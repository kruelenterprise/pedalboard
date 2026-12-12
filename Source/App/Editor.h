#pragma once
#include "I18n.h"
// PEDAL BOARD - editor generico de um pedal (todos os controles em sliders/chaves/listas), aberto sobre a cadeia ao clicar num pedal.
#include <juce_gui_basics/juce_gui_basics.h>
#include "Board/Pedal.h"

namespace pbui {
const juce::Colour ink(0xff0b0c0d), panel(0xff16181a), edge(0xff3a3d40), text(0xffe9e6df), dim(0xff8d9094), accent(0xffff9a1f), on(0xff4cd17a);

class ParamRow : public juce::Component, public juce::SettableTooltipClient {
public:
    ParamRow(pb::Pedal& p, int idx) : pedal(p), index(idx) {
        const auto& d = p.desc(idx); label.setText(d.name, juce::dontSendNotification); label.setColour(juce::Label::textColourId, text); label.setFont(juce::FontOptions(14.f)); addAndMakeVisible(label);
        if (d.kind == pb::Kind::Continuous) {
            slider.setSliderStyle(juce::Slider::LinearHorizontal); slider.setRange(d.lo, d.hi, 0.0);
            if (d.logScale && d.lo > 0) slider.setSkewFactorFromMidPoint(std::sqrt((double) d.lo * d.hi));
            slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 84, 20); slider.setTextValueSuffix(juce::String(" ") + d.unit);
            slider.setNumDecimalPlacesToDisplay(d.hi - d.lo <= 10 ? 1 : 0);
            slider.setValue(p.get(idx), juce::dontSendNotification); slider.setDoubleClickReturnValue(true, d.def);
            slider.setColour(juce::Slider::thumbColourId, accent); slider.setColour(juce::Slider::trackColourId, accent.darker(0.5f)); slider.setColour(juce::Slider::textBoxTextColourId, text); slider.setColour(juce::Slider::textBoxOutlineColourId, edge);
            slider.onValueChange = [this] { pedal.set(index, (float) slider.getValue()); }; addAndMakeVisible(slider);
        } else if (d.kind == pb::Kind::Toggle) {
            toggle.setToggleState(p.get(idx) >= 0.5f, juce::dontSendNotification); toggle.setColour(juce::ToggleButton::tickColourId, on); toggle.setColour(juce::ToggleButton::textColourId, text);
            toggle.onClick = [this] { pedal.set(index, toggle.getToggleState() ? 1.f : 0.f); }; addAndMakeVisible(toggle); label.setVisible(false); toggle.setButtonText(d.name);
        } else {
            auto opts = juce::StringArray::fromTokens(d.choices, "|", ""); for (int i = 0; i < opts.size(); ++i) combo.addItem(opts[i], i + 1);
            combo.setSelectedId((int) p.get(idx) + 1, juce::dontSendNotification); combo.onChange = [this] { pedal.set(index, (float) (combo.getSelectedId() - 1)); }; addAndMakeVisible(combo);
        }
    }
    void resized() override {
        auto r = getLocalBounds(); const auto& d = pedal.desc(index);
        if (d.kind == pb::Kind::Toggle) { toggle.setBounds(r); return; }
        label.setBounds(r.removeFromLeft(190)); (d.kind == pb::Kind::Continuous ? static_cast<juce::Component&>(slider) : static_cast<juce::Component&>(combo)).setBounds(r.reduced(0, 2));
    }
    static constexpr int kHeight = 28;
    void refreshFromPedal() {   // o valor pode mudar por fora (ex.: LEARN NOISE)
        const auto& d = pedal.desc(index); const float v = pedal.get(index);
        if (d.kind == pb::Kind::Continuous) { if (!slider.isMouseButtonDown() && std::fabs((float) slider.getValue() - v) > 1e-4f) slider.setValue(v, juce::dontSendNotification); }
        else if (d.kind == pb::Kind::Toggle) toggle.setToggleState(v >= 0.5f, juce::dontSendNotification); else if (combo.getSelectedId() != (int) v + 1) combo.setSelectedId((int) v + 1, juce::dontSendNotification);
    }
    void setTip(const juce::String& t) { label.setTooltip(t); slider.setTooltip(t); toggle.setTooltip(t); combo.setTooltip(t); setTooltip(t); }
private:
    pb::Pedal& pedal; int index;
    juce::Label label; juce::Slider slider; juce::ToggleButton toggle; juce::ComboBox combo;
};

// Painel do pedal: titulo, ON/OFF, fechar e a lista rolavel de controles (2 colunas quando ha espaco).
class PedalEditor : public juce::Component {
public:
    PedalEditor(pb::Pedal& p, juce::String title, std::function<void()> closeCb) : pedal(p), onClose(std::move(closeCb)) {
        titleLabel.setText(title, juce::dontSendNotification); titleLabel.setFont(juce::FontOptions(26.f, juce::Font::bold)); titleLabel.setColour(juce::Label::textColourId, text); addAndMakeVisible(titleLabel);
        power.setClickingTogglesState(true); power.setToggleState(!p.bypass.load(), juce::dontSendNotification); power.setColour(juce::TextButton::buttonOnColourId, on.darker(0.3f)); power.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a2a2a));
        power.onClick = [this] { pedal.bypass.store(!power.getToggleState()); updatePower(); }; addAndMakeVisible(power); updatePower();
        close.setButtonText(TR("FECHAR")); close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible(close);
        for (int i = 0; i < p.numParams(); ++i) { rows.push_back(std::make_unique<ParamRow>(p, i)); content.addAndMakeVisible(*rows.back()); }
        view.setViewedComponent(&content, false); view.setScrollBarsShown(true, false); addAndMakeVisible(view);
    }
    void paint(juce::Graphics& g) override {
        g.setColour(juce::Colour(0xff101213)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f);
        g.setColour(power.getToggleState() ? on.withAlpha(0.85f) : accent.withAlpha(0.7f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(18); auto head = r.removeFromTop(40);
        close.setBounds(head.removeFromRight(100)); head.removeFromRight(10); power.setBounds(head.removeFromRight(76)); titleLabel.setBounds(head);
        r.removeFromTop(8); view.setBounds(r);
        const int w = r.getWidth() - view.getScrollBarThickness(); const int cols = w >= 900 ? 2 : 1; const int colW = (w - (cols - 1) * 24) / cols; const int perCol = ((int) rows.size() + cols - 1) / cols;
        for (size_t i = 0; i < rows.size(); ++i) { const int c = (int) i / perCol, rr = (int) i % perCol; rows[i]->setBounds(c * (colW + 24), 4 + rr * ParamRow::kHeight, colW, ParamRow::kHeight); }
        content.setSize(w, perCol * ParamRow::kHeight + 8);
    }
private:
    void updatePower() { power.setButtonText(power.getToggleState() ? "ON" : "OFF"); repaint(); }
    pb::Pedal& pedal; std::function<void()> onClose; juce::Label titleLabel; juce::TextButton power, close; juce::Viewport view; juce::Component content; std::vector<std::unique_ptr<ParamRow>> rows;
};
} // namespace pbui
