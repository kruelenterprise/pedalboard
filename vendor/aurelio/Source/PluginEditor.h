#pragma once
#include "PluginProcessor.h"
#include "UpdateCheck.h"
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.0.0"   // test tools that are not a plugin target
#endif

// One-screen, resizable (16:9) editor drawn in code. Layout follows docs/reference-ui.webp (reference coordinates 1672x941).
// BRAND: the original ED AUDIO logo is embedded unaltered; the Aurelio signature is extracted from the supplied mockup (replace with the original file when available). Tubes/knobs are vector approximations, not the mockup's bitmaps.
class AurelioEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit AurelioEditor(AurelioProcessor&);
    ~AurelioEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshNow() { timerCallback(); }   // used by the snapshot tool
    AurelioEditor(const AurelioEditor&) = delete; AurelioEditor& operator=(const AurelioEditor&) = delete;
private:
    struct Look; struct Knob; struct Choice; struct Foot; struct Fader; struct Switch; struct AB;
    void timerCallback() override;
    void drawScopes(juce::Graphics&, float);
    AurelioProcessor& proc;
    std::unique_ptr<Look> look;
    std::vector<std::unique_ptr<Knob>> knobs; std::unique_ptr<Choice> mode, quality; std::unique_ptr<Fader> inFader, outFader;
    std::unique_ptr<Foot> bypass, boost; std::unique_ptr<Switch> adaptive; std::unique_ptr<AB> abA, abB;
    juce::TextButton prev, next, save;   // transparent hit areas over the printed buttons
    juce::Image plate, scaledPlate;
    juce::Label presetName;
    juce::TextButton updateBtn; juce::String updateUrl;
    struct UpdateThread : juce::Thread { std::function<void()> job; UpdateThread() : juce::Thread("update-check") {} void run() override { if (job) job(); } };
    std::unique_ptr<UpdateThread> updateThread;
    juce::dsp::FFT fft { 11 };
    std::array<float, 4096> inWave {}, outWave {}; std::array<float, 64> resp {}; std::array<float, 32> harm {};
    float tubeL = 0.5f, tubeR = 0.5f;   // 12AX7 / EL34 glow (0..1): follows Gain+Mode / Master and the live level; both off in Bypass
    float inMeter = 0, outMeter = 0; int lastProgram = -1, lastSlot = -1;
};
