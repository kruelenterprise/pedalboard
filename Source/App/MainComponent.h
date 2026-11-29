#pragma once
// PEDAL BOARD - janela do app: cadeia de pedais (ordem trocavel, bypass), medidores, audio/MIDI. Interface generica v1:
// cada pedal mostra todos os seus controles; as interfaces com a pele de cada produto entram numa fase seguinte.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Board/Board.h"
#include "Board/State.h"
#include "Board/SustainPedal.h"
#include "Board/ValoriaPedal.h"

namespace pbui {
const juce::Colour ink(0xff0e0f10), panel(0xff191b1d), edge(0xff3a3d40), text(0xffe9e6df), dim(0xff8d9094), accent(0xffe08a2c), on(0xff4cd17a);

// Um controle de parametro (slider, chave ou lista) ligado a um Pedal.
class ParamRow : public juce::Component {
public:
    ParamRow(pb::Pedal& p, int idx, std::function<void()> changed) : pedal(p), index(idx), onChange(std::move(changed)) {
        const auto& d = p.desc(idx); label.setText(d.name, juce::dontSendNotification); label.setColour(juce::Label::textColourId, text); label.setFont(juce::FontOptions(13.f)); addAndMakeVisible(label);
        if (d.kind == pb::Kind::Continuous) {
            slider.setSliderStyle(juce::Slider::LinearHorizontal); slider.setRange(d.lo, d.hi, 0.0);
            if (d.logScale && d.lo > 0) slider.setSkewFactorFromMidPoint(std::sqrt((double) d.lo * d.hi));
            slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 84, 20); slider.setTextValueSuffix(juce::String(" ") + d.unit);
            slider.setNumDecimalPlacesToDisplay(d.hi - d.lo <= 10 ? 1 : 0);
            slider.setValue(p.get(idx), juce::dontSendNotification); slider.setDoubleClickReturnValue(true, d.def);
            slider.setColour(juce::Slider::thumbColourId, accent); slider.setColour(juce::Slider::trackColourId, accent.darker(0.4f)); slider.setColour(juce::Slider::textBoxTextColourId, text); slider.setColour(juce::Slider::textBoxOutlineColourId, edge);
            slider.onValueChange = [this] { pedal.set(index, (float) slider.getValue()); onChange(); }; addAndMakeVisible(slider);
        } else if (d.kind == pb::Kind::Toggle) {
            toggle.setToggleState(p.get(idx) >= 0.5f, juce::dontSendNotification); toggle.setColour(juce::ToggleButton::tickColourId, on); toggle.setColour(juce::ToggleButton::textColourId, text);
            toggle.onClick = [this] { pedal.set(index, toggle.getToggleState() ? 1.f : 0.f); onChange(); }; addAndMakeVisible(toggle); label.setVisible(false); toggle.setButtonText(d.name);
        } else {
            auto opts = juce::StringArray::fromTokens(d.choices, "|", ""); for (int i = 0; i < opts.size(); ++i) combo.addItem(opts[i], i + 1);
            combo.setSelectedId((int) p.get(idx) + 1, juce::dontSendNotification); combo.onChange = [this] { pedal.set(index, (float) (combo.getSelectedId() - 1)); onChange(); }; addAndMakeVisible(combo);
        }
    }
    void refresh() {   // traz o valor do pedal para a tela (ao carregar o estado)
        const auto& d = pedal.desc(index);
        if (d.kind == pb::Kind::Continuous) slider.setValue(pedal.get(index), juce::dontSendNotification);
        else if (d.kind == pb::Kind::Toggle) toggle.setToggleState(pedal.get(index) >= 0.5f, juce::dontSendNotification);
        else combo.setSelectedId((int) pedal.get(index) + 1, juce::dontSendNotification);
    }
    void resized() override {
        auto r = getLocalBounds(); const auto& d = pedal.desc(index);
        if (d.kind == pb::Kind::Toggle) { toggle.setBounds(r); return; }
        label.setBounds(r.removeFromLeft(140)); (d.kind == pb::Kind::Continuous ? static_cast<juce::Component&>(slider) : static_cast<juce::Component&>(combo)).setBounds(r.reduced(0, 2));
    }
    static constexpr int kHeight = 26;
private:
    pb::Pedal& pedal; int index; std::function<void()> onChange;
    juce::Label label; juce::Slider slider; juce::ToggleButton toggle; juce::ComboBox combo;
};

