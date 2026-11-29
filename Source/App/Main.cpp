#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"

class PedalBoardApp : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "PEDAL BOARD"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    void initialise(const juce::String& args) override {
        if (args.startsWith("--preview=")) {   // exporta a janela para PNG sem abrir dispositivo de audio (verificacao visual)
            auto c = std::make_unique<MainComponent>(); if (args.contains("--open=0")) c->openEditorForTest(0); if (args.contains("--open=1")) c->openEditorForTest(1); if (args.contains("--lib")) c->showPageForTest(1, args.contains("--dyn") ? 0 : -1); c->setSize(1336, 752); auto shot = c->createComponentSnapshot(c->getLocalBounds());
            juce::FileOutputStream out(juce::File(args.fromFirstOccurrenceOf("=", false, false).upToFirstOccurrenceOf(" ", false, false))); if (out.openedOk()) juce::PNGImageFormat().writeImageToStream(shot, out); quit(); return; }
        window = std::make_unique<MainWindow>(getApplicationName() + " 0.1");
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }
    class MainWindow : public juce::DocumentWindow {
    public:
        explicit MainWindow(const juce::String& name) : DocumentWindow(name, juce::Colours::black, DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true); setContentOwned(new MainComponent(), true); setResizable(true, true); getConstrainer()->setFixedAspectRatio(1672.0 / 941.0); setResizeLimits(836, 470, 3344, 1882); centreWithSize(getWidth(), getHeight()); setVisible(true); }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
private:
    std::unique_ptr<MainWindow> window;
};
START_JUCE_APPLICATION(PedalBoardApp)
