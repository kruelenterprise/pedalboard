#include "PluginEditor.h"
#include <AldData.h>

// SKIN: the artwork comes from the supplied mockup (assets/skin/plate.png, built by tools/make_skin.py). Everything static (bezel, metal, tubes,
// footswitches, printed labels and tick scales) is in the plate; everything that moves or shows real data is drawn here, in reference coordinates (1672x941).
namespace {
const juce::Colour kAmber(0xffffb52e), kAmberDim(0xff8a6424), kCream(0xffeee4cf), kLine(0xff3a342c);
constexpr float kW = 1672.f, kH = 941.f, kRingFrac = 1.f / 1.15f;
juce::Font F(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
juce::Image img(const void* d, int n) { return juce::ImageCache::getFromMemory(d, n); }

struct KnobPos { float x, y, r; };   // measured on the plate (gold ring centre and radius)
constexpr KnobPos kKnobs[14] = { { 233.9f, 306.0f, 42.4f }, { 360.1f, 305.4f, 42.8f }, { 486.4f, 305.2f, 43.1f }, { 614.5f, 305.5f, 43.2f },
    { 106.0f, 502.2f, 36.2f }, { 221.8f, 503.2f, 36.8f }, { 336.9f, 502.5f, 36.9f }, { 450.8f, 502.0f, 37.0f }, { 566.9f, 501.6f, 37.4f },
    { 1293.0f, 501.6f, 37.9f }, { 1418.5f, 501.8f, 37.7f }, { 1552.1f, 501.8f, 37.8f }, { 1105.0f, 326.0f, 38.1f }, { 1258.3f, 324.8f, 38.3f } };
// scope plots (outer frame, reference coordinates)
const juce::Rectangle<float> kPlotIn(95, 619, 313, 108), kPlotOut(494, 619, 300, 108), kPlotResp(878, 619, 334, 105), kPlotHarm(1303, 619, 315, 110);
}

struct RefComp : juce::Component {   // component placed at a rectangle of the 1672x941 reference layout; helpers convert reference -> local pixels
    juce::Rectangle<float> ref;
    float sc() const { return (float) getWidth() / ref.getWidth(); }
    juce::Rectangle<float> R(float x, float y, float w, float h) const { return { (x - ref.getX()) * sc(), (y - ref.getY()) * sc(), w * sc(), h * sc() }; }
    juce::Point<float> P(float x, float y) const { return { (x - ref.getX()) * sc(), (y - ref.getY()) * sc() }; }
};

struct AurelioEditor::Look : juce::LookAndFeel_V4 {
    Look() { setColour(juce::TooltipWindow::textColourId, juce::Colour(0xfff7f1e3)); setColour(juce::BubbleComponent::backgroundColourId, juce::Colour(0xf0120f0c)); setColour(juce::BubbleComponent::outlineColourId, kAmber.withAlpha(0.7f)); }
    juce::Image cap = img(AldData::fader_cap_png, AldData::fader_cap_pngSize);
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override {
        // the knob body is part of the plate (printed scale + brushed cap); only the pointer is live
        const auto c = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).getCentre(); const float R = (float) w * 0.5f * kRingFrac; const float ang = a0 + pos * (a1 - a0);
        if (s.isMouseOverOrDragging()) { g.setColour(kAmber.withAlpha(s.isMouseButtonDown() ? 0.55f : 0.3f)); g.drawEllipse(c.x - R - 1.5f, c.y - R - 1.5f, 2 * R + 3, 2 * R + 3, R * 0.06f); }
        const auto at = [&](float rr) { return juce::Point<float>(c.x + std::sin(ang) * rr, c.y - std::cos(ang) * rr); };
        const float th = R * 0.115f;
        g.setColour(juce::Colours::black.withAlpha(0.45f)); g.drawLine(juce::Line<float>(at(R * 0.5f) + juce::Point<float>(th * 0.3f, th * 0.45f), at(R * 0.9f) + juce::Point<float>(th * 0.3f, th * 0.45f)), th * 1.15f);   // soft shadow
        g.setColour(juce::Colour(0xfff9f5ec)); g.drawLine(juce::Line<float>(at(R * 0.5f), at(R * 0.9f)), th);
        g.setColour(juce::Colours::white.withAlpha(0.5f)); g.fillEllipse(juce::Rectangle<float>(th * 0.9f, th * 0.9f).withCentre(at(R * 0.9f)));
    }
    void drawLinearSlider(juce::Graphics& g, int x, int, int w, int, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override {
        // cap sprite cut from the mockup (the slot, scale and meter are drawn by the Fader)
        const float cw = (float) w, ch = cw * (float) cap.getHeight() / (float) cap.getWidth(); const auto r = juce::Rectangle<float>(cw, ch).withCentre({ (float) x + cw * 0.5f, pos });
        g.setColour(juce::Colours::black.withAlpha(0.35f)); g.fillRoundedRectangle(r.reduced(cw * 0.12f).translated(0, ch * 0.06f), 4);
        g.setColour(juce::Colours::black); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(cap, r);
    }
    int getSliderThumbRadius(juce::Slider& s) override { return s.isVertical() ? (int) (s.getWidth() * 66.f / 48.f * 0.5f * 0.82f) : 8; }
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override {   // transparent hit areas over printed buttons
        if (hover || down) { g.setColour(juce::Colours::white.withAlpha(down ? 0.18f : 0.08f)); g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(1), 8); }
    }
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {}
};

