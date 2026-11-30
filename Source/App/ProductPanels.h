#pragma once
// PEDAL BOARD - interfaces proprias (com a pele) de cada produto, abertas dentro da cadeia ao clicar no pedal.
// Cada painel e a MESMA janela do produto (codigo do repositorio dele, sem copia), em modo embutido: sem audio e sem MIDI proprios.
// Os valores dos controles sao lidos a ~20 Hz e gravados nos parametros do pedal (que alimentam o audio, o estado salvo e os snapshots).
#include <juce_audio_utils/juce_audio_utils.h>
#include "Board/SustainPedal.h"
#include "Board/ValoriaPedal.h"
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

namespace pbpanel {

// Painel do VALORIA. O motor interno do painel so guarda os valores; eles sao copiados para o pedal.
class ValoriaHost : public juce::Component, private juce::Timer {
public:
    ValoriaHost(pb::ValoriaPedal& p, std::function<bool()> bypassed, std::function<void()> toggleBypass) : pedal(p) {
        panel = std::make_unique<pbvaloria::MainComponent>(true);
        panel->setEmbedded(true); panel->onBypassToggle = std::move(toggleBypass); panel->isBypassed = std::move(bypassed);
        pedal.refreshEngine(); panel->importFromEngine(pedal.engineRef());
        addAndMakeVisible(*panel); startTimerHz(20);
    }
    ~ValoriaHost() override { stopTimer(); sync(); }
    void resized() override { panel->setBounds(getLocalBounds()); }
    void sync() { pedal.adoptFromEngine(panel->getEngine()); }
private:
    void timerCallback() override { sync(); }
    pb::ValoriaPedal& pedal; std::unique_ptr<pbvaloria::MainComponent> panel;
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

} // namespace pbpanel