// Um pedal na cadeia: cabecalho (nome, ON/OFF, mover) + lista rolavel de controles.
class PedalStrip : public juce::Component {
public:
    PedalStrip(pb::Pedal& p, std::function<void()> changed) : pedal(p) {
        title.setText(p.name(), juce::dontSendNotification); title.setFont(juce::FontOptions(22.f, juce::Font::bold)); title.setColour(juce::Label::textColourId, text); addAndMakeVisible(title);
        power.setClickingTogglesState(true); power.setToggleState(!p.bypass.load(), juce::dontSendNotification); power.setColour(juce::TextButton::buttonOnColourId, on.darker(0.3f)); power.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a2a2a));
        power.onClick = [this] { pedal.bypass.store(!power.getToggleState()); updatePower(); }; addAndMakeVisible(power); updatePower();
        addAndMakeVisible(left); addAndMakeVisible(right); left.setButtonText("<"); right.setButtonText(">");
        for (int i = 0; i < p.numParams(); ++i) { rows.push_back(std::make_unique<ParamRow>(p, i, changed)); content.addAndMakeVisible(*rows.back()); }
        content.setSize(300, (int) rows.size() * ParamRow::kHeight + 8); view.setViewedComponent(&content, false); view.setScrollBarsShown(true, false); addAndMakeVisible(view);
    }
    void refresh() { power.setToggleState(!pedal.bypass.load(), juce::dontSendNotification); updatePower(); for (auto& r : rows) r->refresh(); }
    void paint(juce::Graphics& g) override { g.setColour(panel); g.fillRoundedRectangle(getLocalBounds().toFloat(), 8.f); g.setColour(power.getToggleState() ? on.withAlpha(0.8f) : edge); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 8.f, 2.f); }
    void resized() override {
        auto r = getLocalBounds().reduced(10); auto head = r.removeFromTop(34);
        right.setBounds(head.removeFromRight(30)); head.removeFromRight(4); left.setBounds(head.removeFromRight(30)); head.removeFromRight(8); power.setBounds(head.removeFromRight(64)); title.setBounds(head);
        r.removeFromTop(8); view.setBounds(r); content.setSize(std::max(200, r.getWidth() - view.getScrollBarThickness()), content.getHeight());
        int y = 4; for (auto& row : rows) { row->setBounds(4, y, content.getWidth() - 8, ParamRow::kHeight); y += ParamRow::kHeight; }
    }
    std::function<void()> onLeft, onRight;
    juce::TextButton left, right;
private:
    void updatePower() { power.setButtonText(power.getToggleState() ? "ON" : "OFF"); repaint(); }
    pb::Pedal& pedal; juce::Label title; juce::TextButton power; juce::Viewport view; juce::Component content; std::vector<std::unique_ptr<ParamRow>> rows;
};
} // namespace pbui

