#pragma once
// PEDAL BOARD - painel GATE / TIGHT do VALORIA: SMART GATE (limiar, LEARN NOISE, TONE HOLD, HUM, HOLD, RELEASE, RANGE) e TIGHT,
// com indicador ao vivo (aberto/fechado, nivel x limiar, confianca de tom). Todos os controles tem balao de ajuda.
#include <juce_gui_basics/juce_gui_basics.h>
#include "Editor.h"
#include "Board/ValoriaPedal.h"

namespace pbui {

class GatePanel : public juce::Component, private juce::Timer {
public:
    explicit GatePanel(pb::ValoriaPedal& p) : pedal(p) {
        struct T { const char* id; const char* tip; };
        static const T rows[] = {
            { "gate", "LIMIAR do gate (-90 = desligado). Acima dele o gate abre pelo NIVEL. Use LEARN NOISE para ajustar sozinho. Com chiado a -50 dBFS RMS o limiar costuma ficar perto de -38 dB." },
            { "gate_tone", "TONE HOLD: quanto o gate segura aberto uma NOTA que ja caiu abaixo do limiar/chiado (0 = so por nivel). 100 % segura notas ate ~8 dB abaixo do ruido; ruido sem periodo nao abre. Medido em sinais sinteticos." },
            { "gate_hum", "HUM: filtra 50 ou 60 Hz e harmonicos SO na analise de tom (o audio nao muda). Ligue se houver zumbido de rede; sem isso o hum parece uma nota e o gate nao fecha." },
            { "gate_hold", "HOLD: tempo minimo que o gate fica aberto depois do ultimo sinal (evita picotar a nota)." },
            { "gate_release", "RELEASE: quanto tempo o gate leva para fechar. Mais lento = sustain de distorcao mais natural." },
            { "gate_range", "RANGE: quantos dB o gate abaixa o som quando fecha. 80 = silencio; 20-30 = abafa sem cortar de vez." },
            { "tight", "TIGHT: filtro passa-altas ANTES da distorcao (0 = desligado, 60-300 Hz). Tira o grave que embola a saturacao; sem atraso (filtro de fase minima). Acima de ~150 Hz o som afina bastante." },
        };
        for (auto& r : rows) { const int idx = p.indexOf(r.id); if (idx < 0) continue; rowsV.push_back(std::make_unique<ParamRow>(p, idx)); rowsV.back()->setTip(juce::String::fromUTF8(r.tip)); addAndMakeVisible(*rowsV.back()); }
        learn.setButtonText("LEARN NOISE"); learn.setTooltip(juce::String::fromUTF8("Fique com a guitarra MUDA (mao no braco, sem tocar) e clique: o app mede 1,5 s de chiado e ajusta o LIMIAR. Falha se detectar som forte."));
        learn.onClick = [this] { pedal.lastLearn.store(0); pedal.set("gate_learn", 1.f); msg = juce::String::fromUTF8("medindo... fique em sil\xc3\xaancio (1,5 s)"); repaint(); }; addAndMakeVisible(learn);
        startTimerHz(15);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(juce::Colour(0xf2101213)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f); g.setColour(pbui::accent.withAlpha(0.8f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f);
        g.setColour(pbui::text); g.setFont(juce::FontOptions(20.f, juce::Font::bold)); g.drawText("SMART GATE  /  TIGHT", 16, 8, 330, 28, juce::Justification::centredLeft);
        auto& sg = pedal.smartGate(); const bool open = sg.isOpen.load(); const float env = sg.envDb.load(), th = pedal.get("gate"), conf = sg.confidence.load();
        g.setColour(open ? pbui::on : juce::Colour(0xff7a2a22)); g.fillEllipse(getWidth() - 120.f, 14.f, 16.f, 16.f); g.setColour(pbui::dim); g.setFont(juce::FontOptions(13.f)); g.drawText(th <= -90.f ? "OFF" : (open ? "ABERTO" : "FECHADO"), getWidth() - 100, 10, 90, 24, juce::Justification::centredLeft);
        const auto bar = juce::Rectangle<float>(16.f, 44.f, (float) getWidth() - 32.f, 10.f); g.setColour(juce::Colour(0xff0a0b0c)); g.fillRoundedRectangle(bar, 4.f);
        auto xOf = [&](float db) { return bar.getX() + bar.getWidth() * juce::jlimit(0.f, 1.f, (db + 80.f) / 80.f); };
        g.setColour(open ? pbui::on : pbui::accent); g.fillRoundedRectangle(bar.withRight(std::max(bar.getX() + 2.f, xOf(env))), 4.f);
        if (th > -90.f) { g.setColour(juce::Colours::white); g.fillRect(xOf(th) - 1.f, bar.getY() - 3.f, 2.f, bar.getHeight() + 6.f); }
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(12.f)); g.drawText(juce::String::fromUTF8("n\xc3\xadvel ") + juce::String(env, 0) + " dB  |  limiar " + (th <= -90.f ? "-" : juce::String(th, 1) + " dB") + "  |  tom " + juce::String(conf, 2), 16, 56, getWidth() - 32, 18, juce::Justification::centredLeft);
        g.setColour(pbui::accent); g.setFont(juce::FontOptions(13.f)); g.drawText(msg, 150, getHeight() - 36, getWidth() - 166, 24, juce::Justification::centredLeft);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(16); r.removeFromTop(66);
        for (auto& row : rowsV) { row->setBounds(r.removeFromTop(ParamRow::kHeight)); r.removeFromTop(2); }
        learn.setBounds(r.removeFromBottom(32).withWidth(124));
    }
    static constexpr int kW = 560, kH = 6 + 66 + 7 * 30 + 50;
private:
    void timerCallback() override {
        const int st = pedal.lastLearn.exchange(0);
        if (st == 2) msg = juce::String::fromUTF8("limiar ajustado: ") + juce::String(pedal.get("gate"), 1) + " dB"; else if (st == 3) msg = juce::String::fromUTF8("falhou: havia som forte (toque/ru\xc3\xad" "do alto). Deixe a guitarra muda e tente de novo.");
        for (auto& row : rowsV) row->refreshFromPedal();
        repaint();
    }
    pb::ValoriaPedal& pedal; std::vector<std::unique_ptr<ParamRow>> rowsV; juce::TextButton learn; juce::String msg;
};

} // namespace pbui