struct AurelioEditor::Knob : juce::Component {
    Knob(AurelioProcessor& p, const char* id, const char* name_, const char* suffix_, int dec_) : name(name_), suffix(suffix_), dec(dec_), att(*p.apvts.getParameter(id), [this](float v) { s.setValue(v, juce::dontSendNotification); repaint(); }) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); s.setRotaryParameters(juce::degreesToRadians(225.f), juce::degreesToRadians(495.f), true);
        auto r = p.apvts.getParameter(id)->getNormalisableRange(); s.setRange(r.start, r.end, 0); s.setDoubleClickReturnValue(true, p.apvts.getParameter(id)->convertFrom0to1(p.apvts.getParameter(id)->getDefaultValue()));
        s.textFromValueFunction = [this](double v) { return name + "  " + juce::String(v, dec) + suffix; }; s.setPopupDisplayEnabled(true, true, nullptr);
        s.onDragStart = [this] { att.beginGesture(); }; s.onDragEnd = [this] { att.endGesture(); }; s.onValueChange = [this] { att.setValueAsPartOfGesture((float) s.getValue()); repaint(); };
        att.sendInitialUpdate(); addAndMakeVisible(s);
    }
    void resized() override { s.setBounds(getLocalBounds()); }
    juce::String name, suffix; int dec; juce::Slider s; juce::ParameterAttachment att;
};

