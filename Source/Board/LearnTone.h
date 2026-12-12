#pragma once
#include "../App/I18n.h"
// PEDAL BOARD - LEARN TONE: o musico envia uma musica/audio de referencia e diz o timbre que quer; a IA prepara a cadeia.
//
// Fluxo (cada etapa e testada separadamente):
//   1) analyse()      - ANALISE LOCAL do audio (sem rede): nivel, dinamica, bandas por oitava, centroide, rolloff, largura estereo,
//                       indice de saturacao e de ambiencia. So esses NUMEROS saem da maquina; o audio nunca e enviado.
//   2) buildPrompt()  - texto com o pedido do musico, os numeros e o catalogo REAL de efeitos/parametros deste app.
//   3) LlmClient      - chamada a API (Anthropic Messages) com a chave do proprio usuario, guardada so no computador dele.
//   4) parsePlan()    - le o JSON da resposta (aceita texto em volta/``` ), sem confiar em nada.
//   5) applyPlan()    - VALIDA: so efeitos que existem, so parametros que existem, valores limitados a faixa de cada parametro,
//                       no maximo N pedais. Nada fora do catalogo e aplicado. O chamador guarda o estado anterior para DESFAZER.
//   6) heuristicPlan()- plano OFFLINE simples (palavras-chave + numeros) quando nao ha chave/rede ou a chamada falha.
// Limite honesto: separar a guitarra de uma mistura inteira nao e possivel so com estes numeros; a analise descreve a musica
// como um todo (brilho, graves, dinamica, ambiencia). Ela orienta, nao "clona" o timbre.
#include "Effects.h"
#include "Board.h"
#include <complex>
#include <map>
#include <optional>
#include <random>
#include <juce_core/juce_core.h>

namespace pb::lt {

// ------------------------------------------------------------------------------------------------ 1) analise local
struct Features {
    bool valid = false; double seconds = 0, sampleRate = 0;
    double rmsDb = -120, peakDb = -120, crestDb = 0;          // do trecho analisado
    double bandDb[9] = {};                                    // energia por oitava (63 125 250 500 1k 2k 4k 8k 16k Hz), dB relativo ao total
    double centroidHz = 0, rolloffHz = 0, flatness = 0;       // forma do espectro medio (flatness 0..1: 0 = tonal, 1 = ruido)
    double stereoWidth = 0;                                   // 0 = mono, 1 = lado igual ao centro
    double dynRangeDb = 0;                                    // p95 - p10 do nivel de curto prazo
    double driveIndex = 0, ambienceIndex = 0;                 // 0..1 (estimativas grosseiras, ver limite acima)
};

inline void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * M_PI / (double) len; const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w(1.0, 0.0); for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } }
    }
}

