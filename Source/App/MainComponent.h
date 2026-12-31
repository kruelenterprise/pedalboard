#pragma once
#include "SkinAmp.h"
#include "ProductVersions.h"
#include "I18n.h"
// PEDAL BOARD - janela "ED AUDIO ": pagina PEDALBOARD (cadeia de 6 slots, snapshots) e pagina EFFECTS LIBRARY.
// Abordagem (igual ao SUSTAIN): a imagem da interface e o fundo; o que muda (contagens, pedais nos slots, snapshots, CPU,
// botao de saida) e redesenhado por cima. Mostra so os efeitos que EXISTEM; o resto da biblioteca da arte original nao aparece.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Board/Board.h"
#include "Board/PluginHost.h"
#include "Board/State.h"
#include "Editor.h"
#if PB_BUILTIN_EFFECTS
#include "GatePanel.h"
#endif
#include "BrandLook.h"
#include "Pickers.h"
#if PB_BUILTIN_EFFECTS
#include "ProductPanels.h"
#endif
#include "HelpText.h"
#include <map>
#include <set>
#include "Board/Rig.h"
#include "BinaryData.h"

namespace pbui {
using R = juce::Rectangle<float>;
// Geometria medida nos pixels da arte BRONZE (1624 x 969): barra de navegacao, faixa INPUT | RECORDER | LEARN TONE | OUTPUT, lista, cadeia, snapshots.
inline constexpr float kSkinW = 1624.f, kSkinH = 969.f;
inline const R kNav[5] = { { 484, 30, 228, 56 }, { 739, 30, 228, 56 }, { 993, 30, 208, 56 }, { 1202, 30, 180, 56 }, { 1410, 30, 176, 56 } };   // PEDALBOARD, LIBRARY, PRESETS, SETLISTS, SETUP
inline constexpr float kArtRowY[14] = { 361, 404, 438, 471, 505, 538, 572, 606, 639, 673, 707, 741, 776, 812 };   // posicoes das linhas NA ARTE (de onde os icones sao copiados)
inline constexpr float kRowY[15] = { 361, 404, 435, 467, 498, 530, 561, 593, 624, 656, 687, 719, 750, 781, 812 };   // ALL + 14 categorias (linhas na tela, 30 px de altura)                                         // ALL + 13 categorias (centros das linhas)
inline const R kSlotRect[6] = { { 438, 394, 148, 196 }, { 620, 394, 148, 196 }, { 801, 394, 148, 196 }, { 981, 394, 148, 196 }, { 1162, 394, 148, 196 }, { 1344, 394, 148, 196 } };
inline const R kSnapRect[6] = { { 364, 814, 127, 63 }, { 512, 814, 124, 63 }, { 657, 814, 125, 63 }, { 801, 814, 121, 63 }, { 943, 814, 121, 63 }, { 1085, 814, 120, 63 } };
inline const R kAddBtn(738, 648, 362, 52), kGrid(330, 340, 1266, 395);
// faixa superior
inline const R kInKnob(66, 146, 92, 92), kOutKnob(1468, 146, 92, 92), kInMeter(170, 130, 30, 112), kOutMeter(1424, 130, 30, 112);
inline const R kRecPanel(222, 114, 522, 148), kRecDot(253, 128, 22, 22), kRecTime(310, 159, 150, 18), kRecWave(497, 163, 172, 59), kRecVol(680, 154, 50, 80), kRecBar(246, 232, 482, 18), kRecFolder(497, 163, 172, 59), kRecDownload(756, 190, 60, 58), kRecTrash(756, 128, 60, 58);
inline const R kRecBtn[5] = { { 243, 184, 44, 40 }, { 293, 184, 44, 40 }, { 343, 184, 44, 40 }, { 393, 184, 44, 40 }, { 443, 184, 44, 40 } };   // REC, PLAY, PAUSE, STOP, LOOP
inline const R kLtPanel(830, 116, 578, 146), kLtRequest(860, 152, 400, 30), kLtUpload(846, 191, 278, 50), kLtGo(1138, 192, 196, 46), kLtGear(1345, 193, 42, 42);
inline const R kInfoRect(1256, 802, 330, 100), kHintRect(640, 762, 900, 26);
inline const juce::Colour orange(0xffff9a1f), orangeDim(0xffb86a14), silver(0xffd9d6cf), panelBg(0xff07090a);
inline juce::Colour tint(pb::Category c) { return c == pb::Category::Dynamics ? juce::Colour(0xffe8902a) : (c == pb::Category::Distortion ? juce::Colour(0xffd0392b) : juce::Colour(0xff7a8088)); }
}
#include "Strip.h"
#include "Presets.h"
#ifndef PB_STORE
#define PB_STORE 0   // 1 = edicao da loja: efeitos travados ate a compra (Store/StoreClient.h). 0 = build local do dono, tudo liberado
#endif
#if PB_STORE
#include "Store/StoreClient.h"
#endif

// Balao de ajuda: os plugins embutidos escrevem em ingles; aqui o texto vira o idioma escolhido (PT/ES).
class PbTooltipWindow : public juce::TooltipWindow {
public:
    PbTooltipWindow(juce::Component* owner, int delayMs) : juce::TooltipWindow(owner, delayMs), host(owner) {}
protected:
    juce::String getTipFor(juce::Component& c) override {
        const auto t = juce::TooltipWindow::getTipFor(c);
        return &c == host ? t : i18n::trPlugin(t);   // o proprio app ja traduz com TR(); so os plugins passam por aqui
    }
private:
    juce::Component* host;
};

class MainComponent : public juce::AudioAppComponent, private juce::Timer, private juce::MidiInputCallback, private juce::ChangeListener, public juce::TooltipClient {
public:
    MainComponent() {
        i18n::set(i18n::fromCode(dataFile("language.txt").loadFileAsString().trim()));
        juce::LookAndFeel::setDefaultLookAndFeel(&brandLook);                              // menus, janelas e botoes com as cores da marca
        skinBoard = juce::ImageCache::getFromMemory(BinaryData::BronzeInterface_png, BinaryData::BronzeInterface_pngSize);
        skinLib = skinBoard;                                                                // a arte nova serve as duas paginas (faixa INPUT/RECORDER/LEARN TONE/OUTPUT em ambas)
        { skinBoard = skinBoard.createCopy(); skinLib = skinBoard; }   // a arte bronze traz os 6 slots vazios
        setSize(1336, 797); setWantsKeyboardFocus(false);
        search.setMultiLine(false); search.setReturnKeyStartsNewLine(false); search.setTextToShowWhenEmpty(TR("Buscar efeitos..."), pbui::dim); search.setFont(juce::FontOptions(17.f));
        search.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack); search.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); search.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        search.setColour(juce::TextEditor::textColourId, pbui::text); search.setColour(juce::TextEditor::highlightColourId, pbui::accent.withAlpha(0.4f)); search.setIndents(0, 6);
        search.onTextChange = [this] { libScrollY = 0.f; repaint(); }; addChildComponent(search);
        tooltip = std::make_unique<PbTooltipWindow>(this, 600); tooltip->setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff15171a)); tooltip->setColour(juce::TooltipWindow::textColourId, juce::Colour(0xfff3ece0)); tooltip->setColour(juce::TooltipWindow::outlineColourId, juce::Colour(0xffc98a3c));
        loadIcons(); external.loadAll();                                                    // efeitos adicionados antes (VST3/AU) voltam para a biblioteca
        startEdAudioDiscovery();                                                            // produtos ED AUDIO instalados pelo .pkg da loja entram sozinhos, na categoria certa
        loadAppState(dataFile("pedalboard-state.xml"));
        auto saved = juce::parseXML(dataFile("pedalboard-audio.xml")); setAudioChannels(2, 2, saved.get());
        if (!saved) {   // primeira vez: prefere a interface de audio da guitarra (UMC / USB Audio) em vez do microfone do Mac
            auto s = deviceManager.getAudioDeviceSetup(); s.bufferSize = 64;
            if (auto* type = deviceManager.getCurrentDeviceTypeObject()) {
                auto pick = [](const juce::StringArray& names) { for (auto& n : names) if (n.containsIgnoreCase("UMC") || n.containsIgnoreCase("USB Audio") || n.containsIgnoreCase("Scarlett") || n.containsIgnoreCase("Focusrite")) return n; return juce::String(); };
                const auto in = pick(type->getDeviceNames(true)), out = pick(type->getDeviceNames(false));
                if (in.isNotEmpty()) { s.inputDeviceName = in; s.useDefaultInputChannels = true; }
                if (out.isNotEmpty()) { s.outputDeviceName = out; s.useDefaultOutputChannels = true; }
            }
            deviceManager.setAudioDeviceSetup(s, true);
        }
        deviceManager.addMidiInputDeviceCallback({}, this);
        for (auto& dev : juce::MidiInput::getAvailableDevices()) deviceManager.setMidiInputDeviceEnabled(dev.identifier, true);
        deviceManager.addChangeListener(this);      // qualquer mudanca de dispositivo/canal e salva na hora
        board.prepareRecorder(dataFile("recorder").getFullPathName());           // takes do gravador da cadeia (DRY/WET); persistem fora do app
        pbui::Strip::Hooks h; h.flash = [this](const juce::String& t, int ms) { flash(t, ms); }; h.repaint = [this] { repaint(); }; h.dialogParent = [this]() -> juce::Component* { return this; };
        h.cover = [this](juce::Graphics& g, pbui::R r) { cover(g, r); };
        h.openOverlay = [this](std::unique_ptr<juce::Component> c, pbui::R b) { closeEditor(); editor = std::move(c); editorBounds = b; addAndMakeVisible(*editor); resized(); search.setVisible(false); if (editor) editor->toFront(true); };
        h.closeOverlay = [this] { juce::MessageManager::callAsync([this] { closeEditor(); }); };
        h.pickFile = [this](pbui::FilePicker::Options o, std::function<void(juce::File)> cb) { pickFileOverlay(std::move(o), std::move(cb)); };
        h.chainReplaced = [this] { closeEditor(); currentSnap = -1; baseState.clear(); pendingSnapState.clear(); };   // snapshot aceso e desligado (nao alterado) para nao ser sobrescrito pelo auto-salvar
        strip = std::make_unique<pbui::Strip>(board, dataFile("x").getParentDirectory(), h); addAndMakeVisible(strip->request);
        loadTimbre(); resized(); startTimerHz(30);
#if PB_STORE
        store = std::make_unique<pbstore::Client>(juce::JUCEApplication::getInstance() ? juce::JUCEApplication::getInstance()->getApplicationVersion() : juce::String("0"));
        store->onChange = [this] { syncStoreProducts(); showStoreNews(); enforceLocks(); if (setup) setup->refreshAccount(); if (auto* sp = dynamic_cast<StorePanel*>(editor.get())) sp->refresh(); repaint(); };