struct AurelioEditor::Fader : RefComp {   // trim fader (REAL dB scale, per the spec) + dBFS meter with its own scale
    Fader(AurelioProcessor& p, const char* id, bool isInput_, float lo_, float hi_) : isInput(isInput_), lo(lo_), hi(hi_), att(*p.apvts.getParameter(id), [this](float v) { s.setValue(v, juce::dontSendNotification); }) {
        s.setSliderStyle(juce::Slider::LinearVertical); s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0); s.setRange(lo, hi, 0); s.setDoubleClickReturnValue(true, 0.0);
        s.textFromValueFunction = [](double v) { return (v > 0 ? "+" : "") + juce::String(v, 1) + " dB"; }; s.setPopupDisplayEnabled(true, true, nullptr);
        s.onDragStart = [this] { att.beginGesture(); }; s.onDragEnd = [this] { att.endGesture(); }; s.onValueChange = [this] { att.setValueAsPartOfGesture((float) s.getValue()); repaint(); };
        att.sendInitialUpdate(); addAndMakeVisible(s);
    }
    float slotCx() const { return isInput ? 98.3f : 1578.3f; }
    void resized() override { auto r = R(slotCx() - 24, 235, 48, 167); s.setBounds(r.toNearestInt()); }
    void paint(juce::Graphics& g) override {
        const float k = sc(); const float cx = slotCx();
        // slot
        auto slot = R(cx - 6.5f, 235, 13, 167); g.setGradientFill(juce::ColourGradient(juce::Colour(0xff020202), slot.getX(), 0, juce::Colour(0xff1a1815), slot.getRight(), 0, false)); g.fillRoundedRectangle(slot, slot.getWidth() / 2);
        g.setColour(juce::Colour(0xff4a4338).withAlpha(0.7f)); g.drawRoundedRectangle(slot.reduced(0.5f), slot.getWidth() / 2, 1.0f);
        // scale: y of a value on the cap travel (centre of the cap), thumb radius = 27 px of the plate
        const float yT = 262.f, yB = 375.f; auto yOf = [&](float v) { return yT + (hi - v) / (hi - lo) * (yB - yT); };
        std::vector<float> major = isInput ? std::vector<float> { 18, 0, -12, -24 } : std::vector<float> { 12, 0, -12, -24 };
        for (float v = std::ceil(lo / 6.f) * 6.f; v <= hi + 0.01f; v += 6.f) {
            const bool isMajor = std::find(major.begin(), major.end(), v) != major.end(); const float y = yOf(v);
            g.setColour(juce::Colour(0xffa89a78).withAlpha(isMajor ? 0.65f : 0.35f));
            if (isInput) g.drawLine(P(73, y).x, P(73, y).y, P(isMajor ? 92.f : 85.f, y).x, P(73, y).y, isMajor ? 1.2f * k : 1.f * k);
            else         g.drawLine(P(isMajor ? 1553.f : 1560.f, y).x, P(0, y).y, P(1571, y).x, P(0, y).y, isMajor ? 1.2f * k : 1.f * k);
            if (isMajor) { g.setColour(kCream); g.setFont(F(16.f * k, true)); const juce::String t = (v > 0 ? "+" : "") + juce::String((int) v);
                if (isInput) g.drawText(t, R(20, y - 10, 49, 20).toNearestInt(), juce::Justification::centredRight); else g.drawText(t, R(1611, y - 10, 40, 20).toNearestInt(), juce::Justification::centredLeft); }
        }
        // dBFS meter: 12 LEDs, -60..0 (separate from the trim scale)
        const float lx = isInput ? 124.5f : 1534.5f; const int n = 12;
        for (int i = 0; i < n; ++i) {
            const float db = -60.f + 60.f * (float) (i + 1) / (float) n; const bool on = level > db - 60.f / (float) n; const float y = 392.5f - (float) i * 13.45f - 9.f;
            auto r = R(lx, y, 14, 9.5f); const juce::Colour c = i == n - 1 ? juce::Colour(0xffe8472b) : i >= n - 4 ? juce::Colour(0xffff9d1a) : juce::Colour(0xffffc21a);
            if (on) { g.setColour(c.withAlpha(0.28f)); g.fillRoundedRectangle(r.expanded(3.f * k, 2.5f * k), 4 * k); }
            g.setGradientFill(juce::ColourGradient(on ? c.brighter(0.35f) : juce::Colour(0xff4a3414), r.getX(), r.getY(), on ? c.darker(0.25f) : juce::Colour(0xff2a1c08), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle(r, 2.2f * k);
            g.setColour(juce::Colours::black.withAlpha(0.5f)); g.drawRoundedRectangle(r, 2.2f * k, 0.8f * k);
        }
    }
    bool isInput; float lo, hi; juce::Slider s; juce::ParameterAttachment att; float level = -90.f;
};

struct AurelioEditor::Choice : RefComp {   // MODE (3 positions on a rail) and QUALITY (4 buttons), bound to a choice parameter
    enum Kind { Mode, Quality };
    Choice(AurelioProcessor& p, const char* id, Kind k_) : kind(k_), prm(p.apvts.getParameter(id)), att(*prm, [this](float v) { idx = (int) std::lround(prm->convertFrom0to1(prm->convertTo0to1(v))); repaint(); }) {
        att.sendInitialUpdate(); if (kind == Mode) { cap = img(AldData::mode_cap_png, AldData::mode_cap_pngSize); } else { lit = img(AldData::q_lit_png, AldData::q_lit_pngSize); unlit = img(AldData::q_unlit_png, AldData::q_unlit_pngSize); }
    }
    static constexpr float modeX[3] = { 694.f, 787.f, 889.f }, capX[3] = { 702.f, 790.f, 884.f };
    static juce::Rectangle<float> qRect(int i) { static const float x[4] = { 967, 1025, 1083, 1141 }; return { x[i], 489, i == 0 ? 54.f : 55.f, 41.f }; }
    void paint(juce::Graphics& g) override {
        const float k = sc(); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        if (kind == Mode) {
            const char* names[3] = { "CLASSIC", "HIGH GAIN", "ULTRA GAIN" };
            for (int i = 0; i < 3; ++i) { const bool on = i == idx; auto r = R(modeX[i] - 60, 455, 120, 28);
                if (on) { g.setColour(kAmber.withAlpha(0.16f)); g.fillEllipse(r.expanded(-6 * k, -2 * k)); }
                g.setColour(on ? juce::Colour(0xffffb02e) : juce::Colour(0xfff3ede0)); g.setFont(F(17.f * k, true)); g.drawText(names[i], r, juce::Justification::centred); }
            g.setColour(juce::Colour(0xffc9a860).withAlpha(0.75f)); const float tx[5] = { 699, 744, 788, 835, 885 }; for (int i = 0; i < 5; ++i) { auto t = R(tx[i] - 1, 485, 2, i % 2 == 0 ? 11.f : 8.f); g.fillRect(t); }
            auto rail = R(686, 506, 214, 22); g.setGradientFill(juce::ColourGradient(juce::Colour(0xff020202), 0, rail.getY(), juce::Colour(0xff17140f), 0, rail.getBottom(), false)); g.fillRoundedRectangle(rail, rail.getHeight() / 2);
            g.setColour(juce::Colour(0xff6e5f40).withAlpha(0.55f)); g.drawRoundedRectangle(rail.reduced(0.5f), rail.getHeight() / 2, 1.0f * k);
            auto cr = R(capX[idx] - 29, 495, 58, 43); g.setColour(juce::Colours::black.withAlpha(0.4f)); g.fillRoundedRectangle(R(capX[idx] - 21, 500, 42, 32).translated(0, 3 * k), 4 * k); g.setColour(juce::Colours::black); g.drawImage(cap, cr);
        } else {
            for (int i = 0; i < 4; ++i) { const bool on = i == idx; auto r = R(qRect(i).getX(), qRect(i).getY(), qRect(i).getWidth(), qRect(i).getHeight());
                if (on) { g.setColour(kAmber.withAlpha(0.25f)); g.fillRoundedRectangle(r.expanded(5 * k), 10 * k); }
                g.setColour(juce::Colours::black); g.drawImage(on ? lit : unlit, r); g.setColour(on ? juce::Colour(0xff2b1c05) : juce::Colour(0xfff3ede0)); g.setFont(F(18.f * k, true)); const char* t[4] = { "Live", "HD", "Studio", "Master" }; g.drawText(t[i], r, juce::Justification::centred); }
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        int i = 0;
        if (kind == Mode) { const float px = ref.getX() + (float) e.x / sc(); float best = 1e9f; for (int j = 0; j < 3; ++j) { const float d = std::abs(px - capX[j]); if (d < best) { best = d; i = j; } } }
        else { const float px = ref.getX() + (float) e.x / sc(), py = ref.getY() + (float) e.y / sc(); i = -1; for (int j = 0; j < 4; ++j) if (qRect(j).expanded(3).contains(px, py)) i = j; if (i < 0) return; }
        att.setValueAsCompleteGesture((float) i);
    }
    Kind kind; juce::RangedAudioParameter* prm; int idx = 0; juce::ParameterAttachment att; juce::Image cap, lit, unlit;
};

struct AurelioEditor::Foot : RefComp {   // footswitch hit area (cap is on the plate) + live LED (Bypass: lit = BYPASS ENGAGED = clean sound, matches the label; Boost: lit = boost on)
    Foot(AurelioProcessor& p, const char* id, float ledX_, bool invertLed_) : ledX(ledX_), invert(invertLed_), att(*p.apvts.getParameter(id), [this](float v) { on = v > 0.5f; repaint(); }) { att.sendInitialUpdate(); }
    void paint(juce::Graphics& g) override {
        const bool lit = invert ? !on : on; const auto c = P(ledX, 835.f); const float k = sc();
        if (lit) { g.setGradientFill(juce::ColourGradient(kAmber.withAlpha(0.55f), c.x, c.y, kAmber.withAlpha(0.0f), c.x + 30 * k, c.y, true)); g.fillEllipse(juce::Rectangle<float>(60 * k, 60 * k).withCentre(c)); }
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff8c6a2e), c.x - 14 * k, c.y - 14 * k, juce::Colour(0xff2a1d0b), c.x + 14 * k, c.y + 14 * k, false)); g.fillEllipse(juce::Rectangle<float>(35 * k, 35 * k).withCentre(c));   // brass bezel
        g.setGradientFill(juce::ColourGradient(lit ? juce::Colour(0xffffe9a0) : juce::Colour(0xff5a3a14), c.x, c.y, lit ? juce::Colour(0xffe88a10) : juce::Colour(0xff24150a), c.x + 13 * k, c.y + 13 * k, true)); g.fillEllipse(juce::Rectangle<float>(26 * k, 26 * k).withCentre(c));
        g.setColour(juce::Colours::white.withAlpha(lit ? 0.45f : 0.18f)); g.fillEllipse(juce::Rectangle<float>(8 * k, 5 * k).withCentre({ c.x - 4 * k, c.y - 6 * k }));
    }
    void mouseDown(const juce::MouseEvent&) override { att.setValueAsCompleteGesture(on ? 0.f : 1.f); }
    float ledX; bool invert, on = false; juce::ParameterAttachment att;
};