// L e R de comprimento n (R pode ser nulo = mono). Analisa no maximo 120 s (o trecho do meio).
inline Features analyse(const float* L, const float* R, size_t n, double sr) {
    Features f; if (!L || n < (size_t) (sr * 0.5) || sr < 8000.0) return f;
    const size_t maxN = (size_t) (120.0 * sr), off = n > maxN ? (n - maxN) / 2 : 0, N = std::min(n, maxN);
    std::vector<float> m(N); double sumM = 0, sumS = 0, pk = 0, e = 0;
    for (size_t i = 0; i < N; ++i) { const float l = L[off + i], r = R ? R[off + i] : l; if (!std::isfinite(l) || !std::isfinite(r)) return f;
        const float mid = 0.5f * (l + r), side = 0.5f * (l - r); m[i] = mid; sumM += (double) mid * mid; sumS += (double) side * side; pk = std::max(pk, (double) std::max(std::fabs(l), std::fabs(r))); e += (double) mid * mid; }
    const double rms = std::sqrt(e / (double) N); if (rms < 1e-6) return f;                 // silencio: nada a analisar
    f.sampleRate = sr; f.seconds = (double) N / sr; f.rmsDb = 20.0 * std::log10(rms); f.peakDb = 20.0 * std::log10(std::max(pk, 1e-9)); f.crestDb = f.peakDb - f.rmsDb;
    f.stereoWidth = R ? std::clamp(std::sqrt(sumS / std::max(sumM, 1e-12)), 0.0, 1.0) : 0.0;
    // nivel de curto prazo (50 ms)
    const size_t fw = (size_t) (sr * 0.05); std::vector<double> st; for (size_t i = 0; i + fw <= N; i += fw) { double s = 0; for (size_t k = 0; k < fw; ++k) s += (double) m[i + k] * m[i + k]; st.push_back(10.0 * std::log10(s / (double) fw + 1e-12)); }
    auto sorted = st; std::sort(sorted.begin(), sorted.end()); auto pct = [&](double p) { return sorted.empty() ? -120.0 : sorted[(size_t) std::clamp(p * (double) (sorted.size() - 1), 0.0, (double) (sorted.size() - 1))]; };
    f.dynRangeDb = pct(0.95) - pct(0.10);
    // espectro medio (FFT 4096, Hann, passo 2048), so quadros com energia > -50 dB do pico de nivel
    const size_t S = 4096; std::vector<double> pw(S / 2 + 1, 0.0); int used = 0; const double gate = pct(0.95) - 50.0;
    std::vector<double> win(S); for (size_t i = 0; i < S; ++i) win[i] = 0.5 - 0.5 * std::cos(2.0 * M_PI * (double) i / (double) S);
    std::vector<std::complex<double>> buf(S);
    for (size_t i = 0; i + S <= N; i += S / 2) {
        double s = 0; for (size_t k = 0; k < S; ++k) s += (double) m[i + k] * m[i + k]; if (10.0 * std::log10(s / (double) S + 1e-12) < gate) continue;
        for (size_t k = 0; k < S; ++k) buf[k] = { (double) m[i + k] * win[k], 0.0 }; fft(buf); for (size_t k = 0; k <= S / 2; ++k) pw[k] += std::norm(buf[k]); ++used; }
    if (used == 0) return f; for (auto& v : pw) v /= used;
    const double binHz = sr / (double) S; double tot = 0, cen = 0; for (size_t k = 1; k <= S / 2; ++k) { tot += pw[k]; cen += pw[k] * (double) k * binHz; }
    if (tot <= 0) return f; f.centroidHz = cen / tot; double acc = 0; for (size_t k = 1; k <= S / 2; ++k) { acc += pw[k]; if (acc >= 0.85 * tot) { f.rolloffHz = (double) k * binHz; break; } }
    static const double centers[9] = { 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    for (int b = 0; b < 9; ++b) { const double lo = centers[b] / std::sqrt(2.0), hi = centers[b] * std::sqrt(2.0); double s = 0; for (size_t k = 1; k <= S / 2; ++k) { const double hz = (double) k * binHz; if (hz >= lo && hz < hi) s += pw[k]; } f.bandDb[b] = 10.0 * std::log10(s / tot + 1e-12); }
    { double lg = 0, am = 0; int c = 0; for (size_t k = (size_t) (100.0 / binHz); k <= (size_t) (8000.0 / binHz) && k <= S / 2; ++k) { lg += std::log(pw[k] + 1e-20); am += pw[k]; ++c; } f.flatness = c ? std::clamp(std::exp(lg / c) / (am / c + 1e-30), 0.0, 1.0) : 0.0; }
    // estimativas grosseiras: saturacao = crista baixa + espectro denso nos agudos; ambiencia = pouca variacao de nivel
    const double hiFrac = std::pow(10.0, (f.bandDb[6] + 0.0) / 10.0) + std::pow(10.0, f.bandDb[7] / 10.0);
    f.driveIndex = std::clamp(0.7 * std::clamp((15.0 - f.crestDb) / 8.0, 0.0, 1.0) + 0.3 * std::clamp(hiFrac / 0.08, 0.0, 1.0), 0.0, 1.0);
    f.ambienceIndex = std::clamp(1.0 - f.dynRangeDb / 30.0, 0.0, 1.0);
    f.valid = true; return f;
}

// ------------------------------------------------------------------------------------------------ catalogo e prompt
// Catalogo REAL deste app (efeitos embutidos): e o que a IA recebe e o unico vocabulario aceito na resposta.
inline std::string catalogText() {
    std::string s;
    for (auto& e : effects()) { if (e.external) continue; auto p = e.make(); if (!p) continue;
        s += "- id \"" + e.id + "\" (" + e.name + ", " + categoryName(e.category) + "): " + e.subtitle + "\n  params:";
        for (int i = 0; i < p->numParams(); ++i) { const auto& d = p->desc(i); s += std::string(" ") + d.id + "[" + juce::String(d.lo).toStdString() + ".." + juce::String(d.hi).toStdString() + " def " + juce::String(d.def).toStdString();
            if (d.kind == Kind::Choice) s += std::string(" choices:") + d.choices; s += "]"; }
        s += "\n"; }
    return s;
}
inline std::string systemPrompt() {
    const char* lang = i18n::current() == i18n::PT ? "portugues do Brasil." : i18n::current() == i18n::ES ? "espanol." : "ingles americano.";
    return "Voce e um engenheiro de timbre de guitarra, baixo e voz. Recebe: (1) o que o musico quer, (2) numeros medidos de um audio de referencia, "
           "(3) o catalogo dos efeitos disponiveis num pedal board virtual. Responda SOMENTE com um objeto JSON, sem texto fora dele, no formato:\n"
           "{\"name\":\"nome curto do timbre\",\"notes\":\"1-3 frases do que foi feito e por que\",\"inputGainDb\":0,\"outputGainDb\":0,"
           "\"chain\":[{\"effect\":\"<id do catalogo>\",\"bypass\":false,\"params\":{\"<id do parametro>\":<numero>}}]}\n"
           "Regras: use SOMENTE ids de efeito e de parametro do catalogo; valores numericos dentro da faixa [min..max] de cada parametro "
           "(para parametros com choices, use o indice inteiro); no maximo 6 efeitos, na ordem do sinal (gate/compressor -> amp/distorcao -> EQ -> modulacao -> delay/reverb); "
           "inputGainDb e outputGainDb entre -12 e 12. Nao invente efeitos. Os numeros do audio descrevem a musica inteira (nao so a guitarra): "
           "use-os como orientacao de brilho, graves, dinamica e ambiencia, e priorize o que o musico pediu. "
           "Escreva os textos \"name\" e \"notes\" em " + std::string(lang);
}
inline std::string featuresText(const Features& f) {
    auto d = [](double v, int p = 1) { return juce::String(v, p).toStdString(); };
    std::string s = "duracao analisada " + d(f.seconds, 0) + " s; nivel RMS " + d(f.rmsDb) + " dBFS; pico " + d(f.peakDb) + " dBFS; fator de crista " + d(f.crestDb) + " dB; faixa dinamica " + d(f.dynRangeDb) + " dB;\n"
                    "energia por oitava (dB relativo ao total) 63Hz " + d(f.bandDb[0]) + ", 125 " + d(f.bandDb[1]) + ", 250 " + d(f.bandDb[2]) + ", 500 " + d(f.bandDb[3]) + ", 1k " + d(f.bandDb[4]) + ", 2k " + d(f.bandDb[5]) + ", 4k " + d(f.bandDb[6]) + ", 8k " + d(f.bandDb[7]) + ", 16k " + d(f.bandDb[8]) + ";\n"
                    "centroide espectral " + d(f.centroidHz, 0) + " Hz; rolloff 85% " + d(f.rolloffHz, 0) + " Hz; planura espectral " + d(f.flatness, 3) + "; largura estereo " + d(f.stereoWidth, 2) + ";\n"
                    "indice de saturacao estimado " + d(f.driveIndex, 2) + " (0..1); indice de ambiencia estimado " + d(f.ambienceIndex, 2) + " (0..1).";
    return s;
}
inline std::string userPrompt(const Features* f, const std::string& request) {
    std::string s = "PEDIDO DO MUSICO: " + (request.empty() ? std::string("(nenhum texto: copie o carater geral da referencia)") : request) + "\n\n";
    if (f && f->valid) s += "MEDIDAS DA REFERENCIA:\n" + featuresText(*f) + "\n\n"; else s += "MEDIDAS DA REFERENCIA: (sem audio; use so o pedido)\n\n";
    return s + "CATALOGO DE EFEITOS:\n" + catalogText();
}

// ------------------------------------------------------------------------------------------------ 4) plano e validacao
struct PedalPlan { std::string effect; bool bypass = false; std::vector<std::pair<std::string, juce::var>> params; };
struct Plan { std::string name, notes, source; std::vector<PedalPlan> chain; std::optional<float> inGainDb, outGainDb; };

inline bool parsePlan(const std::string& text, Plan& out, std::string& err) {
    const auto a = text.find('{'), b = text.rfind('}'); if (a == std::string::npos || b == std::string::npos || b < a) { err = TRS("a resposta nao contem JSON"); return false; }
    juce::var v; const auto r = juce::JSON::parse(juce::String(text.substr(a, b - a + 1)), v); if (r.failed() || !v.isObject()) { err = TRS("JSON invalido"); return false; }
    Plan p; p.name = v.getProperty("name", "").toString().toStdString(); p.notes = v.getProperty("notes", "").toString().toStdString();
    auto num = [&](const char* k) -> std::optional<float> { const auto x = v.getProperty(k, juce::var()); if (x.isDouble() || x.isInt() || x.isInt64()) { const double d = (double) x; if (std::isfinite(d)) return (float) std::clamp(d, -12.0, 12.0); } return std::nullopt; };
    p.inGainDb = num("inputGainDb"); p.outGainDb = num("outputGainDb");
    const auto ch = v.getProperty("chain", juce::var()); if (!ch.isArray()) { err = TRS("falta o campo chain (lista)"); return false; }
    for (int i = 0; i < ch.size(); ++i) { const auto& e = ch[i]; if (!e.isObject()) continue; PedalPlan pp; pp.effect = e.getProperty("effect", "").toString().toStdString(); pp.bypass = (bool) e.getProperty("bypass", false);
        if (auto* o = e.getProperty("params", juce::var()).getDynamicObject()) for (auto& kv : o->getProperties()) pp.params.emplace_back(kv.name.toString().toStdString(), kv.value);
        p.chain.push_back(std::move(pp)); }
    out = std::move(p); return true;
}

struct ApplyReport { int pedals = 0, params = 0, clamped = 0, unknownEffects = 0, unknownParams = 0, overflow = 0; std::vector<std::string> warnings;
    std::string summary() const { return std::to_string(pedals) + TRS(" pedais, ") + std::to_string(params) + TRS(" ajustes (") + std::to_string(clamped) + TRS(" limitados a faixa, ") + std::to_string(unknownEffects + unknownParams) + TRS(" ignorados)"); } };

// Aplica o plano SO com o que o catalogo permite. Limpa a cadeia atual (o chamador guarda o estado antes para desfazer).
inline ApplyReport applyPlan(Board& b, const Plan& plan, int maxPedals = 6) {
    ApplyReport rep; b.clear(); int slot = 0;
    for (auto& pp : plan.chain) {
        const auto* info = Registry::get().find(pp.effect); if (!info || info->external) { ++rep.unknownEffects; rep.warnings.push_back(TRS("efeito desconhecido ignorado: ") + pp.effect); continue; }
        if (slot >= maxPedals) { ++rep.overflow; rep.warnings.push_back(TRS("alem do limite de ") + std::to_string(maxPedals) + TRS(" pedais: ") + pp.effect); continue; }
        auto ped = info->make(); if (!ped) continue; ped->bypass.store(pp.bypass);
        for (auto& kv : pp.params) {
            int idx = ped->indexOf(kv.first.c_str());
            if (idx < 0) for (int i = 0; i < ped->numParams(); ++i) if (juce::String(ped->desc(i).name).equalsIgnoreCase(juce::String(kv.first))) { idx = i; break; }   // aceita o nome de tela
            if (idx < 0) { ++rep.unknownParams; rep.warnings.push_back(pp.effect + TRS(": parametro desconhecido ignorado: ") + kv.first); continue; }
            const auto& d = ped->desc(idx); double val = d.def; bool ok = false;
            if (kv.second.isBool()) { val = (bool) kv.second ? 1.0 : 0.0; ok = true; }
            else if (kv.second.isDouble() || kv.second.isInt() || kv.second.isInt64()) { val = (double) kv.second; ok = std::isfinite(val); }
            else if (kv.second.isString()) { const auto s = kv.second.toString(); if (d.kind == Kind::Choice) { auto opts = juce::StringArray::fromTokens(d.choices, "|", ""); for (int i = 0; i < opts.size(); ++i) if (opts[i].equalsIgnoreCase(s.trim())) { val = i; ok = true; break; } } if (!ok && s.containsOnly("0123456789.-+eE") && s.isNotEmpty()) { val = s.getDoubleValue(); ok = std::isfinite(val); } }
            if (!ok) { ++rep.unknownParams; rep.warnings.push_back(pp.effect + "." + kv.first + TRS(": valor invalido ignorado")); continue; }
            if (val < d.lo || val > d.hi) ++rep.clamped; ped->set(idx, (float) val); ++rep.params;
        }
        if (b.insert(slot, std::move(ped))) { ++slot; ++rep.pedals; }
    }
    if (plan.inGainDb) b.inGainDb.store(*plan.inGainDb); if (plan.outGainDb) b.outGainDb.store(*plan.outGainDb);
    return rep;
}

// ------------------------------------------------------------------------------------------------ 6) plano offline (palavras-chave + numeros)
inline std::string foldText(const std::string& in) {   // minusculas sem acento (UTF-8 comum do portugues)
    juce::String s = juce::String::fromUTF8(in.c_str()).toLowerCase(); static const char* from[] = { "\xc3\xa1","\xc3\xa0","\xc3\xa2","\xc3\xa3","\xc3\xa9","\xc3\xaa","\xc3\xad","\xc3\xb3","\xc3\xb4","\xc3\xb5","\xc3\xba","\xc3\xa7" }; static const char* to = "aaaaeeiooouc";
    for (int i = 0; i < 12; ++i) s = s.replace(juce::String::fromUTF8(from[i]), juce::String::charToString((juce::juce_wchar) to[i])); return s.toStdString();
}
inline Plan heuristicPlan(const Features* fp, const std::string& request) {
    const std::string q = foldText(request); auto has = [&](std::initializer_list<const char*> ks) { for (auto k : ks) if (q.find(k) != std::string::npos) return true; return false; };
    Features f; if (fp && fp->valid) f = *fp; const bool haveF = f.valid;
    Plan p; p.source = TRS("heuristica offline"); const bool bass = has({ "baixo", "bass", "bajo" }), vocal = has({ "voz", "vocal", "cantor", "cantora", "microfone", "cantante", "microfono", "singer" });
    double g = haveF ? f.driveIndex : 0.35;                                                        // 0 limpo .. 1 muito saturado
    if (has({ "limpo", "clean", "cristalino", "jazz", "limpio" })) g = 0.05; else if (has({ "crunch", "blues", "edge" })) g = 0.35; else if (has({ "drive", "rock", "overdrive" })) g = 0.55;
    else if (has({ "metal", "high gain", "pesado", "heavy", "pesada", "distorc", "fuzz", "brutal" })) g = 0.95;
    const double amb = has({ "reverb", "ambient", "espaco", "espacio", "hall", "catedral", "cathedral", "etereo", "sala" }) ? 0.8 : (haveF ? f.ambienceIndex * 0.6 : 0.1);
    const bool chorus = has({ "chorus", "modula", "largo", "stereo", "estereo", "estéreo" }), sust = has({ "sustain", "solo", "lead", "nota longa", "nota larga", "long note" });
    double lowDb = 0, midDb = 0, hiDb = 0; if (haveF) { lowDb = 0.5 * (f.bandDb[1] + f.bandDb[2]); midDb = 0.5 * (f.bandDb[3] + f.bandDb[4]); hiDb = 0.5 * (f.bandDb[5] + f.bandDb[6]); }
    auto eq3 = [&](double span) { struct E { double lo, mid, hi; }; return E{ std::clamp((lowDb - midDb + 3.0) * 0.8, -span, span), 0.0, std::clamp((hiDb - midDb + 4.0) * 0.8, -span, span) }; };
    auto add = [&](const char* id, std::vector<std::pair<std::string, juce::var>> ps) { PedalPlan pp; pp.effect = id; pp.params = std::move(ps); p.chain.push_back(std::move(pp)); };
    auto N = [](double x) { return juce::var(x); };
    if (g > 0.6 && !vocal) add("gate", { { "threshold", N(-48.0 + 8.0 * (1.0 - g)) }, { "mode", N(0.0) } });
    if (sust && !vocal) add("sustain", { { "sustain", N(55.0 + 20.0 * g) } });
    const auto e = eq3(6.0);
    if (vocal) add("vocal", { { "gain", N(8.0) }, { "tube_drive", N(15.0 + 30.0 * g) }, { "presence", N(std::clamp(e.hi, -4.0, 6.0)) }, { "air", N(2.0) }, { "compression", N(35.0) } });
    else if (bass) add("bass", { { "gain", N(2.0 + 10.0 * g) }, { "drive", N(15.0 + 60.0 * g) }, { "bass", N(e.lo) }, { "treble", N(e.hi) }, { "comp", N(35.0) } });
    else add("valve", { { "gain", N(6.0 + 26.0 * g) }, { "drive", N(10.0 + 80.0 * g) }, { "bass", N(e.lo) }, { "middle", N(e.mid) }, { "treble", N(e.hi) }, { "dynamics", N(50.0 + 20.0 * (1.0 - g)) } });
    if (chorus) add("prism", { { "mix", N(30.0) }, { "depth", N(40.0) }, { "rate", N(0.8) } });
    if (amb > 0.25) add("aether", { { "mix", N(12.0 + 38.0 * amb) } });
    p.name = bass ? TRS("Baixo (offline)") : vocal ? TRS("Voz (offline)") : g < 0.2 ? TRS("Guitarra limpa (offline)") : g < 0.7 ? TRS("Guitarra crunch (offline)") : TRS("Guitarra high gain (offline)");
    p.notes = haveF ? TRS("Plano offline: saturacao estimada ") + std::to_string((int) std::lround(g * 100)) + TRS("%, graves/agudos ajustados pelas bandas medidas. Sem IA: e uma aproximacao simples.") : TRS("Plano offline so pelas palavras do pedido (sem audio).");
    return p;
}

// ------------------------------------------------------------------------------------------------ 3) cliente da IA (Anthropic Messages)
struct LlmConfig { std::string apiKey, model = "claude-sonnet-5-5", endpoint = "https://api.anthropic.com/v1/messages"; };

// Bloqueia ate a resposta: chamar SEMPRE fora da thread de audio e da interface. Devolve false e a mensagem em err (nunca inclui a chave).
inline bool anthropicComplete(const LlmConfig& c, const std::string& system, const std::string& user, std::string& out, std::string& err, int timeoutMs = 90000) {
    if (c.apiKey.empty()) { err = TRS("sem chave de API"); return false; }
    juce::DynamicObject::Ptr body = new juce::DynamicObject(); body->setProperty("model", juce::String(c.model)); body->setProperty("max_tokens", 4096); body->setProperty("system", juce::String(system));
    juce::DynamicObject::Ptr msg = new juce::DynamicObject(); msg->setProperty("role", "user"); msg->setProperty("content", juce::String(user)); juce::Array<juce::var> msgs; msgs.add(juce::var(msg.get())); body->setProperty("messages", msgs);
    int status = 0;
    auto url = juce::URL(juce::String(c.endpoint)).withPOSTData(juce::JSON::toString(juce::var(body.get()), true));
    auto stream = url.createInputStream(juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inPostData).withHttpRequestCmd("POST").withConnectionTimeoutMs(timeoutMs).withStatusCode(&status)
        .withExtraHeaders("x-api-key: " + juce::String(c.apiKey) + "\r\nanthropic-version: 2023-06-01\r\ncontent-type: application/json\r\n"));
    if (!stream) { err = TRS("sem conexao com a API (verifique a internet)"); return false; }
    const auto resp = stream->readEntireStreamAsString(); juce::var v; const bool parsed = juce::JSON::parse(resp, v).wasOk();
    if (status != 200) { juce::String m = parsed ? v.getProperty("error", juce::var()).getProperty("message", "").toString() : juce::String(); err = TRS("a API respondeu ") + std::to_string(status) + (m.isNotEmpty() ? ": " + m.toStdString() : ""); return false; }
    if (!parsed) { err = TRS("resposta da API ilegivel"); return false; }
    const auto content = v.getProperty("content", juce::var()); std::string txt; for (int i = 0; i < content.size(); ++i) if (content[i].getProperty("type", "").toString() == "text") txt += content[i].getProperty("text", "").toString().toStdString();
    if (txt.empty()) { err = TRS("a API nao devolveu texto"); return false; } out = txt; return true;
}