#endif
    }
    ~MainComponent() override {
        discover.reset(); stopTimer(); board.recStop(); juce::LookAndFeel::setDefaultLookAndFeel(nullptr); deviceManager.removeChangeListener(this); deviceManager.removeMidiInputDeviceCallback({}, this);
        savePrefs();
        shutdownAudio();
    }

    // ---------------------------------------------------------------- audio
    void prepareToPlay(int blockSize, double sr) override {
        const int mx = std::max(blockSize, 1024); external.setConfig(sr, mx); board.prepare(sr, mx);
        if (auto* dev = deviceManager.getCurrentAudioDevice()) nIn.store(std::max(1, dev->getActiveInputChannels().countNumberOfSetBits()));
        l.assign((size_t) mx, 0.f); r.assign((size_t) mx, 0.f);
    }
    void releaseResources() override {}
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& info) override {
        auto* buf = info.buffer; const int n = info.numSamples, nch = buf->getNumChannels();
        if (nch <= 0 || n <= 0) return;
        if ((size_t) n > l.size()) { buf->clear(info.startSample, n); return; }   // bloco maior que o previsto: silencio em vez de alocar
        const int inCh = std::clamp(inputChannel.load(), 0, std::max(0, std::min(nch, nIn.load()) - 1));   // so canais de ENTRADA ativos
        const float* in = buf->getReadPointer(inCh, info.startSample);
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = in[i];
        board.process(l.data(), r.data(), n);
        for (int c = 0; c < nch; ++c) { float* o = buf->getWritePointer(c, info.startSample); const float* src = (c == 1) ? r.data() : l.data(); for (int i = 0; i < n; ++i) o[i] = src[i]; }
    }
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override { if (m.isController()) board.midiCC(m.getControllerNumber(), m.getControllerValue()); }

    // TIMBRE (a cadeia de efeitos com todos os ajustes): so e gravado quando o usuario escolhe SALVAR ao fechar; volta sozinho ao abrir.
    juce::String timbreNow() const { return pb::saveState(board)->toString(); }
    bool hasPedals() const { for (int i = 0; i < pb::Board::kSlots; ++i) if (board.pedal(i)) return true; return false; }
    bool hasExternalPedal() const { for (int i = 0; i < pb::Board::kSlots; ++i) if (const auto* p = board.pedal(i)) if (const auto* f = pb::findEffect(p->id())) if (f->external) return true; return false; }
    bool timbreChanged() const { return hasPedals() ? timbreNow() != timbreSaved : timbreSaved.isNotEmpty(); }
    bool saveTimbre() {
        const auto f = dataFile("pedalboard-timbre.xml");
        if (!hasPedals()) { f.deleteFile(); timbreSaved = {}; return true; }
        const auto t = timbreNow(); auto x = juce::parseXML(t); if (!x || !x->writeTo(f)) return false; timbreSaved = t; return true;
    }
    void loadTimbre() {
        auto x = juce::parseXML(dataFile("pedalboard-timbre.xml")); if (!x) return;
        closeEditor(); if (pb::loadState(board, *x)) timbreSaved = timbreNow();
    }
    // Chamado ao fechar o app: pergunta se salva o timbre. done(true) = pode fechar.
    void confirmQuit(std::function<void(bool)> done) {
        savePrefs();
        if (!timbreChanged() && !hasExternalPedal()) { done(true); return; }   // plugin externo: o estado interno dele pode mudar sem o app perceber; entao pergunta sempre
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle(TR("Salvar o timbre?"))
            .withMessage(TR("Voce alterou a cadeia de efeitos. Se nao salvar, o timbre atual sera perdido.")).withButton(TR("Salvar e sair")).withButton(TR("Sair sem salvar")).withButton("Cancelar").withAssociatedComponent(this),
            [this, done](int r) { if (r == 1) { if (saveTimbre()) done(true); else { flash(TR("NAO FOI POSSIVEL SALVAR")); done(false); } } else done(r == 2); });
    }
    juce::String timbreSaved; int snapTick = 0;

    // Preferencias: dispositivos de audio, canal, ganho de entrada, cadeia e snapshots. Salva sozinho (a cada 10 s, ao mudar o
    // dispositivo e ao sair) e no botao SALVAR PREFERENCIAS do SETUP. Nao precisa configurar de novo na proxima vez.
    bool savePrefs() {
        const bool a = saveAppState(dataFile("pedalboard-state.xml"));
        bool b = true; if (auto xml = deviceManager.createStateXml()) b = xml->writeTo(dataFile("pedalboard-audio.xml"));
        return a && b;
    }
    // ---------------------------------------------------------------- estado (cadeia atual + snapshots + canal de entrada)
    bool saveAppState(const juce::File& f) const {
        juce::XmlElement x("PEDALBOARD_APP"); x.setAttribute("canalEntrada", inputChannel.load()); x.setAttribute("slotsUi", nSlotsUi); x.setAttribute("snapAtual", currentSnap); x.setAttribute("recSaidaDb", (double) board.recOutDb.load()); x.setAttribute("recModo", board.playMode.load());
        x.addChildElement(pb::saveState(board).release());
        for (int i = 0; i < 6; ++i) if (snaps[(size_t) i].isNotEmpty()) { auto* e = x.createNewChildElement("SNAP"); e->setAttribute("n", i); e->setAttribute("estado", snaps[(size_t) i]); }
        return x.writeTo(f);
    }
    bool loadAppState(const juce::File& f) {
        auto x = juce::parseXML(f); if (!x || !x->hasTagName("PEDALBOARD_APP")) return false;
        nSlotsUi = juce::jlimit(6, pb::Board::kSlots, x->getIntAttribute("slotsUi", 6)); loadedOnce = true; inputChannel.store(juce::jlimit(0, 1, x->getIntAttribute("canalEntrada", 1))); currentSnap = juce::jlimit(-1, 5, x->getIntAttribute("snapAtual", -1)); board.recOutDb.store((float) juce::jlimit(-60.0, 12.0, x->getDoubleAttribute("recSaidaDb", 0.0))); board.playMode.store(x->getIntAttribute("recModo", (int) pb::Board::PlayMode::WetAsRecorded) == 0 ? 0 : 1);
        if (auto* st = x->getChildByName("PEDALBOARD_STATE")) {   // a cadeia NAO volta sozinha: o pedal board abre vazio e o usuario chama um snapshot; so os ganhos voltam
            board.inGainDb.store((float) juce::jlimit(-24.0, 24.0, st->getDoubleAttribute("entradaDb", 0.0))); board.outGainDb.store((float) juce::jlimit(-24.0, 24.0, st->getDoubleAttribute("saidaDb", 0.0))); }
        for (auto* e : x->getChildWithTagNameIterator("SNAP")) { const int n = e->getIntAttribute("n", -1); if (n >= 0 && n < 6) snaps[(size_t) n] = e->getStringAttribute("estado"); }
        return true;
    }
    // snapshot = estado da cadeia inteira naquele momento
    void storeSnap(int i) { snaps[(size_t) i] = pb::saveState(board)->toString(); currentSnap = i; flash(TR("SNAPSHOT ") + juce::String(i + 1) + TR(" GRAVADO")); }
    // Snapshot = chave LIGA/DESLIGA. Vazio: clique grava (e fica ligado). Gravado: clique LIGA (chama a configuracao; os outros apagam);
    // clique no ligado DESLIGA: se a cadeia nao foi mexida, volta ao que estava antes de ligar; se foi mexida, mantem como esta.
    void snapClick(int i, bool overwrite) {
        if (overwrite || snaps[(size_t) i].isEmpty()) { storeSnap(i); baseState.clear(); return; }
        if (i == currentSnap) {
            const auto now = pb::saveState(board)->toString(); currentSnap = -1;
            if (baseState.isNotEmpty() && now == snaps[(size_t) i]) { auto x = juce::parseXML(baseState); closeEditor(); if (x) pb::loadState(board, *x); flash(TR("SNAPSHOT ") + juce::String(i + 1) + TR(" DESLIGADO: voltou ao que estava antes")); }
            else flash(TR("SNAPSHOT ") + juce::String(i + 1) + TR(" DESLIGADO (a cadeia foi alterada: mantida como esta)"));
            baseState.clear(); return; }
        if (currentSnap < 0) baseState = pb::saveState(board)->toString();       // guarda o que estava antes de ligar o primeiro
        recallSnap(i);
    }
    juce::String baseState, pendingSnapState;
    // AUTO-SALVAR: enquanto um snapshot esta LIGADO, qualquer mudanca na cadeia (parametros de qualquer efeito, ordem, liga/desliga) e gravada nele
    // sozinha, depois de ficar estavel por ~0,5 s. Vale para todos os efeitos (le o estado da cadeia inteira). Devolve true se gravou.
    bool autoUpdateSnap() {
        if (currentSnap < 0 || currentSnap > 5 || snaps[(size_t) currentSnap].isEmpty()) { pendingSnapState.clear(); return false; }
        const auto now = timbreNow();
        if (now == snaps[(size_t) currentSnap]) { pendingSnapState.clear(); return false; }
        if (now != pendingSnapState) { pendingSnapState = now; return false; }   // ainda mudando: espera estabilizar
        snaps[(size_t) currentSnap] = now; pendingSnapState.clear(); savePrefs();
        flash(TR("SNAPSHOT ") + juce::String(currentSnap + 1) + TR(" SALVO AUTOMATICAMENTE")); return true;
    }
    void recallSnap(int i) {
        auto x = juce::parseXML(snaps[(size_t) i]); closeEditor();
        if (x && pb::loadState(board, *x)) { currentSnap = i; flash(TR("SNAPSHOT ") + juce::String(i + 1)); } else flash(TR("SNAPSHOT ") + juce::String(i + 1) + TR(": ESTADO INVALIDO"));
    }

    // ---------------------------------------------------------------- desenho
    void paint(juce::Graphics& g) override {
        g.fillAll(pbui::ink); g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::white); g.setOpacity(1.f);
        g.drawImage(page == 0 ? skinBoard : skinLib, skinBounds);
        juce::Graphics::ScopedSaveState st(g); g.addTransform(skinTransform());
        paintNav(g); paintLeftList(g); if (strip) strip->paint(g); paintBakedLabels(g);
        for (int i : { 3 }) { g.setColour(juce::Colours::black.withAlpha(0.55f)); g.fillRoundedRectangle(pbui::kNav[i], 14.f); }   // SETLISTS: ainda nao existe (PRESETS ja existe)
        if (page == 0) paintBoardPage(g); else paintLibraryPage(g);
        if (statusUntil > juce::Time::getMillisecondCounter()) {   // aviso discreto: etiqueta escura com borda (some sozinha)
            const float w = std::min(1200.f, 46.f + 11.f * (float) status.length()); const bool top = page == 0; const float cx = top ? 963.f : 963.f, y = top ? 296.f : 296.f, x = cx - w * 0.5f;
            g.setColour(juce::Colour(0xf0121416)); g.fillRoundedRectangle(x, y, w, 36.f, 8.f); g.setColour(pbui::orange.withAlpha(.85f)); g.drawRoundedRectangle(x + .5f, y + .5f, w - 1.f, 35.f, 8.f, 1.6f);
            g.setColour(juce::Colour(0xfff3ece0)); g.setFont(juce::FontOptions(16.f)); g.drawText(status, juce::Rectangle<float>(x, y, w, 36.f), juce::Justification::centred); }
    }
    // Botoes da barra superior redesenhados em vetor (a arte original os traz borrados): contorno nitido, laranja solido no ativo.
    void paintNav(juce::Graphics& g) {
        static const char* names[5] = { "PEDALBOARD", "EFFECTS LIBRARY", "PRESETS", "SETLISTS", "SETUP" };
        for (int i = 0; i < 5; ++i) cover(g, pbui::kNav[i].expanded(8.f, 6.f));
        for (int i = 0; i < 5; ++i) {
            const auto r = pbui::kNav[i]; const bool act = (i == 0 && page == 0 && !presetsOpen()) || (i == 1 && page == 1) || (i == 2 && presetsOpen()), dis = i == 3;
            g.setColour(act ? juce::Colour(0xff1c1308) : juce::Colour(0xff0f1112)); g.fillRoundedRectangle(r, 14.f);
            g.setColour(act ? pbui::orange : juce::Colour(0xff3c4044)); g.drawRoundedRectangle(r.reduced(1.2f), 12.f, act ? 2.6f : 1.5f);
            const auto col = act ? pbui::orange : (dis ? pbui::dim : pbui::text); g.setColour(col); const float cx = r.getX() + 40.f, cy = r.getCentreY(); const float t = 2.4f;
            switch (i) {
                case 0: for (int k = 0; k < 3; ++k) g.drawRoundedRectangle(cx - 25.f + (float) k * 17.f, cy - 10.f, 14.f, 20.f, 3.f, t - .6f); break;
                case 1: for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) g.drawRoundedRectangle(cx - 16.f + (float) a * 18.f, cy - 16.f + (float) b * 18.f, 14.f, 14.f, 3.f, t - .4f); break;
                case 2: { juce::Path f; f.startNewSubPath(cx - 20.f, cy - 12.f); f.lineTo(cx - 6.f, cy - 12.f); f.lineTo(cx, cy - 6.f); f.lineTo(cx + 20.f, cy - 6.f); f.lineTo(cx + 20.f, cy + 14.f); f.lineTo(cx - 20.f, cy + 14.f); f.closeSubPath(); g.strokePath(f, juce::PathStrokeType(t, juce::PathStrokeType::curved)); break; }
                case 3: for (int k = 0; k < 3; ++k) { g.fillEllipse(cx - 20.f, cy - 14.f + (float) k * 14.f - 2.f, 4.f, 4.f); g.drawLine(cx - 10.f, cy - 14.f + (float) k * 14.f, cx + 20.f, cy - 14.f + (float) k * 14.f, t - .6f); } break;
                default: { g.drawEllipse(cx - 9.f, cy - 9.f, 18.f, 18.f, t); g.drawEllipse(cx - 3.5f, cy - 3.5f, 7.f, 7.f, t - .6f); for (int k = 0; k < 8; ++k) { const float a = (float) k * juce::MathConstants<float>::pi / 4.f; g.drawLine(cx + std::cos(a) * 11.f, cy + std::sin(a) * 11.f, cx + std::cos(a) * 17.f, cy + std::sin(a) * 17.f, 4.f); } } }
            g.setColour(col); g.setFont(juce::FontOptions(20.f).withKerningFactor(0.04f)); g.drawFittedText(names[i], juce::Rectangle<float>(r.getX() + 72.f, r.getY(), r.getWidth() - 84.f, r.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
    }
    void paintOverChildren(juce::Graphics& g) override {
        if (dragSlot >= 0 && dragging && board.pedal(dragSlot)) {   // pedal sendo arrastado
            juce::Graphics::ScopedSaveState st(g); g.addTransform(skinTransform());
            const auto pos = toSkin(dragPos); const auto* e = pb::findEffect(board.pedal(dragSlot)->id());
            if (e) { g.setOpacity(0.85f); drawCard(g, { pos.x - 65.f, pos.y - 101.f, 130.f, 202.f }, *e, !board.pedal(dragSlot)->bypass.load()); }
        }
    }
    void resized() override {
        const float scale = std::min(getWidth() / pbui::kSkinW, getHeight() / pbui::kSkinH);
        skinBounds = { (getWidth() - pbui::kSkinW * scale) / 2, (getHeight() - pbui::kSkinH * scale) / 2, pbui::kSkinW * scale, pbui::kSkinH * scale };
        search.setBounds(map({ 350, 351, 1228, 30 })); search.setVisible(page == 1 && !editor && !setup);
        if (strip) { strip->request.setBounds(map(pbui::kLtRequest)); strip->request.setFont(juce::FontOptions(14.f * scale)); strip->request.setVisible(!editor && !setup); }
        if (editor) editor->setBounds(map(editorBounds));
        if (setup) setup->setBounds(map({ 330, 284, 1266, 630 }));
    }
    static juce::String effectHelp(const juce::String& n) {
        if (n == "SUSTAIN") return TR("compressor valvulado + motor de sustain infinito (nota longa sem loop). Ponha ANTES da distorcao para prolongar a nota; cuidado com o ruido amplificado.");
        if (n == "PRECISION GATE") return TR("noise gate de precisao (3 modos, histerese, hold, lookahead, sidechain) com buffer valvulado. Ponha DEPOIS da distorcao para limpar o chiado sem cortar o ataque.");
        if (n == "MORPH-EQ") return TR("equalizador criativo: 6 bandas de ate +-36 dB e Q 0,1 a 25 (com dinamica, saturacao e modulacao), filtros 12/24/48 dB com resonance, formant shift, tilt e saturacao valvulada.");
        if (n == "VALORIA") return TR("pedal de distorcao valvulada com varios modos (5 tipos), gate, boost e EQ.");
        return TR("efeito externo (plugin VST3/AU) carregado por voce.");
    }
    juce::String getTooltip() override {
        const auto p = toSkin(lastMouse);
        if (pbui::kNav[2].contains(p) || pbui::kNav[3].contains(p)) return TR("Em breve");
        if (pbui::kNav[4].contains(p)) return TR("Audio, MIDI e entrada da guitarra");
        if (!editor && !setup && strip) { const auto t = strip->tooltip(p); if (t.isNotEmpty()) return t; }
        if (!editor && !setup && helpRect().contains(p)) return TR("AJUDA: como usar o PEDAL BOARD, passo a passo.");
        if (!editor && !setup && page == 0 && kInfoRect().contains(p)) return TR("Estado do \xc3\xa1udio: taxa, uso de CPU, dispositivos de entrada/sa\xc3\xad" "da e lat\xc3\xaancia (mude em SETUP).");
        if (page == 0) {
            for (int i = 0; i < visibleSlots(); ++i) if (slotHit(i, p)) return board.pedal(i) ? (switchZone(i).contains(p) ? juce::String(TR("Pedal de pe: liga/desliga o efeito (")) + board.pedal(i)->name() + ")" : juce::String(board.pedal(i)->name()) + ": " + effectHelp(board.pedal(i)->name()) + TR("\nClique: abrir o painel | arraste: mudar de lugar | x: remover | botao direito: menu")) : juce::String(TR("Slot vazio: clique para escolher um efeito"));
            for (int i = 0; i < 6; ++i) if (pbui::kSnapRect[i].contains(p)) return snaps[(size_t) i].isEmpty() ? TR("Snapshot vazio: clique para gravar a cadeia atual aqui") : TR("Clique: chama este snapshot | Ctrl/botao direito: regrava com a cadeia atual");
            if (visibleSlots() > 6 && miniRect().contains(p)) return TR("Mini-barra da cadeia: clique ou arraste para ir at\xc3\xa9 um pedal. Aceso = ligado.");
            if (visibleSlots() > 6 && stripView().contains(p)) return TR("Role com a roda, o trackpad ou arrastando o fundo para ver os outros pedais.");
            if (addBtnRect().contains(p)) return TR("ADD PEDAL: abre mais um slot na cadeia (ate 12)");
            if (visibleSlots() > 6 && removeBtnRect().contains(p)) return TR("REMOVE SLOT: tira o ultimo slot (precisa estar vazio). Para apagar um efeito, use o x no canto dele ou o botao direito");
        }
        if (page != 0) { const auto infos = visibleEffects(); for (size_t k = 0; k < infos.size(); ++k) if (cardHit((int) k, toSkin(lastMouse))) return juce::String(infos[k]->name) + ": " + effectHelp(infos[k]->name) + TR("\nClique para colocar na cadeia."); }
        return {};
    }

    // ---------------------------------------------------------------- mouse
    void mouseMove(const juce::MouseEvent& e) override { lastMouse = e.getPosition(); }
    void mouseDown(const juce::MouseEvent& e) override {
        lastMouse = e.getPosition(); dragSlot = -1; dragging = false; if (editor || setup) return;
        const auto p = toSkin(e.getPosition());
        if (strip && strip->down(p, e)) return;
        if (page == 0) {
            for (int i = 0; i < visibleSlots(); ++i) if (slotHit(i, p) && board.pedal(i)) {
                if (e.mods.isPopupMenu()) { slotMenu(i); return; }                                   // botao direito / Ctrl+clique: menu (o aviso de menu so e confiavel no mouseDown)
                dragSlot = i; dragStart = e.getPosition(); return; }
            if (visibleSlots() > 6) {   // esteira: mini-barra (clique/arraste) e arrastar o fundo para rolar (mouse ou toque)
                if (miniRect().contains(p)) { miniDrag = true; miniScroll(p); return; }
                if (stripView().contains(p)) { panning = true; panMoved = false; panStart = p; panStartScroll = scrollX; }
            }
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        lastMouse = e.getPosition();
        if (strip && strip->drag(e, toSkin(e.getPosition()))) { repaint(); return; }
        if (miniDrag) { miniScroll(toSkin(e.getPosition())); return; }
        if (panning) { const float dx = toSkin(e.getPosition()).x - panStart.x; if (std::abs(dx) > 6.f) panMoved = true; if (panMoved) { scrollX = panStartScroll - dx; clampScroll(); repaint(); } return; }
        if (dragSlot >= 0) { dragPos = e.getPosition(); if (!dragging && e.getPosition().getDistanceFrom(dragStart) > 8) dragging = true; if (dragging) repaint(); }
    }
    void mouseUp(const juce::MouseEvent& e) override {
        const auto p = toSkin(e.getPosition()); lastMouse = e.getPosition();
        if (editor || setup) return;
        if (strip && strip->up(p, e)) { repaint(); return; }
        if (miniDrag) { miniDrag = false; return; }
        if (panning) { const bool moved = panMoved; panning = false; panMoved = false; if (moved) { repaint(); return; } }
        if (dragSlot >= 0) { const int from = dragSlot; const bool wasDrag = dragging; dragSlot = -1; dragging = false; repaint();
            if (wasDrag) { for (int i = 0; i < visibleSlots(); ++i) if (slotHit(i, p) && i != from) { if (swapAllowed(from, i)) board.swapSlots(from, i); return; } return; }
            if (closeCross(from).contains(p)) { removeSlot(from); return; }                           // x no canto do pedal: remover
            if (switchZone(from).contains(p)) toggleBypass(from); else openEditor(from);        // so o pedal de pe liga/desliga; o resto abre o painel
            return; }
        if (helpRect().contains(p)) { openHelp(); return; }
        for (int i = 0; i < 5; ++i) if (pbui::kNav[i].contains(p)) { navClick(i); return; }
        if (hitRowIndex(p) >= -1 && hitRowIndex(p) != -2) { setCategory(hitRowIndex(p)); return; }
        if (page == 0) {
            for (int i = 0; i < visibleSlots(); ++i) { if (!slotHit(i, p)) continue;
                if (!board.pedal(i)) { pendingSlot = i; category = -1; page = 1; flash(TR("ESCOLHA UM EFEITO PARA O SLOT ") + juce::String(i + 1)); pageChanged(); } return; }
            for (int i = 0; i < 6; ++i) if (pbui::kSnapRect[i].contains(p)) { snapClick(i, e.mods.isPopupMenu() || e.mods.isCommandDown() || e.mods.isCtrlDown()); repaint(); return; }
            if (visibleSlots() > 6 && removeBtnRect().contains(p)) { addPedalSlot(true); return; }
            if (addBtnRect().contains(p)) { addPedalSlot(e.mods.isPopupMenu() || e.mods.isCommandDown() || e.mods.isCtrlDown()); return; }
        } else {
            const auto infos = visibleEffects();
            for (size_t k = 0; k < infos.size(); ++k) if (cardHit((int) k, p)) {
                if (e.mods.isPopupMenu()) { if (infos[k]->external && !isStoreCard(infos[k]->id)) externalMenu(infos[k]->id, infos[k]->name); return; }
                if (locked(infos[k]->id)) { openStore(infos[k]->id); return; }   // travado: abre a compra (o mais direto possivel)
                if (isStoreCard(infos[k]->id)) { openStoreCard(infos[k]->id); return; }
                addEffect(*infos[k]); return; }
            if (cardHit((int) infos.size(), p)) startAddExternal();
        }
    }
    // roda do mouse e trackpad (2 dedos) rolam a esteira de lado
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (page == 0 && !editor && !setup && visibleSlots() > 6 && pbui::R(330.f, 340.f, 1266.f, 395.f).contains(toSkin(e.getPosition()))) {
            const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? -w.deltaX : -w.deltaY; scrollX += d * (w.isReversed ? -900.f : 900.f); clampScroll(); repaint(); return; }
        if (page == 1 && !editor && !setup && libView().contains(toSkin(e.getPosition()))) { libScrollY -= (std::abs(w.deltaY) > 0.f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.f : 1.f) * 600.f; clampLib(); repaint(); return; }
        juce::Component::mouseWheelMove(e, w);
    }
    void mouseDoubleClick(const juce::MouseEvent&) override {}
    // autoteste: coloca 2 efeitos, muda um parametro, salva o timbre; devolve a assinatura da cadeia
    juce::String timbreSelfTestSave() { int n = 0; for (auto& e : pb::effects()) { if (n >= 2) break; board.insertFirstFree(e.make()); ++n; } if (auto* p = board.pedal(0)) p->set(0, p->get(0) * 0.5f + 0.1f); const bool changed = timbreChanged(); const bool ok = saveTimbre(); return juce::String(changed && ok ? "OK " : TR("FALHOU ")) + juce::String(timbreNow().hashCode64()); }
    juce::String snapSelfTest() { int n = 0; for (auto& e : pb::effects()) { if (n >= 2) break; board.insertFirstFree(e.make()); ++n; }
        snapClick(0, false); const auto a = snaps[0]; if (auto* p = board.pedal(0)) p->set(0, p->get(0) * 0.5f + 0.2f);
        const bool t1 = autoUpdateSnap(); const bool t2 = autoUpdateSnap(); const bool t3 = autoUpdateSnap();   // 1o: espera; 2o: grava; 3o: nada a gravar
        const bool changed = snaps[0] != a; snapClick(0, false);   // desliga: cadeia alterada -> mantida como esta
        return juce::String(!t1 && t2 && !t3 && changed ? "OK" : TR("FALHOU")) + " t1=" + juce::String((int) t1) + " t2=" + juce::String((int) t2) + " t3=" + juce::String((int) t3); }
    juce::String timbreSelfTestLoad() { return juce::String(hasPedals() && !timbreChanged() ? "OK " : TR("FALHOU ")) + juce::String(timbreNow().hashCode64()); }
    void slotsForTest(int n, int fill) { nSlotsUi = n; int k = 0; for (auto& e : pb::effects()) { if (k >= fill) break; board.insert(k == 0 ? 0 : (k == 1 ? n - 1 : 3), e.make()); ++k; } }
    void insertForTest(const juce::String& id, int slot) { if (auto* e = pb::findEffect(id)) board.insert(slot, e->make()); }
    void openEditorForTest(int slot) { openEditor(slot); }
    void skinTest(const juce::String& slug) { skinEditorForTest(slug); }
    void pickerForTest(const juce::File& dir) { pbui::FilePicker::Options o; o.title = TR("Escolha a m\xc3\xbasica ou \xc3\xa1udio de refer\xc3\xaancia"); o.patterns = "*.mp3;*.wav;*.flac;*.aif;*.aiff;*.aifc;*.ogg"; o.start = dir; pickFileOverlay(o, nullptr); }
    void downloadForTest() { if (strip) strip->testDownload(); }
    void takesForTest(const std::vector<juce::File>& wavs, bool ask) { if (!strip) return; for (auto& f : wavs) strip->testImport(f); strip->testOpenTakes(ask); }
    void openGateForTest() { if (auto* nf = dynamic_cast<NativeFrame*>(editor.get())) nf->showGate(); }
    void referenceForTest(const juce::File& f) { if (strip) { strip->setReferenceSync(f); } }
    void fakeStoreCardsForTest() {   // so verificacao visual (--fakestore): um cartao "store:<slug>" por skin embutida, como a loja entrega (nome em maiusculas, subtitulo ED AUDIO STORE)
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
            const juce::String orig = BinaryData::getNamedResourceOriginalFilename(BinaryData::namedResourceList[i]); if (!orig.startsWith("ed-audio-") || !orig.endsWith(".png")) continue;
            const auto slug = orig.upToLastOccurrenceOf(".", false, false); const int n = slug.substring(9, 12).getIntValue();
            pb::EffectInfo e; e.id = "store:" + slug.toStdString(); e.name = slug.toUpperCase().toStdString(); e.subtitle = "ED AUDIO STORE";
            e.category = (n >= 56 && n <= 75) ? pb::Category::Cabinets : (n >= 76 && n <= 89) ? pb::Category::Speakers : pb::Category::Amplifiers; e.make = [] { return std::unique_ptr<pb::Pedal>(); };
            pb::Registry::get().addExternal(std::move(e));
        }
    }
    void showPageForTest(int p, int cat) { page = p; category = cat; pageChanged(); }

private:
    // ---- geometria
    juce::AffineTransform skinTransform() const { const float s = skinBounds.getWidth() / pbui::kSkinW; return juce::AffineTransform::scale(s).translated(skinBounds.getX(), skinBounds.getY()); }
    juce::Point<float> toSkin(juce::Point<int> p) const { const float s = skinBounds.getWidth() / pbui::kSkinW; return { ((float) p.x - skinBounds.getX()) / s, ((float) p.y - skinBounds.getY()) / s }; }
    juce::Rectangle<int> map(pbui::R r) const { const float s = skinBounds.getWidth() / pbui::kSkinW; return juce::Rectangle<float>(skinBounds.getX() + r.getX() * s, skinBounds.getY() + r.getY() * s, r.getWidth() * s, r.getHeight() * s).toNearestInt(); }
    // cor media das bordas de um retangulo da imagem (para "apagar" o que estava desenhado)
    juce::Colour sample(const juce::Image& im, pbui::R r) const {
        auto px = [&](float x, float y) { return im.getPixelAt(juce::jlimit(0, im.getWidth() - 1, (int) x), juce::jlimit(0, im.getHeight() - 1, (int) y)); };
        const auto a = px(r.getX() - 3, r.getCentreY()), b = px(r.getRight() + 3, r.getCentreY()), c = px(r.getCentreX(), r.getY() - 3), d = px(r.getCentreX(), r.getBottom() + 3);
        return juce::Colour((juce::uint8) ((a.getRed() + b.getRed() + c.getRed() + d.getRed()) / 4), (juce::uint8) ((a.getGreen() + b.getGreen() + c.getGreen() + d.getGreen()) / 4), (juce::uint8) ((a.getBlue() + b.getBlue() + c.getBlue() + d.getBlue()) / 4));
    }
    void cover(juce::Graphics& g, pbui::R r) { g.setColour(sample(page == 0 ? skinBoard : skinLib, r)); g.fillRect(r); }
    // Igual a cover(), mas em degrade horizontal (para as barras de bronze escovado, que vao do claro ao escuro)
    void coverH(juce::Graphics& g, pbui::R r) {
        const auto& im = page == 0 ? skinBoard : skinLib; auto px = [&](float x, float y) { return im.getPixelAt(juce::jlimit(0, im.getWidth() - 1, (int) x), juce::jlimit(0, im.getHeight() - 1, (int) y)); };
        g.setGradientFill(juce::ColourGradient(px(r.getX() - 4, r.getCentreY()), r.getX(), 0.f, px(r.getRight() + 4, r.getCentreY()), r.getRight(), 0.f, false)); g.fillRect(r); }
    static constexpr juce::uint32 kLeather = 0xff181614;   // fundo escuro do painel da cadeia na arte bronze
    // lista da esquerda em ordem alfabetica: linha 1..14 -> categoria (enum). Nomes mostrados: AMPLIFIERS, CABINETS & IR, DELAY, DISTORTION, DYNAMICS, EQUALIZERS, FILTERS, MODULATION, PITCH, PREAMPS, REVERB, ROUTING, SPEAKERS, UTILITIES
    static constexpr int kAlphaCat[14] = { 12, 4, 5, 1, 0, 2, 9, 7, 8, 3, 6, 10, 13, 11 };
    static const char* alphaName(int row) { static const char* n[14] = { "AMPLIFIERS", "CABINETS & IR", "DELAY", "DISTORTION", "DYNAMICS", "EQUALIZERS", "FILTERS", "MODULATION", "PITCH", "PREAMPS", "REVERB", "ROUTING", "SPEAKERS", "UTILITIES" }; return n[row]; }
    int hitRowIndex(juce::Point<float> p) const {   // -1 = ALL, 0..11 = categoria, -2 = nenhuma
        if (p.x < 38 || p.x > 306) return -2;
        for (int i = 0; i < 15; ++i) if (std::abs(p.y - pbui::kRowY[i]) < 15.5f) return i == 0 ? -1 : kAlphaCat[i - 1];
        return -2;
    }
    int countIn(int cat) const { int n = 0; for (auto& e : pb::effects()) if (cat < 0 || (int) e.category == cat) ++n; return n; }
    std::vector<const pb::EffectInfo*> visibleEffects() const {
        std::vector<const pb::EffectInfo*> v; const auto q = search.getText().trim();
        for (auto& e : pb::effects()) { if (category >= 0 && (int) e.category != category) continue; if (q.isNotEmpty() && !juce::String(e.name).containsIgnoreCase(q) && !juce::String(e.subtitle).containsIgnoreCase(q)) continue; v.push_back(&e); }
        std::sort(v.begin(), v.end(), [](auto* a, auto* b) { return juce::String(a->name).compareIgnoreCase(b->name) < 0; });
        return v;
    }
    // ---- layout da cadeia: ate 6 slots = arte original; 7..12 = duas fileiras (refeitas aqui, em escala)
    int nSlotsUi = 6;                                   // slots visiveis (6..12); cresce com ADD PEDAL
    int visibleSlots() const { int n = std::clamp(nSlotsUi, 6, pb::Board::kSlots); for (int i = pb::Board::kSlots - 1; i >= n; --i) if (board.pedal(i)) { n = i + 1; break; } return n; }
    // ---- ESTEIRA (7+ pedais): uma fila so que rola de lado; IN e OUT ficam fixos nas pontas
    static constexpr float kPitch = 181.2f;                       // distancia entre pedais na esteira
    static pbui::R stripView() { return { 430.f, 376.f, 1070.f, 244.f }; }   // janela visivel da esteira
    static pbui::R miniRect() { return { 430.f, 618.f, 1070.f, 26.f }; }     // mini-barra da cadeia inteira
    float scrollX = 0.f, panStartScroll = 0.f; juce::Point<float> panStart; bool panning = false, panMoved = false, miniDrag = false;
    float maxScroll() const { const int n = visibleSlots(); return n <= 6 ? 0.f : std::max(0.f, 438.f + (float) (n - 1) * kPitch + 148.f - 1494.f); }
    void clampScroll() { scrollX = juce::jlimit(0.f, maxScroll(), scrollX); }
    void scrollToSlot(int i) {
        if (visibleSlots() <= 6) { scrollX = 0.f; return; }
        const float x = 438.f + (float) i * kPitch, v0 = stripView().getX(), v1 = stripView().getRight();
        if (x - scrollX < v0 + 8.f) scrollX = x - v0 - 8.f; else if (x + 148.f - scrollX > v1 - 8.f) scrollX = x + 148.f - v1 + 8.f;
        clampScroll(); repaint();
    }
    bool slotHit(int i, juce::Point<float> p) const { return slotRect(i).contains(p) && (visibleSlots() <= 6 || stripView().contains(p)); }
    void miniScroll(juce::Point<float> p) {   // clique/arraste na mini-barra: centra a janela ali
        const int n = visibleSlots(); const auto m = miniRect(); const float cw = std::min(52.f, (m.getWidth() - 8.f) / (float) n), x0 = m.getCentreX() - cw * (float) n * 0.5f;
        const float u = (p.x - x0) / cw; scrollX = 438.f + u * kPitch - stripView().getCentreX(); clampScroll(); repaint();
    }
    pbui::R slotRect(int i) const {                    // area de clique do slot (a moldura da arte)
        const int n = visibleSlots(); if (n <= 6) return pbui::kSlotRect[i];
        return { 438.f + (float) i * kPitch - scrollX, 394.f, 148.f, 196.f };
    }
    // Retangulo do cartao do pedal dentro do slot, na proporcao da arte (150 x 232), centrado; k = escala em relacao a 150 x 232
    pbui::R cardBox(int i) const { const auto r = slotRect(i); const float h = r.getHeight() - 1.f, w = h * 150.f / 232.f; return { r.getCentreX() - w * 0.5f, r.getY() + 0.5f, w, h }; }
    float cardK(int i) const { return cardBox(i).getHeight() / 232.f; }
    int firstFreeVisible() const { const int n = visibleSlots(); for (int i = 0; i < n; ++i) if (!board.pedal(i)) return i; return -1; }
    pbui::R addBtnRect() const { return visibleSlots() > 6 ? pbui::R(738, 684, 362, 40) : pbui::kAddBtn; }
    pbui::R removeBtnRect() const { const auto a = addBtnRect(); return { a.getRight() + 14.f, a.getY(), 230.f, a.getHeight() }; }
    void addPedalSlot(bool remove) {
        if (remove) { const int n = visibleSlots(); if (n > 6 && !board.pedal(n - 1)) { nSlotsUi = n - 1; flash(TR("SLOT REMOVIDO: ") + juce::String(n - 1) + TR(" SLOTS")); } else flash(n <= 6 ? TR("MINIMO DE 6 SLOTS") : TR("ESVAZIE O ULTIMO SLOT PARA REMOVER")); repaint(); return; }
        if (visibleSlots() >= pb::Board::kSlots) { flash(TR("MAXIMO DE ") + juce::String(pb::Board::kSlots) + TR(" PEDAIS NA CADEIA"), 3000); return; }
        nSlotsUi = visibleSlots() + 1; scrollToSlot(nSlotsUi - 1); flash(TR("PEDAL ADICIONADO: ") + juce::String(nSlotsUi) + TR(" SLOTS. Clique no slot vazio para escolher o efeito."), 3500); repaint();
    }
    // Geometria REAL de cada cartao (medida nos pixels da arte, em px do slot de 150 x 232): o pedal de pe e o LED nem sempre ficam em (75,204)/(75,179).
    static float cardSwitchY(const std::string& id) { if (id == "valve") return 187.4f; if (id == "bass") return 183.7f; if (id == "vocal") return 182.9f; if (id == "prism") return 184.9f; if (id == "aether") return 180.7f; if (id == "chronos") return 190.7f; return kSwitchY; }
    juce::Rectangle<float> switchZone(int slot) const { const auto r = cardBox(slot); const float k = cardK(slot); const auto* pd = board.pedal(slot); const float sy = pd ? cardSwitchY(pd->id()) : kSwitchY; return { r.getCentreX() - 30.f * k, r.getY() + sy * k - 30.f * k, 60.f * k, 60.f * k }; }   // circulo do pedal de pe
    pbui::R closeCross(int slot) const { const auto r = cardBox(slot); const float k = cardK(slot); return { r.getRight() - 38.f * k, r.getY() + 5.f * k, 24.f * k, 24.f * k }; }
    static constexpr float kSwitchY = 204.f, kLedY = 179.f;   // dentro do cartao de 150 x 232: centro do pedal de pe e do LED (ver docs/ICONES.md)
    // Icones dos pedais: arquivos PNG em ~/Library/Application Support/PEDALBOARD/icons/<id>.png (sem mexer no codigo). Ver docs/ICONES.md.
    static juce::String iconName(const std::string& id) { return juce::File::createLegalFileName(juce::String(id).replaceCharacter(':', '_')) + ".png"; }
    void loadIcons() {
        icons.clear(); builtinArt.clear();
        auto def = [this](const char* id, const void* d, int n) { auto im = juce::ImageCache::getFromMemory(d, n); if (im.isValid()) { icons[id] = im; builtinArt.insert(id); } };   // arte oficial embutida (substituivel por icons/<id>.png)
#if PB_BUILTIN_EFFECTS
        def("vsd", BinaryData::Card_valvesolo_png, BinaryData::Card_valvesolo_pngSize); def("aurelio", BinaryData::Card_aurelio_png, BinaryData::Card_aurelio_pngSize);
        def("sustain", BinaryData::Card_sustain_png, BinaryData::Card_sustain_pngSize); def("valoria", BinaryData::Card_valoria_png, BinaryData::Card_valoria_pngSize); def("gate", BinaryData::Card_gate_png, BinaryData::Card_gate_pngSize); def("equalizer", BinaryData::Card_equalizer_png, BinaryData::Card_equalizer_pngSize); def("valve", BinaryData::Card_valve_png, BinaryData::Card_valve_pngSize); def("bass", BinaryData::Card_bass_png, BinaryData::Card_bass_pngSize); def("vocal", BinaryData::Card_vocal_png, BinaryData::Card_vocal_pngSize); def("prism", BinaryData::Card_prism_png, BinaryData::Card_prism_pngSize); def("aether", BinaryData::Card_aether_png, BinaryData::Card_aether_pngSize); def("chronos", BinaryData::Card_chronos_png, BinaryData::Card_chronos_pngSize);
#endif
        loadDotSkins();
        const auto dir = dataFile("x").getParentDirectory().getChildFile("icons"); dir.createDirectory();
        for (auto& e : pb::effects()) { const auto f = dir.getChildFile(iconName(e.id)); if (f.existsAsFile()) { auto im = juce::ImageFileFormat::loadFrom(f); if (im.isValid()) { icons[e.id] = im; builtinArt.erase(e.id); } } }
    }
    std::map<std::string, juce::Image> icons; std::set<std::string> builtinArt;
    // Skins 3D dos 95 produtos ED AUDIO (Assets/DotSkins). Chave = nome sem o numero ("ed-audio-mini-1"); serve ao cartao da loja (store:<slug>) e ao plugin instalado (mesmo nome).
    std::map<std::string, juce::Image> dotSkins; std::map<std::string, juce::String> dotLayouts;   // dotLayouts: posicao dos knobs/chaves pintados (editor pele ampliada)
    static std::string skinKey(juce::String s) {
        s = s.toLowerCase(); juce::String o; for (auto c : s) o << (juce::CharacterFunctions::isLetterOrDigit(c) ? juce::String::charToString(c) : juce::String("-"));
        while (o.contains("--")) o = o.replace("--", "-"); o = o.trimCharactersAtStart("-").trimCharactersAtEnd("-");
        if (o.startsWith("ed-audio-") && o.substring(9, 12).containsOnly("0123456789") && o.substring(12, 13) == "-") o = "ed-audio-" + o.substring(13);   // tira o numero do lote
        return o.toStdString();
    }
    void loadDotSkins() {
        dotSkins.clear(); dotLayouts.clear();
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i) {
            const juce::String orig = BinaryData::getNamedResourceOriginalFilename(BinaryData::namedResourceList[i]);
            if (!orig.startsWith("ed-audio-") || !(orig.endsWith(".png") || orig.endsWith(".json"))) continue;
            int n = 0; const char* d = BinaryData::getNamedResource(BinaryData::namedResourceList[i], n); if (!d) continue;
            if (orig.endsWith(".json")) { dotLayouts[skinKey(orig.upToLastOccurrenceOf(".", false, false))] = juce::String::fromUTF8(d, n); continue; }
            auto im = juce::ImageCache::getFromMemory(d, n); if (im.isValid()) dotSkins[skinKey(orig.upToLastOccurrenceOf(".", false, false))] = im;
        }
        // Valve Series (Dot, 020-032): o repositorio/loja usa "ed-audio-valve-NNN-<nome>" e o plugin instalado se chama "ED AUDIO <Nome> Valve Series".
        // O 2o nome (sem o numero) e o que o cartao da biblioteca e o editor do plugin instalado procuram.
        std::vector<std::pair<std::string, std::string>> alias;
        for (auto& kv : dotSkins) if (kv.first.rfind("ed-audio-valve-", 0) == 0 && kv.first.size() > 19 && kv.first[18] == '-')
            alias.push_back({ kv.first, "ed-audio-" + kv.first.substr(19) + "-valve-series" });
        // Alto-falantes (076-089): repositorio "ed-audio-NNN-speaker-<nome>" -> chave "ed-audio-speaker-<nome>"; o plugin instalado se chama "ED AUDIO <Nome> Speaker" (antes "... Cone Monitor").
        for (auto& kv : dotSkins) if (kv.first.rfind("ed-audio-speaker-", 0) == 0) { const auto rest = kv.first.substr(17); alias.push_back({ kv.first, "ed-audio-" + rest + "-speaker" }); alias.push_back({ kv.first, "ed-audio-" + rest + "-cone-monitor" }); }
        // Gabinetes (056-075): skin "ed-audio-cabinet-<nome>" -> plugin instalado "ED AUDIO <nome>" (ex.: "ED AUDIO 1x10 Compact"). Microfones (090-095): skin "ed-audio-microphone-<tipo>-<n>" -> "ED AUDIO <tipo> <n> Reference Mic Monitor".
        for (auto& kv : dotSkins) { if (kv.first.rfind("ed-audio-cabinet-", 0) == 0) { const auto rest = kv.first.substr(17); alias.push_back({ kv.first, "ed-audio-" + rest });
                std::string x = rest; for (size_t i = 1; i + 1 < x.size(); ++i) if (x[i] == 'x' && std::isdigit((unsigned char) x[i - 1]) && std::isdigit((unsigned char) x[i + 1])) x[i] = '-';   // o plugin tambem pode se chamar "1×10" (o sinal × vira "-" na chave)
                if (x != rest) alias.push_back({ kv.first, "ed-audio-" + x }); }
            else if (kv.first == "ed-audio-acoustic-professional-100") alias.push_back({ kv.first, kv.first + "-instrument" });   // o plugin se chama "... Acoustic Professional 100 Instrument"
            else if (kv.first.rfind("ed-audio-microphone-", 0) == 0) alias.push_back({ kv.first, "ed-audio-" + kv.first.substr(20) + "-reference-mic-monitor" }); }
        for (auto& a : alias) { dotSkins[a.second] = dotSkins[a.first]; const auto li = dotLayouts.find(a.first); if (li != dotLayouts.end()) dotLayouts[a.second] = li->second; }
    }
    const juce::Image* dotSkinFor(const pb::EffectInfo& e) const {
        auto it = dotSkins.find(isStoreCard(e.id) ? skinKey(juce::String(e.id).fromFirstOccurrenceOf(":", false, false)) : skinKey(juce::String(e.name)));
        if (it == dotSkins.end()) it = dotSkins.find(skinKey(juce::String(e.name)));
        return it == dotSkins.end() ? nullptr : &it->second;
    }
    // Cartao com a skin 3D do produto: fundo escuro, imagem encaixada, nome embaixo; LED/pedal de pe ficam por conta da skin.
    void drawSkinCard(juce::Graphics& g, pbui::R r, const pb::EffectInfo& e, const juce::Image& im, bool lit, bool library) {
        if (!library) {   // cadeia (PEDALBOARD CONSTRUCTION): so o desenho do amp, sem moldura nem fundo, nitido
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::white); g.setOpacity(lit ? 1.f : 0.45f);
            g.drawImage(im, r.reduced(2.f, 0.f), juce::RectanglePlacement::centred); return;
        }
        // biblioteca: so o desenho do produto (sem moldura nem fundo), nome pequeno embaixo
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::white); g.setOpacity(lit ? 1.f : 0.5f);
        g.drawImage(im, pbui::R(r.getX(), r.getY(), r.getWidth(), r.getHeight() * 0.80f).reduced(2.f), juce::RectanglePlacement::centred);
        g.setColour(lit ? pbui::text : pbui::dim); g.setFont(juce::FontOptions(r.getWidth() * 0.088f, juce::Font::bold)); g.drawFittedText(juce::String(e.name), r.withTrimmedTop(r.getHeight() * 0.80f).removeFromTop(r.getHeight() * 0.17f).reduced(4, 0).toNearestInt(), juce::Justification::centred, 2, 0.8f);
        g.setColour(pbui::orange); g.setFont(juce::FontOptions(14.f).withKerningFactor(0.1f)); g.drawText(TR("+ ADICIONAR"), r.withTrimmedTop(r.getHeight() - 8).translated(0, 14), juce::Justification::centred);
    }
    // Biblioteca com rolagem vertical: 9 colunas, linhas de 194; so o que cai dentro de libView() aparece e recebe clique.
    float libScrollY = 0.f;
    static pbui::R libView() { return pbui::R(334.f, 392.f, 1258.f, 512.f); }   // abaixo da barra de busca (y 349-383)
    float libMaxScroll() const { const int n = (int) visibleEffects().size() + 1; const int rows = (n + 8) / 9; return std::max(0.f, (float) rows * 194.f + 16.f - libView().getHeight()); }
    void clampLib() { libScrollY = juce::jlimit(0.f, libMaxScroll(), libScrollY); }
    pbui::R cardRect(int k) const { const int col = k % 9, row = k / 9; return { 336.f + (float) col * 140.f + 6.f, 400.f + (float) row * 194.f - libScrollY, 110.f, 170.f }; }
    bool cardHit(int k, juce::Point<float> p) const { return libView().contains(p) && cardRect(k).contains(p); }

    // ---- paginas
    // Dois rotulos vem desenhados na arte (PT): "AJUDA" e "ANALISAR E CRIAR". Fora do portugues, cobre com o fundo da propria arte e redesenha traduzido.
    void patchLabel(juce::Graphics& g, const juce::Image& im, pbui::R r, int srcX) {
        for (int y = (int) r.getY(); y < (int) r.getBottom(); ++y) { g.setColour(pbui::ink.overlaidWith(im.getPixelAt(srcX, y))); g.fillRect(r.getX(), (float) y - 0.5f, r.getWidth(), 2.f); }
    }
    void paintBakedLabels(juce::Graphics& g) {
        if (i18n::current() == i18n::PT) return;
        const auto& im = page == 0 ? skinBoard : skinLib;
        if (strip && !strip->isBusy()) {
            patchLabel(g, im, { 1181.f, 199.f, 143.f, 35.f }, 1328);
            g.setColour(juce::Colour(0xff1a1008)); g.setFont(juce::FontOptions(16.f, juce::Font::bold)); g.drawFittedText(TR("ANALISAR E CRIAR"), juce::Rectangle<float>(1188.f, 203.f, 132.f, 26.f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        patchLabel(g, im, { 104.f, 841.f, 130.f, 34.f }, 240);
        g.setColour(pbui::text); g.setFont(juce::FontOptions(18.f, juce::Font::bold).withKerningFactor(0.06f)); g.drawText(TR("AJUDA"), 112, 846, 110, 26, juce::Justification::centredLeft);
    }
    void paintLeftList(juce::Graphics& g) {
        g.setColour(juce::Colour(kLeather)); g.fillRect(pbui::R(36, pbui::kRowY[1] - 18, 272, pbui::kRowY[14] - pbui::kRowY[1] + 36));   // apaga TODA a area das categorias da arte (as linhas novas sao mais juntas)
        for (int i = 0; i < 15; ++i) {   // contagens reais no lugar das da arte (os nomes das categorias ja vem certos na arte bronze)
            const float y = pbui::kRowY[i]; const int cat = i == 0 ? -1 : kAlphaCat[i - 1]; const bool sel = cat == category;
            if (i == 0) {   // ALL EFFECTS: a arte traz o destaque sempre aceso; aqui e apagado e redesenhado conforme a selecao
                g.setColour(juce::Colour(kLeather)); g.fillRoundedRectangle(pbui::R(33, y - 25, 278, 50), 10.f); drawGridIcon(g, 70.f, y);
                g.setColour(sel ? pbui::orange : pbui::text); g.setFont(juce::FontOptions(16.f).withKerningFactor(0.06f)); g.drawText("ALL EFFECTS", 112, (int) y - 14, 150, 28, juce::Justification::centredLeft);
                drawBadge(g, y, -1, 244.f);
            } else {
                // a arte traz as categorias fora de ordem: apaga a linha, copia o icone da arte (da linha original da categoria) e escreve o nome
                g.setColour(juce::Colour(kLeather)); g.fillRoundedRectangle(pbui::R(40, y - 15, 264, 30), 6.f);
                if (cat == 13) { g.setColour(juce::Colour(0xffb9854f)); g.drawEllipse(66.f, y - 11.f, 22.f, 22.f, 2.f); g.drawEllipse(72.f, y - 5.f, 10.f, 10.f, 1.5f); g.fillEllipse(75.f, y - 2.f, 4.f, 4.f); }   // alto-falante: sem icone na arte, desenhado aqui
                else { const float sy = pbui::kArtRowY[cat + 1]; g.drawImage(skinBoard, 46, (int) (y - 15.f), 62, 30, 46, (int) (sy - 17.f), 62, 34); }
                g.setColour(sel ? pbui::orange : pbui::text); g.setFont(juce::FontOptions(16.f).withKerningFactor(0.04f)); g.drawText(alphaName(i - 1), 122, (int) y - 14, 150, 28, juce::Justification::centredLeft);
                g.setFont(juce::FontOptions(16.f));
                drawBadge(g, y, cat, 246.f);
            }
        }
        // contorno laranja solido, igual para todas as categorias; desenhado DEPOIS de todas as linhas (o fundo da linha de baixo apagava a borda inferior)
        for (int i = 0; i < 15; ++i) { const int cat = i == 0 ? -1 : kAlphaCat[i - 1]; if (cat == category) { g.setColour(pbui::orange); g.drawRoundedRectangle(pbui::R(38, pbui::kRowY[i] - 16, 268, 32), 8.f, 2.f); } }
    }
    static void drawGridIcon(juce::Graphics& g, float cx, float cy) { g.setColour(pbui::text); for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) g.drawRoundedRectangle(cx - 13 + (float) a * 15, cy - 13 + (float) b * 15, 11, 11, 2.f, 1.8f); }

    static pbui::R helpRect() { return { 44.f, 836.f, 262.f, 44.f }; }
    static pbui::R kInfoRect() { return pbui::kInfoRect; }
    void drawRemoveSlotButton(juce::Graphics& g, pbui::R r) {
        const int n = visibleSlots(); const bool ok = n > 6 && !board.pedal(n - 1);
        g.setColour(juce::Colour(0xff121416)); g.fillRoundedRectangle(r, 14.f);
        juce::Path rr; rr.addRoundedRectangle(r.reduced(2.f), 14.f); juce::Path dashed; const float dl[] = { 7.f, 6.f }; juce::PathStrokeType(2.f).createDashedStroke(dashed, rr, dl, 2);
        g.setColour(juce::Colours::white.withAlpha(ok ? 0.85f : 0.3f)); g.fillPath(dashed);
        g.setColour(ok ? juce::Colour(0xffff6a4a) : pbui::dim); g.setFont(juce::FontOptions(17.f).withKerningFactor(0.08f)); g.drawText(TR("\xe2\x88\x92 REMOVE SLOT"), r, juce::Justification::centred);
    }
    void drawAddPedalButton(juce::Graphics& g, pbui::R r) {
        g.setColour(juce::Colour(0xff121416)); g.fillRoundedRectangle(r, 14.f);
        juce::Path rr; rr.addRoundedRectangle(r.reduced(2.f), 14.f); juce::Path dashed; const float dl[] = { 7.f, 6.f }; juce::PathStrokeType(2.f).createDashedStroke(dashed, rr, dl, 2);
        g.setColour(juce::Colours::white.withAlpha(0.85f)); g.fillPath(dashed);
        g.setColour(pbui::orange); g.setFont(juce::FontOptions(20.f).withKerningFactor(0.08f)); g.drawText(TR("+ ADD PEDAL"), r, juce::Justification::centred);
    }
    // 7+ slots: esteira. Refaz o fundo da cadeia, o trilho, as molduras vazias, IN/OUT fixos, botoes e a mini-barra
    void paintBigChain(juce::Graphics& g, int n) {
        g.setColour(juce::Colour(kLeather)); g.fillRoundedRectangle(pbui::R(334.f, 344.f, 1258.f, 388.f), 16.f);
        const auto orange = pbui::orange; const auto view = stripView(); const float cy = 394.f + 98.f;
        {   juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(view.toNearestInt());
            g.setColour(orange); g.fillRect(view.getX(), cy - 1.5f, view.getWidth(), 3.f);
            for (int i = 0; i < n; ++i) {
                const auto r = slotRect(i); if (r.getRight() < view.getX() - 6.f || r.getX() > view.getRight() + 6.f) continue;
                g.setColour(orange); g.fillEllipse(r.getX() - 5.f, cy - 5.f, 10.f, 10.f); g.fillEllipse(r.getRight() - 5.f, cy - 5.f, 10.f, 10.f);
                if (!board.pedal(i)) {   // moldura vazia
                    g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(r, 14.f); g.setColour(pbui::silver.withAlpha(0.55f)); g.drawRoundedRectangle(r.reduced(1.5f), 14.f, 2.5f);
                    juce::Path rr; rr.addRoundedRectangle(r.reduced(14.f), 10.f); juce::Path dashed; const float dl[] = { 5.f, 5.f }; juce::PathStrokeType(1.4f).createDashedStroke(dashed, rr, dl, 2);
                    g.setColour(orange.withAlpha(0.8f)); g.fillPath(dashed); g.setFont(juce::FontOptions(40.f)); g.drawText("+", r, juce::Justification::centred); }
            }
        }
        const juce::Point<float> inP(385.f, cy), outP(1545.f, cy);
        g.setColour(orange); g.drawEllipse(inP.x - 14, inP.y - 14, 28, 28, 3.f); g.drawEllipse(outP.x - 14, outP.y - 14, 28, 28, 3.f);
        g.drawLine(inP.x + 14.f, cy, view.getX(), cy, 3.f); g.drawLine(view.getRight(), cy, outP.x - 14.f, cy, 3.f);
        g.setColour(pbui::text); g.setFont(juce::FontOptions(18.f)); g.drawText("IN", (int) inP.x - 24, (int) inP.y + 18, 48, 22, juce::Justification::centred); g.drawText("OUT", (int) outP.x - 24, (int) outP.y + 18, 48, 22, juce::Justification::centred);
        drawAddPedalButton(g, addBtnRect()); drawRemoveSlotButton(g, removeBtnRect()); paintMini(g, n);
    }
    // sombra nas bordas da esteira: avisa que tem mais pedais para o lado (so aparece se der para rolar)
    void paintStripFades(juce::Graphics& g) {
        const auto v = stripView(); const auto c = juce::Colour(kLeather);
        if (scrollX > 1.f) { g.setGradientFill(juce::ColourGradient(c, v.getX(), 0.f, c.withAlpha(0.f), v.getX() + 46.f, 0.f, false)); g.fillRect(v.getX(), v.getY(), 46.f, v.getHeight()); }
        if (scrollX < maxScroll() - 1.f) { g.setGradientFill(juce::ColourGradient(c, v.getRight(), 0.f, c.withAlpha(0.f), v.getRight() - 46.f, 0.f, false)); g.fillRect(v.getRight() - 46.f, v.getY(), 46.f, v.getHeight()); }
    }
    // mini-barra: a cadeia inteira em miniatura (aceso = pedal ligado) e a janela que voce esta vendo
    void paintMini(juce::Graphics& g, int n) {
        const auto m = miniRect(); const float cw = std::min(52.f, (m.getWidth() - 8.f) / (float) n), x0 = m.getCentreX() - cw * (float) n * 0.5f;
        g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(m, 8.f); g.setColour(pbui::silver.withAlpha(0.35f)); g.drawRoundedRectangle(m.reduced(0.5f), 8.f, 1.2f);
        for (int i = 0; i < n; ++i) {
            const pbui::R c { x0 + (float) i * cw + 2.f, m.getY() + 4.f, cw - 4.f, m.getHeight() - 8.f }; auto* pd = board.pedal(i);
            g.setColour(pd ? (pd->bypass.load() ? pbui::silver.withAlpha(0.35f) : pbui::orange.withAlpha(0.85f)) : juce::Colour(0xff25282b)); g.fillRoundedRectangle(c, 4.f);
            g.setColour(pd ? juce::Colour(0xff0b0c0d) : pbui::dim); g.setFont(juce::FontOptions(12.f, juce::Font::bold)); g.drawText(juce::String(i + 1), c, juce::Justification::centred);
        }
        const auto v = stripView(); const float u0 = juce::jlimit(0.f, (float) n, (v.getX() - 438.f + scrollX) / kPitch), u1 = juce::jlimit(0.f, (float) n, (v.getRight() - 438.f + scrollX) / kPitch);
        g.setColour(pbui::orange); g.drawRoundedRectangle(x0 + u0 * cw, m.getY() + 1.5f, std::max(6.f, (u1 - u0) * cw), m.getHeight() - 3.f, 5.f, 2.f);
    }
    // Latencia: buffer de entrada + saida da interface (o que o driver informa) + atraso dos pedais (oversampling etc.), em ms
    double latencyMs(juce::AudioIODevice* dev) const {
        const double sr = std::max(1.0, dev->getCurrentSampleRate()); int pedals = 0;
        for (int i = 0; i < pb::Board::kSlots; ++i) if (auto* p = board.pedal(i)) if (!p->bypass.load() || p->handlesBypass()) pedals += p->latencySamples();
        return (double) (dev->getInputLatencyInSamples() + dev->getOutputLatencyInSamples() + pedals) * 1000.0 / sr;
    }
    juce::String latencyText(juce::AudioIODevice* dev) const {
        const double sr = std::max(1.0, dev->getCurrentSampleRate()); const int buf = dev->getCurrentBufferSizeSamples(), il = dev->getInputLatencyInSamples(), ol = dev->getOutputLatencyInSamples(); int pedals = 0;
        for (int i = 0; i < pb::Board::kSlots; ++i) if (auto* p = board.pedal(i)) if (!p->bypass.load() || p->handlesBypass()) pedals += p->latencySamples();
        const double total = (double) (il + ol + pedals) * 1000.0 / sr;
        return TR("buffer ") + juce::String(buf) + " (" + juce::String((double) buf * 1000.0 / sr, 1) + TR(" ms) | total ~") + juce::String(total, 1) + TR(" ms (pedais ") + juce::String((double) pedals * 1000.0 / sr, 2) + ")";
    }
    void paintBoardPage(juce::Graphics& g) {
        coverH(g, { 1000, 291, 570, 36 }); g.setColour(pbui::text); g.setFont(juce::FontOptions(20.f).withKerningFactor(0.08f));
        g.drawText(juce::String(board.count()) + (board.count() == 1 ? TR(" PEDAL") : TR(" PEDAIS")) + "  -  " + juce::String(visibleSlots()) + TR(" SLOTS"), 1190, 293, 366, 32, juce::Justification::centredRight);
        const int nVis = visibleSlots(); clampScroll();
        if (nVis > 6) paintBigChain(g, nVis);
        { juce::Graphics::ScopedSaveState ssStrip(g); if (nVis > 6) g.reduceClipRegion(stripView().toNearestInt());
        for (int i = 0; i < nVis; ++i) {
            const auto r = slotRect(i);
            if (dragging && dragSlot >= 0 && slotHit(i, toSkin(dragPos)) && i != dragSlot) { g.setColour(pbui::orange.withAlpha(0.25f)); g.fillRoundedRectangle(r.expanded(4), 12.f); }
            if (auto* p = board.pedal(i)) { if (dragging && dragSlot == i) continue;
                if (const auto* e = pb::findEffect(p->id())) { drawCard(g, cardBox(i), *e, !p->bypass.load()); drawLock(g, cardBox(i), e->id); }
                const auto cx = closeCross(i); g.setColour(juce::Colour(0xdd0b0c0d)); g.fillEllipse(cx); g.setColour(pbui::silver); g.drawEllipse(cx, 1.6f);
                g.setFont(juce::FontOptions(18.f * cardK(i) / 0.87f, juce::Font::bold)); g.drawText("x", cx.translated(0.f, -1.f), juce::Justification::centred);
                if (i == highlightSlot && highlightUntil > juce::Time::getMillisecondCounter()) { g.setColour(pbui::orange.withAlpha(0.9f)); g.drawRoundedRectangle(r.expanded(5.f), 12.f, 3.5f); } }
        }
        }   // fim do clip da esteira
        if (nVis > 6) paintStripFades(g);
        // medidores de entrada/saida sob IN e OUT (cobre as barras vermelha/verde da arte)
        { cover(g, { 356, 533, 58, 16 }); cover(g, { 1517, 533, 58, 16 }); meterBar(g, { 360, 536, 50, 7 }, board.inPeak.load()); meterBar(g, { 1521, 536, 50, 7 }, board.outPeak.load()); }
        // snapshots: vazio = apagado; gravado = laranja aceso; o que esta em uso = laranja cheio
        cover(g, pbui::kHintRect); g.setColour(pbui::dim); g.setFont(juce::FontOptions(14.f)); g.drawText(TR("vazio: clique GRAVA  -  apagado: clique LIGA (chama)  -  aceso: salva sozinho o que voc\xc3\xaa mexer; clique DESLIGA  -  Ctrl/bot\xc3\xa3o direito: regravar"), 646, 762, 890, 26, juce::Justification::centredLeft);
        for (int i = 0; i < 6; ++i) {
            const auto r = pbui::kSnapRect[i]; cover(g, r.expanded(6.f)); g.setColour(juce::Colour(0xff0e1012)); g.fillRoundedRectangle(r.reduced(1.f), 11.f);
            const bool cur = i == currentSnap, has = snaps[(size_t) i].isNotEmpty();
            if (cur) { g.setColour(pbui::orange); g.fillRoundedRectangle(r.reduced(2.f), 11.f); }
            g.setColour(cur ? pbui::orange : (has ? pbui::orange : juce::Colour(0xff4a4d50))); g.drawRoundedRectangle(r.reduced(1.5f), 11.f, cur ? 3.f : (has ? 2.2f : 1.5f));
            g.setColour(has ? (cur ? juce::Colour(0xff0b0c0d) : pbui::orange) : pbui::dim); g.setFont(juce::FontOptions(26.f)); g.drawText(juce::String(i + 1), r, juce::Justification::centred);
        }
        // estado do audio, CPU e dispositivos
        cover(g, pbui::kInfoRect);
        auto* dev = deviceManager.getCurrentAudioDevice(); const bool run = dev != nullptr;
        if (run) { g.setColour(juce::Colour(0x40ff2a1a)); g.fillEllipse(1272, 811, 22, 22); } g.setColour(run ? juce::Colour(0xffff3b30) : juce::Colour(0xff3a3d40)); g.fillEllipse(1275, 814, 16, 16);   // LED: vermelho aceso = audio rodando; apagado (cinza) = sem audio
        g.setColour(pbui::text); g.setFont(juce::FontOptions(17.f));
        g.drawText(run ? juce::String(board.getSampleRate() / 1000.0, board.getSampleRate() == std::floor(board.getSampleRate() / 1000.0) * 1000.0 ? 0 : 1) + TR(" kHz  -  CPU ") + juce::String(juce::roundToInt(deviceManager.getCpuUsage() * 100.0)) + "%" : juce::String(TR("SEM AUDIO")), 1303, 809, 270, 22, juce::Justification::centredLeft);
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(13.f));
        juce::String inName = "-", outName = "-"; if (dev) { auto st = deviceManager.getAudioDeviceSetup(); inName = st.inputDeviceName.isEmpty() ? "-" : st.inputDeviceName; outName = st.outputDeviceName.isEmpty() ? "-" : st.outputDeviceName; }
        g.drawFittedText("IN: " + inName, 1303, 836, 270, 18, juce::Justification::centredLeft, 1, 0.7f); g.drawFittedText(TR("OUT: ") + outName, 1303, 852, 270, 18, juce::Justification::centredLeft, 1, 0.7f);
        if (dev) { const bool slow = latencyMs(dev) > 30.0; g.setColour(slow ? juce::Colour(0xffff6a4a) : pbui::dim.brighter(0.2f)); g.setFont(juce::FontOptions(12.5f)); g.drawFittedText(latencyText(dev), 1263, 876, 318, 18, juce::Justification::centredLeft, 1, 0.7f); }
    }
    static void meterBar(juce::Graphics& g, pbui::R b, float peak) {
        g.setColour(juce::Colour(0xff15181a)); g.fillRoundedRectangle(b, 3.f); const float db = juce::Decibels::gainToDecibels(peak, -60.f), f = juce::jlimit(0.f, 1.f, (db + 60.f) / 60.f);
        g.setColour(db > -1.f ? juce::Colours::red : (db > -12.f ? pbui::orange : pbui::on)); g.fillRoundedRectangle(b.withWidth(b.getWidth() * f), 3.f);
    }
    void paintLibraryPage(juce::Graphics& g) {
        coverH(g, { 346, 293, 410, 34 }); coverH(g, { 1000, 291, 570, 36 }); g.setColour(juce::Colour(kLeather)); g.fillRoundedRectangle(pbui::R(334.f, 344.f, 1258.f, 568.f), 16.f); g.fillRect(pbui::R(1586.f, 736.f, 16.f, 176.f));   // a biblioteca ocupa tambem o espaco do painel de baixo da arte (sem snapshots aqui): mais area para navegar                 // apaga a cadeia e os snapshots da arte (nao existem nesta pagina)
        g.setColour(pbui::text); g.setFont(juce::FontOptions(20.f).withKerningFactor(0.2f)); g.drawText("EFFECTS LIBRARY", 356, 293, 620, 32, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff15171a)); g.fillRoundedRectangle(pbui::R(346, 349, 1236, 34), 8.f); g.setColour(juce::Colour(0xff3c4044)); g.drawRoundedRectangle(pbui::R(346.5f, 349.5f, 1235, 33), 8.f, 1.3f);
        const auto infos = visibleEffects();
        clampLib(); { juce::Graphics::ScopedSaveState ss(g); g.reduceClipRegion(libView().toNearestInt());
        for (size_t k = 0; k < infos.size(); ++k) { const auto cr = cardRect((int) k); if (cr.getBottom() < libView().getY() || cr.getY() > libView().getBottom()) continue; drawCard(g, cr, *infos[k], true, true); drawLock(g, cr, infos[k]->id); drawStoreTag(g, cr, infos[k]->id); }
        drawAddCard(g, cardRect((int) infos.size()));
        if (libMaxScroll() > 0.f) { const auto v = libView(); const float th = std::max(40.f, v.getHeight() * v.getHeight() / (v.getHeight() + libMaxScroll())); const float ty = v.getY() + (v.getHeight() - th) * (libScrollY / libMaxScroll()); g.setColour(pbui::orange.withAlpha(0.7f)); g.fillRoundedRectangle(v.getRight() - 9.f, ty, 5.f, th, 2.5f); } }
        if (infos.empty()) { g.setColour(pbui::dim); g.setFont(juce::FontOptions(20.f)); g.drawText(category >= 0 || search.getText().isNotEmpty() ? TR("Nenhum efeito aqui ainda.") : TR("Nenhum efeito."), pbui::kGrid.withTrimmedTop(260).withTrimmedLeft(150), juce::Justification::topLeft); }
    }

    void drawAddCard(juce::Graphics& g, pbui::R r) {   // cartao tracejado: adiciona um efeito novo (plugin VST3/AU) a biblioteca
        g.setColour(pbui::orange.withAlpha(0.8f)); juce::Path rr; rr.addRoundedRectangle(r.reduced(2.f), 14.f); juce::Path dashed; const float dl[] = { 7.f, 6.f }; juce::PathStrokeType(1.8f).createDashedStroke(dashed, rr, dl, 2); g.fillPath(dashed);
        g.setFont(juce::FontOptions(64.f)); g.drawText("+", r.withTrimmedBottom(r.getHeight() * 0.35f), juce::Justification::centred);
        g.setFont(juce::FontOptions(14.f).withKerningFactor(0.06f)); g.setColour(pbui::text); g.drawFittedText(TR("ADICIONAR\nEFEITO"), r.withTrimmedTop(r.getHeight() * 0.60f).removeFromTop(40.f).toNearestInt(), juce::Justification::centred, 2);
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(12.5f)); g.drawText(TR("plugin VST3 / AU"), r.withTrimmedTop(r.getHeight() * 0.60f + 42.f).removeFromTop(20.f), juce::Justification::centred);
    }

    // Cartao de um pedal (biblioteca e slots): arte procedural no estilo da interface; LED aceso = ligado.
    void drawCard(juce::Graphics& g, pbui::R r, const pb::EffectInfo& e, bool lit, bool library = false) {
        if (!icons.count(e.id)) if (const auto* sk = dotSkinFor(e)) { drawSkinCard(g, r, e, *sk, lit, library); return; }   // skin 3D do produto ED AUDIO (o icone do usuario em icons/ continua mandando)
        if (auto it = icons.find(e.id); it != icons.end()) {   // arte do usuario: so o LED e desenhado por cima (o pedal de pe ja esta na arte)
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality); g.setColour(juce::Colours::white); g.setOpacity(1.f); g.drawImage(it->second, r);
            if (!lit) { g.setColour(juce::Colours::black.withAlpha(0.45f)); g.fillRoundedRectangle(r, 14.f); }
            const float k = r.getHeight() / 232.f, ly = r.getY() + (builtinArt.count(e.id) ? (e.id == "equalizer" ? 154.f : (e.id == "valve" ? 143.2f : (e.id == "bass" ? 155.4f : (e.id == "vocal" ? 156.2f : (e.id == "prism" ? 155.3f : (e.id == "aether" ? 150.3f : (e.id == "chronos" ? 158.0f : 163.5f))))))) : kLedY) * k;
            g.setColour(lit ? juce::Colour(0xffff4a2a) : juce::Colour(0xff3a1c18)); g.fillEllipse(r.getCentreX() - 7.f * k, ly - 7.f * k, 14.f * k, 14.f * k);
            if (lit) { g.setColour(juce::Colour(0xffff4a2a).withAlpha(0.3f)); g.fillEllipse(r.getCentreX() - 13.f * k, ly - 13.f * k, 26.f * k, 26.f * k); }
            if (library) { g.setColour(pbui::orange); g.setFont(juce::FontOptions(14.f).withKerningFactor(0.1f)); g.drawText(TR("+ ADICIONAR"), r.withTrimmedTop(r.getHeight() - 8).translated(0, 14), juce::Justification::centred); }
            return; }
        const auto tc = pbui::tint(e.category); const float cr = 14.f;
        juce::ColourGradient body(tc.darker(0.85f).brighter(0.12f), r.getX(), r.getY(), juce::Colour(0xff0c0d0e), r.getRight(), r.getBottom(), false);
        g.setGradientFill(body); g.fillRoundedRectangle(r, cr);
        g.setColour(pbui::silver.withAlpha(0.65f)); g.drawRoundedRectangle(r.reduced(1.5f), cr, 3.f); g.setColour(tc.withAlpha(0.8f)); g.drawRoundedRectangle(r.reduced(6.f), cr - 4.f, 1.2f);
        for (auto pt : { r.getTopLeft() + juce::Point<float>(14, 14), r.getTopRight() + juce::Point<float>(-14, 14), r.getBottomLeft() + juce::Point<float>(14, -14), r.getBottomRight() + juce::Point<float>(-14, -14) }) { g.setColour(pbui::silver.withAlpha(0.7f)); g.fillEllipse(pt.x - 4, pt.y - 4, 8, 8); }
        g.setColour(tc.brighter(0.4f)); g.setFont(juce::FontOptions(r.getWidth() * 0.075f).withKerningFactor(0.12f)); g.drawText("ED AUDIO", r.withTrimmedTop(17.f).removeFromTop(16.f), juce::Justification::centred);
        g.setColour(pbui::text); g.setFont(juce::FontOptions(r.getWidth() * 0.125f, juce::Font::bold)); g.drawText(e.name, r.withTrimmedTop(34.f).removeFromTop(24.f), juce::Justification::centred);
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(r.getWidth() * 0.062f)); g.drawFittedText(e.subtitle, r.reduced(10, 0).withTrimmedTop(58.f).removeFromTop(26.f).toNearestInt(), juce::Justification::centredTop, 2, 0.8f);
        // janela da arte (tubo para dinamica, onda para distorcao)
        const auto art = pbui::R(r.getX() + 22, r.getY() + 88, r.getWidth() - 44, r.getHeight() * 0.30f);
        g.setColour(juce::Colour(0xff08090a)); g.fillRoundedRectangle(art, 8.f); g.setColour(tc.withAlpha(0.5f)); g.drawRoundedRectangle(art, 8.f, 1.2f);
        if (e.category == pb::Category::Dynamics) {
            const auto c = art.getCentre(); juce::Path tube; tube.addRoundedRectangle(c.x - 17, art.getY() + 8, 34, art.getHeight() - 16, 14.f);
            g.setColour(tc.withAlpha(lit ? 0.9f : 0.3f)); g.fillPath(tube); g.setColour(pbui::silver.withAlpha(0.5f)); g.strokePath(tube, juce::PathStrokeType(1.5f));
        } else {
            juce::Path wave; const float cx0 = art.getX() + 8, w = art.getWidth() - 16, cy = art.getCentreY(); wave.startNewSubPath(cx0, cy);
            for (int i = 1; i <= 40; ++i) { const float t = (float) i / 40.f; const float amp = (art.getHeight() * 0.36f) * std::sin(t * 6.2832f * 3.f) * std::min(1.f, 4.f * t) ; wave.lineTo(cx0 + t * w, cy - std::max(-1.f, std::min(1.f, amp / (art.getHeight() * 0.22f))) * art.getHeight() * 0.3f); }
            g.setColour(tc.withAlpha(lit ? 1.f : 0.35f)); g.strokePath(wave, juce::PathStrokeType(2.2f));
        }
        const float ky = r.getY() + r.getHeight() * 0.62f;   // dois knobs
        for (int k = 0; k < 2; ++k) { const float kx = r.getX() + r.getWidth() * (0.3f + 0.4f * (float) k); juce::ColourGradient kg(juce::Colour(0xff9a9893), kx - 6, ky - 8, juce::Colour(0xff1c1d1f), kx + 8, ky + 10, false); g.setGradientFill(kg); g.fillEllipse(kx - 14, ky - 14, 28, 28);
            g.setColour(juce::Colours::black.withAlpha(0.6f)); g.drawEllipse(kx - 14, ky - 14, 28, 28, 1.5f); g.setColour(pbui::silver); g.drawLine(kx, ky, kx + (k ? 6.f : -5.f), ky - 11.f, 2.f); }
        const float ly = r.getY() + r.getHeight() * 0.77f;   // LED
        g.setColour(lit ? juce::Colour(0xffff4a2a) : juce::Colour(0xff3a1c18)); g.fillEllipse(r.getCentreX() - 6, ly - 6, 12, 12);
        if (lit) { g.setColour(juce::Colour(0xffff4a2a).withAlpha(0.3f)); g.fillEllipse(r.getCentreX() - 11, ly - 11, 22, 22); }
        const float fy = r.getY() + r.getHeight() * 0.88f;   // pedal de pe
        juce::ColourGradient fg(juce::Colour(0xffb6b4ae), r.getCentreX() - 8, fy - 12, juce::Colour(0xff222325), r.getCentreX() + 10, fy + 14, false); g.setGradientFill(fg); g.fillEllipse(r.getCentreX() - 17, fy - 17, 34, 34);
        g.setColour(juce::Colours::black.withAlpha(0.6f)); g.drawEllipse(r.getCentreX() - 17, fy - 17, 34, 34, 1.5f);
        if (library) { g.setColour(pbui::orange); g.setFont(juce::FontOptions(14.f).withKerningFactor(0.1f)); g.drawText(TR("+ ADICIONAR"), r.withTrimmedTop(r.getHeight() - 8).translated(0, 14), juce::Justification::centred); }
    }

    // ---- acoes
    void navClick(int i) {
        if (i == 0) { page = 0; pageChanged(); } else if (i == 1) { pendingSlot = -1; page = 1; pageChanged(); }
        else if (i == 2) openPresets(); else if (i == 4) openSetup(); else flash(TR("EM BREVE"));
    }
    juce::uint32 lastAddTick = 0, highlightUntil = 0; int highlightSlot = -1;
    void pageChanged() { loadIcons(); closeEditor(); search.setVisible(page == 1); repaint(); }
    void setCategory(int c) { category = c; libScrollY = 0.f; if (page == 0) { page = 1; pendingSlot = -1; } pageChanged(); }
    // ---- regra de ligacao (Board/Rig.h): cabecote -> caixa, nunca cabecote -> combo
    std::vector<pb::RigKind> chainKinds(int extraSlot = -1, pb::RigKind extra = pb::RigKind::Other, int swapA = -1, int swapB = -1) const {
        std::vector<pb::RigKind> k(pb::Board::kSlots, pb::RigKind::Other); std::vector<bool> has(pb::Board::kSlots, false);
        for (int i = 0; i < pb::Board::kSlots; ++i) if (const auto* p = board.pedal(i)) { has[(size_t) i] = true; if (const auto* f = pb::findEffect(p->id())) k[(size_t) i] = pb::rigKindOf(f->name, f->category); }
        if (extraSlot >= 0 && extraSlot < pb::Board::kSlots) { k[(size_t) extraSlot] = extra; has[(size_t) extraSlot] = true; }
        if (swapA >= 0 && swapB >= 0 && swapA < pb::Board::kSlots && swapB < pb::Board::kSlots) { std::swap(k[(size_t) swapA], k[(size_t) swapB]); const bool t = has[(size_t) swapA]; has[(size_t) swapA] = has[(size_t) swapB]; has[(size_t) swapB] = t; }
        std::vector<pb::RigKind> out; for (size_t i = 0; i < k.size(); ++i) if (has[i]) out.push_back(k[i]); return out;
    }
    bool swapAllowed(int a, int b) { const auto prob = pb::rigProblem(chainKinds(-1, pb::RigKind::Other, a, b)); if (prob.isEmpty() || !pb::rigProblem(chainKinds()).isEmpty()) return true; flash(prob.toUpperCase(), 7000); return false; }
    void addEffect(const pb::EffectInfo& e) {
        const auto now = juce::Time::getMillisecondCounter(); if (now - lastAddTick < 600) return;     // um clique = um efeito (ignora cliques repetidos)
        const auto kind = pb::rigKindOf(e.name, e.category);
        if (kind != pb::RigKind::Other) { int target = (pendingSlot >= 0 && !board.pedal(pendingSlot)) ? pendingSlot : firstFreeVisible(); if (target < 0 && visibleSlots() < pb::Board::kSlots) target = visibleSlots();
            if (target >= 0) { const auto prob = pb::rigProblem(chainKinds(target, kind)); if (prob.isNotEmpty() && pb::rigProblem(chainKinds()).isEmpty()) { flash(prob.toUpperCase(), 8000); return; } } }
        int slot = -1; bool addedSlot = false; auto p = e.make();
        if (!p) { flash(TR("NAO FOI POSSIVEL CARREGAR ") + juce::String(e.name).toUpperCase(), 5000); return; }
        if (pendingSlot >= 0 && !board.pedal(pendingSlot)) { if (board.insert(pendingSlot, std::move(p))) slot = pendingSlot; } else { int f = firstFreeVisible(); bool grew = false; if (f < 0 && visibleSlots() < pb::Board::kSlots) { nSlotsUi = visibleSlots() + 1; f = firstFreeVisible(); grew = f >= 0; }   // cadeia cheia: abre um slot novo, como o ADD PEDAL
            if (f >= 0 && board.insert(f, std::move(p))) { slot = f; if (grew) addedSlot = true; } }
        if (slot < 0) { flash(TR("A CADEIA J\xc3\x81 TEM O M\xc3\x81XIMO DE ") + juce::String(pb::Board::kSlots) + TR(" PEDAIS. Remova um efeito para colocar outro."), 4500); return; }
        lastAddTick = now; pendingSlot = -1; highlightSlot = slot; highlightUntil = now + 1500;
        page = 0; pageChanged(); scrollToSlot(slot); const bool needCab = kind == pb::RigKind::Head && pb::headWithoutCabinet(chainKinds()); flash(juce::String(e.name) + TR(" ADICIONADO AO SLOT ") + juce::String(slot + 1) + (needCab ? juce::String(". HEAD HAS NO SPEAKER: ADD A CABINET AFTER IT.") : juce::String()) + (addedSlot ? TR(" (CADEIA AUMENTADA PARA ") + juce::String(visibleSlots()) + TR(" SLOTS)") : juce::String()), 3500);   // volta para a cadeia: o pedal aparece no slot
    }
    // ---- campo ADICIONAR EFEITO: carrega um plugin VST3/AU escolhido pelo usuario
    void pickFileOverlay(pbui::FilePicker::Options o, std::function<void(juce::File)> cb) {   // seletor de arquivos do app, sobre a interface
        auto done = [this, cb](juce::File f) { juce::MessageManager::callAsync([this, cb, f] { closeEditor(); if (cb) cb(f); }); };
        closeEditor(); editor = std::make_unique<pbui::FilePicker>(std::move(o), done); editorBounds = { 330, 284, 1266, 630 }; addAndMakeVisible(*editor); resized(); search.setVisible(false); editor->grabKeyboardFocus();
    }
    struct DiscoverThread : juce::Thread {
        DiscoverThread(std::function<void()> f) : juce::Thread("ed-audio-discovery"), fn(std::move(f)) {}
        ~DiscoverThread() override { stopThread(20000); }
        void run() override { fn(); }
        std::function<void()> fn;
    };
    std::set<std::string> installing;   // slugs em instalacao (evita clique duplo)
    void startEdAudioDiscovery() {
        const auto reg = external.registeredPaths(); juce::Component::SafePointer<MainComponent> self(this);
        discover = std::make_unique<DiscoverThread>([this, reg, self] {
            auto found = external.discoverEdAudio(pb::ExternalEffects::edAudioFolders(), reg, [this] { return discover && discover->threadShouldExit(); });
            if (found.isEmpty()) return;
            juce::MessageManager::callAsync([self, found] { if (!self) return; int n = 0; for (auto& f : found) { self->external.add(f.desc, f.cat); ++n; }
                self->flash(juce::String(n) + TR(" PRODUTO(S) ED AUDIO ENCONTRADO(S) E ADICIONADO(S) A BIBLIOTECA"), 5000); self->repaint(); }); });
        discover->startThread();
    }
    void startAddExternal() {
        pbui::FilePicker::Options o; o.title = TR("Escolha o efeito (plugin .vst3 ou .component)"); o.primary = TR("ADICIONAR"); o.patterns = "*.vst3;*.component"; o.dirsAsFiles = true;
        const juce::File vst3("/Library/Audio/Plug-Ins/VST3"); o.start = vst3.isDirectory() ? vst3 : juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        pickFileOverlay(o, [this](juce::File f) {
            if (f == juce::File()) return;
            juce::String err; auto found = external.scan(f, err);
            if (found.isEmpty()) { flash(err.toUpperCase(), 6000); return; }
            juce::PopupMenu m; m.addSectionHeader(TR("Em que categoria fica ") + found[0].name + "?");
            for (int c = 0; c < pb::kNumCategories; ++c) m.addItem(c + 1, pb::categoryName((pb::Category) c));
            m.showMenuAsync(juce::PopupMenu::Options(), [this, found](int id) {
                if (id <= 0) return; const auto cat = (pb::Category) (id - 1); juce::StringArray names;
                for (auto& d : found) { external.add(d, cat); names.add(d.name); }
                category = -1; search.clear(); flash(names.joinIntoString(", ").toUpperCase() + TR(" ADICIONADO A BIBLIOTECA"), 4000); repaint(); });
        });
    }
    void externalMenu(const std::string& id, const std::string& name) {
        juce::PopupMenu m; m.addItem(1, TR("Remover ") + juce::String(name) + TR(" da biblioteca"));
        m.showMenuAsync(juce::PopupMenu::Options(), [this, id, name](int r) { if (r == 1) { external.remove(id); flash(juce::String(name) + TR(" REMOVIDO DA BIBLIOTECA")); repaint(); } });
    }
    // ---------------------------------------------------------------- loja (efeitos travados, badges, compra)
    bool locked(const std::string& id) const {
#if PB_STORE
        return store && !store->unlocked(id);
#else
        juce::ignoreUnused(id); return false;
#endif
    }
    // Efeito travado que esteja na cadeia (preset, snapshot, conta que saiu) fica desligado; roda no timer da interface.
    void enforceLocks() { for (int i = 0; i < pb::Board::kSlots; ++i) if (auto* p = board.pedal(i)) if (locked(p->id()) && !p->bypass.load()) p->bypass.store(true); }
    void drawLock(juce::Graphics& g, pbui::R r, const std::string& id) {
        if (!locked(id)) return;
        g.setColour(juce::Colours::black.withAlpha(0.55f)); g.fillRoundedRectangle(r, 14.f);
        const float cx = r.getCentreX(), cy = r.getY() + r.getHeight() * 0.40f, s = std::min(r.getWidth(), r.getHeight()) * 0.16f;
        g.setColour(pbui::orange); g.drawRoundedRectangle(cx - s * 0.55f, cy - s * 1.15f, s * 1.1f, s * 1.1f, s * 0.5f, s * 0.16f); g.fillRoundedRectangle(cx - s * 0.85f, cy - s * 0.4f, s * 1.7f, s * 1.3f, s * 0.2f);
        juce::String label = TR("COMPRAR");
#if PB_STORE
        pbstore::Item it; if (store && store->item(pbstore::storeSlug(id), it)) label = it.status == pbstore::Status::ForSale ? juce::String(it.price) : it.status == pbstore::Status::Free ? TR("GRATIS") : it.status == pbstore::Status::ComingSoon ? TR("EM BREVE") : TR("COMPRAR");
#endif
        const pbui::R pill { r.getX() + r.getWidth() * 0.12f, r.getBottom() - r.getHeight() * 0.25f, r.getWidth() * 0.76f, r.getHeight() * 0.13f };
        g.setColour(pbui::orange); g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);
        g.setColour(juce::Colour(0xff120c06)); g.setFont(juce::FontOptions(pill.getHeight() * 0.62f, juce::Font::bold)); g.drawFittedText(label, pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    // Badge de cada categoria: "tem/total" e, em laranja, quantos efeitos NOVOS a loja tem nessa categoria (atualize o app).
    void drawBadge(juce::Graphics& g, float y, int cat, float right) {
#if PB_STORE
        if (store) {
            std::vector<std::pair<std::string, int>> inst; for (auto& e : pb::effects()) inst.push_back({ e.id, (int) e.category });
            const auto v = store->view(); const auto b = pbstore::badges(inst, v.catalog, v.own, pb::kNumCategories); const auto& x = b[(size_t) (cat + 1)];
            g.setFont(juce::FontOptions(14.f)); g.setColour(x.locked > 0 ? pbui::dim : pbui::text);   // contagem encostada na borda direita; o "+N" novo fica ao lado, sem cobrir nome nem numero
            g.drawText(juce::String(x.owned) + "/" + juce::String(x.installed + x.fresh), (int) right - 8, (int) y - 14, 60, 28, juce::Justification::centredRight);
            if (x.fresh > 0) { const pbui::R pill { right - 36.f, y - 8.f, 26.f, 16.f }; g.setColour(pbui::orange); g.fillRoundedRectangle(pill, 8.f);
                g.setColour(juce::Colour(0xff120c06)); g.setFont(juce::FontOptions(11.f, juce::Font::bold)); g.drawText("+" + juce::String(x.fresh), pill.toNearestInt(), juce::Justification::centred); }
            return; }
#endif
        g.drawText("(" + juce::String(countIn(cat)) + ")", (int) right, (int) y - 14, 52, 28, juce::Justification::centredRight);
    }
#if PB_STORE
    std::unique_ptr<pbstore::Client> store; int storeTick = 0;
    // Consulta diaria a loja: avisa (uma vez) quando ha versao nova do app ou efeitos novos. "news" vem como "V:versao|E:nomes".
    // Produtos ED AUDIO da loja (lote do Dot) ainda nao instalados aparecem na biblioteca, na categoria certa, como cartao "store:<slug>".
    // Instalado (achado pela descoberta, mesmo nome) -> o cartao some e vale o plugin real. Clicar: comprar (cliente) ou abrir a pagina (dono / ja comprado).
#endif
    static bool isStoreCard(const std::string& id) { return id.rfind("store:", 0) == 0; }
#if PB_STORE
    // Nome canonico para saber se o produto da loja ja esta instalado: o plugin instalado pode ter nome antigo ("... Cone Monitor"), com "x" ou "×" nos gabinetes, ou sufixo ("Valve Series", "Instrument").
    static std::string canonName(const std::string& n) {
        juce::String t = juce::String(n).toLowerCase().replace(juce::String::fromUTF8("\xc3\x97"), "x");
        for (auto suf : { " cone monitor", " speaker", " valve series", " instrument", " reference mic monitor" }) if (t.endsWith(suf)) { t = t.dropLastCharacters((int) std::strlen(suf)); break; }
        juce::String o; for (auto c : t) if (juce::CharacterFunctions::isLetterOrDigit(c)) o << juce::String::charToString(c); return o.toStdString();
    }
    void syncStoreProducts() {
        if (!store) return; const auto v = store->view(); auto& reg = pb::Registry::get();
        std::set<std::string> installed; for (auto& e : reg.list()) if (e.external && !isStoreCard(e.id)) installed.insert(canonName(e.name));
        std::set<std::string> want;
        for (auto& it : v.catalog.items) {
            if (it.slug.rfind("ed-audio-", 0) != 0 || it.category < 0 || it.category >= pb::kNumCategories) continue;
            const auto up = juce::String(it.name).toUpperCase(); if (installed.count(canonName(it.name))) continue;
            pb::EffectInfo e; e.id = "store:" + it.slug; e.name = up.toStdString(); e.subtitle = "ED AUDIO STORE"; e.category = (pb::Category) it.category; e.make = [] { return std::unique_ptr<pb::Pedal>(); };
            reg.addExternal(std::move(e)); want.insert("store:" + it.slug);
        }
        std::vector<std::string> stale; for (auto& e : reg.list()) if (isStoreCard(e.id) && !want.count(e.id)) stale.push_back(e.id);
        for (auto& id : stale) reg.removeExternal(id);
        repaint();
    }
#endif
    void openStoreCard(const std::string& id) {   // produto da loja que ainda nao esta instalado: instala em 1 clique (conta do dono, teste) ou abre a pagina de download
#if PB_STORE
        pbstore::Item it; if (!store || !store->item(pbstore::storeSlug(id), it)) return;
        const juce::String url(it.pageUrl), nm(it.name); const std::string slug = it.slug; juce::Component::SafePointer<MainComponent> self(this);
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle("Not installed on this computer")
            .withMessage(nm + " is not installed on this computer.\n\nINSTALL NOW downloads the test build from the store and installs it for you (owner account). The PEDAL BOARD stays open.")
            .withButton("Install now").withButton(url.isNotEmpty() ? "Open download page" : "Cancel").withButton("Cancel").withAssociatedComponent(this),
            [self, url, nm, slug](int r) {
                if (!self) return;
                if (r == 1) {
                    if (!self->installing.insert(slug).second) { self->flash("Already installing " + nm + "...", 3000); return; }
                    self->flash("Installing " + nm + "...", 60000);
                    self->store->installPlugin(slug, [self, nm](const juce::String& m) { if (self) self->flash(m, 60000); },
                        [self, url, nm, slug](bool ok, const juce::String& msg, const juce::String& code) {
                            if (!self) return; self->installing.erase(slug);
                            if (ok) { self->flash(msg, 9000); if (code == "vst3") self->startEdAudioDiscovery(); self->repaint(); return; }
                            if ((code == "owner_only" || code == "no_file") && url.isNotEmpty()) { self->flash(msg + " Opening the download page.", 9000); juce::URL(url).launchInDefaultBrowser(); return; }
                            self->flash(msg, 12000); });
                } else if (r == 2 && url.isNotEmpty()) { juce::URL(url).launchInDefaultBrowser(); self->flash("Download page opened in your browser. Install the plugin and reopen the PEDAL BOARD.", 8000); } });
#else
        juce::ignoreUnused(id);
#endif
    }
    void drawStoreTag(juce::Graphics& g, pbui::R r, const std::string& id) {   // preco (ou "LOJA") no rodape do cartao de produto da loja; travado usa o cadeado
        if (!isStoreCard(id) || locked(id)) return; juce::String label = "STORE";
#if PB_STORE
        pbstore::Item it; if (store && store->item(pbstore::storeSlug(id), it)) label = (it.status == pbstore::Status::Owned || it.status == pbstore::Status::Free) ? juce::String("INSTALL") : it.price.size() ? juce::String(it.price) : label;   // liberado (conta do dono ou ja comprado): sem preco, so INSTALL
#endif
        const pbui::R pill { r.getX() + r.getWidth() * 0.12f, r.getBottom() - r.getHeight() * 0.25f, r.getWidth() * 0.76f, r.getHeight() * 0.13f };
        g.setColour(pbui::orange.withAlpha(0.9f)); g.fillRoundedRectangle(pill, pill.getHeight() * 0.5f);
        g.setColour(juce::Colour(0xff120c06)); g.setFont(juce::FontOptions(pill.getHeight() * 0.62f, juce::Font::bold)); g.drawFittedText(label, pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
#if PB_STORE
    void showStoreNews() {
        const auto n = store->takeNews(); if (n.isEmpty()) return; juce::String msg;
        for (auto& part : juce::StringArray::fromTokens(n, "|", "")) {
            if (part.startsWith("V:")) msg << TR("NOVA VERSAO DO PEDAL BOARD NA LOJA: ") << part.substring(2) << "   ";
            else if (part.startsWith("E:")) msg << TR("EFEITOS NOVOS NA LOJA: ") << part.substring(2) << "   ";
        }
        if (msg.isNotEmpty()) flash(msg.trim() + TR("  (veja EFFECTS LIBRARY)"), 20000);
    }
    // Painel da compra: um botao principal (Comprar / Entrar), o codigo da conexao quando preciso, e o que esta acontecendo.
    struct StorePanel : juce::Component {
        StorePanel(pbstore::Client& c, std::string slug, juce::String effName, std::function<void()> closeCb) : cl(c), slug(std::move(slug)), name(std::move(effName)) {
            for (auto* b : { &primary, &secondary, &close }) addAndMakeVisible(*b);
            close.setButtonText(TR("FECHAR")); close.onClick = std::move(closeCb);
            primary.onClick = [this] { const auto v = cl.view();
                if (v.phase != pbstore::Client::Phase::Idle) { cl.cancelWaiting(); return; }
                if (v.updateAvailable && !known()) { juce::URL(v.appPageUrl).launchInDefaultBrowser(); return; }
                cl.buy(this->slug); };
            secondary.onClick = [this] { cl.signIn(); };
            refresh();
        }
        bool known() const { pbstore::Item it; return cl.item(slug, it) != nullptr; }
        void refresh() {
            const auto v = cl.view(); pbstore::Item it; const bool has = cl.item(slug, it) != nullptr; const bool owned = v.own.count(slug) > 0;
            if (v.phase == pbstore::Client::Phase::Linking) primary.setButtonText(TR("CANCELAR"));
            else if (v.phase == pbstore::Client::Phase::WaitingPayment) primary.setButtonText(TR("CANCELAR ESPERA"));
            else if (owned) primary.setButtonText(TR("LIBERADO"));
            else if (has && it.status == pbstore::Status::Free) primary.setButtonText(TR("PEGAR GRATIS"));
            else if (has && it.status == pbstore::Status::ForSale) primary.setButtonText(TR("COMPRAR ") + juce::String(it.price));
            else primary.setButtonText(TR("VER NA LOJA"));
            primary.setEnabled(!owned || v.phase != pbstore::Client::Phase::Idle);
            secondary.setButtonText(TR("ENTRAR COM A CONTA ED AUDIO")); secondary.setVisible(!v.signedIn);   // conta e "sair" ficam em SETUP, nao aqui
            info = v.signedIn ? juce::String() : TR("Suas compras ficam na sua conta: valem em todas as atualizacoes e reinstalacoes.");
            msg = v.message; code = v.linkCode;
            if (v.updateAvailable) msg = (msg.isEmpty() ? juce::String() : msg + "\n") + TR("Nova versao do PEDAL BOARD: ") + v.latestVersion + TR(" (efeitos novos). Baixe na loja.");
            repaint();
        }
        void paint(juce::Graphics& g) override {
            g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f); g.setColour(pbui::accent.withAlpha(0.7f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f);
            auto r = getLocalBounds().reduced(28); g.setColour(pbui::orange); g.setFont(juce::FontOptions(30.f, juce::Font::bold)); g.drawText(name, r.removeFromTop(44), juce::Justification::centredLeft);
            g.setColour(pbui::text); g.setFont(juce::FontOptions(18.f)); g.drawFittedText(info, r.removeFromTop(30), juce::Justification::centredLeft, 1);
            if (code.isNotEmpty()) { r.removeFromTop(16); g.setFont(juce::FontOptions(18.f)); g.drawText(TR("Confira se o navegador mostra este codigo:"), r.removeFromTop(28), juce::Justification::centredLeft);
                g.setColour(pbui::orange); g.setFont(juce::FontOptions(54.f, juce::Font::bold).withKerningFactor(0.15f)); g.drawText(code, r.removeFromTop(70), juce::Justification::centredLeft); }
            g.setColour(pbui::dim); g.setFont(juce::FontOptions(17.f)); r.removeFromTop(10); g.drawFittedText(msg, r.removeFromTop(90), juce::Justification::topLeft, 4);
        }
        void resized() override { auto r = getLocalBounds().reduced(28); auto bot = r.removeFromBottom(54); close.setBounds(bot.removeFromRight(150)); bot.removeFromRight(14); secondary.setBounds(bot.removeFromRight(330)); bot.removeFromRight(14); primary.setBounds(bot.removeFromRight(300)); }
        pbstore::Client& cl; std::string slug; juce::String name, info, msg, code; juce::TextButton primary, secondary, close;
    };
#endif
    void openStore(const std::string& effectId) {
#if PB_STORE
        if (!store) return; const auto* e = pb::findEffect(effectId); const auto slug = pbstore::storeSlug(effectId); if (slug.empty()) return;
        closeEditor(); editor = std::make_unique<StorePanel>(*store, slug, e ? juce::String(e->name) : juce::String(slug), [this] { juce::MessageManager::callAsync([this] { closeEditor(); }); });
        editorBounds = { 480, 300, 1000, 470 }; addAndMakeVisible(*editor); resized(); search.setVisible(false); store->refresh();
#else
        juce::ignoreUnused(effectId);
#endif
    }
    void toggleBypass(int slot) { if (auto* p = board.pedal(slot); p && locked(p->id())) { openStore(p->id()); return; } if (auto* p = board.pedal(slot)) { p->bypass.store(!p->bypass.load()); flash(juce::String(p->name()) + (p->bypass.load() ? TR(" DESLIGADO") : TR(" LIGADO")), 1200); repaint(); } }
    void removeSlot(int slot) { closeEditor(); auto p = board.remove(slot); if (p) flash(juce::String(p->name()) + TR(" REMOVIDO")); p.reset(); repaint(); }
    void slotMenu(int slot) {
        juce::PopupMenu m; auto* p = board.pedal(slot); if (!p) return;
        m.addItem(1, "Editar"); m.addItem(2, p->bypass.load() ? "Ligar" : "Desligar"); m.addSeparator(); m.addItem(3, TR("Mover para a esquerda"), slot > 0); m.addItem(4, TR("Mover para a direita"), slot < 5); m.addSeparator(); m.addItem(5, TR("Remover da cadeia"));
        m.showMenuAsync(juce::PopupMenu::Options(), [this, slot](int id) { if (id == 1) openEditor(slot); else if (id == 2) toggleBypass(slot); else if (id == 3) { if (swapAllowed(slot, slot - 1)) board.swapSlots(slot, slot - 1); repaint(); } else if (id == 4) { if (swapAllowed(slot, slot + 1)) board.swapSlots(slot, slot + 1); repaint(); } else if (id == 5) removeSlot(slot); });
    }
    std::unique_ptr<pbskin::SkinAmpEditor> makeSkinEditor(pb::Pedal& p) {
        const auto key = skinKey(juce::String(p.name())); const auto si = dotSkins.find(key); if (si == dotSkins.end()) return nullptr;
        pbskin::Layout L; const auto li = dotLayouts.find(key);
        if (li == dotLayouts.end() || !pbskin::Layout::parse(li->second, L)) { L = pbskin::Layout(); L.w = (float) si->second.getWidth(); L.h = (float) si->second.getHeight(); }   // sem layout de knobs: skin ampliada + painel de controles aberto
        return std::make_unique<pbskin::SkinAmpEditor>(p, si->second, std::move(L));
    }
    std::unique_ptr<pb::Pedal> testPedal;
    void skinEditorForTest(const juce::String& slug) {   // verificacao visual (Linux): abre o editor pele ampliada com um pedal de teste
        const auto key = skinKey(slug); if (!dotSkins.count(key)) return; pbskin::Layout L; const auto li = dotLayouts.find(key);
        if (li == dotLayouts.end() || !pbskin::Layout::parse(li->second, L)) { L = pbskin::Layout(); L.w = 1; L.h = 1; for (auto n : { "Distance", "Cone Position", "Angle", "Trim", "Pan" }) { pbskin::Knob k; k.name = n; L.knobs.push_back(k); } }
        testPedal = std::make_unique<pbskin::LayoutTestPedal>(L, juce::String(slug).toUpperCase().replace("-", " ").toStdString()); closeEditor();
        auto ed = makeSkinEditor(*testPedal); if (!ed) return; ed->openMoreForTest(); const double asp = ed->aspect();
        editor = std::make_unique<NativeFrame>(*testPedal, juce::String(testPedal->name()) + "  -  SLOT 1", std::move(ed), asp, [] {}); editorBounds = { 16, 112, 1592, 840 }; addAndMakeVisible(*editor); resized(); search.setVisible(false);
    }
    void openEditor(int slot) {
        auto* p = board.pedal(slot); if (!p) return;
        if (locked(p->id())) { openStore(p->id()); return; }   // travado: nao abre o painel (nem pelo clique no pedal, nem pelo menu Editar); abre a compra
        closeEditor();
        const juce::String title = juce::String(p->name()) + TR("  -  SLOT ") + juce::String(slot + 1);
        auto closer = [this] { juce::MessageManager::callAsync([this] { closeEditor(); }); };
#if PB_BUILTIN_EFFECTS
        if (auto* vp = dynamic_cast<pb::ValoriaPedal*>(p)) {          // interface propria do VALORIA
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::ValoriaHost>(*vp, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1152.0 / 872.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* aep = dynamic_cast<pb::AetherPedal*>(p)) {     // interface propria do AETHER
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::AetherHost>(*aep, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* prp = dynamic_cast<pb::PrismPedal*>(p)) {     // interface propria do PRISM
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::PrismHost>(*prp, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 955.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* vcp = dynamic_cast<pb::VocalPedal*>(p)) {     // interface propria do VALVE ARCHITECT VOCAL
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::VocalHost>(*vcp, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / (84.0 + 855.0 * 1672.0 / 1839.0), closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* bp = dynamic_cast<pb::BassPedal*>(p)) {      // interface propria do VALVE ARCHITECT BASS
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::BassHost>(*bp, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 1025.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* vap = dynamic_cast<pb::ValvePedal*>(p)) {     // interface propria do VALVE ARCHITECT
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::ValveHost>(*vap, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* ep = dynamic_cast<pb::EqPedal*>(p)) {        // interface propria do MORPH-EQ
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::EqHost>(*ep, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* gp = dynamic_cast<pb::GatePedal*>(p)) {      // interface propria do PRECISION GATE
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::GateHost>(*gp, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* chp = dynamic_cast<pb::ChronosPedal*>(p)) {   // interface propria do CHRONOS DELAY
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::ChronosHost>(*chp, board, [p] { return p->bypass.load(); }, [this, p] { p->bypass.store(!p->bypass.load()); repaint(); }, dataFile("chronos")), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* vsp = dynamic_cast<pb::ValveSoloPedal*>(p)) {   // interface propria (skin) do VALVE SOLO DISTORTION
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::ProcessorHost>(*vsp, vsp->processor(), pb::ValveSoloPedal::ids(), pb::ValveSoloPedal::kN, vsp->processor().apvts), 3.0 / 2.0, closer);
            editorBounds = { 200, 112, 1224, 840 };
        } else if (auto* alp = dynamic_cast<pb::AurelioPedal*>(p)) {   // interface propria (skin) do AURELIO LOUZADA DISTORTION
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::ProcessorHost>(*alp, alp->processor(), pb::AurelioPedal::ids(), pb::AurelioPedal::kN, alp->processor().apvts), 16.0 / 9.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else if (auto* sp = dynamic_cast<pb::SustainPedal*>(p)) {   // interface propria do SUSTAIN
            editor = std::make_unique<NativeFrame>(*p, title, std::make_unique<pbpanel::SustainHost>(*sp), 1672.0 / 941.0, closer);
            editorBounds = { 16, 112, 1592, 840 };
        } else
#endif
        if (auto skinEd = makeSkinEditor(*p)) {                 // amp/cabecote/caixa/microfone ED AUDIO: a skin ampliada com os controles pintados funcionando
            const double asp = skinEd->aspect(); editor = std::make_unique<NativeFrame>(*p, title, std::move(skinEd), asp, closer); editorBounds = { 16, 112, 1592, 840 };
        } else {                                               // efeitos externos (plugins)
            editor = std::make_unique<pbui::PedalEditor>(*p, title, closer); editorBounds = { 362, 140, 1270, 590 };
        }
        addAndMakeVisible(*editor); resized(); search.setVisible(false);
    }
    class HelpPanel : public juce::Component {
    public:
        explicit HelpPanel(std::function<void()> closeCb) {
            text.setMultiLine(true, true); text.setReadOnly(true); text.setCaretVisible(false); text.setScrollbarsShown(true); text.setPopupMenuEnabled(false);
            text.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0b0c0d)); text.setColour(juce::TextEditor::textColourId, pbui::text); text.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            text.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack); text.setFont(juce::FontOptions(17.f)); text.setText(juce::String::fromUTF8(i18n::current() == i18n::PT ? kHelpText : i18n::current() == i18n::ES ? kHelpText_es : kHelpText_en), false); addAndMakeVisible(text);
            close.setButtonText(TR("FECHAR")); close.onClick = std::move(closeCb); addAndMakeVisible(close);
        }
        void paint(juce::Graphics& g) override { g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f); g.setColour(pbui::accent.withAlpha(0.7f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f);
            g.setColour(pbui::text); g.setFont(juce::FontOptions(18.f).withKerningFactor(0.1f)); g.drawText(TR("?  AJUDA"), 24, 14, 500, 36, juce::Justification::centredLeft); }
        void resized() override { auto r = getLocalBounds().reduced(20); auto top = r.removeFromTop(44); close.setBounds(top.removeFromRight(100)); r.removeFromTop(6); text.setBounds(r); }
    private:
        juce::TextEditor text; juce::TextButton close;
    };
    void openHelp() {
        closeEditor(); editor = std::make_unique<HelpPanel>([this] { juce::MessageManager::callAsync([this] { closeEditor(); }); }); editorBounds = { 340, 118, 1300, 812 };
        addAndMakeVisible(*editor); resized(); search.setVisible(false);
    }
    void setLanguage(int l) {
        i18n::set(l); dataFile("language.txt").replaceWithText(i18n::code(l));
        search.setTextToShowWhenEmpty(TR("Buscar efeitos..."), pbui::dim);
        if (strip) strip->refreshLanguage();
        const bool wasSetup = (bool) setup; if (wasSetup) juce::MessageManager::callAsync([this] { openSetup(); });
        repaint();
    }
    void closeEditor() { if (editor) { removeChildComponent(editor.get()); editor.reset(); } if (setup) { removeChildComponent(setup.get()); setup.reset(); } search.setVisible(page == 1); repaint(); }
    // PRESETS: guarda e chama a cadeia inteira por nome (arquivos da pasta de dados do app)
    std::unique_ptr<pbui::PresetStore> presets;
    bool presetsOpen() const { return dynamic_cast<pbui::PresetsPanel*>(editor.get()) != nullptr; }
    void openPresets() {
        if (!presets) presets = std::make_unique<pbui::PresetStore>(dataFile("x").getParentDirectory().getChildFile("presets"));
        if (presetsOpen()) { closeEditor(); repaint(); return; }                // segundo clique no botao fecha
        page = 0; pageChanged(); pbui::PresetsPanel::Hooks h;
        h.current = [this] { return pb::saveState(board); };
        h.apply = [this](const juce::XmlElement& x) { currentSnap = -1; baseState.clear(); const bool ok = pb::loadState(board, x); repaint(); return ok; };   // desliga o snapshot aceso (senao ele regravaria o preset por cima)
        h.flash = [this](const juce::String& t, int ms) { flash(t, ms); };
        h.close = [this] { juce::MessageManager::callAsync([this] { closeEditor(); repaint(); }); };
        h.dialogParent = [this]() -> juce::Component* { return this; };
#if PB_STORE
        h.signedIn = [this] { return store && store->signedIn(); };
        h.backup = [this](const juce::String& n, const juce::String& xml, int fx) { if (store) store->uploadTone(n, xml, fx); };
        h.restore = [this](auto ex, auto sv, auto dn) { if (store) store->restoreTones(std::move(ex), std::move(sv), std::move(dn)); };
#endif
        editor = std::make_unique<pbui::PresetsPanel>(*presets, std::move(h)); editorBounds = { 400, 290, 824, 600 };
        addAndMakeVisible(*editor); resized(); search.setVisible(false); editor->grabKeyboardFocus(); repaint();
    }
    void openSetup() {   // audio, MIDI e canal da guitarra, no mesmo painel sobre a cadeia
        closeEditor(); setup = std::make_unique<SetupPanel>(*this); addAndMakeVisible(*setup); resized(); search.setVisible(false);
    }
    void flash(const juce::String& s, int ms = 2600) { status = s; statusUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms; repaint(); }
    int silentTicks = 0;
    void checkInputSignal() {   // entrada em silencio digital por ~3 s = dispositivo/canal errado ou microfone sem permissao
        if (!deviceManager.getCurrentAudioDevice()) { silentTicks = 0; return; }
        if (board.inPeak.load() > 1e-6f) { silentTicks = 0; return; }
        if (++silentTicks == 90) flash(TR("SEM SINAL DE ENTRADA: abra SETUP, escolha a interface da guitarra e o canal (e permita o microfone no macOS)."), 9000);
    }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { savePrefs(); }
    int prefsTick = 0;
    void timerCallback() override {
#if PB_STORE
        if (store && ++storeTick >= 30 * 60) { storeTick = 0; store->checkIfDue(); }   // consulta diaria a loja (a cada 24 h com o app aberto)
#endif
        enforceLocks(); if (++snapTick >= 15) { snapTick = 0; autoUpdateSnap(); } checkInputSignal(); if (++prefsTick >= 300) { prefsTick = 0; savePrefs(); } if (strip) strip->tick(); if (++warnTick == 75) warnBuiltinMic();
        if (dragging && dragSlot >= 0 && page == 0 && visibleSlots() > 6) { const auto q = toSkin(dragPos); const auto v = stripView(); const float old = scrollX; if (q.x < v.getX() + 60.f) scrollX -= 16.f; else if (q.x > v.getRight() - 60.f) scrollX += 16.f; clampScroll(); if (scrollX != old) repaint(); }
        repaint(map({ 0, 104, 1624, 165 })); if (page == 0) repaint(map({ 330, 525, 1260, 30 })), repaint(map({ 1256, 802, 330, 100 })); if (statusUntil && statusUntil < juce::Time::getMillisecondCounter()) { statusUntil = 0; repaint(); } }
    void warnBuiltinMic() {   // a causa mais comum de TR("so microfonia"): entrada = microfone do computador, saida = caixa
        if (!deviceManager.getCurrentAudioDevice()) return; const auto n = deviceManager.getAudioDeviceSetup().inputDeviceName;
        { const auto st = deviceManager.getAudioDeviceSetup(); const auto outN = st.outputDeviceName; auto bt = [](const juce::String& d) { return d.containsIgnoreCase("bluetooth") || d.containsIgnoreCase("airpods") || d.containsIgnoreCase("buds") || d.containsIgnoreCase("hands-free"); };
          if (bt(n) || bt(outN)) { flash(TR("DISPOSITIVO BLUETOOTH (") + (bt(n) ? n : outN) + TR("): lat\xc3\xaancia alta (100 ms ou mais) e taxa baixa. Para tocar, use interface USB/cabo e escolha em SETUP. O rodap\xc3\xa9 mostra a lat\xc3\xaancia."), 20000); return; } }
        if (n.containsIgnoreCase("microphone") || n.containsIgnoreCase("microfone") || n.containsIgnoreCase("built-in") || n.containsIgnoreCase("macbook"))
            flash(TR("ENTRADA = MICROFONE DO COMPUTADOR (") + n + TR("). Para guitarra/baixo escolha a interface em SETUP; com caixa de som perto isso causa microfonia."), 14000);
    }

    // Moldura de uma interface propria de produto: barra com nome, ON/OFF e FECHAR; a interface do produto ocupa o resto (proporcao mantida).
    class NativeFrame : public juce::Component, private juce::Timer {
    public:
        NativeFrame(pb::Pedal& p, juce::String title, std::unique_ptr<juce::Component> c, double aspectRatio, std::function<void()> closeCb) : pedal(p), content(std::move(c)), aspect(aspectRatio) {
            titleLabel.setText(title, juce::dontSendNotification); titleLabel.setFont(juce::FontOptions(17.f)); titleLabel.setColour(juce::Label::textColourId, pbui::text); addAndMakeVisible(titleLabel);
            power.setClickingTogglesState(true); power.setToggleState(!p.bypass.load(), juce::dontSendNotification); power.setColour(juce::TextButton::buttonOnColourId, pbui::on.darker(0.3f)); power.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a2a2a));
            power.onClick = [this] { pedal.bypass.store(!power.getToggleState()); updatePower(); }; addAndMakeVisible(power); updatePower();
            close.setButtonText(TR("FECHAR")); close.onClick = std::move(closeCb); addAndMakeVisible(close); addAndMakeVisible(*content); startTimerHz(10);
#if PB_BUILTIN_EFFECTS
            if (auto* vp = dynamic_cast<pb::ValoriaPedal*>(&p)) {   // VALORIA: painel SMART GATE / TIGHT
                gatePanel = std::make_unique<pbui::GatePanel>(*vp); gateBtn.setButtonText(TR("GATE / TIGHT")); gateBtn.setClickingTogglesState(true); gateBtn.setColour(juce::TextButton::buttonOnColourId, pbui::accent.darker(0.3f));
                gateBtn.setTooltip(TR("SMART GATE (detector de nota x ruido, com LEARN NOISE) e TIGHT (corta graves antes da distor\xc3\xa7\xc3\xa3o).")); gateBtn.onClick = [this] { gatePanel->setVisible(gateBtn.getToggleState()); resized(); };
                addAndMakeVisible(gateBtn); addChildComponent(*gatePanel); }
#endif
            qIdx = p.indexOf("quality");   // VALORIA: QUALITY (zero latencia / 2x / 4x) na barra da moldura
            if (qIdx >= 0) { auto opts = juce::StringArray::fromTokens(p.desc(qIdx).choices, "|", ""); for (int i = 0; i < opts.size(); ++i) quality.addItem(TR("QUALITY: ") + opts[i], i + 1); quality.setSelectedId((int) p.get(qIdx) + 1, juce::dontSendNotification);
                quality.onChange = [this] { pedal.set(qIdx, (float) (quality.getSelectedId() - 1)); }; quality.setTooltip(TR("QUALITY: ZERO LATENCY = 0 ms, sem oversampling (mais aliasing na distor\xc3\xa7\xc3\xa3o pesada). LIVE 2x = ~0,12 ms, bem menos aliasing. PERFORMANCE 4x = ~0,33 ms, o mais limpo (usa mais CPU).")); addAndMakeVisible(quality); }
        }
        void showGate() { if (gatePanel) { gateBtn.setToggleState(true, juce::dontSendNotification); gatePanel->setVisible(true); resized(); } }   // so para a captura de teste
        ~NativeFrame() override { content.reset(); }                // o painel grava o estado final nos parametros ao ser destruido
        void paint(juce::Graphics& g) override { g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f); g.setColour(pbui::accent.withAlpha(0.7f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f); }
        void resized() override {
            auto r = getLocalBounds().reduced(10); auto bar = r.removeFromTop(40); close.setBounds(bar.removeFromRight(100)); bar.removeFromRight(10); power.setBounds(bar.removeFromRight(76)); if (qIdx >= 0) { bar.removeFromRight(10); quality.setBounds(bar.removeFromRight(260)); } if (gatePanel) { bar.removeFromRight(10); gateBtn.setBounds(bar.removeFromRight(130)); 
#if PB_BUILTIN_EFFECTS
                gatePanel->setBounds(getWidth() - pbui::GatePanel::kW - 14, 56, pbui::GatePanel::kW, pbui::GatePanel::kH);
#endif
                 gatePanel->toFront(false); } titleLabel.setBounds(bar);
            r.removeFromTop(6); int w = r.getWidth(), h = (int) (w / aspect); if (h > r.getHeight()) { h = r.getHeight(); w = (int) (h * aspect); }
            content->setBounds(r.withSizeKeepingCentre(w, h));
        }
    private:
        void timerCallback() override { if (qIdx >= 0 && quality.getSelectedId() != (int) pedal.get(qIdx) + 1) quality.setSelectedId((int) pedal.get(qIdx) + 1, juce::dontSendNotification); const bool on = !pedal.bypass.load(); if (power.getToggleState() != on) { power.setToggleState(on, juce::dontSendNotification); updatePower(); } }   // BYPASS dentro do painel tambem atualiza aqui
        void updatePower() { power.setButtonText(power.getToggleState() ? "ON" : "OFF"); repaint(); }
        pb::Pedal& pedal; std::unique_ptr<juce::Component> content; double aspect; juce::Label titleLabel; juce::TextButton power, close; juce::ComboBox quality; int qIdx = -1; juce::TextButton gateBtn; std::unique_ptr<juce::Component> gatePanel;
    };

    // Painel de ajustes: interface de audio/MIDI, canal de entrada da guitarra e ganho de entrada.
    class SetupPanel : public juce::Component {
    public:
        explicit SetupPanel(MainComponent& o) : owner(o), selector(o.deviceManager, 0, 2, 0, 2, true, false, true, false) {
            addAndMakeVisible(selector);
            chan.addItem(TR("Entrada da guitarra: canal 1"), 1); chan.addItem(TR("Entrada da guitarra: canal 2 (INST 2)"), 2); chan.setSelectedId(o.inputChannel.load() + 1, juce::dontSendNotification);
            chan.onChange = [this] { owner.inputChannel.store(chan.getSelectedId() - 1); }; addAndMakeVisible(chan);
            gain.setSliderStyle(juce::Slider::LinearHorizontal); gain.setRange(-24.0, 24.0, 0.1); gain.setValue(o.board.inGainDb.load(), juce::dontSendNotification); gain.setDoubleClickReturnValue(true, 0.0); gain.setTextValueSuffix(" dB");
            gain.setTextBoxStyle(juce::Slider::TextBoxRight, false, 80, 22); gain.onValueChange = [this] { owner.board.inGainDb.store((float) gain.getValue()); }; addAndMakeVisible(gain);
            for (int l = 0; l < 3; ++l) lang.addItem(i18n::name(l), l + 1);
            lang.setSelectedId(i18n::current() + 1, juce::dontSendNotification); lang.setTooltip(TR("Language / Idioma / Idioma"));
            lang.onChange = [this] { owner.setLanguage(lang.getSelectedId() - 1); }; addAndMakeVisible(lang);
            gl.setText(TR("Ganho de entrada"), juce::dontSendNotification); gl.setColour(juce::Label::textColourId, pbui::text); addAndMakeVisible(gl);
            close.setButtonText(TR("FECHAR")); close.onClick = [this] { owner.savePrefs(); juce::MessageManager::callAsync([o = &owner] { o->closeEditor(); }); }; addAndMakeVisible(close);
#if PB_STORE
            acct.setColour(juce::Label::textColourId, pbui::text); addAndMakeVisible(acct); addAndMakeVisible(acctBtn);
            acctBtn.onClick = [this] { if (!owner.store) return; if (owner.store->view().signedIn) owner.store->signOut(); else owner.store->signIn(); };
            refreshAccount();
#endif
            verBtn.setButtonText(TR("VERSOES")); verBtn.setClickingTogglesState(true); verBtn.onClick = [this] { const bool on = verBtn.getToggleState(); vers.setVisible(on); for (juce::Component* c : { (juce::Component*) &selector, (juce::Component*) &chan, (juce::Component*) &gain, (juce::Component*) &gl }) c->setVisible(!on); }; addAndMakeVisible(verBtn);
            vers.setMultiLine(true, false); vers.setReadOnly(true); vers.setCaretVisible(false); vers.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0b0c0d)); vers.setColour(juce::TextEditor::textColourId, pbui::text); vers.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); vers.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 18.f, juce::Font::plain));
            { juce::String t; for (auto& pv : pb::kProductVersions) t << juce::String(pv.name).paddedRight(' ', 34) << "v" << pv.version << "\n"; vers.setText(t, false); } vers.setVisible(false); addChildComponent(vers);
            saveBtn.setButtonText(TR("SALVAR PREFERENCIAS")); saveBtn.onClick = [this] { owner.flash(owner.savePrefs() ? TR("PREFERENCIAS SALVAS (ficam para a proxima vez)") : TR("NAO FOI POSSIVEL SALVAR AS PREFERENCIAS"), 4000); }; addAndMakeVisible(saveBtn);
        }
        void paint(juce::Graphics& g) override { g.setColour(juce::Colour(0xff101213)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 12.f); g.setColour(pbui::accent.withAlpha(0.7f)); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 12.f, 2.f);
            g.setColour(pbui::text); g.setFont(juce::FontOptions(18.f).withKerningFactor(0.1f)); g.drawText(TR("SETUP  -  AUDIO E MIDI"), 20, 10, 600, 30, juce::Justification::centredLeft);
            g.setColour(pbui::dim); g.setFont(juce::FontOptions(14.f)); g.drawText(juce::String("PEDAL BOARD v") + pb::kProductVersions[0].version + "   -   " + TR("versoes de todos os produtos: botao VERSOES"), 20, 38, 600, 20, juce::Justification::centredLeft); }
        void resized() override { auto r = getLocalBounds().reduced(20); auto top = r.removeFromTop(40); close.setBounds(top.removeFromRight(100)); top.removeFromRight(10); saveBtn.setBounds(top.removeFromRight(210)); top.removeFromRight(10); verBtn.setBounds(top.removeFromRight(120)); top.removeFromRight(10); lang.setBounds(top.removeFromRight(170)); r.removeFromTop(8);
            auto row = r.removeFromTop(34); chan.setBounds(row.removeFromLeft(380)); row.removeFromLeft(20); gl.setBounds(row.removeFromLeft(140)); gain.setBounds(row.removeFromLeft(320)); r.removeFromTop(12);
#if PB_STORE
            { auto a = r.removeFromTop(34); acctBtn.setBounds(a.removeFromRight(140)); a.removeFromRight(10); acct.setBounds(a); r.removeFromTop(12); }
#endif
            selector.setBounds(r); vers.setBounds(r.withTop(top.getBottom() + 8)); }
