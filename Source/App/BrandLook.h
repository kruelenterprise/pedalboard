#pragma once
// PEDAL BOARD - aparencia da marca ED AUDIO para menus, janelas de dialogo, botoes, listas e balões: fundo grafite, contorno e destaque
// laranja (0xffff9a1f), texto claro. Vale para tudo que o app abre (menus de takes, confirmacoes, escolha de arquivo, combos).
#include <juce_gui_basics/juce_gui_basics.h>

namespace pbui {

class BrandLook : public juce::LookAndFeel_V4 {
public:
    static inline const juce::Colour bg { 0xff0f1113 }, bg2 { 0xff181a1d }, edge { 0xff3a3d40 }, brand { 0xffff9a1f }, txt { 0xfff3ece0 }, dimTxt { 0xff9a9ea3 }, ink { 0xff0b0c0d };
    BrandLook() {
        setUsingNativeAlertWindows(false);
        using PM = juce::PopupMenu;
        setColour(PM::backgroundColourId, bg); setColour(PM::textColourId, txt); setColour(PM::headerTextColourId, brand); setColour(PM::highlightedBackgroundColourId, brand); setColour(PM::highlightedTextColourId, ink);
        setColour(juce::AlertWindow::backgroundColourId, bg); setColour(juce::AlertWindow::textColourId, txt); setColour(juce::AlertWindow::outlineColourId, brand);
        setColour(juce::TextButton::buttonColourId, bg2); setColour(juce::TextButton::buttonOnColourId, brand); setColour(juce::TextButton::textColourOffId, txt); setColour(juce::TextButton::textColourOnId, ink);
        setColour(juce::ComboBox::backgroundColourId, bg2); setColour(juce::ComboBox::textColourId, txt); setColour(juce::ComboBox::outlineColourId, edge); setColour(juce::ComboBox::arrowColourId, brand); setColour(juce::ComboBox::focusedOutlineColourId, brand);
        setColour(juce::TextEditor::backgroundColourId, bg2); setColour(juce::TextEditor::textColourId, txt); setColour(juce::TextEditor::outlineColourId, edge); setColour(juce::TextEditor::focusedOutlineColourId, brand); setColour(juce::TextEditor::highlightColourId, brand.withAlpha(0.4f));
        setColour(juce::TooltipWindow::backgroundColourId, bg); setColour(juce::TooltipWindow::textColourId, txt); setColour(juce::TooltipWindow::outlineColourId, brand.withAlpha(0.8f));
        setColour(juce::ListBox::backgroundColourId, bg); setColour(juce::ListBox::textColourId, txt); setColour(juce::ListBox::outlineColourId, edge);
        setColour(juce::DirectoryContentsDisplayComponent::highlightColourId, brand.withAlpha(0.35f)); setColour(juce::DirectoryContentsDisplayComponent::textColourId, txt); setColour(juce::DirectoryContentsDisplayComponent::highlightedTextColourId, txt);
        setColour(juce::ScrollBar::thumbColourId, brand.withAlpha(0.6f)); setColour(juce::Slider::thumbColourId, brand); setColour(juce::Slider::trackColourId, brand.darker(0.5f)); setColour(juce::Slider::textBoxTextColourId, txt);
        setColour(juce::Label::textColourId, txt); setColour(juce::ToggleButton::tickColourId, brand); setColour(juce::ToggleButton::textColourId, txt);
        setColour(juce::ResizableWindow::backgroundColourId, bg); setColour(juce::DocumentWindow::textColourId, txt);
    }
    juce::Font getPopupMenuFont() override { return juce::Font(juce::FontOptions(17.f)); }
    juce::Font getAlertWindowMessageFont() override { return juce::Font(juce::FontOptions(16.f)); }
    juce::Font getAlertWindowTitleFont() override { return juce::Font(juce::FontOptions(22.f, juce::Font::bold)); }
    void drawPopupMenuBackground(juce::Graphics& g, int w, int h) override {
        g.fillAll(juce::Colours::transparentBlack); g.setColour(bg); g.fillRoundedRectangle(0.f, 0.f, (float) w, (float) h, 10.f);
        g.setColour(brand.withAlpha(0.85f)); g.drawRoundedRectangle(1.f, 1.f, (float) w - 2.f, (float) h - 2.f, 10.f, 1.6f);
    }
    void drawPopupMenuSectionHeader(juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& text) override {
        g.setFont(juce::Font(juce::FontOptions(14.f, juce::Font::bold)).withExtraKerningFactor(0.08f)); g.setColour(brand); g.drawText(text.toUpperCase(), area.reduced(14, 0), juce::Justification::centredLeft);
        g.setColour(brand.withAlpha(0.35f)); g.fillRect(area.getX() + 10, area.getBottom() - 2, area.getWidth() - 20, 1);
    }
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut, const juce::Drawable* icon, const juce::Colour* textColour) override {
        if (isSeparator) { g.setColour(brand.withAlpha(0.3f)); g.fillRect(area.getX() + 10, area.getCentreY(), area.getWidth() - 20, 1); return; }
        const auto r = area.reduced(5, 1); if (isHighlighted && isActive) { g.setColour(brand); g.fillRoundedRectangle(r.toFloat(), 6.f); }
        const auto col = !isActive ? dimTxt.withAlpha(0.5f) : (isHighlighted ? ink : (textColour ? *textColour : txt)); g.setColour(col); g.setFont(getPopupMenuFont());
        auto t = r.reduced(30, 0); if (isTicked) { juce::Path tick; const float cx = (float) r.getX() + 15.f, cy = (float) r.getCentreY(); tick.startNewSubPath(cx - 5.f, cy); tick.lineTo(cx - 1.5f, cy + 4.f); tick.lineTo(cx + 6.f, cy - 5.f); g.setColour(isHighlighted ? ink : brand); g.strokePath(tick, juce::PathStrokeType(2.4f)); g.setColour(col); }
        if (hasSubMenu) { juce::Path a; const float cx = (float) r.getRight() - 14.f, cy = (float) r.getCentreY(); a.startNewSubPath(cx - 3.f, cy - 5.f); a.lineTo(cx + 3.f, cy); a.lineTo(cx - 3.f, cy + 5.f); g.strokePath(a, juce::PathStrokeType(2.f)); t.removeFromRight(20); }
        g.drawFittedText(text, t, juce::Justification::centredLeft, 1); if (shortcut.isNotEmpty()) { g.setColour(col.withAlpha(0.7f)); g.setFont(juce::Font(juce::FontOptions(14.f))); g.drawText(shortcut, t, juce::Justification::centredRight); }
    }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override {
        const auto r = b.getLocalBounds().toFloat().reduced(1.f); const bool on = b.getToggleState() || down;
        g.setColour(on ? brand : (over ? bg2.brighter(0.12f) : bg2)); g.fillRoundedRectangle(r, 8.f);
        g.setColour(on ? brand : brand.withAlpha(over ? 0.95f : 0.6f)); g.drawRoundedRectangle(r, 8.f, 1.6f);
    }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return juce::Font(juce::FontOptions(juce::jmin(17.f, (float) h * 0.55f), juce::Font::bold)); }
    void drawAlertBox(juce::Graphics& g, juce::AlertWindow& a, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override {
        const auto b = a.getLocalBounds().toFloat(); g.setColour(bg); g.fillRoundedRectangle(b, 12.f); g.setColour(brand); g.drawRoundedRectangle(b.reduced(1.f), 12.f, 2.f);
        { juce::Path top; top.addRoundedRectangle(1.f, 1.f, b.getWidth() - 2.f, 8.f, 11.f, 11.f, true, true, false, false); g.setColour(brand); g.fillPath(top); }   // faixa laranja no topo (sem icone de sistema)
        g.setColour(txt); layout.draw(g, textArea.toFloat());
    }
    int getAlertWindowButtonHeight() override { return 38; }
};

} // namespace pbui
