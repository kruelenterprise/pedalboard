// Teste do plugin VALORIA como um HOST de verdade carrega: abre o arquivo .vst3, cria a instancia, processa audio e confere contra o pedal direto.
// Uso: test_valoria_plugin "/caminho/ED AUDIO VALORIA.vst3" [captura.png]   (rodar sob xvfb-run para criar a janela)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cstdio>
#include <random>
#include "Board/ValoriaPedal.h"
#include "Board/LearnTone.h"
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
static const double FS = 48000.0;

static std::unique_ptr<juce::AudioPluginInstance> load(juce::AudioPluginFormatManager& fm, const juce::String& path, int block = 256) {
    juce::OwnedArray<juce::PluginDescription> d; fm.getFormat(0)->findAllTypesForFile(d, path); if (d.isEmpty()) return nullptr; juce::String err;
    auto p = fm.createPluginInstance(*d[0], FS, block, err); if (!p) std::printf("erro ao criar: %s\n", err.toRawUTF8()); return p;
}
// Parametros de um VST3 hospedado nao sao RangedAudioParameter e o ID e um numero: acha pelo NOME de tela (o mesmo que o plugin declara) e converte o valor real para 0..1
static pb::ValoriaPedal gDesc;   // so para ler nomes/faixas dos parametros
static juce::AudioProcessorParameter* byName(juce::AudioPluginInstance& p, const juce::String& id) {
    if (id == "bypass") { for (auto* q : p.getParameters()) if (q->getName(64) == "Bypass") return q; return nullptr; }
    const int i = gDesc.indexOf(id.toRawUTF8()); if (i < 0) return nullptr; for (auto* q : p.getParameters()) if (q->getName(64) == juce::String(gDesc.desc(i).name)) return q; return nullptr; }
static float toNorm(const juce::String& id, float real) {
    if (id == "bypass") return real >= 0.5f ? 1.f : 0.f; const auto& d = gDesc.desc(gDesc.indexOf(id.toRawUTF8()));
    if (d.kind == pb::Kind::Choice) { const int n = juce::StringArray::fromTokens(d.choices, "|", "").size(); return n > 1 ? real / (float) (n - 1) : 0.f; } if (d.kind == pb::Kind::Toggle) return real >= 0.5f ? 1.f : 0.f; return (real - d.lo) / (d.hi - d.lo); }
static void setReal(juce::AudioPluginInstance& p, const juce::String& id, float real) { auto* q = byName(p, id); CHECK(q != nullptr); if (q) q->setValueNotifyingHost(toNorm(id, real)); }
// Um host entrega as mudancas de parametro junto com o audio: depois de mexer, processa um bloco curto para elas chegarem ao plugin
static void settle(juce::AudioPluginInstance& p) { juce::AudioBuffer<float> b(2, 64); b.clear(); juce::MidiBuffer m; p.processBlock(b, m); }
static std::vector<float> run(juce::AudioPluginInstance& p, const std::vector<float>& in, int block = 256) {
    std::vector<float> out; juce::MidiBuffer m; for (size_t at = 0; at < in.size(); at += (size_t) block) { const int n = (int) std::min<size_t>((size_t) block, in.size() - at); juce::AudioBuffer<float> b(2, n); for (int i = 0; i < n; ++i) { b.setSample(0, i, in[at + (size_t) i]); b.setSample(1, i, in[at + (size_t) i]); } p.processBlock(b, m); for (int i = 0; i < n; ++i) out.push_back(b.getSample(0, i)); } return out; }