#if PB_STORE
        // Mostra quem esta conectado a conta ED AUDIO (e-mail) e permite entrar/sair.
        void refreshAccount() {
            if (!owner.store) return; const auto v = owner.store->view();
            acct.setText(v.signedIn ? juce::String("ED AUDIO account: ") + (v.email.isNotEmpty() ? v.email : juce::String("connected")) : juce::String("ED AUDIO account: not connected"), juce::dontSendNotification);
            acctBtn.setButtonText(v.phase == pbstore::Client::Phase::Linking ? "WAITING..." : v.signedIn ? "SIGN OUT" : "SIGN IN");
        }
#endif
    private:
        MainComponent& owner; juce::AudioDeviceSelectorComponent selector; juce::ComboBox chan, lang; juce::Slider gain; juce::Label gl; juce::TextButton close, saveBtn, verBtn; juce::TextEditor vers;
#if PB_STORE
        juce::Label acct; juce::TextButton acctBtn;
#endif
    };

    static juce::File dataFile(const char* name) { auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PEDALBOARD"); d.createDirectory(); return d.getChildFile(name); }

    pbui::BrandLook brandLook; pb::Board board; std::unique_ptr<pbui::Strip> strip;
    pb::ExternalEffects external { dataFile("pedalboard-effects.xml") };
    std::unique_ptr<juce::Thread> discover;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Image skinBoard, skinLib; juce::Rectangle<float> skinBounds;
    juce::TextEditor search; std::unique_ptr<juce::TooltipWindow> tooltip;
    std::unique_ptr<juce::Component> editor; pbui::R editorBounds { 362, 140, 1270, 590 }; std::unique_ptr<SetupPanel> setup;
    int page = 0, category = -1, pendingSlot = -1, currentSnap = -1; bool loadedOnce = false;
    std::array<juce::String, 6> snaps;
    juce::String status; juce::uint32 statusUntil = 0;
    int dragSlot = -1; bool dragging = false; juce::Point<int> dragStart, dragPos, lastMouse; int warnTick = 0;
    std::vector<float> l, r; std::atomic<int> inputChannel{1}, nIn{2};   // padrao: canal 2 (INST 2 da interface), limitado aos canais existentes
    friend class SetupPanel;
};