struct AurelioEditor::Switch : juce::Component {
    Switch(AurelioProcessor& p, const char* id) : att(*p.apvts.getParameter(id), [this](float v) { on = v > 0.5f; repaint(); }) { att.sendInitialUpdate(); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(3); const float h = r.getHeight();
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe2bd6a), r.getX(), r.getY(), juce::Colour(0xff7d5a1e), r.getX(), r.getBottom(), false)); g.fillRoundedRectangle(r, h / 2);
        auto in = r.reduced(h * 0.1f); g.setColour(juce::Colour(0xff0a0908)); g.fillRoundedRectangle(in, in.getHeight() / 2);
        const float d = in.getHeight() * 0.92f; const juce::Point<float> c(on ? in.getRight() - d * 0.5f - 1 : in.getX() + d * 0.5f + 1, in.getCentreY());
        if (on) { g.setGradientFill(juce::ColourGradient(kAmber.withAlpha(0.5f), c.x, c.y, kAmber.withAlpha(0.f), c.x + d * 0.95f, c.y, true)); g.fillEllipse(juce::Rectangle<float>(d * 1.9f, d * 1.9f).withCentre(c)); }
        g.setGradientFill(juce::ColourGradient(on ? juce::Colour(0xfffff0a8) : juce::Colour(0xff8a7a58), c.x, c.y, on ? juce::Colour(0xffe08a0c) : juce::Colour(0xff2f281c), c.x + d * 0.5f, c.y + d * 0.5f, true)); g.fillEllipse(juce::Rectangle<float>(d, d).withCentre(c));
        g.setColour(kAmberDim.withAlpha(0.8f)); g.drawEllipse(juce::Rectangle<float>(d, d).withCentre(c), 1.2f);
    }
    void mouseDown(const juce::MouseEvent&) override { att.setValueAsCompleteGesture(on ? 0.f : 1.f); }
    bool on = false; juce::ParameterAttachment att;
};

struct AurelioEditor::AB : juce::Component {   // preset slot A / B (sprites cut from the mockup, letter drawn live)
    AB(const char* letter_) : letter(letter_) { lit_ = img(AldData::ab_lit_png, AldData::ab_lit_pngSize); unlit_ = img(AldData::ab_unlit_png, AldData::ab_unlit_pngSize); }
    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(juce::Colours::black); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(lit ? lit_ : unlit_, r);
        g.setColour(lit ? juce::Colour(0xff2b1c05) : juce::Colour(0xfff3ede0)); g.setFont(F(r.getHeight() * 0.6f, true)); g.drawText(letter, r, juce::Justification::centred);
        if (isMouseOver()) { g.setColour(juce::Colours::white.withAlpha(0.08f)); g.fillRoundedRectangle(r.reduced(1), 6); }
    }
    void mouseDown(const juce::MouseEvent&) override { if (onClick) onClick(); }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); } void mouseExit(const juce::MouseEvent&) override { repaint(); }
    juce::String letter; bool lit = false; juce::Image lit_, unlit_; std::function<void()> onClick;
};

