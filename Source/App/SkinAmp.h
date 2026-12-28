#pragma once
// PEDAL BOARD - editor "pele ampliada" dos amps/cabecotes/caixas/microfones ED AUDIO: a skin 3D do produto ocupa a janela inteira (responsiva)
// e os controles pintados nela viram controles de verdade (knobs giram, chaves viram, LED acende). O layout (posicao de cada knob/chave e o
// angulo do ponteiro pintado) vem de Assets/DotSkins/<produto>.json, na mesma escala da imagem; o parametro e achado pelo NOME impresso na skin.
#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>
#include <set>
#include <memory>
#include <functional>
#include "Board/Pedal.h"

namespace pbskin {

inline juce::String normName(const juce::String& s) { juce::String o; for (auto c : s.toLowerCase()) if (juce::CharacterFunctions::isLetterOrDigit(c)) o << juce::String::charToString(c); return o; }

struct Knob { juce::String name; float x = 0, y = 0, r = 0, a0 = 0; int idx = -1; };
struct Sw { juce::String name; float x = 0, y = 0, w = 0, h = 0; bool painted = false; float lx = 0, ly = 0, lr = 0; bool hasLed = false; int idx = -1; bool isPower = false; };
struct Ch { juce::String name; float x = 0, y = 0, w = 0, h = 0; int sel = 0; std::vector<float> segs; juce::StringArray labels; float px = 0, py = 0, pw = 0, ph = 0; juce::Colour pc, ec, lc, tc; int idx = -1; std::vector<int> segVal; };
struct Fader { juce::String name; float x = 0, y0 = 0, y1 = 0, cy = 0, cw = 0, ch = 0; int idx = -1; };   // fader vertical pintado: y0 = centro da pastilha no topo (maximo), y1 = embaixo (minimo), cy = onde esta pintada
struct Layout {
    float w = 0, h = 0; std::vector<Knob> knobs; std::vector<Sw> sws; std::vector<Ch> chs; std::vector<Fader> fds;
    static bool parse(const juce::String& json, Layout& out) {
        const auto v = juce::JSON::parse(json); if (!v.isObject()) return false;
        out.w = (float) (double) v["w"]; out.h = (float) (double) v["h"]; if (out.w <= 0 || out.h <= 0) return false;
        if (auto* ks = v["knobs"].getArray()) for (auto& k : *ks) { Knob o; o.name = k["name"].toString(); o.x = (float) (double) k["x"]; o.y = (float) (double) k["y"]; o.r = (float) (double) k["r"]; o.a0 = (float) (double) k["a0"]; out.knobs.push_back(o); }
        if (auto* ss = v["switches"].getArray()) for (auto& s : *ss) { Sw o; o.name = s["name"].toString(); o.x = (float) (double) s["x"]; o.y = (float) (double) s["y"]; o.w = (float) (double) s["w"]; o.h = (float) (double) s["h"]; o.painted = (int) s["painted"] != 0;
            if (s["led"].isObject()) { o.hasLed = true; o.lx = (float) (double) s["led"]["x"]; o.ly = (float) (double) s["led"]["y"]; o.lr = (float) (double) s["led"]["r"]; } out.sws.push_back(o); }
        if (auto* fs = v["faders"].getArray()) for (auto& f : *fs) { Fader o; o.name = f["name"].toString(); o.x = (float) (double) f["x"]; o.y0 = (float) (double) f["y0"]; o.y1 = (float) (double) f["y1"]; o.cy = (float) (double) f["cy"]; o.cw = (float) (double) f["cw"]; o.ch = (float) (double) f["ch"]; if (o.y1 > o.y0 && o.cw > 0) out.fds.push_back(o); }
        if (auto* cs = v["choices"].getArray()) for (auto& c : *cs) { Ch o; o.name = c["name"].toString(); o.x = (float) (double) c["x"]; o.y = (float) (double) c["y"]; o.w = (float) (double) c["w"]; o.h = (float) (double) c["h"]; o.sel = (int) c["sel"];
            if (auto* sg = c["segs"].getArray()) for (auto& e : *sg) o.segs.push_back((float) (double) e); if (auto* lb = c["labels"].getArray()) for (auto& e : *lb) o.labels.add(e.toString());
            if (auto* pl = c["pill"].getArray(); pl && pl->size() == 4) { o.px = (float) (double) (*pl)[0]; o.py = (float) (double) (*pl)[1]; o.pw = (float) (double) (*pl)[2]; o.ph = (float) (double) (*pl)[3]; }
            o.pc = juce::Colour::fromString(c["pc"].toString()); o.ec = juce::Colour::fromString(c["ec"].toString()); o.lc = juce::Colour::fromString(c["lc"].toString()); o.tc = juce::Colour::fromString(c["tc"].toString());
            if ((int) o.segs.size() == o.labels.size() + 1 && o.labels.size() >= 2) out.chs.push_back(o); }
        return true;
    }
};

class SkinAmpEditor : public juce::Component, private juce::Timer {
public:
    SkinAmpEditor(pb::Pedal& p, juce::Image skinImage, Layout lay) : pedal(p), skin(std::move(skinImage)), L(std::move(lay)) {
        for (auto& k : L.knobs) k.idx = find(k.name);
        for (auto& s : L.sws) { s.idx = find(s.name); s.isPower = s.idx < 0 && normName(s.name) == "power"; }
        for (auto& f : L.fds) f.idx = findKind(f.name, pb::Kind::Continuous);
        for (auto& c : L.chs) {   // chave de escolha pintada: acha o parametro Choice e liga cada segmento ao valor com o mesmo texto
            c.idx = findKind(c.name, pb::Kind::Choice); if (c.idx < 0) continue; const auto o = juce::StringArray::fromTokens(pedal.desc(c.idx).choices, "|", ""); c.segVal.assign((size_t) c.labels.size(), -1);
            for (int i = 0; i < c.labels.size(); ++i) for (int j = 0; j < o.size(); ++j) if (normName(o[j]) == normName(c.labels[i])) c.segVal[(size_t) i] = j;
            bool ok = true; for (int v : c.segVal) ok = ok && v >= 0; if (!ok) { if (o.size() != c.labels.size()) { c.idx = -1; continue; } for (int i = 0; i < c.labels.size(); ++i) c.segVal[(size_t) i] = i; } }
        seen = pedal.version(); startTimerHz(12); setWantsKeyboardFocus(false);
        std::set<int> used; for (auto& k : L.knobs) used.insert(k.idx); for (auto& s : L.sws) used.insert(s.idx); for (auto& c : L.chs) used.insert(c.idx); for (auto& f : L.fds) used.insert(f.idx);
        for (int i = 0; i < pedal.numParams(); ++i) if (!used.count(i)) extra.push_back(i);
        if (!extra.empty()) {   // chaves/listas que a skin nao tem desenhadas como knob (CHANNEL, LIMITER, ...): painel "MAIS CONTROLES"
            more.setButtonText("MORE CONTROLS"); more.setClickingTogglesState(true); more.onClick = [this] { panel.setVisible(more.getToggleState()); resized(); }; addAndMakeVisible(more);
            for (int i : extra) rows.push_back(std::make_unique<Row>(pedal, i)); for (auto& r : rows) panel.addAndMakeVisible(*r); addChildComponent(panel);
            if (L.knobs.empty() && L.sws.empty() && L.chs.empty() && L.fds.empty()) { more.setVisible(false); panel.setVisible(true); resized(); }   // skin sem layout de knobs: o painel fica sempre aberto
        }
    }
    void resized() override {
        if (extra.empty()) return;
        more.setBounds(getWidth() - 150, 6, 144, 28);
        const int rh = 34, w = fixedPanel() ? panelW() : 330, h = (int) rows.size() * rh + 16; panel.setBounds(getWidth() - w - 6, fixedPanel() ? std::max(6, (getHeight() - h) / 2) : 40, w, std::min(h, getHeight() - 50));
        for (size_t i = 0; i < rows.size(); ++i) rows[i]->setBounds(8, 8 + (int) i * rh, w - 16, rh - 4);
    }
    float aspect() const { return L.w / L.h + (L.knobs.empty() && L.sws.empty() && L.chs.empty() && L.fds.empty() ? 0.42f : 0.f); }   // sem layout de knobs: reserva a coluna do painel de controles (0,42 x altura)
    void openMoreForTest() { if (!extra.empty()) { more.setToggleState(true, juce::dontSendNotification); panel.setVisible(true); resized(); } }
    int unmatched() const { int n = 0; for (auto& k : L.knobs) n += k.idx < 0; for (auto& s : L.sws) n += (s.idx < 0 && !s.isPower); return n; }

