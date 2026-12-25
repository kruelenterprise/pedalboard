#pragma once
#include "I18n.h"
// PEDAL BOARD - faixa superior da interface: INPUT (knob + medidor) | RECORDER | LEARN TONE | OUTPUT (knob + medidor).
// Desenha por cima da arte (as partes dinamicas sao redesenhadas) e trata os cliques. Coordenadas = pixels da arte (1672 x 941).
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <filesystem>
#include <set>
#include <thread>
#include "Board/Board.h"
#include "Board/State.h"
#include "Board/LearnTone.h"
#include "Pickers.h"

namespace pbui {

class Strip {
public:
    using R = juce::Rectangle<float>;
    struct Hooks {
        std::function<void(const juce::String&, int)> flash;                    // aviso discreto (texto, ms)
        std::function<void(juce::Graphics&, R)> cover;                          // apaga um retangulo da arte (cor do entorno)
        std::function<void()> repaint;
        std::function<void()> openSetup;
        std::function<void()> chainReplaced;                                    // a cadeia foi trocada pelo LEARN TONE (fechar editores, desligar snapshot aceso)
        std::function<juce::Component*()> dialogParent;
        std::function<void(std::unique_ptr<juce::Component>, R)> openOverlay;       // abre um painel proprio sobre a interface
        std::function<void()> closeOverlay;
        std::function<void(pbui::FilePicker::Options, std::function<void(juce::File)>)> pickFile;   // seletor de arquivos do app (File() = cancelado)
    };
    Strip(pb::Board& b, juce::File dataDirectory, Hooks h) : board(b), dir(std::move(dataDirectory)), hk(std::move(h)), alive(std::make_shared<std::atomic<bool>>(true)) {
        request.setMultiLine(false); request.setReturnKeyStartsNewLine(false); request.setFont(juce::FontOptions(14.f)); request.setTextToShowWhenEmpty(TR("Descreva o timbre que voc\xc3\xaa quer (ex.: limpo, estilo Pink Floyd, com reverb)"), pbui::dim);
        request.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack); request.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack); request.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0x66ff9a1f));
        request.setColour(juce::TextEditor::textColourId, pbui::text); request.setColour(juce::TextEditor::highlightColourId, pbui::accent.withAlpha(0.4f)); request.setIndents(2, 3);
        request.onReturnKey = [this] { analyseAndCreate(); };
        formats.registerBasicFormats(); loadSettings(); for (auto& v : liveHist) v = 0.f; refreshTakeNames();
    }
    ~Strip() { *alive = false; }
    bool isBusy() const { return busy; }
    void refreshLanguage() { request.setTextToShowWhenEmpty(TR("Descreva o timbre que voc\xc3\xaa quer (ex.: limpo, estilo Pink Floyd, com reverb)"), pbui::dim); }
    juce::TextEditor request;

    // ---------------------------------------------------------------- por quadro (30 Hz)
    void tick() {
        const float pi = board.inPeak.load(), po = board.outPeak.load();
        mIn = std::max(pi, mIn * 0.86f); mOut = std::max(po, mOut * 0.86f);
        if (pi >= 0.98f) clipIn = 30; else if (clipIn) --clipIn; if (po >= 0.98f) clipOut = 30; else if (clipOut) --clipOut;
        if (board.recording()) { histAcc = std::max(histAcc, pi); if (++histN >= 3) { histN = 0; for (size_t i = 0; i + 1 < liveHist.size(); ++i) liveHist[i] = liveHist[i + 1]; liveHist.back() = histAcc; histAcc = 0.f; } wasRec = true; }
        else if (wasRec) finishTake();
        if (board.guard.tripped.load()) { if (!tripShown) { tripShown = true; hk.flash(TR("MICROFONIA DETECTADA: sa\xc3\xad" "da silenciada. Clique no bot\xc3\xa3o OUTPUT para liberar (abaixe o volume da caixa ou use fones)."), 15000); } } else tripShown = false;
    }

    // ---------------------------------------------------------------- desenho
    void paint(juce::Graphics& g) {
        paintKnob(g, kInKnob, board.inGainDb.load(), mIn, mIn, clipIn > 0, kInMeter, false);
        paintKnob(g, pbui::kOutKnob, board.outGainDb.load(), 0.f, 0.f, clipOut > 0, kOutMeter, true);
        paintRecorder(g); paintLearn(g);
    }
    void paintMetersOnly(juce::Graphics&) {}

    // ---------------------------------------------------------------- mouse (p em pixels da arte). Devolve true se tratou.
    bool down(juce::Point<float> p, const juce::MouseEvent& e) {
        for (int k = 0; k < 2; ++k) { const auto box = k == 0 ? kInKnob : kOutKnob;
            if (box.getCentre().getDistanceFrom(p) < 46.f) { knob = k; knobStartDb = k == 0 ? board.inGainDb.load() : board.outGainDb.load(); knobStartY = e.getPosition().y;
                if (k == 1 && board.guard.tripped.load()) { board.guard.reset(); hk.flash(TR("SA\xc3\x8d" "DA LIBERADA (prote\xc3\xa7\xc3\xa3o rearmada)"), 2500); }
                if (e.getNumberOfClicks() >= 2) { setGain(k, 0.f); knobStartDb = 0.f; } return true; } }
        if (kRecVol.contains(p)) { knob = 2; knobStartDb = board.recOutDb.load(); knobStartY = e.getPosition().y; if (e.getNumberOfClicks() >= 2) { board.recOutDb.store(0.f); knobStartDb = 0.f; } return true; }
        if (markerHit(p, e)) return true;
        if (kRecBar.contains(p)) { if (seekTo(p)) { barDrag = true; return true; } }
        return false;
    }
    // ---- marcadores A (inicio) e B (fim) do loop: arraste na barra de posicao; duplo clique no marcador volta ao inicio/fim do take
    struct LoopFr { double a = 0.0, b = 1.0; bool set = false; };
    LoopFr loopFractions() {
        auto& ar = board.active(); LoopFr r; if (board.recording() || !ar.hasTake()) return r; const auto t = ar.current(); const double len = (double) t.end() - (double) t.start();
        if (len > 0 && t.loopB > t.loopA) { r.a = std::clamp(((double) t.loopA - (double) t.start()) / len, 0.0, 1.0); r.b = std::clamp(((double) t.loopB - (double) t.start()) / len, 0.0, 1.0); r.set = true; } return r; }
    double minGapFraction() { const auto t = board.active().current(); const double len = (double) t.end() - (double) t.start(); return len > 0 ? std::min(0.5, 0.1 * (double) t.sampleRate / len) : 0.0; }   // o loop tem no minimo 0,1 s
    float markerX(double f) const { return kRecBar.getX() + kRecBar.getWidth() * (float) f; }
    void commitLoop(double fa, double fb) {
        for (auto* rc : { &board.recDry, &board.recWet }) { if (!rc->hasTake()) continue; const auto t = rc->current(); const double len = (double) t.end() - (double) t.start();
            if (fa <= 0.0005 && fb >= 0.9995) { rc->setLoopAB(0, 0); continue; }
            uint64_t a = t.start() + (uint64_t) std::llround(fa * len), b = t.start() + (uint64_t) std::llround(fb * len); b = std::min<uint64_t>(b, t.end()); a = std::max<uint64_t>(a, t.start()); rc->setLoopAB(a, b); } }
    bool markerHit(juce::Point<float> p, const juce::MouseEvent& e) {
        if (board.recording() || !board.recorderReady() || !board.active().hasTake() || !board.active().loopEnabled() || !kRecBar.expanded(10.f, 8.f).contains(p)) return false;
        const auto f = loopFractions(); const float da = std::abs(p.x - markerX(f.a)), db = std::abs(p.x - markerX(f.b)); if (std::min(da, db) > 10.f) return false;
        const int which = da < db ? 0 : (db < da ? 1 : (p.x < markerX(f.a) ? 0 : 1));
        if (e.getNumberOfClicks() >= 2) { commitLoop(which == 0 ? 0.0 : f.a, which == 1 ? 1.0 : f.b); hk.flash(which == 0 ? TR("MARCADOR A: voltou ao in\xc3\xad" "cio do take") : TR("MARCADOR B: voltou ao fim do take"), 1800); hk.repaint(); return true; }
        markerDrag = which; dragA = f.a; dragB = f.b; hk.repaint(); return true; }
    juce::String clock(double f) { const auto t = board.active().current(); const double sr = std::max(1, t.sampleRate); const double s = f * ((double) t.end() - (double) t.start()) / sr; return juce::String::formatted("%d:%04.1f", (int) (s / 60.0), std::fmod(s, 60.0)); }
    bool drag(const juce::MouseEvent& e, juce::Point<float> p) {
        if (knob == 2) { const float p0 = (knobStartDb + 60.f) / 72.f; const float p = std::clamp(p0 + (float) (knobStartY - e.getPosition().y) * 0.01f, 0.f, 1.f); board.recOutDb.store(p <= 0.005f ? -60.f : std::round((-60.f + 72.f * p) * 2.f) / 2.f); hk.flash(board.recOutDb.load() <= -60.f ? juce::String(TR("VOLUME DO GRAVADOR: MUDO")) : TR("VOLUME DO GRAVADOR ") + juce::String(board.recOutDb.load(), 1) + " dB", 800); hk.repaint(); return true; }
        if (knob >= 0) { setGain(knob, std::round(std::clamp(knobStartDb + (float) (knobStartY - e.getPosition().y) * 0.25f, -24.f, 24.f) * 10.f) / 10.f); hk.flash(juce::String(knob == 0 ? TR("ENTRADA ") : TR("SA\xc3\x8d" "DA ")) + juce::String(knob == 0 ? board.inGainDb.load() : board.outGainDb.load(), 1) + " dB", 800); return true; }
        if (markerDrag >= 0) { const double fr = std::clamp(((double) p.x - (double) kRecBar.getX()) / (double) kRecBar.getWidth(), 0.0, 1.0), g = minGapFraction();
            if (markerDrag == 0) dragA = std::clamp(fr, 0.0, std::max(0.0, dragB - g)); else dragB = std::clamp(fr, std::min(1.0, dragA + g), 1.0);
            hk.flash("A " + clock(dragA) + "  ->  B " + clock(dragB), 700); hk.repaint(); return true; }
        if (barDrag) { seekTo(p); return true; }
        return false;
    }
    bool up(juce::Point<float> p, const juce::MouseEvent&) {
        if (knob >= 0) { knob = -1; return true; } if (barDrag) { barDrag = false; return true; }
        if (markerDrag >= 0) { const double a = dragA, b = dragB; markerDrag = -1; commitLoop(a, b);
            if (a > 0.0005 || b < 0.9995) { board.setLoop(true); hk.flash(TR("LOOP LIGADO: ") + "A " + clock(a) + "  ->  B " + clock(b), 2500); } else hk.flash(TR("LOOP: take inteiro"), 1800); hk.repaint(); return true; }
        if (R(440.f, 126.f, 288.f, 22.f).contains(p) && !board.recording() && board.recorderReady()) {   // clique no texto de estado: alterna COMO GRAVADO / REAMP
            const bool toWet = board.playMode.load() != (int) pb::Board::PlayMode::WetAsRecorded; board.playMode = toWet ? (int) pb::Board::PlayMode::WetAsRecorded : (int) pb::Board::PlayMode::DryThroughChain;
            hk.flash(toWet ? TR("REPRODUZIR: WET COMO GRAVADO") : TR("REPRODUZIR: DRY PELA CADEIA"), 2500); hk.repaint(); return true; }
        for (int i = 0; i < 5; ++i) if (kRecBtn[i].contains(p)) { recButton(i); return true; }
        if (kRecDownload.contains(p)) { downloadTake(); return true; }
        if (kRecFolder.contains(p)) { openTakes(); return true; } if (kRecTrash.contains(p)) { if (board.recDry.hasTake() && !board.recording()) openTakes(true); else hk.flash(TR("N\xc3\x83O H\xc3\x81 TAKE PARA APAGAR"), 2500); return true; }
        if (R(kLtUpload.getRight() - 34.f, kLtUpload.getY() + 6.f, 24.f, 24.f).contains(p) && refFile != juce::File() && !busy) { clearReference(); return true; } if (kLtUpload.contains(p)) { chooseReference(); return true; } if (kLtGo.contains(p)) { analyseAndCreate(); return true; } if (kLtGear.contains(p)) { gearMenu(); return true; }
        return false;
    }
    bool wantsPoint(juce::Point<float> p) const { return kInKnob.expanded(8).contains(p) || kOutKnob.expanded(8).contains(p) || kRecPanel.contains(p) || kLtPanel.contains(p); }

    juce::String tooltip(juce::Point<float> p) const {
        if (kInKnob.expanded(8).contains(p)) return TR("INPUT: ganho de entrada (-24 a +24 dB). Arraste para cima/baixo; duplo clique volta a 0 dB. Se o medidor ficar vermelho, abaixe.");
        if (kInMeter.contains(p)) return TR("Medidor da entrada (pico). Vermelho = estourando: abaixe o INPUT ou o ganho da interface.");
        if (kOutKnob.expanded(8).contains(p)) return board.guard.tripped.load() ? TR("Microfonia detectada: a sa\xc3\xad" "da est\xc3\xa1 silenciada. Clique aqui para liberar (depois de abaixar a caixa ou usar fones).") : TR("OUTPUT: volume de sa\xc3\xad" "da (-24 a +24 dB). Arraste; duplo clique volta a 0 dB. Clique tamb\xc3\xa9m rearma a prote\xc3\xa7\xc3\xa3o contra microfonia.");
        if (kOutMeter.contains(p)) return TR("Medidor da sa\xc3\xad" "da (pico, esquerdo e direito).");
        const juce::String tb[5] = { TR("REC: grava a entrada (DRY) e a sa\xc3\xad" "da final (WET) da cadeia. Clique de novo para parar. At\xc3\xa9 10 minutos."), TR("PLAY: toca o take. DRY = o take entra na cadeia (voc\xc3\xaa ouve o timbre com ele); WET = toca como foi gravado. Escolha no \xc3\xad" "cone da pasta."), TR("PAUSE: pausa a reprodu\xc3\xa7\xc3\xa3o."), TR("STOP: para a grava\xc3\xa7\xc3\xa3o ou a reprodu\xc3\xa7\xc3\xa3o e volta ao in\xc3\xad" "cio."), TR("LOOP: repete o take.") };
        for (int i = 0; i < 5; ++i) if (kRecBtn[i].contains(p)) return tb[i];
        if (kRecVol.contains(p)) return TR("VOLUME DE SA\xc3\x8d" "DA DO GRAVADOR: s\xc3\xb3 do take que est\xc3\xa1 tocando (o som ao vivo continua pelo INPUT/OUTPUT). Todo apagado = MUDO; todo aceso = +12 dB; 0 dB fica a 83 %. Arraste para cima/baixo; duplo clique volta a 0 dB. Acima de 0 dB o pico pode cortar.");
        if (R(440.f, 126.f, 288.f, 22.f).contains(p)) return TR("Clique aqui para alternar: COMO GRAVADO (toca o take do jeito que foi gravado: em bypass, toca bypass) ou DRY PELA CADEIA (reamp: o take entra na cadeia e recebe os efeitos atuais).");
        if (board.active().loopEnabled() && kRecBar.expanded(10.f, 8.f).contains(p)) { auto* self = const_cast<Strip*>(this); const auto f = self->loopFractions(); if (std::min(std::abs(p.x - markerX(f.a)), std::abs(p.x - markerX(f.b))) <= 10.f) return TR("Marcador do loop: arraste A (in\xc3\xad" "cio) ou B (fim) para escolher o trecho que repete. Duplo clique volta ao in\xc3\xad" "cio/fim do take."); }
        if (kRecBar.contains(p)) return TR("Posi\xc3\xa7\xc3\xa3o no take. Arraste para avan\xc3\xa7" "ar ou voltar.");
        if (kRecDownload.contains(p)) return TR("BAIXAR: salva o take selecionado (WAV 24 bits, com a cadeia/WET) direto na pasta Downloads. Para escolher outra pasta ou baixar o DRY, use o painel de takes (pasta).");
        if (kRecFolder.contains(p)) return TR("Takes: abre o painel para escolher, ouvir, importar WAV, exportar DRY/WET, modo de reprodu\xc3\xa7\xc3\xa3o e apagar.");
        if (kRecTrash.contains(p)) return TR("Apagar o take selecionado (confirma na linha do painel de takes).");
        if (kRecTime.contains(p)) return TR("Tempo atual / dura\xc3\xa7\xc3\xa3o m\xc3\xa1xima da grava\xc3\xa7\xc3\xa3o (10 min).");
        if (kLtRequest.contains(p)) return TR("Escreva o timbre que voc\xc3\xaa quer (instrumento, estilo, ambiente). Enter = ANALISAR E CRIAR.");
        if (R(kLtUpload.getRight() - 34.f, kLtUpload.getY() + 6.f, 24.f, 24.f).contains(p) && refFile != juce::File()) return TR("Remover o \xc3\xa1udio de refer\xc3\xaancia (o LEARN TONE volta a usar s\xc3\xb3 o texto do pedido).");
        if (kLtUpload.contains(p)) return TR("Envie a m\xc3\xbasica/\xc3\xa1udio de refer\xc3\xaancia (MP3, WAV, FLAC, AIFF). A an\xc3\xa1lise \xc3\xa9 feita no seu computador; o \xc3\xa1udio nunca \xc3\xa9 enviado.");
        if (kLtGo.contains(p)) return TR("ANALISAR E CRIAR: mede a refer\xc3\xaancia e monta a cadeia do timbre pedido (com IA se houver chave; sen\xc3\xa3o, plano offline). Voc\xc3\xaa pode DESFAZER pela engrenagem.");
        if (kLtGear.contains(p)) return TR("Ajustes do LEARN TONE: chave da IA, modelo, modo offline, desfazer o \xc3\xbaltimo timbre e privacidade.");
        if (kLtPanel.contains(p)) return TR("LEARN TONE: a IA prepara o timbre a partir da sua refer\xc3\xaancia e do que voc\xc3\xaa pedir.");
        return {};
    }

    // ---------------------------------------------------------------- LEARN TONE (publico para testes manuais)
    void testImport(const juce::File& f) { board.recDry.importWav(f.getFullPathName().toStdString(), f.getFileNameWithoutExtension().toStdString()); board.recDry.refreshPeaks(); }   // so para capturas de teste
    void testOpenTakes(bool ask) { openTakes(ask); }
    void testDownload() { downloadTake(); }   // so para verificacao automatica
    bool hasUndo() const { return undoState.isNotEmpty(); }
    juce::String lastPlanNotes;