// ------------------------------------------------------------------------------------------------ 7) AJUSTE AUTOMATICO pelo espectro
// Depois de montar a cadeia (IA ou offline), o app RODA a cadeia de verdade (uma copia, fora do audio) com um ruido rosa de teste e mede
// a energia por oitava na saida; compara com a da referencia e ajusta as 6 bandas do MORPH-EQ (iterando 3 vezes) para aproximar o
// BALANCO ESPECTRAL (graves/medios/agudos). So isso e ajustado de forma automatica: ganho/saturacao/ambiente vem do plano.
// Limites: a referencia e uma mistura inteira (bateria, voz...), nao so a guitarra; o ruido rosa nao e uma guitarra; a correcao e limitada
// a +-14 dB e aplicada com 80 % de forca para nao exagerar. Aproxima o brilho e o corpo; nao clona o timbre.
struct FitReport { bool done = false; double errBefore = 0, errAfter = 0; std::string note; float gains[6] = {}; };

inline std::vector<float> pinkNoise(size_t n, double rms, unsigned seed) {
    std::mt19937 g(seed); std::normal_distribution<float> nd(0.f, 1.f); std::vector<float> v(n); double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0; double e = 0;
    for (auto& x : v) { const double w = nd(g); b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520; b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double y = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926; x = (float) y; e += y * y; }
    const float k = (float) (rms / std::sqrt(e / (double) n + 1e-12)); for (auto& x : v) x *= k; return v;
}
inline double bandError(const Features& a, const Features& b) {   // erro RMS (dB) entre os perfis por oitava, sem o nivel geral
    double ma = 0, mb = 0; for (int i = 0; i < 9; ++i) { ma += a.bandDb[i]; mb += b.bandDb[i]; } ma /= 9; mb /= 9; double s = 0; for (int i = 0; i < 9; ++i) { const double d = (a.bandDb[i] - ma) - (b.bandDb[i] - mb); s += d * d; } return std::sqrt(s / 9);
}
// Garante um MORPH-EQ no plano (antes de reverb/modulacao, se houver espaco) e devolve o indice dele.
inline int ensureEq(Plan& p, int maxPedals) {
    for (size_t i = 0; i < p.chain.size(); ++i) if (p.chain[i].effect == "equalizer") return (int) i;
    if ((int) p.chain.size() >= maxPedals) return -1; size_t at = p.chain.size();
    for (size_t i = 0; i < p.chain.size(); ++i) if (p.chain[i].effect == "aether" || p.chain[i].effect == "prism") { at = i; break; }
    PedalPlan e; e.effect = "equalizer"; p.chain.insert(p.chain.begin() + (long) at, e); return (int) at;
}
inline FitReport autoFit(Plan& plan, const Features& ref, double sr, int maxPedals = 6) {
    FitReport rep; if (!ref.valid) { rep.note = TRS("sem referencia analisada"); return rep; }
    const int eqIdx = ensureEq(plan, maxPedals); if (eqIdx < 0) { rep.note = TRS("sem espaco para o MORPH-EQ"); return rep; }
    Board tmp; tmp.prepare(sr, 256); tmp.guard.enabled = false; applyPlan(tmp, plan, maxPedals);
    Pedal* eq = nullptr; for (int i = 0; i < Board::kSlots; ++i) if (auto* q = tmp.pedal(i)) if (std::string(q->id()) == "equalizer") eq = q; if (!eq) { rep.note = TRS("MORPH-EQ nao entrou na cadeia"); return rep; }
    static const char* gid[6] = { "b1_gain", "b2_gain", "b3_gain", "b4_gain", "b5_gain", "b6_gain" }; static const double fc[6] = { 60, 200, 800, 2500, 6000, 12000 }, oc[9] = { 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    float g[6]; for (int k = 0; k < 6; ++k) g[k] = eq->get(gid[k]);
    const size_t N = (size_t) (3.0 * sr); const auto in = pinkNoise(N, 0.05, 11);
    auto measure = [&]() { std::vector<float> l = in, r = in; for (size_t at = 0; at + 256 <= N; at += 256) tmp.process(l.data() + at, r.data() + at, 256); return analyse(l.data(), r.data(), N, sr); };
    Features out = measure(); if (!out.valid) { rep.note = TRS("a cadeia nao produziu sinal de teste"); return rep; }
    rep.errBefore = bandError(ref, out);
    for (int it = 0; it < 3; ++it) {
        double dm = 0; double d[9]; for (int i = 0; i < 9; ++i) { d[i] = ref.bandDb[i] - out.bandDb[i]; dm += d[i]; } dm /= 9; for (int i = 0; i < 9; ++i) d[i] -= dm;   // so o formato, sem o nivel
        for (int k = 0; k < 6; ++k) { double x = 0; if (fc[k] <= oc[0]) x = d[0]; else if (fc[k] >= oc[8]) x = d[8]; else for (int i = 0; i < 8; ++i) if (fc[k] >= oc[i] && fc[k] <= oc[i + 1]) { const double t = std::log(fc[k] / oc[i]) / std::log(oc[i + 1] / oc[i]); x = d[i] * (1 - t) + d[i + 1] * t; }
            g[k] = (float) std::clamp((double) g[k] + 0.8 * 0.6 * x, -14.0, 14.0); eq->set(gid[k], g[k]); }
        out = measure(); if (!out.valid) break; }
    rep.errAfter = bandError(ref, out);
    if (rep.errAfter >= rep.errBefore) { rep.note = TRS("o ajuste automatico nao melhorou o balanco espectral: mantive o plano original"); return rep; }   // nunca piora
    auto& pp = plan.chain[(size_t) eqIdx]; for (int k = 0; k < 6; ++k) { rep.gains[k] = g[k]; bool set = false; for (auto& kv : pp.params) if (kv.first == gid[k]) { kv.second = juce::var((double) g[k]); set = true; } if (!set) pp.params.emplace_back(gid[k], juce::var((double) g[k])); }
    rep.done = true; rep.note = TRS("balanco espectral aproximado da referencia: erro ") + std::to_string((int) std::lround(rep.errBefore * 10) / 10.0).substr(0, 4) + " dB -> " + std::to_string((int) std::lround(rep.errAfter * 10) / 10.0).substr(0, 4) + TRS(" dB (medido no ruido rosa de teste)"); return rep;
}

} // namespace pb::lt