    void paint(juce::Graphics& g) override {
        const auto T = toScreen(); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::black);
        g.drawImageTransformed(skin, T);   // skin inteira, nitida, sem moldura
        const float s = scale();
        for (auto& k : L.knobs) {
            if (k.idx < 0) continue;
            const float delta = (-135.f + 270.f * norm(k.idx)) - k.a0; const auto c = pt(k.x, k.y); const float rad = k.r * s;
            juce::Graphics::ScopedSaveState ss(g); juce::Path cp; cp.addEllipse(c.x - rad, c.y - rad, rad * 2, rad * 2); g.reduceClipRegion(cp);
            g.drawImageTransformed(skin, T.followedBy(juce::AffineTransform::rotation(juce::degreesToRadians(delta), c.x, c.y)));   // o disco do knob gira com o ponteiro pintado
        }
        for (auto& sw : L.sws) {
            const bool on = swState(sw); const bool flip = (sw.idx >= 0 || sw.isPower) && on != sw.painted;
            if (flip) {   // chave na posicao oposta da pintada: gira o retangulo 180 graus
                const auto c = pt(sw.x + sw.w / 2, sw.y + sw.h / 2); const auto rc = juce::Rectangle<float>(pt(sw.x, sw.y), pt(sw.x + sw.w, sw.y + sw.h));
                juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(rc.toNearestInt()); g.drawImageTransformed(skin, T.followedBy(juce::AffineTransform::rotation(juce::MathConstants<float>::pi, c.x, c.y)));
            }
            if (sw.hasLed) {
                const auto c = pt(sw.lx, sw.ly); const float rad = sw.lr * s;
                if (on) { juce::ColourGradient gl(juce::Colour(0xffffd27a).withAlpha(0.95f), c.x, c.y, juce::Colour(0xffff8a1f).withAlpha(0.f), c.x + rad * 2.2f, c.y, true); g.setGradientFill(gl); g.fillEllipse(c.x - rad * 2.2f, c.y - rad * 2.2f, rad * 4.4f, rad * 4.4f); }
                else if (sw.painted) { g.setColour(juce::Colour(0xff2a2420)); g.fillEllipse(c.x - rad * 0.9f, c.y - rad * 0.9f, rad * 1.8f, rad * 1.8f); }
            }
        }
        for (auto& f : L.fds) {   // fader: apaga a pastilha pintada (copiando uma faixa limpa da propria skin) e a redesenha na posicao do valor
            if (f.idx < 0) continue; const float ncur = norm(f.idx), cyNew = f.y1 + (f.y0 - f.y1) * ncur; if (std::abs(cyNew - f.cy) < 0.6f) continue;
            const auto rcOld = juce::Rectangle<float>(pt(f.x - f.cw / 2 - 1, f.cy - f.ch / 2 - 1), pt(f.x + f.cw / 2 + 1, f.cy + f.ch / 2 + 1)); const auto rcNew = rcOld.translated(0.f, (cyNew - f.cy) * s);
            { juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(rcOld.toNearestInt()); const float off = (f.cy + f.ch + 4 < f.y1 + f.ch) ? f.ch + 6 : -(f.ch + 6); g.drawImageTransformed(skin, T.followedBy(juce::AffineTransform::translation(0.f, -off * s))); }
            { juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(rcNew.toNearestInt()); g.drawImageTransformed(skin, T.followedBy(juce::AffineTransform::translation(0.f, (cyNew - f.cy) * s))); }
        }
        for (auto& c : L.chs) {   // chave de escolha: se a escolha atual nao e a pintada, apaga a pastilha pintada e desenha a nova no segmento escolhido
            if (c.idx < 0) continue; const int cur = curSeg(c); if (cur == c.sel) continue;
            const auto cell = [&](int i) { return juce::Rectangle<float>(pt(c.segs[(size_t) i], c.py), pt(c.segs[(size_t) i + 1], c.py + c.ph)); };
            const float rr = std::min(c.ph, 28.f) * s * 0.22f; const float fs = c.ph * s * 0.33f;
            { auto r = juce::Rectangle<float>(pt(c.px, c.py), pt(c.px + c.pw, c.py + c.ph)).expanded(1.f); g.setColour(c.ec); g.fillRoundedRectangle(r, rr); g.setColour(c.lc); g.setFont(juce::FontOptions(fs, juce::Font::bold)); g.drawFittedText(c.labels[c.sel].toUpperCase(), cell(c.sel).reduced(2.f * s, 0.f).toNearestInt(), juce::Justification::centred, 1, 0.4f); }
            { auto r = cell(cur).expanded(1.5f * s, 0.f); r = r.withHeight(c.ph * s).withY(pt(0, c.py).y); juce::ColourGradient gr(c.pc.brighter(0.12f), r.getX(), r.getY(), c.pc.darker(0.12f), r.getX(), r.getBottom(), false); g.setGradientFill(gr); g.fillRoundedRectangle(r, rr);
              g.setColour(c.tc); g.setFont(juce::FontOptions(fs, juce::Font::bold)); g.drawFittedText(c.labels[cur].toUpperCase(), r.reduced(2.f * s, 0.f).toNearestInt(), juce::Justification::centred, 1, 0.4f); }
        }
        if (drag >= 0 && drag < (int) L.knobs.size()) {   // valor do knob enquanto gira
            auto& k = L.knobs[(size_t) drag]; const auto c = pt(k.x, k.y); const auto txt = valueText(k.idx); const float fs = std::max(14.f, k.r * s * 0.8f);
            const auto box = juce::Rectangle<float>(fs * 0.62f * (float) txt.length() + 16.f, fs + 8.f).withCentre({ c.x, c.y - k.r * s - fs });
            g.setColour(juce::Colour(0xe6101010)); g.fillRoundedRectangle(box, 6.f); g.setColour(juce::Colour(0xffffd27a)); g.setFont(juce::FontOptions(fs, juce::Font::bold)); g.drawText(txt, box, juce::Justification::centred);
        }
    }
    int knobAt(juce::Point<float> p) const { int best = -1; float bd = 1e9f; for (size_t i = 0; i < L.knobs.size(); ++i) { auto& k = L.knobs[i]; if (k.idx < 0) continue; const float d = p.getDistanceFrom(pt(k.x, k.y)); if (d <= k.r * scale() * 1.35f && d < bd) { bd = d; best = (int) i; } } return best; }
    int swAt(juce::Point<float> p) const { for (size_t i = 0; i < L.sws.size(); ++i) { auto& s = L.sws[i]; if ((s.idx >= 0 || s.isPower) && juce::Rectangle<float>(pt(s.x, s.y), pt(s.x + s.w, s.y + s.h)).expanded(6.f).contains(p)) return (int) i; } return -1; }
    int faderAt(juce::Point<float> p) const { for (size_t i = 0; i < L.fds.size(); ++i) { auto& f = L.fds[i]; if (f.idx >= 0 && juce::Rectangle<float>(pt(f.x - 12, f.y0 - f.ch), pt(f.x + 12, f.y1 + f.ch)).contains(p)) return (int) i; } return -1; }
    void faderSet(const Fader& f, juce::Point<float> p) { const float y = (p.y - pt(0, 0).y) / scale(); setNorm(f.idx, (f.y1 - y) / (f.y1 - f.y0)); }
    bool chClick(juce::Point<float> p) { for (auto& c : L.chs) { if (c.idx < 0 || !juce::Rectangle<float>(pt(c.x, c.y), pt(c.x + c.w, c.y + c.h)).expanded(4.f).contains(p)) continue;
            for (size_t i = 0; i < c.segVal.size(); ++i) if (p.x < pt(c.segs[i + 1], 0).x || i + 1 == c.segVal.size()) { pedal.set(c.idx, (float) c.segVal[i]); return true; } } return false; }
    bool overCh(juce::Point<float> p) const { for (auto& c : L.chs) if (c.idx >= 0 && juce::Rectangle<float>(pt(c.x, c.y), pt(c.x + c.w, c.y + c.h)).expanded(4.f).contains(p)) return true; return false; }
    void mouseDown(const juce::MouseEvent& e) override {
        const auto p = e.position; if (chClick(p)) { repaint(); return; } if (const int fi = faderAt(p); fi >= 0) { fdrag = fi; faderSet(L.fds[(size_t) fi], p); repaint(); return; } const int si = swAt(p);
        if (si >= 0) { toggle(L.sws[(size_t) si]); repaint(); return; }
        drag = knobAt(p); if (drag >= 0) { dragStart = norm(L.knobs[(size_t) drag].idx); setMouseCursor(juce::MouseCursor::NoCursor); } repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (fdrag >= 0) { faderSet(L.fds[(size_t) fdrag], e.position); repaint(); return; } if (drag < 0) return; const float sens = e.mods.isShiftDown() ? 900.f : 220.f;
        setNorm(L.knobs[(size_t) drag].idx, dragStart - (float) e.getDistanceFromDragStartY() / sens + (float) e.getDistanceFromDragStartX() / (sens * 2.f)); repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { drag = -1; fdrag = -1; setMouseCursor(juce::MouseCursor::NormalCursor); repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { const int k = knobAt(e.position); if (k >= 0) { const int i = L.knobs[(size_t) k].idx; pedal.set(i, pedal.desc(i).def); repaint(); } }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { const int k = knobAt(e.position); if (k >= 0) { const int i = L.knobs[(size_t) k].idx; setNorm(i, norm(i) + w.deltaY * 0.25f); repaint(); } }
    void mouseMove(const juce::MouseEvent& e) override { setMouseCursor(knobAt(e.position) >= 0 || swAt(e.position) >= 0 || overCh(e.position) || faderAt(e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }

private:
    int panelW() const { return std::max(300, (int) (0.42f * (float) getHeight())); }
    int areaW() const { return fixedPanel() ? getWidth() - panelW() - 12 : getWidth(); }   // skin sem layout de knobs: a arte fica a esquerda e o painel de controles a direita
    bool fixedPanel() const { return !extra.empty() && L.knobs.empty() && L.sws.empty() && L.chs.empty() && L.fds.empty(); }
    float scale() const { return std::min(areaW() / L.w, getHeight() / L.h); }
    juce::Point<float> origin() const { const float s = scale(); return { (areaW() - L.w * s) / 2.f, (getHeight() - L.h * s) / 2.f }; }
    juce::Point<float> pt(float x, float y) const { const auto o = origin(); const float s = scale(); return { o.x + x * s, o.y + y * s }; }
    juce::AffineTransform toScreen() const { const float s = scale() * L.w / (float) skin.getWidth(); const auto o = origin(); return juce::AffineTransform::scale(s).translated(o.x, o.y); }
    int find(const juce::String& name) const {
        const auto n = normName(name); int best = -1;
        for (int i = 0; i < pedal.numParams(); ++i) { const auto pn = normName(pedal.desc(i).name); if (pn == n) return i; if (best < 0 && n.length() > 3 && pn.length() > 3 && (pn.contains(n) || n.contains(pn)) && !(n.contains("notch") != pn.contains("notch"))) best = i; }
        return best;
    }
    int findKind(const juce::String& name, pb::Kind k) const { const auto n = normName(name); for (int i = 0; i < pedal.numParams(); ++i) if (pedal.desc(i).kind == k && normName(pedal.desc(i).name) == n) return i; return -1; }
    int curSeg(const Ch& c) const { const int v = (int) std::lround(pedal.get(c.idx)); for (size_t i = 0; i < c.segVal.size(); ++i) if (c.segVal[i] == v) return (int) i; return c.sel; }
    float norm(int i) const { const auto& d = pedal.desc(i); return d.hi > d.lo ? juce::jlimit(0.f, 1.f, (pedal.get(i) - d.lo) / (d.hi - d.lo)) : 0.f; }
    void setNorm(int i, float n) { const auto& d = pedal.desc(i); pedal.set(i, d.lo + juce::jlimit(0.f, 1.f, n) * (d.hi - d.lo)); }
    bool swState(const Sw& s) const { return s.idx >= 0 ? pedal.get(s.idx) >= 0.5f : (s.isPower ? !pedal.bypass.load() : s.painted); }
    void toggle(const Sw& s) { if (s.idx >= 0) pedal.set(s.idx, pedal.get(s.idx) >= 0.5f ? 0.f : 1.f); else if (s.isPower) pedal.bypass.store(!pedal.bypass.load()); }
    juce::String valueText(int i) const { const auto& d = pedal.desc(i); const float v = pedal.get(i); if (d.kind == pb::Kind::Choice) { auto o = juce::StringArray::fromTokens(d.choices, "|", ""); return o[(int) v]; }
        if (std::strcmp(d.unit, "%") == 0 && d.hi == 100.f) return juce::String(v / 10.f, 1); return juce::String(v, 1) + (d.unit[0] ? juce::String(" ") + d.unit : juce::String()); }
    void timerCallback() override { if (pedal.version() != seen) { seen = pedal.version(); repaint(); for (auto& r : rows) r->refresh(); } }
    struct Row : public juce::Component {
        Row(pb::Pedal& p, int i) : pedal(p), idx(i) {
            const auto& d = p.desc(i); lab.setText(d.name, juce::dontSendNotification); lab.setColour(juce::Label::textColourId, juce::Colour(0xfff0e6d8)); lab.setFont(juce::FontOptions(14.f, juce::Font::bold)); addAndMakeVisible(lab);
            if (d.kind == pb::Kind::Continuous) { sl.setSliderStyle(juce::Slider::LinearHorizontal); sl.setTextBoxStyle(juce::Slider::TextBoxRight, false, 62, 22); sl.setNumDecimalPlacesToDisplay(1); sl.setRange(d.lo, d.hi); sl.onValueChange = [this] { pedal.set(idx, (float) sl.getValue()); }; addAndMakeVisible(sl); }
            else if (d.kind == pb::Kind::Toggle) { tg.onClick = [this] { pedal.set(idx, tg.getToggleState() ? 1.f : 0.f); }; addAndMakeVisible(tg); }
            else { auto o = juce::StringArray::fromTokens(d.choices, "|", ""); for (int k = 0; k < o.size(); ++k) cb.addItem(o[k], k + 1); cb.onChange = [this] { pedal.set(idx, (float) (cb.getSelectedId() - 1)); }; addAndMakeVisible(cb); }
            refresh();
        }
        void refresh() { const auto& d = pedal.desc(idx); const float v = pedal.get(idx); if (d.kind == pb::Kind::Continuous) { if (!sl.isMouseButtonDown()) sl.setValue(v, juce::dontSendNotification); } else if (d.kind == pb::Kind::Toggle) tg.setToggleState(v >= 0.5f, juce::dontSendNotification); else cb.setSelectedId((int) v + 1, juce::dontSendNotification); }
        void resized() override { auto r = getLocalBounds(); lab.setBounds(r.removeFromLeft(118)); sl.setBounds(r); tg.setBounds(r); cb.setBounds(r.reduced(0, 2)); }
        pb::Pedal& pedal; int idx; juce::Label lab; juce::Slider sl; juce::ToggleButton tg; juce::ComboBox cb;
    };
    struct Panel : public juce::Component { void paint(juce::Graphics& g) override { g.setColour(juce::Colour(0xf2101112)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 10.f); g.setColour(juce::Colour(0xffe8a24a)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 10.f, 1.5f); } } panel;
    std::vector<int> extra; std::vector<std::unique_ptr<Row>> rows; juce::TextButton more;
    pb::Pedal& pedal; juce::Image skin; Layout L; int drag = -1, fdrag = -1; float dragStart = 0; uint32_t seen = 0;
};

// Pedal de teste (so para a verificacao visual no Linux, onde nao da para carregar o plugin): cria um parametro por controle do layout.
class LayoutTestPedal : public pb::Pedal {
public:
    LayoutTestPedal(const Layout& L, std::string n) : nm(std::move(n)) {
        std::vector<pb::ParamDesc> d; auto add = [&](const juce::String& s, bool tog) { names.push_back(s.toStdString()); ids.push_back("t" + std::to_string(ids.size()));
            d.push_back({ ids.back().c_str(), names.back().c_str(), 0.f, tog ? 1.f : 100.f, tog ? 0.f : 50.f, tog ? pb::Kind::Toggle : pb::Kind::Continuous, "", tog ? "" : "%" }); };
        for (auto& k : L.knobs) add(k.name, false); for (auto& s : L.sws) if (normName(s.name) != "power") add(s.name, true);
        if (L.chs.empty()) { names.push_back("Channel"); ids.push_back("tch"); chs.push_back("Clean|Drive"); d.push_back({ ids.back().c_str(), names.back().c_str(), 0.f, 1.f, 0.f, pb::Kind::Choice, chs.back().c_str(), "" }); }
        for (auto& f : L.fds) add(f.name, false);
        for (auto& c : L.chs) { names.push_back(c.name.toStdString()); ids.push_back("t" + std::to_string(ids.size())); chs.push_back(c.labels.joinIntoString("|").toStdString()); d.push_back({ ids.back().c_str(), names.back().c_str(), 0.f, (float) (c.labels.size() - 1), (float) c.sel, pb::Kind::Choice, chs.back().c_str(), "" }); }
        define(std::move(d)); int i = 0; for (auto& k : L.knobs) { set(i, 50.f + 40.f * (float) std::sin(i * 1.7)); ++i; }
        for (size_t k = 0; k < L.fds.size(); ++k) set((int) (L.knobs.size() + L.sws.size() - (size_t) std::count_if(L.sws.begin(), L.sws.end(), [](const Sw& w) { return normName(w.name) == "power"; }) + k), 80.f);
        for (auto& c : L.chs) { set(numParams() - (int) L.chs.size() + (int) (&c - &L.chs[0]), (float) ((c.sel + 1) % c.labels.size())); }   // so verificacao visual: escolhe um segmento diferente do pintado
    }
    const char* name() const override { return nm.c_str(); } const char* id() const override { return "layouttest"; }
    void prepare(double, int) override {} void process(float*, float*, int) noexcept override {}
private:
    std::string nm; std::deque<std::string> names, ids, chs;
};
} // namespace pbskin
