#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"

class PedalBoardApp : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "ED Pedal Board"; }
    const juce::String getApplicationVersion() override { return "0.5.32"; }
    void initialise(const juce::String& args) override {
        if (args.startsWith("--selftest-snap")) { auto c = std::make_unique<MainComponent>(); std::printf("SNAP %s\n", c->snapSelfTest().toRawUTF8()); std::fflush(stdout); c = nullptr; quit(); return; }
        if (args.startsWith("--selftest-timbre")) { auto c = std::make_unique<MainComponent>(); const auto r = args.contains("save") ? c->timbreSelfTestSave() : c->timbreSelfTestLoad(); std::printf("TIMBRE %s\n", r.toRawUTF8()); std::fflush(stdout); c = nullptr; quit(); return; }
        if (args.startsWith("--selftest-audio")) {   // decodificacao + analise do LEARN TONE com arquivos reais (WAV, AIFF, FLAC gerados aqui) e verificacao do leitor de MP3
            juce::AudioFormatManager fm; fm.registerBasicFormats(); const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_lt_selftest"); dir.createDirectory(); int bad = 0;
            auto writeFile = [&](juce::AudioFormat& f, const juce::File& file, double sr, int bits) { file.deleteFile(); std::unique_ptr<juce::FileOutputStream> os(file.createOutputStream()); if (!os) return false; std::unique_ptr<juce::AudioFormatWriter> w(f.createWriterFor(os.get(), sr, 2, bits, {}, 0)); if (!w) return false; os.release();
                juce::AudioBuffer<float> b(2, (int) (sr * 4)); for (int i = 0; i < b.getNumSamples(); ++i) { const float v = 0.4f * (float) std::sin(2 * M_PI * 440.0 * i / sr) + 0.2f * (float) std::sin(2 * M_PI * 3000.0 * i / sr); b.setSample(0, i, v); b.setSample(1, i, v * 0.8f); } return w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); };
            juce::WavAudioFormat wav; juce::AiffAudioFormat aiff; juce::FlacAudioFormat flac;
            struct T { const char* n; juce::AudioFormat* f; double sr; int bits; } ts[] = { { "t.wav", &wav, 44100, 24 }, { "t48.wav", &wav, 48000, 16 }, { "t.aiff", &aiff, 44100, 16 }, { "t.flac", &flac, 44100, 16 } };
            for (auto& t : ts) { const auto f = dir.getChildFile(t.n); const bool wrote = writeFile(*t.f, f, t.sr, t.bits); std::string err; const auto ft = wrote ? pbui::Strip::loadAndAnalyse(fm, f, err) : pb::lt::Features{};
                const bool ok = wrote && ft.valid && std::fabs(ft.seconds - 4.0) < 0.05 && ft.centroidHz > 300 && ft.centroidHz < 3000 && ft.stereoWidth > 0.05; if (!ok) ++bad;
                std::printf("AUDIO %s: %s (gravou=%d valido=%d dur=%.2f s sr=%.0f centroide=%.0f Hz largura=%.2f %s)\n", t.n, ok ? "OK" : "FALHOU", (int) wrote, (int) ft.valid, ft.seconds, ft.sampleRate, ft.centroidHz, ft.stereoWidth, err.c_str()); }
            std::string err; const auto bogus = dir.getChildFile("nao_e_audio.mp3"); bogus.replaceWithText("isto nao e um mp3"); const auto fb = pbui::Strip::loadAndAnalyse(fm, bogus, err); const bool rejects = !fb.valid && !err.empty(); if (!rejects) ++bad; std::printf("AUDIO arquivo invalido rejeitado: %s (%s)\n", rejects ? "OK" : "FALHOU", err.c_str());
            if (args.contains("--mp3=")) { const juce::File mf(args.fromFirstOccurrenceOf("--mp3=", false, false).upToFirstOccurrenceOf(" ", false, false)); std::string e2; const auto fm3 = pbui::Strip::loadAndAnalyse(fm, mf, e2); const bool ok3 = fm3.valid && std::fabs(fm3.seconds - 4.0) < 0.2 && fm3.centroidHz > 300 && fm3.centroidHz < 3000; if (!ok3) ++bad; std::printf("AUDIO MP3 real (gerado com ffmpeg): %s (valido=%d dur=%.2f s centroide=%.0f Hz largura=%.2f %s)\n", ok3 ? "OK" : "FALHOU", (int) fm3.valid, fm3.seconds, fm3.centroidHz, fm3.stereoWidth, e2.c_str()); }
            std::printf("AUDIO leitor de MP3 registrado: %s\n", fm.findFormatForFileExtension("mp3") != nullptr ? "sim" : "NAO"); dir.deleteRecursively(); std::printf("AUDIO %s\n", bad ? "FALHOU" : "TUDO OK"); std::fflush(stdout); quit(); return; }
        if (args.startsWith("--look=")) {   // verificacao visual dos menus/janelas da marca (desenha direto com o LookAndFeel)
            pbui::BrandLook look; juce::LookAndFeel::setDefaultLookAndFeel(&look); juce::Image img(juce::Image::ARGB, 1100, 520, true); juce::Graphics g(img); g.fillAll(juce::Colour(0xff060708));
            { juce::Graphics::ScopedSaveState ss(g); g.addTransform(juce::AffineTransform::translation(20.f, 20.f)); look.drawPopupMenuBackground(g, 520, 330); int y = 4; auto item = [&](const juce::String& t, bool hi, bool tick, bool sub, bool sep = false) { look.drawPopupMenuItem(g, { 0, y, 520, sep ? 8 : 32 }, sep, true, hi, tick, sub, t, {}, nullptr, nullptr); y += sep ? 8 : 32; };
              look.drawPopupMenuSectionHeader(g, { 0, y, 520, 30 }, "Takes (clique para selecionar)"); y += 32; item("Take 01-12 16:58:13  (00:00:19)", false, false, false); item("Take 01-12 16:50:58  (00:00:12)", true, false, false); item("Take 01-12 16:50:07  (00:00:03)", false, true, false); item("", false, false, false, true);
              item(juce::String::fromUTF8("Importar WAV como take DRY..."), false, false, false); item(juce::String::fromUTF8("Exportar take DRY (WAV)..."), false, false, false); item("", false, false, false, true); item(juce::String::fromUTF8("Apagar take..."), false, false, true); item(juce::String::fromUTF8("Apagar TODOS os takes..."), false, false, false); }
            { juce::AlertWindow aw(juce::String::fromUTF8("Apagar take?"), juce::String::fromUTF8("O take \"Take 01-12 16:50:07\" (DRY e WET) ser\xc3\xa1 apagado do disco. Isso n\xc3\xa3o pode ser desfeito."), juce::MessageBoxIconType::WarningIcon); aw.addButton("Apagar", 1); aw.addButton("Cancelar", 0); aw.setSize(520, 190); aw.setLookAndFeel(&look);
              auto im = aw.createComponentSnapshot(aw.getLocalBounds()); g.drawImageAt(im, 560, 40); aw.setLookAndFeel(nullptr); }
            juce::FileOutputStream out(juce::File(args.fromFirstOccurrenceOf("=", false, false).upToFirstOccurrenceOf(" ", false, false))); if (out.openedOk()) juce::PNGImageFormat().writeImageToStream(img, out); juce::LookAndFeel::setDefaultLookAndFeel(nullptr); quit(); return; }
        if (args.startsWith("--preview=")) {   // exporta a janela para PNG sem abrir dispositivo de audio (verificacao visual)
            auto c = std::make_unique<MainComponent>(); if (args.contains("--fakestore")) c->fakeStoreCardsForTest(); if (args.contains("--lib=")) c->showPageForTest(1, args.fromFirstOccurrenceOf("--lib=", false, false).getIntValue()); if (args.contains("--slots=")) c->slotsForTest(args.fromFirstOccurrenceOf("--slots=", false, false).getIntValue(), 3); if (args.contains("--add=")) c->insertForTest(args.fromFirstOccurrenceOf("--add=", false, false).upToFirstOccurrenceOf(" ", false, false), 1); if (args.contains("--open=")) c->openEditorForTest(args.fromFirstOccurrenceOf("--open=", false, false).getIntValue()); if (args.contains("--ref=")) c->referenceForTest(juce::File(args.fromFirstOccurrenceOf("--ref=", false, false).upToFirstOccurrenceOf(" ", false, false))); if (args.contains("--gate")) c->openGateForTest(); if (args.contains("--skintest=")) c->skinTest(args.fromFirstOccurrenceOf("--skintest=", false, false).upToFirstOccurrenceOf(" ", false, false));
            if (args.contains("--picker=")) c->pickerForTest(juce::File(args.fromFirstOccurrenceOf("--picker=", false, false).upToFirstOccurrenceOf(" ", false, false)));
            if (args.contains("--takes")) { std::vector<juce::File> w; const auto d = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("pb_takes_prev"); d.createDirectory(); juce::WavAudioFormat wf; for (int k = 0; k < 3; ++k) { const auto f = d.getChildFile(juce::String("Take guitarra ") + juce::String(k + 1) + ".wav"); f.deleteFile(); std::unique_ptr<juce::FileOutputStream> os(f.createOutputStream()); if (!os) continue; std::unique_ptr<juce::AudioFormatWriter> wr(wf.createWriterFor(os.get(), 48000.0, 2, 24, {}, 0)); if (!wr) continue; os.release(); juce::AudioBuffer<float> b(2, 48000 * (3 + k * 4)); for (int i = 0; i < b.getNumSamples(); ++i) { const float v = 0.3f * (float) std::sin(2 * M_PI * (200.0 + 80 * k) * i / 48000.0); b.setSample(0, i, v); b.setSample(1, i, v); } wr->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); w.push_back(f); } c->takesForTest(w, args.contains("--ask")); if (args.contains("--download")) { c->downloadForTest(); juce::Thread::sleep(3500); } } if (args.contains("--lib")) c->showPageForTest(1, args.contains("--dyn") ? 0 : -1); c->setSize(1336, 797); auto shot = c->createComponentSnapshot(c->getLocalBounds());
            juce::FileOutputStream out(juce::File(args.fromFirstOccurrenceOf("=", false, false).upToFirstOccurrenceOf(" ", false, false))); if (out.openedOk()) juce::PNGImageFormat().writeImageToStream(shot, out); quit(); return; }
        window = std::make_unique<MainWindow>(getApplicationName() + " " + getApplicationVersion());
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override {
        if (quitAsked) return;   // ja ha uma pergunta aberta
        if (window) if (auto* mc = dynamic_cast<MainComponent*>(window->getContentComponent())) { quitAsked = true; mc->confirmQuit([this](bool ok) { quitAsked = false; if (ok) quit(); }); return; }
        quit();
    }
    class MainWindow : public juce::DocumentWindow {
    public:
        explicit MainWindow(const juce::String& name) : DocumentWindow(name, juce::Colours::black, DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true); setContentOwned(new MainComponent(), true); setResizable(true, true); getConstrainer()->setFixedAspectRatio(1624.0 / 969.0); setResizeLimits(812, 485, 3248, 1938); centreWithSize(getWidth(), getHeight()); setVisible(true); }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
private:
    std::unique_ptr<MainWindow> window; bool quitAsked = false;
};
START_JUCE_APPLICATION(PedalBoardApp)