AurelioEditor::AurelioEditor(AurelioProcessor& p) : juce::AudioProcessorEditor(p), proc(p), look(std::make_unique<Look>()) {
    setLookAndFeel(look.get());
    plate = img(AldData::plate_png, AldData::plate_pngSize);
    // Updates: asked once, in the background, when the window opens. The button only appears if a newer PUBLISHED version exists.
    addChildComponent(updateBtn); updateBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2f7d4f)); updateBtn.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    updateBtn.onClick = [this] { if (updateUrl.isNotEmpty()) juce::URL(updateUrl).launchInDefaultBrowser(); };
    updateThread = std::make_unique<UpdateThread>();
    updateThread->job = [this] {
        const auto r = ald::update::check("aurelio-louzada-distortion", JucePlugin_VersionString);
        if (!r.newer) return;
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<AurelioEditor>(this), r] { if (safe == nullptr) return;
            safe->updateUrl = r.pageUrl; safe->updateBtn.setButtonText("New version " + r.version + " available - click to update"); safe->updateBtn.setVisible(true); });
    };
    updateThread->startThread();
    auto k = [&](const char* id, const char* nm, const char* sfx, int dec) { knobs.push_back(std::make_unique<Knob>(p, id, nm, sfx, dec)); addAndMakeVisible(*knobs.back()); };
    k(ald::id::gain, "GAIN", " %", 0); k(ald::id::tight, "TIGHT", " %", 0); k(ald::id::boost, "BOOST", " dB", 1); k(ald::id::bias, "BIAS", " %", 0);                         // 0-3
    k(ald::id::bass, "BASS", "", 1); k(ald::id::middle, "MIDDLE", "", 1); k(ald::id::treble, "TREBLE", "", 1); k(ald::id::presence, "PRESENCE", "", 1); k(ald::id::depth, "DEPTH", "", 1);   // 4-8
    k(ald::id::master, "MASTER", " %", 0); k(ald::id::sag, "SAG", " %", 0); k(ald::id::resonance, "RESONANCE", " %", 0);                                              // 9-11
    k(ald::id::gateThreshold, "THRESHOLD", " dB", 0); k(ald::id::gateRelease, "RELEASE", " ms", 0);                                                                  // 12-13
    mode = std::make_unique<Choice>(p, ald::id::mode, Choice::Mode); quality = std::make_unique<Choice>(p, ald::id::quality, Choice::Quality);
    inFader = std::make_unique<Fader>(p, ald::id::input, true, -24.f, 18.f); outFader = std::make_unique<Fader>(p, ald::id::output, false, -24.f, 12.f);
    bypass = std::make_unique<Foot>(p, ald::id::bypass, 513.f, false); boost = std::make_unique<Foot>(p, ald::id::boostEnable, 1148.f, false); adaptive = std::make_unique<Switch>(p, ald::id::gateAdaptive);
    mode->ref = { 650, 445, 292, 102 }; quality->ref = { 957, 445, 250, 102 }; inFader->ref = { 30, 224, 120, 185 }; outFader->ref = { 1524, 224, 119, 185 }; bypass->ref = { 370, 790, 330, 100 }; boost->ref = { 1005, 790, 330, 100 };
    for (juce::Component* c : { (juce::Component*) mode.get(), (juce::Component*) quality.get(), (juce::Component*) inFader.get(), (juce::Component*) outFader.get(), (juce::Component*) bypass.get(), (juce::Component*) boost.get(), (juce::Component*) adaptive.get() }) addAndMakeVisible(c);
    abA = std::make_unique<AB>("A"); abB = std::make_unique<AB>("B"); addAndMakeVisible(*abA); addAndMakeVisible(*abB);
    for (auto* b : { &prev, &next, &save }) addAndMakeVisible(*b);
    prev.onClick = [this] { proc.setCurrentProgram((proc.getCurrentProgram() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
    next.onClick = [this] { proc.setCurrentProgram((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); };
    abA->onClick = [this] { if (proc.activeSlot() != 0) proc.toggleAB(); }; abB->onClick = [this] { if (proc.activeSlot() != 1) proc.toggleAB(); };
    save.setTooltip("Save the current sound as a preset");
    // Save: on one of YOUR presets it asks "Save" (update it) or "Save as..." (new name); factory presets cannot be overwritten, so it goes straight to the name.
    auto report = [this](int code) { if (code < 0) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Not saved", code == -2 ? "The preset list is full (100)." : "Invalid name, or it matches a factory preset name."); };
    auto askName = [this, report](bool fromFactory) {
        auto* w = new juce::AlertWindow(fromFactory ? "Save as new preset" : "Save as", fromFactory ? "Factory presets cannot be changed.\nName for the new preset:" : "Name for the new preset:", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor("name", ""); w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, report](int r) { std::unique_ptr<juce::AlertWindow> own(w); if (r != 1) return; report(proc.saveCurrentAs(w->getTextEditorContents("name"))); }), false);
    };
    save.onClick = [this, askName, report] {
        const int cur = proc.getCurrentProgram(), nFactory = (int) ald::presets::kPresets.size();
        if (cur < nFactory) { askName(true); return; }
        const juce::String name = proc.getProgramName(cur);
        auto* w = new juce::AlertWindow("Save preset", "Update \"" + name + "\" with the current sound, or save it as a new preset?", juce::MessageBoxIconType::NoIcon, this);
        w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey)); w->addButton("Save as...", 2); w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([this, w, askName, report, name](int r) { std::unique_ptr<juce::AlertWindow> own(w);
            if (r == 1) report(proc.saveCurrentAs(name)); else if (r == 2) askName(false); }), false);
    };
    presetName.setJustificationType(juce::Justification::centred); presetName.setColour(juce::Label::textColourId, juce::Colour(0xfff7f1e3)); presetName.setInterceptsMouseClicks(false, false); addAndMakeVisible(presetName);
    setResizable(true, true); setResizeLimits(836, 470, 3344, 1882); getConstrainer()->setFixedAspectRatio(kW / kH); setSize(1180, 664);
    startTimerHz(30);
}
AurelioEditor::~AurelioEditor() { if (updateThread) updateThread->stopThread(6000); setLookAndFeel(nullptr); }

