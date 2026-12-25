#pragma once
// PEDAL BOARD - cadeia de ate 12 pedais em slots: guitarra -> [slot 1] -> ... -> [slot 6] -> saida. Slots vazios deixam o sinal passar.
// Inserir/remover/trocar pedais pode ser feito com o audio rodando: a interface troca os ponteiros por um instante sob SpinLock
// (a alocacao e o prepare() acontecem ANTES, fora do lock); a thread de audio usa try-lock e, no raro bloco em que a interface
// esta trocando, deixa o sinal passar sem processar (um bloco). Nada de alocacao nem espera no caminho de audio.
#include "Pedal.h"
#include "Guard.h"
#include "Prism/PrismRecorder.h"
#include <array>
#include <juce_core/juce_core.h>

namespace pb {

class Board {
public:
    static constexpr int kSlots = 12;   // capacidade; a interface mostra 6 e cresce com ADD PEDAL

    // ---- estrutura (thread da interface)
    int count() const { int n = 0; for (auto& s : slots) n += s ? 1 : 0; return n; }
    Pedal* pedal(int slot) { return validSlot(slot) ? slots[(size_t) slot].get() : nullptr; }
    const Pedal* pedal(int slot) const { return validSlot(slot) ? slots[(size_t) slot].get() : nullptr; }

    // Coloca o pedal no slot (precisa estar vazio). Retorna false se o slot for invalido/ocupado.
    bool insert(int slot, std::unique_ptr<Pedal> p) {
        if (!p || !validSlot(slot) || slots[(size_t) slot]) return false;
        p->prepare(sampleRate, maxBlk);                                  // fora do lock
        const juce::SpinLock::ScopedLockType lock(lk);
        mix[(size_t) slot] = p->bypass.load() ? 0.f : 1.f; slots[(size_t) slot] = std::move(p); return true;
    }
    // Coloca no primeiro slot livre; retorna o slot ou -1 se a cadeia estiver cheia.
    int insertFirstFree(std::unique_ptr<Pedal> p) {
        for (int i = 0; i < kSlots; ++i) if (!slots[(size_t) i]) return insert(i, std::move(p)) ? i : -1;
        return -1;
    }
    // Tira o pedal do slot e o devolve (quem chama o destroi, fora do lock). nullptr se estava vazio.
    std::unique_ptr<Pedal> remove(int slot) {
        if (!validSlot(slot)) return nullptr;
        const juce::SpinLock::ScopedLockType lock(lk); return std::move(slots[(size_t) slot]);
    }
    // Troca o conteudo de dois slots (um pode estar vazio = mover).
    bool swapSlots(int a, int b) {
        if (!validSlot(a) || !validSlot(b)) return false;
        const juce::SpinLock::ScopedLockType lock(lk);
        std::swap(slots[(size_t) a], slots[(size_t) b]); std::swap(mix[(size_t) a], mix[(size_t) b]); return true;
    }
    void clear() { for (int i = 0; i < kSlots; ++i) { auto p = remove(i); (void) p; } }
    // Troca a cadeia INTEIRA de uma vez (snapshots, presets): os novos pedais ja vem prontos; o som abaixa em ~3 ms, a troca e feita sob um unico
    // lock e o som volta. Os pedais antigos ficam em `novos` (quem chama os destroi, fora do lock). Sem lacunas nem estalos.
    void replaceAll(std::array<std::unique_ptr<Pedal>, kSlots>& novos) {
        for (auto& p : novos) if (p) p->prepare(sampleRate, maxBlk);
        duck.store(0.f); juce::Thread::sleep(18);
        { const juce::SpinLock::ScopedLockType lock(lk);
          for (int s = 0; s < kSlots; ++s) { std::swap(slots[(size_t) s], novos[(size_t) s]); mix[(size_t) s] = slots[(size_t) s] ? (slots[(size_t) s]->bypass.load() ? 0.f : 1.f) : 0.f; } }
        duck.store(1.f);
    }

    void prepare(double sr, int maxBlock) {
        sampleRate = sr; maxBlk = std::max(16, maxBlock); guard.prepare(sr);
        if (recDir.isNotEmpty() && sr != recSr) { recReady.store(false); const bool a = recDry.prepare(sr, (recDir + "/dry").toStdString()), b = recWet.prepare(sr, (recDir + "/wet").toStdString()); recDry.setCrossfadeMs(5.0); recWet.setCrossfadeMs(5.0); recSr = sr; recReady.store(a && b); }
        scrL.assign((size_t) maxBlk, 0.f); scrR.assign((size_t) maxBlk, 0.f);
        const juce::SpinLock::ScopedLockType lock(lk);                    // so no inicio/troca de dispositivo, com o audio parado
        for (int i = 0; i < kSlots; ++i) if (slots[(size_t) i]) { slots[(size_t) i]->prepare(sr, maxBlk); mix[(size_t) i] = slots[(size_t) i]->bypass.load() ? 0.f : 1.f; }
    }
    double getSampleRate() const noexcept { return sampleRate; }

