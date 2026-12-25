#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Dsp/DistortionEngine.h"
#include "Dsp/AutoMono.h"
#include "PresetLogic.h"

// Engine wired in (delivery steps 1-2). Still pending: PresetStore/A-B (step 3), real GUI + analyzer (step 4), MIDI Learn, calibration listening tests.
// Lock-free telemetry for the GUI (audio thread writes, GUI reads; benign races on sample data, never blocks audio).
struct Telemetry {
    static constexpr int N = 4096;
    std::atomic<float> inPeak { 0.f }, outPeak { 0.f };
    std::array<std::atomic<float>, N> in, out; std::atomic<int> wr { 0 };
    void push(const float* a, const float* b, int n) {
        int w = wr.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { in[(size_t) w].store(a[i], std::memory_order_relaxed); out[(size_t) w].store(b[i], std::memory_order_relaxed); w = (w + 1) % N; }
        wr.store(w, std::memory_order_release);
    }
};

class AurelioProcessor : public juce::AudioProcessor {
public:
    AurelioProcessor();
    const juce::String getName() const override { return "Aurelio Louzada Distortion"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return (int) (ald::presets::kPresets.size() + user.list.size()); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int i) override;
    const juce::String getProgramName(int i) override;
    int saveCurrentAs(const juce::String& name);   // 0 added, 1 replaced, <0 refused (see UserPresets::add); persists to the user file
    void toggleAB();                       // stores the current sound in the active slot and loads the other (quality/bypass untouched)
    int activeSlot() const { return ab.active; }
    Telemetry telemetry;
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorValueTreeState apvts;
private:
    ald::dsp::EngineParams readParams() const;
    ald::dsp::DistortionEngine engine;
    ald::dsp::AutoMono autoMono;
    int reportedLatency = -1, currentProgram = 0;
    ald::presets::AB ab; ald::presets::UserPresets user;
    static juce::File userFile();
    void persistUser();
    std::vector<float> inScratch;
    ald::presets::Values currentValues() const;
    void applyValues(const ald::presets::Values&);
};