void AurelioEditor::resized() {
    const float s = (float) getWidth() / kW;
    auto R = [s](float x, float y, float w, float h) { return juce::Rectangle<int>((int) std::lround(x * s), (int) std::lround(y * s), (int) std::lround(w * s), (int) std::lround(h * s)); };
    auto C = [&](float cx, float cy, float w, float h) { return R(cx - w / 2, cy - h / 2, w, h); };
    for (size_t i = 0; i < 14; ++i) { const auto& kp = kKnobs[i]; const float side = kp.r * 2.f / kRingFrac; knobs[i]->setBounds(C(kp.x, kp.y, side, side)); }
    adaptive->setBounds(C(1424, 330, 90, 46));
    for (RefComp* c : { (RefComp*) mode.get(), (RefComp*) quality.get(), (RefComp*) inFader.get(), (RefComp*) outFader.get(), (RefComp*) bypass.get(), (RefComp*) boost.get() }) c->setBounds(R(c->ref.getX(), c->ref.getY(), c->ref.getWidth(), c->ref.getHeight()));
    prev.setBounds(R(1100, 22, 40, 38)); presetName.setBounds(R(1142, 22, 248, 38)); next.setBounds(R(1392, 22, 36, 38));
    abA->setBounds(R(1447, 22, 49, 36)); abB->setBounds(R(1497, 22, 46, 36)); save.setBounds(R(1558, 22, 62, 38));
    presetName.setFont(F(25.f * s, true));
    updateBtn.setBounds(R(480, 886, 700, 30));
    scaledPlate = plate.rescaled(getWidth(), getHeight(), juce::Graphics::highResamplingQuality);
}

