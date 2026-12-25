#pragma once
#include "I18n.h"
// PEDAL BOARD - interfaces proprias (com a pele) de cada produto, abertas dentro da cadeia ao clicar no pedal.
// Cada painel e a MESMA janela do produto (codigo do repositorio dele, sem copia), em modo embutido: sem audio e sem MIDI proprios.
// Os valores dos controles sao lidos a ~20 Hz e gravados nos parametros do pedal (que alimentam o audio, o estado salvo e os snapshots).
#include <juce_audio_utils/juce_audio_utils.h>
#include "Board/SustainPedal.h"
#include "Board/ValoriaPedal.h"
#include "Board/GatePedal.h"
#include "Board/EqPedal.h"
#include "Board/ValvePedal.h"
#include "Board/BassPedal.h"
#include "Board/VocalPedal.h"
#include "Board/PrismPedal.h"
#include "Board/AetherPedal.h"
#include "Board/ChronosPedal.h"
#include "Board/Board.h"
#include "Board/ValveSoloPedal.h"
#include "Board/AurelioPedal.h"
#include "Source/PluginEditor.h"            // VALVE SOLO DISTORTION: interface com a skin do produto (-I external/signature-series/valve-solo-distortion)
#include "aurelio/Source/PluginEditor.h"   // AURELIO LOUZADA DISTORTION: interface com a skin do produto (-I vendor)
#include "../../external/delay/Source/Chronos/Bridge.h"
#include "../../external/delay/Source/ChronosApp/Root.h"   // CHRONOS DELAY: interface propria (repositorio delay, sem copia)
#include "EQ/EqEngine.h"          // MORPH EQ: nucleo, estado e pecas de interface entram antes, fora de namespace
#include "EQ/Fft.h"
#include "EqApp/EqUi.h"
#include "EqApp/EqState.h"
#include "Valve/Engine.h"         // VALVE ARCHITECT: nucleo e pecas de interface entram antes, fora de namespace
#include "ValveApp/VaUi.h"
#include "ValveApp/VaState.h"
#include "Bass/BassEngine.h"          // VALVE ARCHITECT BASS: nucleo e estado entram antes, fora de namespace
#include "BassApp/BassState.h"
#include "Vocal/Channel.h"           // VALVE ARCHITECT VOCAL: motor, gravador e estado entram antes, fora de namespace
#include "VocalApp/VocalState.h"
#include "Prism/PrismChannel.h"          // PRISM: motor, gravador e estado entram antes, fora de namespace
#include "PrismApp/PrismState.h"
#include "EdLicense/JuceAdapter.h"      // licenca do PRISM: fora de namespace (a biblioteca edlicense define ::edlic)
#include "Aether/AetherChannel.h"          // AETHER: motor, gravador, estado e pecas de interface entram antes, fora de namespace
#include "Aether/AetherCapture.h"
#include "AetherApp/AetherState.h"
#include "AetherApp/UiBase.h"
#include "Gate/GateEngine.h"       // PRECISION GATE: nucleo e pecas de interface entram antes, fora de namespace
#include "GateApp/GateUi.h"
#include "Sustain/MidiMap.h"        // tudo que as janelas dos produtos incluem tem de entrar ANTES, fora de namespace
#include "Presets/ModePresets.h"
#include "BinaryData.h"
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

// As janelas dos produtos se chamam todas "MainComponent": cada uma vai para o seu namespace. Os nucleos de DSP ja foram
// incluidos acima, fora de namespace (o #pragma once os impede de entrar de novo).
namespace pbsustain {
#include "../../external/sustain/Source/SustainApp/MainComponent.h"
}
namespace pbvaloria {
#include "Interface/MainComponent.h"
}
namespace pbgate {
#include "GateApp/MainComponent.h"
}
namespace pbeq {
#include "EqApp/MainComponent.h"
}
namespace pbvalve {
#include "ValveApp/MainComponent.h"
}
namespace pbbass {
#include "BassApp/MainComponent.h"
}
namespace pbvocal {
#include "VocalApp/MainComponent.h"
}
namespace pbprism {
#include "PrismApp/MainComponent.h"
}
namespace pbaether {
#include "AetherApp/MainComponent.h"
}