    void midiCC(int cc, int value) noexcept {                             // thread de MIDI (pode esperar a interface por microssegundos)
        const juce::SpinLock::ScopedLockType lock(lk);
        for (auto& s : slots) if (s) s->midiCC(cc, value);
    }

    // ---- audio (thread de audio)
    std::atomic<float> inGainDb{0.f}, outGainDb{0.f};                     // -24..+24 dB
    std::atomic<float> inPeak{0.f}, outPeak{0.f}, outPeakL{0.f}, outPeakR{0.f};                         // pico do ultimo bloco (medidores)

    // ---- protecao contra microfonia
    FeedbackGuard guard;

    // ---- gravador da cadeia (DRY = entrada ja com o ganho de entrada; WET = saida final). REC grava os dois; PLAY toca o DRY
    // pela cadeia (reamp: ouve o timbre com o take) ou o WET como foi gravado. Nada de arquivo no callback de audio.
    enum class PlayMode { DryThroughChain = 0, WetAsRecorded };
    std::atomic<int> playMode{(int) PlayMode::WetAsRecorded};          // padrao: toca COMO FOI GRAVADO (take em bypass toca em bypass); REAMP (DRY pela cadeia) so quando o usuario escolhe
    std::atomic<float> recOutDb{0.f};                                     // VOLUME DE SAIDA DO GRAVADOR: so atua enquanto um take toca (-60..+12 dB; -60 ou menos = MUDO)
    prismrec::Recorder recDry, recWet;
    bool prepareRecorder(const juce::String& dir) {
        recDir = dir; recSr = 0.0; juce::File(dir).createDirectory();
        recReady.store(false); const bool a = recDry.prepare(sampleRate, (dir + "/dry").toStdString()), b = recWet.prepare(sampleRate, (dir + "/wet").toStdString());
        recDry.setCrossfadeMs(5.0); recWet.setCrossfadeMs(5.0); recSr = sampleRate; recReady.store(a && b); return a && b;
    }
    bool recorderReady() const noexcept { return recReady.load(); }
    bool recording() const { return recDry.getState() == prismrec::State::Rec || recWet.getState() == prismrec::State::Rec; }
    bool recStart() { if (!recReady.load()) return false; stopPlay(); const bool a = recDry.record(2), b = recWet.record(2); return a && b; }
    void recStop() { recDry.stopRecording(); recWet.stopRecording(); }
    prismrec::Recorder& active() noexcept { return playMode.load() == (int) PlayMode::WetAsRecorded ? recWet : recDry; }
    // Musica de referencia (LEARN TONE: take "Ref: ...") NUNCA passa pela cadeia: a cadeia e do instrumento. Toca sempre como esta (WET), em qualquer modo.
    static bool isReference(const std::string& name) { return name.rfind("Ref: ", 0) == 0; }
    void forceReferenceAsIs() {
        if (!recDry.hasTake()) return; const auto t = recDry.current(); if (!isReference(t.name)) return;
        std::string wetId; for (auto& w : recWet.takes()) if (w.name == t.name) wetId = w.id;
        if (wetId.empty() && recWet.importWav(recDir.toStdString() + "/dry/" + t.id + ".wav", t.name)) { for (auto& w : recWet.takes()) if (w.name == t.name) wetId = w.id; recWet.refreshPeaks(); }
        if (!wetId.empty()) { if (recWet.selectedId() != wetId || recWet.getState() != prismrec::State::Play) recWet.selectTake(wetId); playMode = (int) PlayMode::WetAsRecorded; }
    }
    // Liga/desliga o loop SEM perder a posicao: o gravador reinicia a leitura quando o loop muda, entao a leitura e reposicionada no ponto atual
    // (se o loop A-B estiver ligado e o ponto estiver fora dele, vai para A). Toca, pausa e parado continuam como estavam.
    void setLoop(bool on) {
        for (auto* r : { &recDry, &recWet }) {
            const bool has = r->hasTake(); const auto st = r->getState(); const bool live = st == prismrec::State::Play || st == prismrec::State::Paused;
            const uint64_t pos = r->positionFrames(); r->setLoop(on); if (!has || st == prismrec::State::Rec) continue;
            const auto t = r->current(); uint64_t to = live ? pos : t.start();
            if (on && t.loopB > t.loopA && (!live || to < t.loopA || to >= t.loopB)) to = t.loopA;
            r->seekFrame((int64_t) to);
        }
    }
    bool play() { if (recording() || !recReady.load()) return false; forceReferenceAsIs(); auto& a = active(); auto& o = (&a == &recDry) ? recWet : recDry; o.stop(); return a.play(); }
    void pausePlay() { recDry.pause(); recWet.pause(); }
    void stopPlay() { recDry.stop(); recWet.stop(); }
    void stopAll() { if (recording()) recStop(); else stopPlay(); }
    double recSeconds() { return recording() ? (double) recDry.recordedFrames() / std::max(1.0, sampleRate) : (double) active().positionFrames() / std::max(1.0, sampleRate); }