class MainComponent : public juce::AudioAppComponent, private juce::Timer, private juce::MidiInputCallback {
public:
    MainComponent() {
        board.add(std::make_unique<pb::SustainPedal>()); board.add(std::make_unique<pb::ValoriaPedal>());
        board.pedal(1).bypass = true;                                         // VALORIA entra desligado por seguranca; o SUSTAIN ja entra ligado
        for (int i = 0; i < board.size(); ++i) {
            strips.push_back(std::make_unique<pbui::PedalStrip>(board.pedal(i), [] {})); auto& s = *strips.back(); addAndMakeVisible(s);
            s.left.onClick = [this, i] { moveStrip(i, -1); }; s.right.onClick = [this, i] { moveStrip(i, +1); };
        }
        auto style = [this](juce::Slider& s, const juce::String& name, std::atomic<float>& target) {
            s.setSliderStyle(juce::Slider::LinearHorizontal); s.setRange(-24.0, 24.0, 0.1); s.setValue(target.load(), juce::dontSendNotification); s.setDoubleClickReturnValue(true, 0.0);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20); s.setTextValueSuffix(" dB"); s.setName(name); s.setColour(juce::Slider::thumbColourId, pbui::accent); s.setColour(juce::Slider::textBoxTextColourId, pbui::text);
            s.onValueChange = [&s, &target] { target.store((float) s.getValue()); }; addAndMakeVisible(s); };
        style(inSlider, "ENTRADA", board.inGainDb); style(outSlider, "SAIDA", board.outGainDb);
        for (auto* l : { &inLabel, &outLabel }) { l->setColour(juce::Label::textColourId, pbui::text); addAndMakeVisible(*l); }
        inLabel.setText("ENTRADA", juce::dontSendNotification); outLabel.setText("SAIDA", juce::dontSendNotification);
        chanBox.addItem("Entrada da guitarra: canal 1", 1); chanBox.addItem("Entrada da guitarra: canal 2 (INST 2)", 2); chanBox.setSelectedId(1, juce::dontSendNotification);
        chanBox.onChange = [this] { inputChannel.store(chanBox.getSelectedId() - 1); }; addAndMakeVisible(chanBox);
        audioBtn.setButtonText("AUDIO / MIDI"); audioBtn.onClick = [this] { showAudioSettings(); }; addAndMakeVisible(audioBtn);
        setSize(1180, 760);
        loadStateFrom(dataFile("pedalboard-state.xml"));
        auto saved = juce::parseXML(dataFile("pedalboard-audio.xml")); setAudioChannels(2, 2, saved.get());
        if (!saved) { auto s = deviceManager.getAudioDeviceSetup(); s.bufferSize = 64; deviceManager.setAudioDeviceSetup(s, true); }
        deviceManager.addMidiInputDeviceCallback({}, this);
        for (auto& dev : juce::MidiInput::getAvailableDevices()) deviceManager.setMidiInputDeviceEnabled(dev.identifier, true);
        layoutStrips(); startTimerHz(30);
    }
    ~MainComponent() override {
        stopTimer(); deviceManager.removeMidiInputDeviceCallback({}, this);
        saveStateTo(dataFile("pedalboard-state.xml")); if (auto xml = deviceManager.createStateXml()) xml->writeTo(dataFile("pedalboard-audio.xml"));
        shutdownAudio();
    }

    // ---- audio
    void prepareToPlay(int blockSize, double sr) override {
        board.prepare(sr, std::max(blockSize, 512));
        if (auto* dev = deviceManager.getCurrentAudioDevice()) nIn.store(std::max(1, dev->getActiveInputChannels().countNumberOfSetBits()));
        l.assign((size_t) std::max(blockSize, 512) * 2, 0.f); r.assign(l.size(), 0.f);
    }
    void releaseResources() override {}
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& info) override {
        auto* buf = info.buffer; const int n = info.numSamples, nch = buf->getNumChannels();
        if (nch <= 0 || n <= 0) return;
        if ((size_t) n > l.size()) { buf->clear(info.startSample, n); return; }   // bloco maior que o previsto: silencio em vez de alocar
        const int inCh = std::clamp(inputChannel.load(), 0, std::max(0, std::min(nch, nIn.load()) - 1));   // so canais de ENTRADA ativos
        const float* in = buf->getReadPointer(inCh, info.startSample);
        for (int i = 0; i < n; ++i) { l[(size_t) i] = r[(size_t) i] = in[i]; }
        board.process(l.data(), r.data(), n);
        for (int c = 0; c < nch; ++c) { float* o = buf->getWritePointer(c, info.startSample); const float* src = (c == 1) ? r.data() : l.data(); for (int i = 0; i < n; ++i) o[i] = src[i]; }
    }
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override { if (m.isController()) board.midiCC(m.getControllerNumber(), m.getControllerValue()); }

    // ---- estado
    bool saveStateTo(const juce::File& f) const { auto x = pb::saveState(board); x->setAttribute("canalEntrada", inputChannel.load()); return x->writeTo(f); }
    bool loadStateFrom(const juce::File& f) {
        auto x = juce::parseXML(f); if (!x || !pb::loadState(board, *x)) return false;
        const int c = juce::jlimit(0, 1, x->getIntAttribute("canalEntrada", 0)); inputChannel.store(c); chanBox.setSelectedId(c + 1, juce::dontSendNotification);
        inSlider.setValue(board.inGainDb.load(), juce::dontSendNotification); outSlider.setValue(board.outGainDb.load(), juce::dontSendNotification);
        for (auto& s : strips) s->refresh();
        return true;
    }

    // ---- desenho
    void paint(juce::Graphics& g) override {
        g.fillAll(pbui::ink); g.setColour(pbui::text); g.setFont(juce::FontOptions(24.f, juce::Font::bold)); g.drawText("PEDAL BOARD", 16, 12, 260, 34, juce::Justification::centredLeft);
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(13.f)); g.drawText("guitarra  >  " + chainText() + "  >  saida", 16, 46, 760, 20, juce::Justification::centredLeft);
        meter(g, { 330.f, 20.f, 240.f, 10.f }, board.inPeak.load()); meter(g, { 330.f, 36.f, 240.f, 10.f }, board.outPeak.load());
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(12.f)); g.drawText("entrada", 580, 15, 80, 20, juce::Justification::centredLeft); g.drawText("saida", 580, 31, 80, 20, juce::Justification::centredLeft);
        if (!status.isEmpty()) { g.setColour(pbui::accent); g.drawText(status, 16, getHeight() - 24, getWidth() - 32, 20, juce::Justification::centredLeft); }
    }
    void resized() override {
        auto r = getLocalBounds().reduced(12); auto top = r.removeFromTop(78); r.removeFromTop(6);
        const int R = top.getRight(), x0 = R - 420;
        audioBtn.setBounds(R - 130, 12, 130, 28); chanBox.setBounds(x0, 12, 280, 28);
        inLabel.setBounds(x0, 46, 66, 24); inSlider.setBounds(x0 + 66, 46, 150, 24); outLabel.setBounds(x0 + 226, 46, 50, 24); outSlider.setBounds(x0 + 276, 46, 144, 24);
        stripArea = r.withTrimmedBottom(24); layoutStrips();
    }
    void layoutStrips() {
        const auto ord = board.order(); const int n = std::max(1, (int) ord.size()); const int gap = 12; const int w = (stripArea.getWidth() - gap * (n - 1)) / n;
        for (int pos = 0; pos < (int) ord.size(); ++pos) { auto& s = *strips[(size_t) ord[(size_t) pos]]; s.setBounds(stripArea.getX() + pos * (w + gap), stripArea.getY(), w, stripArea.getHeight());
            s.left.setEnabled(pos > 0); s.right.setEnabled(pos < (int) ord.size() - 1); }
        repaint();
    }