namespace pbpanel {

// Painel do VALORIA. O motor interno do painel so guarda os valores; eles sao copiados para o pedal.
class ValoriaHost : public juce::Component, private juce::Timer {
public:
    ValoriaHost(pb::ValoriaPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbvaloria::MainComponent>(true);
        panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        pedal.refreshEngine(); { valoria::PedalEngine shown; pedal.exportToEngine(shown); panel->importFromEngine(shown); lastPanelGate = lastPedalGate = pedal.get("gate"); }   // mostra o limiar de gate real (o motor do pedal tem o gate desligado)
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~ValoriaHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() {
        if (pedal.syncGate(panel->getEngine(), lastPanelGate, lastPedalGate)) { valoria::PedalEngine shown; pedal.exportToEngine(shown); panel->importFromEngine(shown); }   // gate mudou por fora (LEARN NOISE etc.)
        pedal.adoptFromEngine(panel->getEngine());
    }
private:
    void timerCallback() override { sync(); }
    pb::ValoriaPedal& pedal; std::unique_ptr<pbvaloria::MainComponent> panel; float lastPanelGate = -90.f, lastPedalGate = -90.f;
};

// Painel do NOISE GATE (PRECISION GATE). Mesma janela do produto, embutida; os 12 knobs e os botoes viram parametros do pedal.
class GateHost : public juce::Component, private juce::Timer {
public:
    GateHost(pb::GatePedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbgate::MainComponent>(true); panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        juce::XmlElement x("GATE_STATE");
        for (int i = 0; i < 12; ++i) x.setAttribute(juce::String("k") + juce::String(i), (double) pedal.get(knobIds[i]));
        x.setAttribute("modo", (int) pedal.get("mode")); x.setAttribute("buffer", (int) pedal.get("buffer")); x.setAttribute("look", pedal.get("look") >= 0.5f); x.setAttribute("aud", pedal.get("aud") >= 0.5f);
        x.setAttribute("auto", pedal.get("autorel") >= 0.5f); x.setAttribute("ext", false); x.setAttribute("ativo", true);
        panel->restoreState(x); addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~GateHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() {
        auto x = panel->createState(); if (!x) return;
        auto upd = [this](const char* id, double v) { const int i = pedal.indexOf(id); if (i >= 0 && std::fabs((double) pedal.get(i) - v) > 1e-4) pedal.set(i, (float) v); };
        for (int i = 0; i < 12; ++i) upd(knobIds[i], x->getDoubleAttribute(juce::String("k") + juce::String(i), (double) pedal.get(knobIds[i])));
        upd("mode", x->getIntAttribute("modo")); upd("buffer", x->getIntAttribute("buffer")); upd("look", x->getBoolAttribute("look") ? 1 : 0); upd("aud", x->getBoolAttribute("aud") ? 1 : 0); upd("autorel", x->getBoolAttribute("auto") ? 1 : 0);
    }
private:
    void timerCallback() override { sync(); panel->feedMeters(pedal.mIn.load(), pedal.mGr.load()); }
    static constexpr const char* knobIds[12] = { "trim", "threshold", "hysteresis", "range", "attack", "hold", "release", "schpf", "sclpf", "warmth", "blend", "output" };
    pb::GatePedal& pedal; std::unique_ptr<pbgate::MainComponent> panel;
};

// Painel do VALVE ARCHITECT VOCAL. Mesma janela do produto, embutida; o motor e o GRAVADOR sao do pedal (fechar o editor nao para uma gravacao).
class VocalHost : public juce::Component, private juce::Timer {
public:
    VocalHost(pb::VocalPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbvocal::MainComponent>(true, &pedal.channel()); panel->setEmbedded(true); panel->setTakesPath(juce::String(pedal.storageDir())); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        panel->setParams(pedal.toParams()); panel->onParamsChanged = [this](const vocal::VocalParams&) { changed = true; };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~VocalHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromParams(panel->params()); } }
private:
    void timerCallback() override { sync(); static float post[2048]; const int n = pedal.drain(post, 2048); panel->feedMeters(pedal.mIn.load(), pedal.mOut.load(), pedal.mCpu.load(), pedal.latencySamples(), pedal.sampleRate(), post, n); }
    pb::VocalPedal& pedal; std::unique_ptr<pbvocal::MainComponent> panel; bool changed = false;
};

// Painel do PRISM (chorus multidimensional). Mesma janela do produto, embutida; o motor e o GRAVADOR sao do pedal (fechar o editor nao para uma gravacao).
class PrismHost : public juce::Component, private juce::Timer {
public:
    PrismHost(pb::PrismPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbprism::MainComponent>(true, &pedal.channel()); panel->setEmbedded(true); panel->setTakesPath(juce::String(pedal.storageDir())); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        panel->setParams(pedal.toParams()); panel->onParamsChanged = [this](const prism::PrismParams&) { changed = true; };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~PrismHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromParams(panel->params()); } }
private:
    void timerCallback() override { sync(); panel->feedMeters(pedal.mCpu.load(), pedal.latencySamples(), pedal.sampleRate()); }
    pb::PrismPedal& pedal; std::unique_ptr<pbprism::MainComponent> panel; bool changed = false;
};

// Painel do AETHER (reverb hibrido). Mesma janela do produto, embutida; o motor e o GRAVADOR sao do pedal (fechar o editor nao para uma gravacao).
class AetherHost : public juce::Component, private juce::Timer {
public:
    AetherHost(pb::AetherPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbaether::MainComponent>(true, &pedal.channel()); panel->setEmbedded(true); panel->setTakesPath(juce::String(pedal.storageDir())); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        const auto b = pedal.morph(); panel->setIrPaths(juce::String(pedal.irPath(0)), juce::String(pedal.irPath(1))); panel->setParams(pedal.toParams(), &b); panel->onParamsChanged = [this](const aether::Params&, const aether::Params&) { changed = true; }; panel->onIrChanged = [this](const juce::String& a, const juce::String& b2) { pedal.setIrPath(0, a.toStdString()); pedal.setIrPath(1, b2.toStdString()); };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~AetherHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromParams(panel->params()); pedal.setMorph(panel->paramsB()); } }
private:
    void timerCallback() override { sync(); }
    pb::AetherPedal& pedal; std::unique_ptr<pbaether::MainComponent> panel; bool changed = false;
};