void AurelioEditor::timerCallback() {
    {   // tube glow + BOOST knob state. The plate carries the tubes fully lit; a dark overlay (see paint) dims them.
        auto pv = [this](const char* id) { return proc.apvts.getRawParameterValue(id)->load(); };
        const bool byp = pv(ald::id::bypass) > 0.5f, boostOn = pv(ald::id::boostEnable) > 0.5f;
        const float md = pv(ald::id::mode), drive = juce::jlimit(0.f, 1.f, pv(ald::id::gain) / 100.f + (md > 1.5f ? 0.1f : md < 0.5f ? -0.1f : 0.f));
        auto lv = [](float peak) { return juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(peak, -90.f) + 45.f) / 35.f); };
        const float tl = byp ? 0.04f : juce::jlimit(0.f, 1.f, 0.10f + 0.65f * drive + 0.35f * lv(proc.telemetry.inPeak.load()));
        const float tr = byp ? 0.04f : juce::jlimit(0.f, 1.f, 0.10f + 0.55f * (pv(ald::id::master) / 100.f) + 0.35f * lv(proc.telemetry.outPeak.load()));
        if (std::abs(tl - tubeL) > 0.004f || std::abs(tr - tubeR) > 0.004f) { tubeL += (tl - tubeL) * 0.3f; tubeR += (tr - tubeR) * 0.3f; repaint(getLocalBounds().withTrimmedTop(0)); }
        knobs[2]->setAlpha(boostOn ? 1.f : 0.4f);   // BOOST knob does nothing while the BOOST switch is off: show it dimmed
    }
    auto& t = proc.telemetry; const int w = t.wr.load(std::memory_order_acquire); constexpr int N = Telemetry::N;
    for (int i = 0; i < N; ++i) { const int j = (w + i) % N; inWave[(size_t) i] = t.in[(size_t) j].load(std::memory_order_relaxed); outWave[(size_t) i] = t.out[(size_t) j].load(std::memory_order_relaxed); }
    inFader->level = juce::Decibels::gainToDecibels(t.inPeak.load(), -90.f); outFader->level = juce::Decibels::gainToDecibels(t.outPeak.load(), -90.f); inFader->repaint(); outFader->repaint();
    // spectra of the last 2048 samples (Hann). Response = output/input spectral SHAPE (mean over 100 Hz-5 kHz removed, since the product is a non-linear gain stage).
    constexpr int M = 2048; std::array<float, 2 * M> a {}, b {}; for (int i = 0; i < M; ++i) { const float h = 0.5f - 0.5f * std::cos(2.f * juce::MathConstants<float>::pi * i / M); a[(size_t) i] = inWave[(size_t) (N - M + i)] * h; b[(size_t) i] = outWave[(size_t) (N - M + i)] * h; }
    fft.performFrequencyOnlyForwardTransform(a.data()); fft.performFrequencyOnlyForwardTransform(b.data());
    const double fs = std::max(8000.0, proc.getSampleRate()); const float norm = 4.f / M;
    if (juce::Decibels::gainToDecibels(t.inPeak.load(), -90.f) > -60.f) {
        std::array<float, 64> r {}; float mean = 0; int cnt = 0;
        for (int i = 0; i < 64; ++i) { const double f0 = 20.0 * std::pow(1000.0, i / 64.0), f1 = 20.0 * std::pow(1000.0, (i + 1) / 64.0); int k0 = std::max(1, (int) (f0 * M / fs)), k1 = std::max(k0 + 1, (int) (f1 * M / fs)); float sa = 1e-9f, sb = 1e-9f; for (int k = k0; k < k1 && k < M / 2; ++k) { sa += a[(size_t) k] * a[(size_t) k]; sb += b[(size_t) k] * b[(size_t) k]; }
            r[(size_t) i] = 10.f * std::log10(sb / sa); const double fc = std::sqrt(f0 * f1); if (fc > 100 && fc < 5000) { mean += r[(size_t) i]; ++cnt; } }
        mean /= (float) std::max(1, cnt); for (int i = 0; i < 64; ++i) resp[(size_t) i] = 0.85f * resp[(size_t) i] + 0.15f * juce::jlimit(-12.f, 12.f, r[(size_t) i] - mean);
        // harmonics: strongest bin in 70-1200 Hz is the fundamental; bars for k*f0, k=1..32 relative to it
        int kp = 0; float mp = 0; for (int k = (int) (70 * M / fs); k < (int) (1200 * M / fs); ++k) if (b[(size_t) k] > mp) { mp = b[(size_t) k]; kp = k; }
        for (int h = 1; h <= 32; ++h) { const int kk = kp * h; float v = 0; for (int d = -1; d <= 1; ++d) if (kk + d > 0 && kk + d < M / 2) v = std::max(v, b[(size_t) (kk + d)]); harm[(size_t) (h - 1)] = 0.7f * harm[(size_t) (h - 1)] + 0.3f * juce::jlimit(-60.f, 0.f, juce::Decibels::gainToDecibels(v * norm, -90.f) - juce::Decibels::gainToDecibels(mp * norm, -90.f)); }
    }
    (void) norm;
    if (proc.getCurrentProgram() != lastProgram) { lastProgram = proc.getCurrentProgram(); presetName.setText(proc.getProgramName(lastProgram), juce::dontSendNotification); }
    if (proc.activeSlot() != lastSlot) { lastSlot = proc.activeSlot(); abA->lit = lastSlot == 0; abB->lit = lastSlot == 1; abA->repaint(); abB->repaint(); }
    repaint(juce::Rectangle<int>(0, (int) (610.f * getWidth() / kW), getWidth(), (int) (125.f * getWidth() / kW)));
}

// x position (reference px) of a frequency on the plate's printed scale: the labels 20 50 100 250 500 1k 2k 5k 10k 20k are evenly spaced, so the curve is mapped through them
static float respX(float f) {
    static const float lf[10] = { 20, 50, 100, 250, 500, 1000, 2000, 5000, 10000, 20000 }, px[10] = { 882.5f, 920.5f, 956.5f, 995.f, 1033.f, 1066.5f, 1098.f, 1137.f, 1171.f, 1206.f };
    f = juce::jlimit(20.f, 20000.f, f); int i = 0; while (i < 8 && f > lf[i + 1]) ++i;
    const float t = std::log(f / lf[i]) / std::log(lf[i + 1] / lf[i]); return px[i] + t * (px[i + 1] - px[i]);
}