private:
    void moveStrip(int pedalIdx, int dir) {
        const auto ord = board.order(); int pos = (int) (std::find(ord.begin(), ord.end(), pedalIdx) - ord.begin());
        if (dir < 0) board.moveEarlier(pos); else board.moveLater(pos);
        layoutStrips();
    }
    juce::String chainText() const { juce::StringArray a; for (int i : board.order()) a.add(board.pedal(i).bypass.load() ? juce::String("(") + board.pedal(i).name() + ")" : juce::String(board.pedal(i).name())); return a.joinIntoString("  >  "); }
    static void meter(juce::Graphics& g, juce::Rectangle<float> b, float peak) {
        g.setColour(pbui::panel); g.fillRoundedRectangle(b, 3.f); const float db = juce::Decibels::gainToDecibels(peak, -60.f); const float f = juce::jlimit(0.f, 1.f, (db + 60.f) / 60.f);
        g.setColour(db > -1.f ? juce::Colours::red : (db > -12.f ? pbui::accent : pbui::on)); g.fillRoundedRectangle(b.withWidth(b.getWidth() * f), 3.f);
    }
    void timerCallback() override { repaint(320, 12, 360, 40); repaint(0, getHeight() - 24, getWidth(), 24); }
    void showAudioSettings() {
        auto* sel = new juce::AudioDeviceSelectorComponent(deviceManager, 0, 2, 0, 2, true, false, true, false); sel->setSize(620, 460);
        juce::DialogWindow::LaunchOptions o; o.content.setOwned(sel); o.dialogTitle = "Audio e MIDI"; o.componentToCentreAround = this; o.dialogBackgroundColour = pbui::ink; o.escapeKeyTriggersCloseButton = true; o.useNativeTitleBar = true; o.resizable = false; o.launchAsync();
    }
    static juce::File dataFile(const char* name) { auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PEDALBOARD"); d.createDirectory(); return d.getChildFile(name); }

    pb::Board board;
    std::vector<std::unique_ptr<pbui::PedalStrip>> strips;
    juce::Slider inSlider, outSlider; juce::Label inLabel, outLabel; juce::ComboBox chanBox; juce::TextButton audioBtn;
    juce::Rectangle<int> stripArea; juce::String status;
    std::vector<float> l, r; std::atomic<int> inputChannel{0}, nIn{2};
};