// Painel do VALVE ARCHITECT BASS. Mesma janela do produto, embutida; os parametros viram parametros do pedal.
class BassHost : public juce::Component, private juce::Timer {
public:
    BassHost(pb::BassPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbbass::MainComponent>(true); panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        panel->setParams(pedal.toParams()); panel->onParamsChanged = [this](const bass::BassParams&) { changed = true; };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~BassHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromParams(panel->params()); } }
private:
    void timerCallback() override { sync(); static float pre[2048], post[2048]; const int n = pedal.drain(pre, post, 2048); panel->feedMeters(pedal.mIn.load(), pedal.mOut.load(), pedal.mCpu.load(), pedal.latencySamples(), pedal.sampleRate(), post, n); }
    pb::BassPedal& pedal; std::unique_ptr<pbbass::MainComponent> panel; bool changed = false;
};

// Painel do VALVE ARCHITECT (pre-amp valvulado). Mesma janela do produto, embutida; os parametros viram parametros do pedal.
class ValveHost : public juce::Component, private juce::Timer {
public:
    ValveHost(pb::ValvePedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbvalve::MainComponent>(true); panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        panel->setParams(pedal.toParams()); panel->onParamsChanged = [this](const valve::ValveParams&) { changed = true; };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~ValveHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromParams(panel->params()); } }
private:
    void timerCallback() override { sync(); static float pre[2048], post[2048]; const int n = pedal.drain(pre, post, 2048); float c = pedal.mCpu.load(); panel->feedMeters(pedal.mIn.load(), pedal.mOut.load(), c, pedal.latencySamples(), pedal.sampleRate(), post, pre, n); }
    pb::ValvePedal& pedal; std::unique_ptr<pbvalve::MainComponent> panel; bool changed = false;
};

