#pragma once
// Janela do plugin VALORIA: o MESMO painel do produto (pele, knobs, valvula) + barra com QUALITY e GATE / TIGHT (SMART GATE, LEARN NOISE).
#include <juce_audio_utils/juce_audio_utils.h>
#include "App/Editor.h"
#include "App/GatePanel.h"
#include "ValoriaProcessor.h"
#include "BinaryData.h"                 // imagens do produto (binary data do alvo), fora de namespace
#include "Presets/ModePresets.h"      // entra antes, fora de namespace (como no PEDAL BOARD): senao cria pbvaloria::valoria e esconde ::valoria
namespace pbvaloria {
#include "Interface/MainComponent.h"
}

class ValoriaEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit ValoriaEditor(ValoriaProcessor& p) : juce::AudioProcessorEditor(p), proc(p) {
        panel = std::make_unique<pbvaloria::MainComponent>(true); panel->setEmbedded(true); panel->onBypassToggle = [this] { proc.toggleBypass(); }; panel->isBypassed = [this] { return proc.bypassed(); };
        auto& ped = proc.pedal(); ped.refreshEngine(); { valoria::PedalEngine shown; ped.exportToEngine(shown); panel->importFromEngine(shown); lastPanelGate = lastPedalGate = ped.get("gate"); }
        addAndMakeVisible(*panel);
        const int q = ped.indexOf("quality"); auto opts = juce::StringArray::fromTokens(ped.desc(q).choices, "|", ""); for (int i = 0; i < opts.size(); ++i) quality.addItem("QUALITY: " + opts[i], i + 1);
        quality.setSelectedId((int) ped.get(q) + 1, juce::dontSendNotification); quality.onChange = [this, q] { proc.pedal().set(q, (float) (quality.getSelectedId() - 1)); };
        quality.setTooltip(juce::String::fromUTF8("QUALITY: ZERO LATENCY = 0 ms, sem oversampling. LIVE 2x = ~0,12 ms, bem menos aliasing. PERFORMANCE 4x = ~0,33 ms, o mais limpo (mais CPU).")); addAndMakeVisible(quality);
        gateBtn.setButtonText("GATE / TIGHT"); gateBtn.setClickingTogglesState(true); gateBtn.onClick = [this] { gatePanel->setVisible(gateBtn.getToggleState()); resized(); };
        gateBtn.setTooltip(juce::String::fromUTF8("SMART GATE (nota x ruido, com LEARN NOISE) e TIGHT (corta graves antes da distor\xc3\xa7\xc3\xa3o).")); addAndMakeVisible(gateBtn);
        gatePanel = std::make_unique<pbui::GatePanel>(ped); addChildComponent(*gatePanel);
        tip = std::make_unique<juce::TooltipWindow>(this, 600);
        setConstrainer(&limits); limits.setFixedAspectRatio(1152.0 / (872.0 + 44.0)); limits.setMinimumSize(576, 458); limits.setMaximumSize(2304, 1832); setResizable(true, true); setSize(1000, (int) (1000.0 * (872.0 + 44.0) / 1152.0));
        startTimerHz(20);
    }
    ~ValoriaEditor() override { stopTimer(); sync(); }
    void paint(juce::Graphics& g) override { g.fillAll(juce::Colour(0xff0b0c0d)); }
    void resized() override {
        auto r = getLocalBounds(); auto bar = r.removeFromTop((int) (44.0 * getWidth() / 1152.0)).reduced(6, 4);
        gateBtn.setBounds(bar.removeFromRight(std::min(150, bar.getWidth() / 3))); bar.removeFromRight(8); quality.setBounds(bar.removeFromRight(std::min(280, bar.getWidth() / 2)));
        panel->setBounds(r);
        if (gatePanel->isVisible()) { const int w = std::min(pbui::GatePanel::kW, getWidth() - 20); gatePanel->setBounds(getWidth() - w - 10, bar.getBottom() + 8, w, pbui::GatePanel::kH); gatePanel->toFront(false); }
    }
private:
    void sync() {
        auto& ped = proc.pedal();
        if (ped.syncGate(panel->getEngine(), lastPanelGate, lastPedalGate)) { valoria::PedalEngine shown; ped.exportToEngine(shown); panel->importFromEngine(shown); }   // gate mudou por fora (LEARN NOISE ou painel GATE/TIGHT)
        ped.adoptFromEngine(panel->getEngine());
    }
    void timerCallback() override {
        sync(); proc.pullFromPedal(); const int q = proc.pedal().indexOf("quality"); if (quality.getSelectedId() != (int) proc.pedal().get(q) + 1) quality.setSelectedId((int) proc.pedal().get(q) + 1, juce::dontSendNotification);
    }
    ValoriaProcessor& proc; std::unique_ptr<pbvaloria::MainComponent> panel; juce::ComboBox quality; juce::TextButton gateBtn; std::unique_ptr<pbui::GatePanel> gatePanel; std::unique_ptr<juce::TooltipWindow> tip;
    juce::ComponentBoundsConstrainer limits; float lastPanelGate = -90.f, lastPedalGate = -90.f;
};