static double rmsDb(const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < std::min(b, v.size()); ++i) s += (double) v[i] * v[i]; return 10 * std::log10(s / (double) (b - a) + 1e-20); }

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("uso: %s plugin.vst3 [captura.png]\n", argv[0]); return 2; }
    juce::ScopedJuceInitialiser_GUI init; juce::AudioPluginFormatManager fm; fm.addFormat(new juce::VST3PluginFormat()); const juce::String path(argv[1]);
    auto plug = load(fm, path); if (!plug) { std::printf("FAIL: nao consegui carregar o VST3\n"); return 1; }
    std::printf("plugin carregado: \"%s\" | fabricante \"%s\" | %d parametros | editor=%d\n", plug->getName().toRawUTF8(), plug->getPluginDescription().manufacturerName.toRawUTF8(), plug->getParameters().size(), (int) plug->hasEditor());
    CHECK(plug->getName() == "ED AUDIO VALORIA"); CHECK(plug->hasEditor()); CHECK(plug->getParameters().size() >= 20); for (const char* id : { "mode", "gate", "tight", "quality", "bypass", "gate_tone", "gate_hum", "master" }) CHECK(byName(*plug, id) != nullptr);
    plug->setPlayConfigDetails(2, 2, FS, 256); plug->prepareToPlay(FS, 256);
    auto in = pb::lt::pinkNoise((size_t) (2 * FS), 0.1, 9);
    // 1) mesmo som que o pedal direto (mesmos parametros)
    pb::ValoriaPedal ref; ref.prepare(FS, 256);
    struct P { const char* id; float v; } cfg[] = { { "mode", 3 }, { "gain", 8.f }, { "master", 6.f }, { "preamp", 7.f }, { "quality", 1 }, { "tight", 120.f }, { "gate", -80.f }, { "gate_hum", 2 } };
    for (auto& c : cfg) { setReal(*plug, c.id, c.v); ref.set(c.id, c.v); }
    auto a = run(*plug, in); auto r = in; auto rr = in; for (size_t at = 0; at + 256 <= r.size(); at += 256) ref.process(r.data() + at, rr.data() + at, 256);
    double maxd = 0; for (size_t i = 0; i < std::min(a.size(), r.size()); ++i) maxd = std::max(maxd, (double) std::fabs(a[i] - r[i]));
    std::printf("plugin x pedal direto (mesmos parametros): diferenca maxima = %.9f | nivel %.1f dBFS\n", maxd, rmsDb(a, 24000, 96000)); CHECK(maxd < 1e-5); CHECK(rmsDb(a, 24000, 96000) > -40.0);
    // 2) automacao: master a 0 => silencio
    setReal(*plug, "master", 0.f); auto z = run(*plug, in); std::printf("automacao (master = 0): %.1f dBFS (antes %.1f)\n", rmsDb(z, 48000, 96000), rmsDb(a, 48000, 96000)); CHECK(rmsDb(z, 48000, 96000) < rmsDb(a, 48000, 96000) - 20.0); setReal(*plug, "master", 6.f);
    // 3) latencia segue QUALITY ao preparar
    for (int q = 0; q < 3; ++q) { setReal(*plug, "quality", (float) q); settle(*plug); plug->prepareToPlay(FS, 256); const int expect = q == 0 ? 0 : (q == 1 ? 6 : 16); std::printf("QUALITY %d: latencia informada ao host = %d (esperado %d)\n", q, plug->getLatencySamples(), expect); CHECK(plug->getLatencySamples() == expect); }
    setReal(*plug, "quality", 1.f); settle(*plug); plug->prepareToPlay(FS, 256);
    // 4) estado: salvar, restaurar em outra instancia, mesmo som
    settle(*plug); juce::MemoryBlock st; plug->getStateInformation(st); auto plug2 = load(fm, path); CHECK(plug2 != nullptr);
    if (plug2) { plug2->setPlayConfigDetails(2, 2, FS, 256); plug2->prepareToPlay(FS, 256); plug2->setStateInformation(st.getData(), (int) st.getSize()); settle(*plug2); settle(*plug); int same = 0, tot = 0; for (auto* q : plug->getParameters()) { juce::AudioProcessorParameter* r2 = nullptr; for (auto* x : plug2->getParameters()) if (x->getName(64) == q->getName(64)) r2 = x; ++tot; if (r2 && std::fabs(r2->getValue() - q->getValue()) < 1e-4f) ++same; }
      std::printf("estado: %d de %d parametros iguais na instancia restaurada (%zu bytes)\n", same, tot, st.getSize()); CHECK(same == tot);
      plug->reset(); plug2->reset(); auto o1 = run(*plug, in), o2 = run(*plug2, in); double d = 0; for (size_t i = 0; i < o1.size(); ++i) d = std::max(d, (double) std::fabs(o1[i] - o2[i])); std::printf("   som da instancia restaurada: diferenca maxima %.9f\n", d); CHECK(d < 1e-5); }
    // 5) bypass: saida = entrada
    setReal(*plug, "bypass", 1.f); settle(*plug); { auto o = run(*plug, in); double d = 0; for (size_t i = 0; i < o.size(); ++i) d = std::max(d, (double) std::fabs(o[i] - in[i])); std::printf("bypass: diferenca maxima para a entrada = %.9f\n", d); CHECK(d < 1e-6); } setReal(*plug, "bypass", 0.f);
    // 6) blocos de tamanhos estranhos (1, 7, 513, 4096), mono e estereo: sem NaN e dentro de +-1
    for (int bs : { 1, 7, 513, 4096 }) { plug->prepareToPlay(FS, bs); auto o = run(*plug, in, bs);   // o host nunca passa de samplesPerBlock
      bool ok = true; for (auto x : o) ok = ok && std::isfinite(x) && std::fabs(x) <= 1.0001f; CHECK(ok); }
    { juce::AudioProcessor::BusesLayout mono; mono.inputBuses.add(juce::AudioChannelSet::mono()); mono.outputBuses.add(juce::AudioChannelSet::mono()); CHECK(plug->checkBusesLayoutSupported(mono)); }
    // 7) janela: cria o editor, deixa rodar uns quadros, captura e destroi sem travar
    { std::unique_ptr<juce::AudioProcessorEditor> ed(plug->createEditor()); CHECK(ed != nullptr); if (ed) { ed->setVisible(false); auto img = ed->createComponentSnapshot(ed->getLocalBounds()); std::printf("editor: %dx%d\n", ed->getWidth(), ed->getHeight()); CHECK(ed->getWidth() > 400 && img.isValid());
        if (argc > 2) { juce::FileOutputStream out{ juce::File(argv[2]) }; if (out.openedOk()) { out.setPosition(0); out.truncate(); juce::PNGImageFormat().writeImageToStream(img, out); } } } }
    std::printf(fails ? "%d falha(s)\n" : "plugin VALORIA (VST3 carregado como host): todos os testes passaram\n", fails); return fails != 0;
}
