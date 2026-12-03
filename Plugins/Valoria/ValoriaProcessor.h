#pragma once
// ED AUDIO VALORIA como plugin (VST3 / AU / Standalone). Reusa EXATAMENTE o mesmo pb::ValoriaPedal do PEDAL BOARD (mesmo som, SMART GATE, TIGHT,
// QUALITY) e o mesmo painel do produto. Todos os parametros viram parametros do host (automacao); o estado do plugin guarda todos eles.
#include <juce_audio_processors/juce_audio_processors.h>
#include "Board/ValoriaPedal.h"

class ValoriaProcessor : public juce::AudioProcessor, private juce::AsyncUpdater {
public:
    ValoriaProcessor();
    ~ValoriaProcessor() override { cancelPendingUpdate(); }
    const juce::String getName() const override { return "ED AUDIO VALORIA"; }
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet(); return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    pb::ValoriaPedal& pedal() noexcept { return ped; }
    bool bypassed() const noexcept { return bypassParam->get(); }
    void toggleBypass() { bypassParam->setValueNotifyingHost(bypassParam->get() ? 0.f : 1.f); }
    // Thread da interface: leva ao host o que mudou no pedal por fora dos parametros (painel do produto, LEARN NOISE...).
    void pullFromPedal();
    // Leva os valores dos parametros do host ao pedal (audio e prepareToPlay). Os parametros do host sao a FONTE DA VERDADE (estado, automacao).
    void pushHostToPedal() noexcept;

private:
    struct Slot { juce::RangedAudioParameter* param = nullptr; int idx = 0; std::atomic<float> lastHost{0.f}, lastPed{0.f}; };
    float hostValue(const Slot& s) const noexcept { return s.param->convertFrom0to1(s.param->getValue()); }
    void handleAsyncUpdate() override { setLatencySamples(ped.latencySamples()); }

    pb::ValoriaPedal ped; std::vector<std::unique_ptr<Slot>> slots; juce::AudioParameterBool* bypassParam = nullptr; int qualityIdx = -1; int lastLatency = -1;
    std::vector<float> bufL, bufR; double sampleRate = 48000.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ValoriaProcessor)
};