    void process(float* l, float* r, int n) noexcept {
        while (n > 0) { const int k = std::min(n, maxBlk); processBlock(l, r, k); l += k; r += k; n -= k; }
    }

private:
    static bool validSlot(int s) noexcept { return s >= 0 && s < kSlots; }
    void processBlock(float* l, float* r, int n) noexcept {
        const float gi = dbToLin(inGainDb.load()), go = dbToLin(outGainDb.load());
        float pi = 0.f;
        for (int i = 0; i < n; ++i) { l[i] = fin(l[i]) * gi; r[i] = fin(r[i]) * gi; pi = std::max(pi, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
        inPeak.store(pi, std::memory_order_relaxed);
        guard.analyse(l, n);                                                // microfonia: olha a entrada ao vivo
        const bool rdy = recReady.load(std::memory_order_relaxed);
        if (rdy) recDry.process(l, r, n);                                   // grava a entrada; se um take DRY toca, ele a substitui
        {
            const juce::SpinLock::ScopedTryLockType lock(lk);
            if (lock.isLocked()) {
                for (int s = 0; s < kSlots; ++s) {
                    Pedal* ped = slots[(size_t) s].get(); if (!ped) continue;
                    if (ped->handlesBypass()) { ped->process(l, r, n); mix[(size_t) s] = ped->bypass.load() ? 0.f : 1.f; continue; }   // AETHER: bypass proprio (trails, recorder vivo)
                    const float target = ped->bypass.load(std::memory_order_relaxed) ? 0.f : 1.f; float& m = mix[(size_t) s];
                    if (target == 0.f && m == 0.f) continue;                   // contornado: o sinal passa direto
                    if (target == 1.f && m == 1.f) { ped->process(l, r, n); continue; }
                    std::memcpy(scrL.data(), l, sizeof(float) * (size_t) n); std::memcpy(scrR.data(), r, sizeof(float) * (size_t) n);
                    ped->process(scrL.data(), scrR.data(), n);                 // transicao: crossfade linear ao longo do bloco
                    for (int i = 0; i < n; ++i) { const float a = m + (target - m) * (float) (i + 1) / (float) n;
                        l[i] = (1.f - a) * l[i] + a * fin(scrL[(size_t) i]); r[i] = (1.f - a) * r[i] + a * fin(scrR[(size_t) i]); }
                    m = target;
                }
            }
        }
        float po = 0.f, pl = 0.f, pr = 0.f;
        for (int i = 0; i < n; ++i) { l[i] = std::clamp(fin(l[i]) * go, -1.f, 1.f); r[i] = std::clamp(fin(r[i]) * go, -1.f, 1.f); pl = std::max(pl, std::fabs(l[i])); pr = std::max(pr, std::fabs(r[i])); }
        po = std::max(pl, pr); outPeak.store(po, std::memory_order_relaxed); outPeakL.store(pl, std::memory_order_relaxed); outPeakR.store(pr, std::memory_order_relaxed);
        if (rdy) recWet.process(l, r, n);                                   // grava a saida; se um take WET toca, ele a substitui
        if (rdy) {                                                          // volume do gravador: so enquanto um take toca; rampa de ~2 ms (sem estalo)
            const bool playing = recDry.getState() == prismrec::State::Play || recWet.getState() == prismrec::State::Play;
            const float rdb = recOutDb.load(std::memory_order_relaxed); const float target = playing ? (!std::isfinite(rdb) || rdb <= -60.f ? 0.f : std::pow(10.f, std::min(rdb, 12.f) / 20.f)) : 1.f;
            if (recG != target || recG != 1.f) { const float k = 1.f - std::exp(-1.f / (float) std::max(1.0, sampleRate * 0.002));
                for (int i = 0; i < n; ++i) { recG += (target - recG) * k; l[i] = std::clamp(l[i] * recG, -1.f, 1.f); r[i] = std::clamp(r[i] * recG, -1.f, 1.f); } if (std::fabs(recG - target) < 1e-4f) recG = target; } }
        { const float t = duck.load(std::memory_order_relaxed);             // troca de cadeia: rampa de ~3 ms (sem estalo)
          if (duckG != t || duckG != 1.f) { const float k = 1.f - std::exp(-1.f / (float) std::max(1.0, sampleRate * 0.003));
              for (int i = 0; i < n; ++i) { duckG += (t - duckG) * k; l[i] *= duckG; r[i] *= duckG; } if (std::fabs(duckG - t) < 1e-4f) duckG = t; } }
        guard.apply(l, r, n);                                               // microfonia detectada: saida silenciada
    }
    static float fin(float x) noexcept { return std::isfinite(x) ? x : 0.f; }
    static float dbToLin(float db) noexcept { return std::isfinite(db) ? std::pow(10.f, std::clamp(db, -24.f, 24.f) / 20.f) : 1.f; }

    std::array<std::unique_ptr<Pedal>, kSlots> slots;
    std::array<float, kSlots> mix{};
    juce::SpinLock lk;
    std::vector<float> scrL, scrR;
    double sampleRate = 48000.0; int maxBlk = 512; juce::String recDir; float recG = 1.f, duckG = 1.f; std::atomic<float> duck{1.f}; double recSr = 0.0; std::atomic<bool> recReady{false};
};

} // namespace pb