void AurelioEditor::drawScopes(juce::Graphics& g, float) {
    const juce::Colour amber(0xffffb52e);
    auto grid = [&](juce::Rectangle<float> r, int hl, int vl) { g.setColour(juce::Colour(0xffc08a30).withAlpha(0.20f)); for (int i = 1; i < hl; ++i) g.drawHorizontalLine((int) std::lround(r.getY() + r.getHeight() * i / hl), r.getX(), r.getRight()); for (int i = 1; i < vl; ++i) g.drawVerticalLine((int) std::lround(r.getX() + r.getWidth() * i / vl), r.getY(), r.getBottom()); };
    auto glowLine = [&](const juce::Path& p, float w) { g.setColour(amber.withAlpha(0.14f)); g.strokePath(p, juce::PathStrokeType(w * 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); g.setColour(amber.withAlpha(0.35f)); g.strokePath(p, juce::PathStrokeType(w * 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xffffcf5a)); g.strokePath(p, juce::PathStrokeType(w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
    auto wave = [&](juce::Rectangle<float> frame, const std::array<float, 4096>& d) {
        auto r = frame.reduced(3.f, 3.f); grid(frame, 4, 10); g.saveState(); g.reduceClipRegion(r.toNearestInt()); juce::Path p; const int n = 600; const int from = 4096 - 1200;
        for (int i = 0; i < n; ++i) { const float v = juce::jlimit(-1.f, 1.f, d[(size_t) (from + i * 2)]); const float x = r.getX() + r.getWidth() * i / (n - 1), y = frame.getCentreY() - v * frame.getHeight() * 0.5f; if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y); }
        glowLine(p, 1.6f); g.restoreState(); };
    wave(kPlotIn, inWave); wave(kPlotOut, outWave);
    { // frequency response: +12 .. -12 dB maps to y 619 .. 722
        const auto f = kPlotResp; const juce::Rectangle<float> r(f.getX(), 619.f, f.getWidth(), 103.f); g.setColour(juce::Colour(0xffc08a30).withAlpha(0.20f));
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine((int) std::lround(r.getY() + r.getHeight() * i / 4), r.getX(), r.getRight());
        static const float px[10] = { 882.5f, 920.5f, 956.5f, 995.f, 1033.f, 1066.5f, 1098.f, 1137.f, 1171.f, 1206.f }; for (float x : px) g.drawVerticalLine((int) std::lround(x), r.getY(), f.getBottom());
        juce::Path line, area; for (int i = 0; i < 64; ++i) { const float fr = 20.f * std::pow(1000.f, ((float) i + 0.5f) / 64.f); const float x = respX(fr), y = r.getCentreY() - resp[(size_t) i] / 12.f * r.getHeight() * 0.5f; if (i == 0) { line.startNewSubPath(x, y); area.startNewSubPath(x, r.getBottom()); area.lineTo(x, y); } else { line.lineTo(x, y); area.lineTo(x, y); } }
        area.lineTo(respX(20000.f), r.getBottom()); area.closeSubPath(); g.saveState(); g.reduceClipRegion(f.reduced(3.f).toNearestInt());
        g.setGradientFill(juce::ColourGradient(amber.withAlpha(0.5f), 0, r.getY(), amber.withAlpha(0.04f), 0, r.getBottom(), false)); g.fillPath(area); glowLine(line.createPathWithRoundedCorners(6.f), 1.9f); g.restoreState(); }
    { // harmonic analyzer: 0 dB (top) .. -60 dB (bottom)
        const auto f = kPlotHarm; const juce::Rectangle<float> r(f.getX() + 3, 621.f, f.getWidth() - 6, 105.f); g.setColour(juce::Colour(0xffc08a30).withAlpha(0.18f));
        for (int i = 1; i < 5; ++i) g.drawHorizontalLine((int) std::lround(r.getY() + r.getHeight() * i / 5), r.getX(), r.getRight()); for (int i = 1; i < 8; ++i) g.drawVerticalLine((int) std::lround(r.getX() + r.getWidth() * i / 8), r.getY(), r.getBottom());
        const float bw = r.getWidth() / 32.f;
        for (int i = 0; i < 32; ++i) { const float h = juce::jlimit(1.f, r.getHeight(), (harm[(size_t) i] + 60.f) / 60.f * r.getHeight()); auto b = juce::Rectangle<float>(r.getX() + i * bw + bw * 0.2f, r.getBottom() - h, bw * 0.6f, h);
            g.setColour(amber.withAlpha(0.25f)); g.fillRoundedRectangle(b.expanded(1.5f, 0.f), 2.f); g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffd45e), 0, b.getY(), juce::Colour(0xffc2700c), 0, b.getBottom(), false)); g.fillRoundedRectangle(b, 1.5f); }
    }
}

void AurelioEditor::paint(juce::Graphics& g) {
    const float s = (float) getWidth() / kW; g.fillAll(juce::Colours::black);
    if (scaledPlate.isValid() && scaledPlate.getWidth() == getWidth()) g.drawImageAt(scaledPlate, 0, 0); else { g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::black); g.drawImage(plate, getLocalBounds().toFloat()); }
    g.addTransform(juce::AffineTransform::scale(s));
    // ORIGINAL ED AUDIO logo file (never the mockup's redraw), aspect kept, on the plate's logo panel
    { static const juce::Image logo = juce::ImageCache::getFromMemory(AldData::logohorizontalclaro_png, AldData::logohorizontalclaro_pngSize);
      g.setColour(juce::Colours::black); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.drawImage(logo, juce::Rectangle<float>(82, 26, 404, 68), juce::RectanglePlacement::centred); }
    {   // tubes: dark overlay over the glass, opacity = 1 - glow
        auto tube = [&g](float cx, float stemTop, float bodyTop, float bottom, float bw, float glow) {
            juce::Path path; path.addRoundedRectangle(cx - bw / 2 + 1.f, bodyTop, bw - 2.f, bottom - bodyTop, bw * 0.36f); path.addRoundedRectangle(cx - 6.5f, stemTop, 13.f, bodyTop - stemTop + 16.f, 6.f);
            g.setColour(juce::Colour(0xff080503).withAlpha((1.f - glow) * 0.82f)); g.fillPath(path); };
        tube(778.f, 212.f, 238.f, 379.f, 90.f, tubeL); tube(899.5f, 197.f, 232.f, 377.f, 97.f, tubeR);
    }
    drawScopes(g, s);
}