private:
    // ---- knobs/medidores
    void setGain(int k, float db) { (k == 0 ? board.inGainDb : board.outGainDb).store(db); hk.repaint(); }
    void paintKnob(juce::Graphics& g, R box, float db, float levelL, float levelR, bool clip, R meter, bool isOut) {
        if (isOut) { mOutLv = std::max(board.outPeakL.load(), mOutLv * 0.86f); mOutRv = std::max(board.outPeakR.load(), mOutRv * 0.86f); levelL = mOutLv; levelR = mOutRv; }
        const auto c = box.getCentre(); const float pi = juce::MathConstants<float>::pi;
        g.setColour(juce::Colour(0xff0e0a07)); g.fillRect(R(c.x - 52.f, c.y - 50.f, 104.f, 100.f)); g.setColour(juce::Colour(0xff120e0a)); g.fillRect(R(c.x - 46.f, c.y + 38.f, 92.f, 28.f));   // fundo escuro da arte bronze (a media das bordas pegaria o aro claro)
        const float rr = 44.f, lim = pi * 0.75f; juce::Path track; track.addCentredArc(c.x, c.y, rr, rr, 0.f, -lim, lim, true);
        g.setColour(juce::Colour(0xff2b2d30)); g.strokePath(track, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float ang = juce::jlimit(-1.f, 1.f, db / 24.f) * lim; juce::Path lit; lit.addCentredArc(c.x, c.y, rr, rr, 0.f, std::min(0.f, ang), std::max(0.f, ang), true);
        g.setColour(pbui::orange); g.strokePath(lit, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0xff6b6e72)); g.fillEllipse(c.x - 1.5f, c.y - rr - 1.5f, 3.f, 3.f);
        juce::ColourGradient grad(juce::Colour(0xff9a9ca0), c.x - 16, c.y - 20, juce::Colour(0xff1d1e20), c.x + 20, c.y + 24, false); g.setGradientFill(grad); g.fillEllipse(c.x - 31, c.y - 31, 62, 62);
        g.setColour(juce::Colour(0xff050506)); g.drawEllipse(c.x - 31, c.y - 31, 62, 62, 1.5f);
        g.setColour(pbui::orange); juce::Path tick; tick.addRoundedRectangle(-1.6f, -27.f, 3.2f, 13.f, 1.6f); g.fillPath(tick, juce::AffineTransform::rotation(ang).translated(c.x, c.y));
        g.setColour(isOut && board.guard.tripped.load() ? juce::Colour(0xffff5a4a) : pbui::text); g.setFont(juce::FontOptions(15.f)); g.drawText(isOut && board.guard.tripped.load() ? "MUTE" : juce::String(db, 1) + " dB", R(c.x - 44.f, c.y + 40.f, 88.f, 20.f), juce::Justification::centred);
        // medidor: 2 colunas x 22 segmentos
        g.setColour(juce::Colour(0xff08090a)); g.fillRoundedRectangle(meter.reduced(2.f, 2.f), 3.f);
        for (int col = 0; col < 2; ++col) { const float lv = col == 0 ? levelL : levelR; const float d = juce::Decibels::gainToDecibels(lv, -60.f);
            for (int s = 0; s < 22; ++s) { const bool on = d > -60.f + (float) s * (60.f / 22.f) + 1.f; const float y = meter.getBottom() - 7.f - (float) s * 4.45f;
                const auto base = s >= 20 ? juce::Colour(0xffe8352a) : (s >= 14 ? juce::Colour(0xfff0b21a) : juce::Colour(0xff3fcf6a));
                g.setColour(on ? base : base.withAlpha(0.14f)); g.fillRect(meter.getX() + 5.f + (float) col * 10.5f, y, 8.f, 3.4f); } }
        if (clip) { g.setColour(juce::Colour(0xffff3b30)); g.fillEllipse(meter.getCentreX() - 3.f, meter.getY() - 1.f, 6.f, 6.f); }
    }

    // ---- gravador
    static juce::String hms(double s) { const int t = (int) std::max(0.0, s); return juce::String::formatted("%02d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60); }
    void paintRecorder(juce::Graphics& g) {
        const bool rec = board.recording(); auto& ar = board.active(); const auto st = ar.getState();
        hk.cover(g, kRecDot); g.setColour(rec ? juce::Colour(0xffff2a22) : juce::Colour(0xff5a1210)); g.fillEllipse(kRecDot.reduced(3.f)); if (rec && ((juce::Time::getMillisecondCounter() / 500) & 1)) { g.setColour(juce::Colour(0x55ff2a22)); g.fillEllipse(kRecDot.expanded(1.f)); }
        { juce::String stt; juce::Colour sc = pbui::dim; const bool wetMode = board.playMode.load() == 1; if (rec) { stt = TR("\xe2\x97\x8f GRAVANDO (entrada DRY + sa\xc3\xad" "da WET)"); sc = juce::Colour(0xffff4a3a); } else if (st == prismrec::State::Play) { stt = TR("\xe2\x96\xb6 TOCANDO O TAKE (") + (wetMode ? "WET" : TR("DRY pela cadeia")) + ")" + (board.recOutDb.load() <= -60.f ? TR("  |  VOL MUDO") : ""); sc = pbui::orange; }
          else if (st == prismrec::State::Paused) { stt = TR("\xe2\x9d\x9a\xe2\x9d\x9a PAUSADO"); sc = pbui::orange; } else stt = TR("AO VIVO (o gravador est\xc3\xa1 parado)");
          g.setColour(juce::Colour(0xff120f0c)); g.fillRect(R(440.f, 126.f, 288.f, 22.f)); g.setColour(sc); g.setFont(juce::FontOptions(13.f, juce::Font::bold)); g.drawText(stt, R(440.f, 127.f, 286.f, 20.f), juce::Justification::centredRight); }
        hk.cover(g, kRecTime); g.setColour(pbui::text); g.setFont(juce::FontOptions(14.f)); g.drawText(hms(board.recSeconds()) + " / 10:00:00", kRecTime, juce::Justification::centredLeft);
        hk.cover(g, kRecWave.expanded(1.f)); g.setColour(juce::Colour(0xff0b0c0d)); g.fillRoundedRectangle(kRecWave, 6.f); g.setColour(juce::Colour(0xff2c2e31)); g.drawRoundedRectangle(kRecWave, 6.f, 1.2f);
        const auto inner = kRecWave.reduced(6.f, 6.f); const float midY = inner.getCentreY(), hh = inner.getHeight() * 0.5f; g.setColour(juce::Colour(0xfff08a1c));
        if (rec) { for (size_t i = 0; i < liveHist.size(); ++i) { const float x = inner.getX() + inner.getWidth() * (float) i / (float) liveHist.size(); const float a = juce::jlimit(0.f, 1.f, liveHist[i]) * hh; g.drawLine(x, midY - a, x, midY + a, 1.2f); } g.setFont(juce::FontOptions(11.f)); g.setColour(juce::Colour(0xffff4a3a)); g.drawText("REC", kRecWave.reduced(8.f, 3.f), juce::Justification::topRight); }
        else { const auto pk = ar.peaks(); if (!pk.empty()) { const int w = (int) inner.getWidth(); for (int x = 0; x < w; ++x) { const auto& q = pk[(size_t) ((double) x / w * (double) pk.size())]; const float lo = juce::jlimit(-1.f, 1.f, q.first), hi = juce::jlimit(-1.f, 1.f, q.second); g.drawLine(inner.getX() + (float) x, midY - hi * hh, inner.getX() + (float) x, midY - lo * hh + 0.5f, 1.f); } }
               else { g.setFont(juce::FontOptions(11.f)); g.setColour(pbui::dim); g.drawText(TR("sem take: aperte REC"), kRecWave, juce::Justification::centred); } }
        { g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(R(kRecVol.getX() - 2.f, kRecVol.getY() - 2.f, kRecVol.getWidth() + 8.f, kRecVol.getHeight() + 4.f), 6.f); const auto c = kRecVol.getCentre().translated(0.f, 3.f); const float db = board.recOutDb.load(), lim = juce::MathConstants<float>::pi * 0.75f, pos = db <= -60.f ? 0.f : juce::jlimit(0.f, 1.f, (db + 60.f) / 72.f), ang = -lim + pos * 2.f * lim;
          g.setColour(pbui::dim); g.setFont(juce::FontOptions(10.5f, juce::Font::bold)); g.drawText("VOL", R(kRecVol.getX(), kRecVol.getY() - 1.f, kRecVol.getWidth(), 12.f), juce::Justification::centred);
          juce::Path tr; tr.addCentredArc(c.x, c.y, 19.f, 19.f, 0.f, -lim, lim, true); g.setColour(juce::Colour(0xff2b2d30)); g.strokePath(tr, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
          if (pos > 0.f) { juce::Path lt; lt.addCentredArc(c.x, c.y, 19.f, 19.f, 0.f, -lim, ang, true); g.setColour(pbui::orange); g.strokePath(lt, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }   // zerado: sem LED; maximo: contorno todo aceso
          juce::ColourGradient gr(juce::Colour(0xff9a9ca0), c.x - 8, c.y - 10, juce::Colour(0xff1d1e20), c.x + 10, c.y + 12, false); g.setGradientFill(gr); g.fillEllipse(c.x - 14.f, c.y - 14.f, 28.f, 28.f); g.setColour(juce::Colour(0xff050506)); g.drawEllipse(c.x - 14.f, c.y - 14.f, 28.f, 28.f, 1.2f);
          g.setColour(pbui::orange); juce::Path tk; tk.addRoundedRectangle(-1.2f, -13.f, 2.4f, 7.f, 1.2f); g.fillPath(tk, juce::AffineTransform::rotation(ang).translated(c.x, c.y));
          g.setColour(pbui::text); g.setFont(juce::FontOptions(11.f)); g.drawText(db <= -60.f ? juce::String("MUTE") : (db > 0.05f ? "+" : "") + juce::String(db, 1), R(kRecVol.getX() - 2.f, kRecVol.getBottom() - 12.f, kRecVol.getWidth() + 4.f, 12.f), juce::Justification::centred); }
        const double fr = takeFraction(); hk.cover(g, kRecBar); g.setColour(juce::Colour(0xff4a4d50)); g.fillRoundedRectangle(kRecBar.getX(), kRecBar.getCentreY() - 1.5f, kRecBar.getWidth(), 3.f, 1.5f);
        g.setColour(juce::Colour(0xff9a9da1)); g.fillRoundedRectangle(kRecBar.getX(), kRecBar.getCentreY() - 1.5f, kRecBar.getWidth() * (float) fr, 3.f, 1.5f);   // progresso: neutro (o laranja e so do loop)
        const bool loopShow = board.recorderReady() && !rec && ar.hasTake() && ar.loopEnabled();
        double la = 0.0, lb = 1.0; bool lset = false;
        if (loopShow) { auto f = loopFractions(); if (markerDrag >= 0) { f.a = dragA; f.b = dragB; f.set = true; } la = f.a; lb = f.b; lset = f.set;
            const float xa = markerX(la), xb = markerX(lb); g.setColour(pbui::orange); g.fillRoundedRectangle(xa, kRecBar.getCentreY() - 2.f, std::max(2.f, xb - xa), 4.f, 2.f); }   // LED laranja: SO entre A e B
        g.setColour(juce::Colour(0xfff3ece0)); g.fillEllipse(kRecBar.getX() + kRecBar.getWidth() * (float) fr - 6.f, kRecBar.getCentreY() - 6.f, 12.f, 12.f);
        if (loopShow) {   // marcadores A / B: so com o LOOP ligado
            const float xa = markerX(la), xb = markerX(lb), cy = kRecBar.getCentreY();
            for (int k = 0; k < 2; ++k) { const float x = k == 0 ? xa : xb; const auto col = lset ? pbui::orange : juce::Colour(0xffb9bcc0);
                g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(x - 3.f, cy - 9.f, 6.f, 18.f, 2.f); g.setColour(col); g.fillRoundedRectangle(x - 1.6f, cy - 8.f, 3.2f, 16.f, 1.4f);
                g.setFont(juce::FontOptions(10.5f, juce::Font::bold)); g.drawText(k == 0 ? "A" : "B", R(x - 8.f, kRecBar.getBottom() + 1.f, 16.f, 11.f), juce::Justification::centred); } }
        auto mark = [&](int i, bool on) { if (!on) return; g.setColour(pbui::orange.withAlpha(0.22f)); g.fillRoundedRectangle(kRecBtn[i], 8.f); g.setColour(pbui::orange); g.drawRoundedRectangle(kRecBtn[i].reduced(1.f), 8.f, 2.4f); };
        mark(0, rec); mark(1, st == prismrec::State::Play); mark(2, st == prismrec::State::Paused); mark(4, ar.loopEnabled());
        { const bool can = board.recorderReady() && !rec && ar.hasTake(); hk.cover(g, kRecDownload.expanded(1.f)); const auto b = kRecDownload.reduced(1.f);
          g.setColour(juce::Colour(0xff0c0d0f)); g.fillRoundedRectangle(b, 7.f); g.setColour(can ? pbui::orange : juce::Colour(0xff4a4d50)); g.drawRoundedRectangle(b, 7.f, 1.6f);
          const auto c = b.getCentre(); juce::Path ic; ic.startNewSubPath(c.x, c.y - 9.f); ic.lineTo(c.x, c.y + 3.f); ic.startNewSubPath(c.x - 6.f, c.y - 3.f); ic.lineTo(c.x, c.y + 3.f); ic.lineTo(c.x + 6.f, c.y - 3.f);
          ic.startNewSubPath(c.x - 9.f, c.y + 7.f); ic.lineTo(c.x + 9.f, c.y + 7.f); g.strokePath(ic, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
        if (!board.recorderReady()) { g.setColour(juce::Colour(0xb00b0c0d)); g.fillRoundedRectangle(kRecPanel.reduced(6.f), 10.f); g.setColour(pbui::dim); g.setFont(juce::FontOptions(13.f)); g.drawText(TR("gravador indispon\xc3\xadvel (sem \xc3\xa1udio)"), kRecPanel, juce::Justification::centred); }
        else if (st == prismrec::State::Error) { g.setColour(juce::Colour(0xffff5a4a)); g.setFont(juce::FontOptions(12.f)); g.drawText(juce::String(ar.lastError()), R(kRecPanel.getX() + 300.f, 92.f, 300.f, 18.f), juce::Justification::centredRight); }
    }
    double takeFraction() { auto& ar = board.active(); if (board.recording() || !ar.hasTake()) return 0.0; const auto t = ar.current(); const double len = (double) (t.end() - t.start()); if (len <= 0) return 0.0; return std::clamp(((double) ar.positionFrames() - (double) t.start()) / len, 0.0, 1.0); }
    bool seekTo(juce::Point<float> p) {
        if (board.recording() || !board.recorderReady()) return false; auto& a = board.active(); if (!a.hasTake()) return false; const auto t = a.current();
        const double f = std::clamp(((double) p.x - (double) (kRecBar.getX())) / (double) kRecBar.getWidth(), 0.0, 1.0); const int64_t fr = (int64_t) t.start() + (int64_t) (f * (double) (t.end() - t.start()));
        board.recDry.seekFrame(fr); board.recWet.seekFrame(fr); hk.repaint(); return true;
    }
    void recButton(int i) {
        if (!board.recorderReady()) { hk.flash(TR("GRAVADOR INDISPON\xc3\x8dVEL: sem dispositivo de \xc3\xa1udio ativo"), 4000); return; }
        switch (i) {
            case 0: if (board.recording()) { board.recStop(); hk.flash(TR("GRAVA\xc3\x87\xc3\x83O PARADA: salvando o take..."), 2500); }
                    else { knownDry = ids(board.recDry); knownWet = ids(board.recWet); if (board.recStart()) hk.flash(TR("GRAVANDO (entrada DRY + sa\xc3\xad" "da WET)"), 2500); else hk.flash(TR("N\xc3\x83O FOI POSSÍVEL GRAVAR: ") + juce::String(board.recDry.lastError()), 5000); } break;
            case 1: if (!board.active().hasTake()) hk.flash(TR("SEM TAKE: grave primeiro (REC) ou importe um WAV (pasta)"), 3500); else if (!board.play()) hk.flash(TR("N\xc3\x83O FOI POSSÍVEL TOCAR O TAKE"), 3000); else if (board.playMode.load() == (int) pb::Board::PlayMode::DryThroughChain) hk.flash(TR("TOCANDO O TAKE DRY PELA CADEIA (a entrada ao vivo fica em sil\xc3\xaancio)"), 3500); break;
            case 2: board.pausePlay(); break; case 3: board.stopAll(); break;
            default: { const bool on = !board.recDry.loopEnabled(); board.setLoop(on); hk.flash(on ? TR("LOOP LIGADO") : TR("LOOP DESLIGADO"), 1200); } }
        hk.repaint();
    }
    static std::set<std::string> ids(prismrec::Recorder& r) { std::set<std::string> s; for (auto& t : r.takes()) s.insert(t.id); return s; }
    void finishTake() {   // chamado no tick depois de parar: quando os arquivos aparecem, os dois (DRY e WET) recebem o mesmo nome e ficam selecionados
        std::string d, w; for (auto& t : board.recDry.takes()) if (!knownDry.count(t.id)) d = t.id; for (auto& t : board.recWet.takes()) if (!knownWet.count(t.id)) w = t.id;
        if (d.empty() && w.empty()) { if (++waitTake > 90) { wasRec = false; waitTake = 0; } return; }
        if ((d.empty() || w.empty()) && ++waitTake < 90) return;
        wasRec = false; waitTake = 0; const std::string name = juce::Time::getCurrentTime().formatted("Take %d-%m %H:%M:%S").toStdString();
        if (!d.empty()) { board.recDry.renameTake(d, name); board.recDry.selectTake(d); board.recDry.refreshPeaks(); } if (!w.empty()) { board.recWet.renameTake(w, name); board.recWet.selectTake(w); board.recWet.refreshPeaks(); }
        hk.flash(TR("TAKE SALVO: ") + juce::String(name), 3000); hk.repaint();
    }
    void refreshTakeNames() {}
    void selectByName(const std::string& name) { for (auto& t : board.recDry.takes()) if (t.name == name) board.recDry.selectTake(t.id); for (auto& t : board.recWet.takes()) if (t.name == name) board.recWet.selectTake(t.id); board.recDry.refreshPeaks(); board.recWet.refreshPeaks(); hk.repaint(); }
    // ---- takes: painel proprio (no lugar de menu + janelas de sistema)
    void openTakes(bool askDeleteSelected = false) { if (!board.recorderReady() || !hk.openOverlay) return; hk.openOverlay(std::make_unique<TakesPanel>(*this, askDeleteSelected), R(380, 270, 1050, 560)); }
    void selectTake(const prismrec::Take& t) {
        board.stopAll(); if (!t.name.empty()) selectByName(t.name); board.recDry.selectTake(t.id); board.recDry.refreshPeaks(); hk.repaint(); }
    void importWav() {
        pbui::FilePicker::Options o; o.title = TR("Importar \xc3\xa1udio WAV"); o.primary = TR("IMPORTAR"); o.patterns = "*.wav"; o.start = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        hk.pickFile(o, [this](juce::File f) { if (f != juce::File()) {
            const auto before = ids(board.recDry); if (!board.recDry.importWav(f.getFullPathName().toStdString(), f.getFileNameWithoutExtension().toStdString())) hk.flash(TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL IMPORTAR: ") + juce::String(board.recDry.lastError()), 6000);
            else { for (auto& t : board.recDry.takes()) if (!before.count(t.id)) board.recDry.selectTake(t.id); board.recDry.refreshPeaks(); board.playMode = (int) pb::Board::PlayMode::DryThroughChain; hk.flash(TR("IMPORTADO: ") + f.getFileNameWithoutExtension() + TR(" (toca como DRY pela cadeia)"), 4000); } }
            openTakes(); });
    }
    void exportTake(bool wet) {
        auto& r = wet ? board.recWet : board.recDry; if (!r.hasTake()) return; const auto id = r.selectedId(); const auto nm = juce::String(r.current().name);
        pbui::FilePicker::Options o; o.title = wet ? TR("Exportar take WET (com a cadeia)") : juce::String(TR("Exportar take DRY (entrada)")); o.primary = TR("EXPORTAR"); o.patterns = "*.wav"; o.save = true; o.start = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        o.defaultName = juce::File::createLegalFileName(nm.isEmpty() ? juce::String("take") : nm) + (wet ? "_WET.wav" : "_DRY.wav");
        hk.pickFile(o, [this, wet, id](juce::File f) { if (f != juce::File()) { auto a = alive; auto* rr = wet ? &board.recWet : &board.recDry; const auto path = f.getFullPathName().toStdString();
            std::thread([this, a, rr, id, path, name = f.getFileName()] { const bool ok = rr->exportDry(id, path, 24); juce::MessageManager::callAsync([this, a, ok, name] { if (*a) hk.flash(ok ? TR("EXPORTADO: ") + name : TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL EXPORTAR"), 4000); }); }).detach(); } openTakes(); });
    }
    // BAIXAR: grava o take selecionado como WAV 24 bits direto em ~/Downloads (sem janela). Usa o WET (som final com a cadeia); se so houver DRY (take importado), baixa o DRY.
    void downloadTake() {
        if (board.recording()) { hk.flash(TR("PARE A GRAVA\xc3\x87\xc3\x83O ANTES DE BAIXAR"), 2500); return; }
        const bool wet = board.recWet.hasTake(); auto& r = wet ? board.recWet : board.recDry;
        if (!r.hasTake()) { hk.flash(TR("N\xc3\x83O H\xc3\x81 TAKE PARA BAIXAR: grave (REC) ou importe um WAV"), 3500); return; }
        const auto id = r.selectedId(); const auto nm = juce::String(r.current().name);
        auto dl = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Downloads"); dl.createDirectory();
        const auto stem = juce::File::createLegalFileName(nm.isEmpty() ? juce::String("take") : nm) + (wet ? "_WET" : "_DRY");
        auto f = dl.getChildFile(stem + ".wav"); for (int n = 2; f.exists() && n < 1000; ++n) f = dl.getChildFile(stem + " (" + juce::String(n) + ").wav");   // nunca sobrescreve
        auto a = alive; auto* rr = &r; const auto path = f.getFullPathName().toStdString(); hk.flash(TR("BAIXANDO..."), 1500);
        std::thread([this, a, rr, id, path, name = f.getFileName()] { const bool ok = rr->exportDry(id, path, 24);
            juce::MessageManager::callAsync([this, a, ok, name] { if (*a) hk.flash(ok ? TR("BAIXADO NA PASTA DOWNLOADS: ") + name : TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL BAIXAR"), 5000); }); }).detach();
    }
    // Apaga takes (DRY e o WET de mesmo nome). A confirmacao e feita NA LINHA do painel de takes (2 toques), nao em janela de sistema.
    void deleteList(const std::vector<prismrec::Take>& list) {
        if (list.empty() || board.recording()) return; board.stopAll(); int done = 0;
        for (auto& t : list) { std::vector<std::string> wetIds; for (auto& w : board.recWet.takes()) if (!t.name.empty() && w.name == t.name) wetIds.push_back(w.id); if (board.recDry.deleteTake(t.id)) ++done; for (auto& id : wetIds) board.recWet.deleteTake(id); }
        auto tk = board.recDry.takes(); if (!tk.empty()) selectByName(tk.back().name); board.recDry.refreshPeaks(); board.recWet.refreshPeaks(); hk.flash(done == 1 ? TR("TAKE APAGADO") : juce::String(done) + TR(" TAKES APAGADOS"), 2500); hk.repaint();
    }
    class TakesPanel : public juce::Component, private juce::ListBoxModel, private juce::Timer {
    public:
        TakesPanel(Strip& st, bool askSel) : s(st) {
            list.setModel(this); list.setRowHeight(46); list.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff0b0c0d)); list.setColour(juce::ListBox::outlineColourId, BrandLook::edge); list.setOutlineThickness(1); addAndMakeVisible(list);
            auto btn = [this](juce::TextButton& b, const juce::String& t, const juce::String& tip, std::function<void()> f) { b.setButtonText(t); b.setTooltip(tip); b.onClick = std::move(f); addAndMakeVisible(b); };
            btn(imp, TR("IMPORTAR WAV"), TR("Importa um WAV como take (toca como DRY pela cadeia)."), [this] { s.hk.closeOverlay(); s.importWav(); });
            btn(expD, TR("EXPORTAR DRY"), TR("Exporta a entrada do take selecionado (WAV 24 bits)."), [this] { if (s.board.recDry.hasTake()) { s.hk.closeOverlay(); s.exportTake(false); } });
            btn(expW, TR("EXPORTAR WET"), TR("Exporta a sa\xc3\xad" "da com a cadeia do take selecionado (WAV 24 bits)."), [this] { if (s.board.recWet.hasTake()) { s.hk.closeOverlay(); s.exportTake(true); } });
            btn(mode, "", TR("DRY: o take entra na cadeia (voc\xc3\xaa ouve o timbre atual com ele). WET: toca como foi gravado."), [this] { s.board.playMode = s.board.playMode.load() == 0 ? 1 : 0; refresh(); });
            btn(delAll, TR("APAGAR TODOS"), TR("Apaga todos os takes. Pede um segundo toque para confirmar."), [this] { if (rows.empty()) return; if (confirmAll) { confirmAll = false; s.deleteList(rows); refresh(); } else { confirmAll = true; confirmUntil = juce::Time::getMillisecondCounter() + 5000; refresh(); } });
            btn(close, TR("FECHAR"), "", [this] { s.hk.closeOverlay(); }); refresh(); if (askSel) { const auto sel = s.board.recDry.selectedId(); for (int i = 0; i < (int) rows.size(); ++i) if (rows[(size_t) i].id == sel) { confirmRow = i; confirmUntil = juce::Time::getMillisecondCounter() + 5000; } }
            startTimerHz(4);
        }
        void paint(juce::Graphics& g) override {
            auto b = getLocalBounds().toFloat(); g.setColour(BrandLook::bg); g.fillRoundedRectangle(b, 14.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(b.reduced(1.f), 14.f, 2.f);
            g.setColour(BrandLook::brand); g.setFont(juce::FontOptions(17.f).withKerningFactor(0.14f)); g.drawText(TR("TAKES DO GRAVADOR"), 24, 14, 420, 32, juce::Justification::centredLeft);
            g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(14.f)); g.drawText(juce::String((int) rows.size()) + (rows.size() == 1 ? TR(" take") : TR(" takes")) + TR("  |  clique para selecionar, \xe2\x96\xb6 para ouvir, lixeira para apagar"), 24, 46, getWidth() - 48, 22, juce::Justification::centredLeft);
            if (rows.empty()) { g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(17.f)); g.drawText(TR("Nenhum take ainda. Aperte REC na faixa do gravador."), list.getBounds(), juce::Justification::centred); }
        }
        void resized() override {
            auto r = getLocalBounds().reduced(24); r.removeFromTop(30 + 30); auto foot = r.removeFromBottom(40); close.setBounds(foot.removeFromRight(120)); foot.removeFromRight(10); delAll.setBounds(foot.removeFromRight(220)); foot.removeFromRight(10); mode.setBounds(foot.removeFromRight(270)); r.removeFromBottom(10);
            auto top = r.removeFromTop(36); imp.setBounds(top.removeFromLeft(170)); top.removeFromLeft(10); expD.setBounds(top.removeFromLeft(160)); top.removeFromLeft(10); expW.setBounds(top.removeFromLeft(160)); r.removeFromTop(10); list.setBounds(r);
        }
    private:
        void refresh() {
            rows = s.board.recDry.takes(); std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.created > b.created; }); wetNames.clear(); for (auto& w : s.board.recWet.takes()) wetNames.insert(w.name);
            mode.setButtonText(s.board.playMode.load() == 0 ? TR("REPRODUZIR: DRY PELA CADEIA") : juce::String(TR("REPRODUZIR: WET COMO GRAVADO"))); delAll.setButtonText(confirmAll ? TR("CONFIRMAR: APAGAR ") + juce::String((int) rows.size()) : juce::String(TR("APAGAR TODOS"))); delAll.setColour(juce::TextButton::buttonColourId, confirmAll ? juce::Colour(0xffb02a1e) : BrandLook::bg2);
            list.updateContent(); list.repaint(); repaint(); }
        void timerCallback() override { const auto now = juce::Time::getMillisecondCounter(); if ((confirmAll || confirmRow >= 0) && now > confirmUntil) { confirmAll = false; confirmRow = -1; } refresh(); }
        int getNumRows() override { return (int) rows.size(); }
        void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool) override {
            if (row < 0 || row >= (int) rows.size()) return; const auto& t = rows[(size_t) row]; const bool sel = t.id == s.board.recDry.selectedId();
            if (sel) { g.setColour(BrandLook::brand.withAlpha(0.18f)); g.fillRoundedRectangle(2.f, 1.f, (float) w - 4.f, (float) h - 2.f, 8.f); g.setColour(BrandLook::brand); g.drawRoundedRectangle(2.5f, 1.5f, (float) w - 5.f, (float) h - 3.f, 8.f, 1.4f); } else if (row & 1) { g.setColour(juce::Colour(0x0cffffff)); g.fillRect(0, 0, w, h); }
            const float cy = (float) h * 0.5f; g.setColour(sel ? BrandLook::brand : BrandLook::edge); g.drawEllipse(14.f, cy - 8.f, 16.f, 16.f, 1.8f); if (sel) g.fillEllipse(18.f, cy - 4.f, 8.f, 8.f);
            g.setColour(BrandLook::txt); g.setFont(juce::FontOptions(18.f)); g.drawFittedText(juce::String(t.name.empty() ? t.id.substr(0, 8) : t.name), 44, 0, w - 44 - 430, h, juce::Justification::centredLeft, 1, 0.8f);
            g.setColour(BrandLook::dimTxt); g.setFont(juce::FontOptions(15.f)); g.drawText(hms((double) (t.end() - t.start()) / std::max(1, t.sampleRate)), w - 420, 0, 90, h, juce::Justification::centredLeft);
            auto badge = [&](const juce::String& txt, float x, bool on) { g.setColour(on ? BrandLook::brand : BrandLook::edge); g.drawRoundedRectangle(x, cy - 10.f, 46.f, 20.f, 5.f, 1.4f); g.setFont(juce::FontOptions(12.f, juce::Font::bold)); g.drawText(txt, juce::Rectangle<float>(x, cy - 10.f, 46.f, 20.f), juce::Justification::centred); };
            badge("DRY", (float) w - 322.f, true); badge("WET", (float) w - 270.f, wetNames.count(t.name) > 0);
            if (confirmRow == row) { g.setColour(juce::Colour(0xff2a1210)); g.fillRoundedRectangle((float) w - 214.f, 4.f, 206.f, (float) h - 8.f, 8.f); g.setColour(juce::Colour(0xffff5a4a)); g.setFont(juce::FontOptions(14.f, juce::Font::bold)); g.drawText(TR("Apagar?"), w - 208, 0, 66, h, juce::Justification::centredLeft);
                auto bt = [&](const juce::String& txt, float x, bool strong) { const juce::Rectangle<float> rr(x, cy - 14.f, 60.f, 28.f); g.setColour(strong ? juce::Colour(0xffb02a1e) : BrandLook::bg2); g.fillRoundedRectangle(rr, 6.f); g.setColour(strong ? juce::Colour(0xffff5a4a) : BrandLook::edge); g.drawRoundedRectangle(rr, 6.f, 1.4f); g.setColour(BrandLook::txt); g.setFont(juce::FontOptions(14.f, juce::Font::bold)); g.drawText(txt, rr, juce::Justification::centred); };
                bt(TR("SIM"), (float) w - 142.f, true); bt(TR("N\xc3\x83O"), (float) w - 76.f, false); return; }
            // tocar (triangulo) e lixeira
            g.setColour(BrandLook::brand); const float px = (float) w - 190.f; g.drawEllipse(px, cy - 14.f, 28.f, 28.f, 1.6f); juce::Path tri; tri.addTriangle(px + 11.f, cy - 7.f, px + 11.f, cy + 7.f, px + 21.f, cy); g.fillPath(tri);
            const float tx = (float) w - 74.f; g.setColour(BrandLook::txt); g.drawRoundedRectangle(tx + 5.f, cy - 6.f, 14.f, 16.f, 2.f, 1.6f); g.drawLine(tx + 2.f, cy - 8.f, tx + 22.f, cy - 8.f, 1.8f); g.drawLine(tx + 8.f, cy - 11.f, tx + 16.f, cy - 11.f, 1.8f); g.drawLine(tx + 10.f, cy - 3.f, tx + 10.f, cy + 7.f, 1.2f); g.drawLine(tx + 14.f, cy - 3.f, tx + 14.f, cy + 7.f, 1.2f);
        }
        void listBoxItemClicked(int row, const juce::MouseEvent& e) override {
            if (row < 0 || row >= (int) rows.size()) return; const auto t = rows[(size_t) row]; const int w = list.getVisibleRowWidth(), x = e.x;
            if (confirmRow == row) { if (x >= w - 142 && x < w - 82) { confirmRow = -1; s.deleteList({ t }); refresh(); } else if (x >= w - 76 && x < w - 16) { confirmRow = -1; refresh(); } return; }
            confirmAll = false;
            if (x >= w - 80) { confirmRow = row; confirmUntil = juce::Time::getMillisecondCounter() + 5000; refresh(); }
            else if (x >= w - 196 && x < w - 150) { s.selectTake(t); if (!s.board.play()) s.hk.flash(TR("N\xc3\x83O FOI POSS\xc3\x8d" "VEL TOCAR O TAKE"), 3000); refresh(); }
            else { s.selectTake(t); refresh(); }
        }
        Strip& s; std::vector<prismrec::Take> rows; std::set<std::string> wetNames; juce::ListBox list; juce::TextButton imp, expD, expW, mode, delAll, close; int confirmRow = -1; bool confirmAll = false; juce::uint32 confirmUntil = 0;
    };

    // ---- LEARN TONE
        void paintLearn(juce::Graphics& g) {
        g.setColour(juce::Colour(0xff0c0d0e)); g.fillRoundedRectangle(kLtUpload.reduced(3.f), 10.f); g.setColour(pbui::text); g.setFont(juce::FontOptions(14.5f)); const bool have = refFile != juce::File();
        g.drawFittedText(have ? refFile.getFileName() : TR("Upload da M\xc3\xbasica / \xc3\x81udio"), juce::Rectangle<float>(kLtUpload.getX() + 36.f, kLtUpload.getY() + 6.f, kLtUpload.getWidth() - 70.f, 22.f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour(pbui::dim); g.setFont(juce::FontOptions(11.5f)); g.drawText(analysing ? TR("analisando o \xc3\xa1udio...") : (feats.valid ? juce::String((int) feats.seconds) + TR(" s analisados \xe2\x80\xa2 pronto") : TR("MP3 \xe2\x80\xa2 WAV \xe2\x80\xa2 FLAC \xe2\x80\xa2 AIFF")), R(kLtUpload.getX() + 8.f, kLtUpload.getY() + 28.f, kLtUpload.getWidth() - 16.f, 18.f), juce::Justification::centred);
        if (have && !busy) { const R x(kLtUpload.getRight() - 34.f, kLtUpload.getY() + 6.f, 24.f, 24.f); g.setColour(juce::Colour(0xff2a2c2f)); g.fillEllipse(x.reduced(2.f)); g.setColour(pbui::text); g.drawLine(x.getX() + 8.f, x.getY() + 8.f, x.getRight() - 8.f, x.getBottom() - 8.f, 1.8f); g.drawLine(x.getRight() - 8.f, x.getY() + 8.f, x.getX() + 8.f, x.getBottom() - 8.f, 1.8f); }
        hk.cover(g, kLtRequest.expanded(3.f)); // o campo de texto (componente) fica por cima
        if (busy) { g.setColour(juce::Colour(0xe0201408)); g.fillRoundedRectangle(kLtGo, 12.f); g.setColour(pbui::orange); g.setFont(juce::FontOptions(15.f, juce::Font::bold)); g.drawText(TR("CRIANDO O TIMBRE..."), kLtGo, juce::Justification::centred); }
    }
    void clearReference() { if (analysing) return; refFile = juce::File(); feats = {}; hk.flash(TR("\xc3\x81UDIO DE REFER\xc3\x8aNCIA REMOVIDO"), 2500); hk.repaint(); }
    void chooseReference() {
        if (busy || !hk.pickFile) return; pbui::FilePicker::Options o; o.title = TR("Escolha a m\xc3\xbasica ou \xc3\xa1udio de refer\xc3\xaancia"); o.primary = TR("ABRIR"); o.patterns = "*.mp3;*.wav;*.flac;*.aif;*.aiff;*.aifc;*.ogg"; o.start = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        hk.pickFile(o, [this](juce::File f) { if (f != juce::File()) setReference(f); });
    }
public:
    void setReference(const juce::File& f) {
        refFile = f; feats = {}; analysing = true; hk.repaint(); auto a = alive; juce::AudioFormatManager* fm = &formats; const juce::String path = f.getFullPathName();
        std::thread([this, a, fm, path] { std::string err; auto ft = loadAndAnalyse(*fm, juce::File(path), err); juce::MessageManager::callAsync([this, a, ft, err, path] { if (!*a) return; analysing = false; feats = ft;
            if (!ft.valid) { refFile = juce::File(); hk.flash(TR("N\xc3\x83O FOI POSSÍVEL ANALISAR: ") + juce::String(err), 7000); } else hk.flash(TR("REFER\xc3\x8aNCIA ANALISADA NO SEU COMPUTADOR (") + juce::String((int) ft.seconds) + " s). " + TR("Agora descreva o timbre e clique ANALISAR E CRIAR."), 5000); if (ft.valid) addReferenceToRecorder(juce::File(path)); hk.repaint(); }); }).detach();
    }
    // Deixa a musica de referencia ouvivel: vira um take do gravador (selecionado), que toca pela cadeia com o PLAY. So fica no computador do usuario.
    void addReferenceToRecorder(const juce::File& f) {
        auto a = alive; juce::AudioFormatManager* fm = &formats; const juce::String path = f.getFullPathName(), nm = f.getFileNameWithoutExtension();
        std::thread([this, a, fm, path, nm] {
            const juce::File tmp = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_ref_" + juce::String::toHexString(juce::Time::currentTimeMillis()) + ".wav"); bool ok = false;
            { std::unique_ptr<juce::AudioFormatReader> rd(fm->createReaderFor(juce::File(path)));
              if (rd && rd->lengthInSamples > 0) { const juce::int64 n = std::min<juce::int64>(rd->lengthInSamples, (juce::int64) (rd->sampleRate * 600.0));   // ate 10 min (limite do gravador)
                  juce::WavAudioFormat wav; if (auto os = tmp.createOutputStream()) { if (std::unique_ptr<juce::AudioFormatWriter> wr { wav.createWriterFor(os.get(), rd->sampleRate, (unsigned int) std::min(2u, rd->numChannels), 24, {}, 0) }) { os.release(); ok = wr->writeFromAudioReader(*rd, 0, n); } } } }
            juce::MessageManager::callAsync([this, a, tmp, nm, ok] { if (!*a) { tmp.deleteFile(); return; }
                if (!ok) { tmp.deleteFile(); hk.flash(TR("N\xc3\x83O FOI POSS\xc3\x8dVEL COLOCAR A REFER\xc3\x8aNCIA NO GRAVADOR"), 5000); return; }
                const auto before = ids(board.recDry);
                // A musica de referencia NAO passa pela cadeia (a cadeia e do instrumento): entra nos dois gravadores com o mesmo nome e toca "como esta" (WET como gravado).
                const auto refName = (TR("Ref: ") + nm).toStdString(); const auto refPath = tmp.getFullPathName().toStdString();
                if (board.recDry.importWav(refPath, refName) && board.recWet.importWav(refPath, refName)) { for (auto& t : board.recDry.takes()) if (!before.count(t.id)) board.recDry.selectTake(t.id);
                    selectByName(refName); board.recDry.refreshPeaks(); board.recWet.refreshPeaks(); board.playMode = (int) pb::Board::PlayMode::WetAsRecorded;
                    hk.flash(TR("REFER\xc3\x8aNCIA NO GRAVADOR: aperte PLAY para ouvir (toca como est\xc3\xa1, sem a sua cadeia)"), 6000); }
                tmp.deleteFile(); hk.repaint(); }); }).detach();
    }
    void setReferenceSync(const juce::File& f) { std::string err; refFile = f; feats = loadAndAnalyse(formats, f, err); if (!feats.valid) refFile = juce::File(); }   // so para a captura de tela de teste
    // Decodifica no maximo o trecho do meio de 120 s (nao carrega a musica inteira) e mede. Sem rede.
    static pb::lt::Features loadAndAnalyse(juce::AudioFormatManager& fm, const juce::File& f, std::string& err) {
        std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(f)); if (!rd) { err = TRS("formato nao suportado (use MP3, WAV, FLAC ou AIFF)"); return {}; }
        if (rd->lengthInSamples < (juce::int64) (rd->sampleRate * 0.5)) { err = TRS("audio curto demais (menos de 0,5 s)"); return {}; }
        const juce::int64 maxN = (juce::int64) (120.0 * rd->sampleRate), N = std::min<juce::int64>(rd->lengthInSamples, maxN), start = (rd->lengthInSamples - N) / 2;
        juce::AudioBuffer<float> buf((int) std::min<int>(2, (int) rd->numChannels), (int) N); if (!rd->read(&buf, 0, (int) N, start, true, true)) { err = TRS("falha ao ler o arquivo"); return {}; }
        const float* L = buf.getReadPointer(0); const float* R = buf.getNumChannels() > 1 ? buf.getReadPointer(1) : nullptr; auto ft = pb::lt::analyse(L, R, (size_t) N, rd->sampleRate); if (!ft.valid) err = TRS("o trecho analisado est\xc3\xa1 em sil\xc3\xaancio"); return ft;
    }
private:
    void analyseAndCreate() {
        if (busy || analysing) { hk.flash(TR("AGUARDE: an\xc3\xa1lise em andamento"), 2000); return; }
        const std::string req = request.getText().trim().toStdString(); if (!feats.valid && req.empty()) { hk.flash(TR("ENVIE UMA M\xc3\x9aSICA OU ESCREVA O TIMBRE QUE VOC\xc3\x8a QUER"), 4500); return; }
        busy = true; hk.repaint(); auto a = alive; const auto f = feats; const bool haveF = feats.valid; const auto cfg = cfgNow(); const bool useAi = !cfg.apiKey.empty() && !offlineOnly; const double sr = board.getSampleRate() > 0 ? board.getSampleRate() : 48000.0;
        std::thread([this, a, f, haveF, req, cfg, useAi, sr] {
            pb::lt::Plan plan; std::string how, err;
            if (useAi) { std::string out; if (pb::lt::anthropicComplete(cfg, pb::lt::systemPrompt(), pb::lt::userPrompt(haveF ? &f : nullptr, req), out, err) && pb::lt::parsePlan(out, plan, err)) { plan.source = "IA (" + cfg.model + ")"; how = "ia"; } else how = TRS("falhou: ") + err; }
            if (how != "ia") { plan = pb::lt::heuristicPlan(haveF ? &f : nullptr, req); if (!useAi) how = cfg.apiKey.empty() ? TRS("sem chave da IA") : TRS("modo offline"); }
            std::string fitNote; if (haveF && !plan.chain.empty()) { const auto fr = pb::lt::autoFit(plan, f, sr, 6); fitNote = fr.note; }
            juce::MessageManager::callAsync([this, a, plan, how, fitNote] { if (!*a) return; busy = false; offerPlan(plan, how, fitNote); hk.repaint(); }); }).detach();
    }
    void offerPlan(const pb::lt::Plan& plan, const std::string& how, const std::string& fitNote) {
        if (plan.chain.empty()) { hk.flash(TR("N\xc3\x83O FOI POSSÍVEL MONTAR O TIMBRE (plano vazio)"), 6000); return; }
        juce::String chain; for (auto& p : plan.chain) chain += (chain.isEmpty() ? "" : " > ") + juce::String(p.effect).toUpperCase();
        const bool aiOk = how == "ia"; juce::String why = aiOk ? juce::String() : (how == TR("sem chave da IA") ? TR("\nSem chave da IA (engrenagem): usei o plano OFFLINE simples.") : (how == TR("modo offline") ? TR("\nModo offline ligado: usei o plano OFFLINE simples.") : TR("\nA IA n\xc3\xa3o respondeu (") + juce::String(how) + TR("): usei o plano OFFLINE simples.")));
        const auto doApply = [this, plan, fitNote]() { const auto prev = pb::saveState(board)->toString(); const auto g0 = board.inGainDb.load(), o0 = board.outGainDb.load(); hk.chainReplaced(); const auto rep = pb::lt::applyPlan(board, plan, 6);
            undoState = prev; undoIn = g0; undoOut = o0; lastPlanNotes = plan.notes; hk.flash(TR("TIMBRE APLICADO: ") + juce::String(rep.summary()) + (fitNote.empty() ? juce::String() : " | " + juce::String(fitNote)) + TR(" | engrenagem > Desfazer volta ao anterior"), 12000); hk.repaint(); };
        if (!askBeforeApply) { doApply(); return; }
        const bool has = board.count() > 0; juce::String msg = TR("Timbre: ") + juce::String(plan.name) + "\n" + chain + "\n\n" + juce::String(plan.notes) + (fitNote.empty() ? juce::String() : "\n\n" + juce::String(fitNote)) + why;
        if (has) msg += TR("\n\nA cadeia atual ser\xc3\xa1 substitu\xc3\xad" "da. Voc\xc3\xaa poder\xc3\xa1 DESFAZER pela engrenagem do LEARN TONE; um snapshot aceso ser\xc3\xa1 desligado (n\xc3\xa3o \xc3\xa9 alterado).");
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle(TR("Aplicar o timbre criado?")).withMessage(msg).withButton("Aplicar").withButton("Cancelar").withAssociatedComponent(hk.dialogParent ? hk.dialogParent() : nullptr),
            [this, doApply](int r) { if (r != 1) { hk.flash(TR("TIMBRE NAO APLICADO (nada foi alterado)"), 3000); return; } doApply(); });
    }
    void undoPlan() {
        if (undoState.isEmpty()) return; auto x = juce::parseXML(undoState); if (!x) return; hk.chainReplaced(); pb::loadState(board, *x); board.inGainDb.store(undoIn); board.outGainDb.store(undoOut); undoState.clear(); hk.flash(TR("TIMBRE ANTERIOR RESTAURADO"), 3500); hk.repaint();
    }
    void gearMenu() {
        juce::PopupMenu m; const bool env = std::getenv("ANTHROPIC_API_KEY") != nullptr && std::strlen(std::getenv("ANTHROPIC_API_KEY")) > 0;
        m.addSectionHeader(juce::String::fromUTF8("LEARN TONE")); m.addItem(1, TR("Chave da API da IA...") + (cfg.apiKey.empty() ? "" : TR("  (configurada)")));
        m.addItem(2, TR("Remover a chave guardada"), !cfg.apiKey.empty() && !env); m.addItem(3, TR("Modelo da IA: ") + juce::String(cfg.model) + "...");
        m.addItem(4, TR("Modo offline (n\xc3\xa3o usar a IA)"), true, offlineOnly); m.addSeparator(); m.addItem(8, TR("Remover o \xc3\xa1udio de refer\xc3\xaancia"), refFile != juce::File() && !busy); m.addItem(9, TR("Perguntar antes de aplicar o timbre"), true, askBeforeApply); m.addItem(5, TR("Desfazer o \xc3\xbaltimo timbre criado"), hasUndo());
        m.addItem(6, TR("Privacidade: o que \xc3\xa9 enviado")); m.addItem(7, TR("Prote\xc3\xa7\xc3\xa3o contra microfonia"), true, board.guard.enabled.load());
        m.showMenuAsync(juce::PopupMenu::Options(), [this](int id) {
            if (id == 1) askKey(); else if (id == 2) { cfg.apiKey.clear(); saveSettings(); hk.flash(TR("CHAVE REMOVIDA"), 2500); } else if (id == 3) askModel(); else if (id == 4) { offlineOnly = !offlineOnly; saveSettings(); hk.flash(offlineOnly ? TR("MODO OFFLINE LIGADO") : TR("MODO OFFLINE DESLIGADO"), 2500); }
            else if (id == 5) undoPlan(); else if (id == 8) clearReference(); else if (id == 9) { askBeforeApply = !askBeforeApply; saveSettings(); hk.flash(askBeforeApply ? TR("VAI PERGUNTAR ANTES DE APLICAR") : TR("APLICA DIRETO (com DESFAZER na engrenagem)"), 3500); } else if (id == 6) privacy(); else if (id == 7) { board.guard.enabled = !board.guard.enabled.load(); if (!board.guard.enabled.load()) board.guard.reset(); hk.flash(board.guard.enabled.load() ? TR("PROTE\xc3\x87\xc3\x83O CONTRA MICROFONIA LIGADA") : TR("PROTE\xc3\x87\xc3\x83O CONTRA MICROFONIA DESLIGADA"), 3000); } });
    }
    void askKey() {
        auto* aw = new juce::AlertWindow(TR("Chave da API da IA"), TR("Cole a sua chave da API da Anthropic. Ela fica guardada s\xc3\xb3 neste computador (arquivo da pasta de dados do app, nunca no reposit\xc3\xb3rio) e s\xc3\xb3 \xc3\xa9 enviada \xc3\xa0 API da Anthropic."), juce::MessageBoxIconType::QuestionIcon, hk.dialogParent ? hk.dialogParent() : nullptr);
        aw->addTextEditor("key", "", "Chave", true); aw->addButton("Salvar", 1); aw->addButton("Cancelar", 0);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw](int r) { if (r == 1) { const auto k = aw->getTextEditorContents("key").trim(); if (k.isNotEmpty()) { cfg.apiKey = k.toStdString(); saveSettings(); hk.flash(TR("CHAVE GUARDADA NESTE COMPUTADOR"), 3000); } } delete aw; }), false);
    }
    void askModel() {
        auto* aw = new juce::AlertWindow(TR("Modelo da IA"), TR("Identificador do modelo usado no LEARN TONE:"), juce::MessageBoxIconType::QuestionIcon, hk.dialogParent ? hk.dialogParent() : nullptr);
        aw->addTextEditor("m", juce::String(cfg.model), "Modelo"); aw->addButton("Salvar", 1); aw->addButton("Cancelar", 0);
        aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw](int r) { if (r == 1) { const auto k = aw->getTextEditorContents("m").trim(); if (k.isNotEmpty()) { cfg.model = k.toStdString(); saveSettings(); hk.flash(TR("MODELO: ") + k, 3000); } } delete aw; }), false);
    }
    void privacy() {
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::InfoIcon).withTitle(TR("Privacidade do LEARN TONE")).withMessage(TR("A an\xc3\xa1lise do \xc3\xa1udio \xc3\xa9 feita no seu computador. O arquivo de \xc3\xa1udio NUNCA sai da m\xc3\xa1quina.\n\n" "Com a IA ligada, s\xc3\xb3 \xc3\xa9 enviado \xc3\xa0 API da Anthropic: o texto que voc\xc3\xaa escreveu, ~25 n\xc3\xbameros medidos (n\xc3\xadvel, bandas de frequ\xc3\xaancia, din\xc3\xa2mica...) e a lista dos efeitos deste app.\n\n" "A chave da API fica em arquivo local sem criptografia (acesso s\xc3\xb3 do seu usu\xc3\xa1rio); voc\xc3\xaa pode remov\xc3\xa1-la aqui. Sem chave, ou no modo offline, nada \xc3\xa9 enviado.")).withButton("OK").withAssociatedComponent(hk.dialogParent ? hk.dialogParent() : nullptr), [](int) {});
    }
    pb::lt::LlmConfig cfgNow() const { auto c = cfg; if (c.apiKey.empty()) if (const char* e = std::getenv("ANTHROPIC_API_KEY")) c.apiKey = e; return c; }
    juce::File settingsFile() const { return dir.getChildFile("learntone.json"); }
    void loadSettings() { juce::var v; if (juce::JSON::parse(settingsFile().loadFileAsString(), v).wasOk() && v.isObject()) { cfg.apiKey = v.getProperty("apiKey", "").toString().toStdString(); const auto m = v.getProperty("model", "").toString(); if (m.isNotEmpty()) cfg.model = m.toStdString(); offlineOnly = (bool) v.getProperty("offline", false); askBeforeApply = (bool) v.getProperty("ask", false); } }
    void saveSettings() { juce::DynamicObject::Ptr o = new juce::DynamicObject(); o->setProperty("apiKey", juce::String(cfg.apiKey)); o->setProperty("model", juce::String(cfg.model)); o->setProperty("offline", offlineOnly); o->setProperty("ask", askBeforeApply);
        const auto f = settingsFile(); f.replaceWithText(juce::JSON::toString(juce::var(o.get()), true)); std::error_code ec; std::filesystem::permissions(f.getFullPathName().toStdString(), std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace, ec); }

    pb::Board& board; juce::File dir; Hooks hk; std::shared_ptr<std::atomic<bool>> alive;
    float mIn = 0.f, mOut = 0.f, mOutLv = 0.f, mOutRv = 0.f; int clipIn = 0, clipOut = 0; int knob = -1; float knobStartDb = 0.f; int knobStartY = 0; bool barDrag = false, tripShown = false; int markerDrag = -1; double dragA = 0.0, dragB = 1.0;
    std::array<float, 110> liveHist{}; float histAcc = 0.f; int histN = 0; bool wasRec = false; int waitTake = 0; std::set<std::string> knownDry, knownWet;
    juce::AudioFormatManager formats; std::unique_ptr<juce::FileChooser> chooser; juce::File refFile; pb::lt::Features feats; bool analysing = false, busy = false, offlineOnly = false, askBeforeApply = false;
    pb::lt::LlmConfig cfg; juce::String undoState; float undoIn = 0.f, undoOut = 0.f;
};

} // namespace pbui