// Painel do MORPH-EQ (equalizador criativo). Mesma janela do produto, embutida; os parametros viram parametros do pedal.
class EqHost : public juce::Component, private juce::Timer {
public:
    EqHost(pb::EqPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbeq::MainComponent>(true); panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        panel->setParams(pedal.toEq()); panel->onParamsChanged = [this](const eq::EqParams&) { changed = true; };
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~EqHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { if (changed) { changed = false; pedal.fromEq(panel->params()); } }
private:
    void timerCallback() override { sync(); static float pre[2048], post[2048]; const int n = pedal.drain(pre, post, 2048); panel->feedMeters(pedal.mIn.load(), pedal.mOut.load(), post, pre, n); }
    pb::EqPedal& pedal; std::unique_ptr<pbeq::MainComponent> panel; bool changed = false;
};

// Painel do SUSTAIN. Estado dos controles <-> parametros do pedal (mesmas unidades; tabela abaixo).
class SustainHost : public juce::Component, private juce::Timer {
public:
    explicit SustainHost(pb::SustainPedal& p) : pedal(p) {
        panel = std::make_unique<pbsustain::MainComponent>(true); panel->setEmbedded(true);
        juce::XmlElement x("SUSTAIN_STATE");
        for (int i = 0; i < 18; ++i) x.setAttribute(juce::String("k") + juce::String(i), (double) pedal.get(knobIds[i]));
        for (int a = 0; a < 6; ++a) x.setAttribute(juce::String("a") + juce::String(a), (double) pedal.get(altIds[a]));
        x.setAttribute("ratio", (int) pedal.get("ratio")); x.setAttribute("topologia", (int) pedal.get("topology")); x.setAttribute("knee", (int) pedal.get("knee"));
        x.setAttribute("modo", (int) pedal.get("mode")); x.setAttribute("rota", (int) pedal.get("routing")); x.setAttribute("autoGain", pedal.get("autogain") >= 0.5f); x.setAttribute("compOn", pedal.get("comp") >= 0.5f);
        panel->restoreState(x); panel->setHold(pedal.get("hold") >= 0.5f);
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~SustainHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() {
        auto x = panel->createState(); if (!x) return;
        auto upd = [this](const char* id, double v) { const int i = pedal.indexOf(id); if (i >= 0 && std::fabs((double) pedal.get(i) - v) > 1e-4) pedal.set(i, (float) v); };
        for (int i = 0; i < 18; ++i) upd(knobIds[i], x->getDoubleAttribute(juce::String("k") + juce::String(i), (double) pedal.get(knobIds[i])));
        for (int a = 0; a < 6; ++a) upd(altIds[a], x->getDoubleAttribute(juce::String("a") + juce::String(a), (double) pedal.get(altIds[a])));
        upd("ratio", x->getIntAttribute("ratio")); upd("topology", x->getIntAttribute("topologia")); upd("knee", x->getIntAttribute("knee")); upd("mode", x->getIntAttribute("modo"));
        upd("routing", x->getIntAttribute("rota")); upd("autogain", x->getBoolAttribute("autoGain") ? 1 : 0); upd("comp", x->getBoolAttribute("compOn") ? 1 : 0); upd("hold", panel->isHoldOn() ? 1 : 0); upd("harmonics", x->getIntAttribute("harmonics"));
    }
private:
    void timerCallback() override { sync(); panel->feedMeters(pedal.mIn.load(), pedal.mGr.load(), pedal.mWet.load(), pedal.mPedal.load(), pedal.mEngaged.load()); }
    static constexpr const char* altIds[6] = { "i_resp", "i_margin", "i_fade", "i_bright", "i_bloom", "i_bloomtime" };
    static constexpr const char* knobIds[18] = { "trim", "gate", "sustain", "attack", "release", "blend", "output", "schpf", "warmth", "level", "rise", "tail", "layers", "tone", "damper", "drift", "shimmer", "chorus" };
    pb::SustainPedal& pedal; std::unique_ptr<pbsustain::MainComponent> panel;
};


// Painel do CHRONOS DELAY. A interface vem do repositorio delay (chronosui::ChronosPanel); aqui ficam so as pontes: a Session da interface escreve nos
// parametros/extras do pedal (que alimentam o audio e o estado salvo), mudancas vindas de fora (projeto, automacao) sao assumidas sem entrar no historico,
// e o GRAVADOR e o da cadeia (Board: grava DRY = entrada da cadeia e WET = saida final; REPRODUZIR DRY passa pela cadeia, WET toca como gravado).
class ChronosHost : public juce::Component, public chronosui::Host, private juce::Timer {
public:
    ChronosHost(pb::ChronosPedal& p, pb::Board& b, std::function<bool()> byp, std::function<void()> tog, juce::File data) : pedal(p), rec(b), isByp(std::move(byp)), doToggle(std::move(tog)), dir(std::move(data)) {
        sess = std::make_unique<chronos::Session>(chronos::PedalBridge<pb::ChronosPedal>::read(pedal)); bridge = std::make_unique<chronos::PedalBridge<pb::ChronosPedal>>(pedal, *sess);
        sess->onChange = [this](const chronos::Snapshot& n) { bridge->push(n); };
        panel = std::make_unique<chronosui::ChronosPanel>(*this); addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~ChronosHost() override { stopTimer(); rec.finishTail(); panel.reset(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    // ---- chronosui::Host ----
    chronos::Session& session() override { return *sess; } chronos::Processor& proc() override { return pedal.proc(); }
    bool bypassed() const override { return isByp(); } void toggleBypass() override { doToggle(); }
    float meterIn() const override { return pedal.mIn.load(); } float meterOut() const override { return pedal.mOut.load(); }
    chronosui::RecorderIface* recorder() override { return &rec; }
    juce::File dataDir() const override { return dir; }
    juce::Image skin(int tab) override { static const std::pair<const char*, int> d[8] = { { BinaryData::chronos_0_jpg, BinaryData::chronos_0_jpgSize }, { BinaryData::chronos_1_jpg, BinaryData::chronos_1_jpgSize }, { BinaryData::chronos_2_jpg, BinaryData::chronos_2_jpgSize }, { BinaryData::chronos_3_jpg, BinaryData::chronos_3_jpgSize }, { BinaryData::chronos_4_jpg, BinaryData::chronos_4_jpgSize }, { BinaryData::chronos_5_jpg, BinaryData::chronos_5_jpgSize }, { BinaryData::chronos_6_jpg, BinaryData::chronos_6_jpgSize }, { BinaryData::chronos_7_jpg, BinaryData::chronos_7_jpgSize } }; return tab < 0 || tab > 7 ? juce::Image() : juce::ImageCache::getFromMemory(d[tab].first, d[tab].second); }
private:
    struct BoardRec : chronosui::RecorderIface {
        explicit BoardRec(pb::Board& b) : bd(b) {}
        State state() const override { if (!bd.recorderReady()) return Idle; if (bd.recording()) return State::Rec; switch (const_cast<pb::Board&>(bd).active().getState()) { case prismrec::State::Play: return Play; case prismrec::State::Paused: return Paused; case prismrec::State::Error: return Error; default: return Idle; } }
        void record() override { stopAt = 0.0; bd.recStart(); }
        void stop() override { if (bd.recording() && tailOn.load() && stopAt <= 0.0) stopAt = chronosui::nowSec() + 3.0; else { stopAt = 0.0; bd.stopAll(); } }   // RECORD TAIL: continua gravando ~3 s para captar o fim dos ecos; um segundo STOP encerra na hora
        void finishTail() { if (stopAt > 0.0) { stopAt = 0.0; bd.stopAll(); } }   // editor fechado durante o tail: encerra a gravacao (senao ela nunca pararia)
        void pollTail() { if (stopAt > 0.0 && chronosui::nowSec() >= stopAt) { stopAt = 0.0; bd.stopAll(); } }
        bool tail() const override { return tailOn.load(); } void setTail(bool b) override { tailOn = b; }
        void setLoopAB(double a, double b) override { auto& r = bd.active(); const auto t = r.current(); if (t.id.empty()) return; if (b <= a) { r.setLoopAB(0, 0); return; } const double f = sr(); r.setLoopAB(t.start() + (uint64_t) (std::max(0.0, a) * f), t.start() + (uint64_t) (std::max(0.0, b) * f)); }   // o gravador recusa A/B com menos de 100 ms
        std::atomic<bool> tailOn { false }; double stopAt = 0.0; void play() override { bd.play(); } void pause() override { bd.pausePlay(); }
        void rewind() override { bd.active().rewind(); } void forward() override { bd.active().forward(); }
        void setLoop(bool on) override { bd.recDry.setLoop(on); bd.recWet.setLoop(on); } bool loop() const override { return bd.recDry.loopEnabled(); }
        int source() const override { return bd.playMode.load(); } void setSource(int i) override { bd.playMode = i == 1 ? (int) pb::Board::PlayMode::WetAsRecorded : (int) pb::Board::PlayMode::DryThroughChain; }
        double sr() const { const auto t = bd.active().current(); return t.id.empty() ? std::max(1.0, bd.getSampleRate()) : (double) std::max(1, t.sampleRate); }
        double positionSec() const override { if (bd.recording()) return (double) bd.recDry.recordedFrames() / std::max(1.0, bd.getSampleRate()); const auto t = bd.active().current(); if (t.id.empty()) return 0.0; const uint64_t p = bd.active().positionFrames(); return p > t.start() ? (double) (p - t.start()) / sr() : 0.0; }
        double lengthSec() const override { if (bd.recording()) return (double) bd.recDry.recordedFrames() / std::max(1.0, bd.getSampleRate()); const auto t = bd.active().current(); return t.id.empty() ? 0.0 : (double) (t.end() - t.start()) / sr(); }
        std::vector<std::pair<float, float>> peaks() const override { return bd.recording() ? std::vector<std::pair<float, float>>{} : bd.active().peaks(); }
        void seekFraction(double f) override { const auto t = bd.active().current(); if (t.id.empty()) return; bd.active().seekFrame((int64_t) t.start() + (int64_t) (std::max(0.0, std::min(1.0, f)) * (double) (t.end() - t.start()))); }
        double loopA() const override { const auto t = bd.active().current(); return t.id.empty() || t.loopB <= t.loopA ? 0.0 : (double) (std::max(t.loopA, t.start()) - t.start()) / sr(); }
        double loopB() const override { const auto t = bd.active().current(); return t.id.empty() || t.loopB <= t.loopA ? 0.0 : (double) (std::min(t.loopB, t.end()) - t.start()) / sr(); }
        std::string error() const override { if (!bd.recorderReady()) return TRS("Recorder unavailable: no active audio device"); return bd.active().lastError(); }
        pb::Board& bd;
    };
    void timerCallback() override { bridge->poll(); rec.pollTail(); }
    pb::ChronosPedal& pedal; BoardRec rec; std::function<bool()> isByp; std::function<void()> doToggle; juce::File dir; std::unique_ptr<chronos::Session> sess; std::unique_ptr<chronos::PedalBridge<pb::ChronosPedal>> bridge; std::unique_ptr<chronosui::ChronosPanel> panel;
};


// ---- SIGNATURE SERIES (VALVE SOLO / AURELIO): a MESMA interface com skin do produto, ligada ao processador que o proprio pedal contem ----
// O pedal copia os parametros do pedal -> processador (audio); este painel copia nos dois sentidos: o que o usuario mexe na interface vai
// para o pedal (estado salvo, snapshots) e o que muda no pedal (snapshot, preset) vai para a interface.
class ProcessorHost : public juce::Component, private juce::Timer {
public:
    ProcessorHost(pb::Pedal& p, juce::AudioProcessor& proc, const char* const* apvtsIds, int nIds, juce::AudioProcessorValueTreeState& state, std::function<void(std::vector<float>&)> extra = {})
        : pedal(p), vts(state), ids(apvtsIds), n(nIds), last((size_t) nIds, 0.f) {
        (void) extra;
        for (int i = 0; i < n; ++i) { if (auto* a = vts.getRawParameterValue(ids[i])) { a->store(pedal.get(i)); setNorm(i, pedal.get(i)); last[(size_t) i] = pedal.get(i); } }
        ed.reset(proc.createEditor()); ed->setResizable(false, false); addAndMakeVisible(*ed); startTimerHz(20);
    }
    ~ProcessorHost() override { stopTimer(); ed.reset(); }
    void resized() override { if (ed) ed->setBounds(getLocalBounds()); }
private:
    void setNorm(int i, float v) { if (auto* pr = vts.getParameter(ids[i])) pr->setValueNotifyingHost(pr->convertTo0to1(v)); }
    void timerCallback() override {
        for (int i = 0; i < n; ++i) {
            auto* a = vts.getRawParameterValue(ids[i]); if (!a) continue; const float av = a->load(), pv = pedal.get(i);
            if (std::fabs(av - last[(size_t) i]) > 1e-4f) { if (std::fabs(av - pv) > 1e-4f) pedal.set(i, av); last[(size_t) i] = av; }        // o usuario mexeu na interface
            else if (std::fabs(pv - av) > 1e-4f) { setNorm(i, pv); last[(size_t) i] = pv; }                                                     // o pedal mudou (snapshot/estado)
        }
    }
    pb::Pedal& pedal; juce::AudioProcessorValueTreeState& vts; const char* const* ids; int n; std::vector<float> last; std::unique_ptr<juce::AudioProcessorEditor> ed;
};

} // namespace pbpanel
