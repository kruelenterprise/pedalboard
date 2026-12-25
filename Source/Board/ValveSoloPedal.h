#pragma once
// VALVE SOLO DISTORTION (Signature Series) dentro da cadeia, COM A SKIN do produto: o pedal embrulha o proprio processador do produto
// (ValveSoloAudioProcessor, repo signature-series) como motor de audio; a interface (ValveSoloAudioProcessorEditor) abre no PEDAL BOARD
// ligada aos mesmos parametros. Os valores ficam nos parametros do pedal (estado/snapshots) e sao copiados para o processador.
#include "Pedal.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "Source/PluginProcessor.h"     // -I external/signature-series/valve-solo-distortion

namespace pb {

class ValveSoloPedal : public Pedal {
public:
    // ids do produto (ed::ids::*) na MESMA ordem dos parametros do pedal (os ids do pedal ficam como antes: estado salvo continua valendo)
    static constexpr int kN = 12;
    static const char* const* ids() { static const char* const a[kN] = { "distortionEnabled", "valveEnabled", "soloEnabled", "gain", "sustain", "tone", "presence", "tubeSaturation", "drive", "gateThreshold", "volume", "soloVolume" }; return a; }
    ValveSoloPedal() : proc(std::make_unique<ValveSoloAudioProcessor>()) {
        define({
            { "distortion", "Distortion Switch", 0, 1, 1, Kind::Toggle },
            { "valve", "Valve Switch", 0, 1, 0, Kind::Toggle },
            { "solo", "Solo Switch", 0, 1, 0, Kind::Toggle },
            { "gain", "Gain", 0, 100, 50, Kind::Continuous, "", "%" },
            { "sustain", "Sustain", 0, 100, 35, Kind::Continuous, "", "%" },
            { "tone", "Tone", 0, 100, 50, Kind::Continuous, "", "%" },
            { "presence", "Presence", 0, 100, 50, Kind::Continuous, "", "%" },
            { "tube", "Tube Saturation", 0, 100, 40, Kind::Continuous, "", "%" },
            { "drive", "Drive", 0, 100, 0, Kind::Continuous, "", "%" },
            { "gate", "Gate", -90, -30, -70, Kind::Continuous, "", "dB" },
            { "volume", "Volume", -24, 12, 0, Kind::Continuous, "", "dB" },
            { "solovol", "Solo Volume", 0, 18, 6, Kind::Continuous, "", "dB" },
        });
        proc->setPlayConfigDetails(2, 2, 48000.0, 512);
    }
    const char* name() const override { return "VALVE SOLO DISTORTION"; }
    const char* id() const override { return "vsd"; }
    ValveSoloAudioProcessor& processor() noexcept { return *proc; }

    void prepare(double sr, int maxBlock) override { proc->setPlayConfigDetails(2, 2, sr, std::max(16, maxBlock)); proc->prepareToPlay(sr, std::max(16, maxBlock)); latency = proc->getLatencySamples(); push(); applied = version(); }
    int latencySamples() const noexcept override { return latency; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) { push(); applied = version(); }
        float* ch[2] = { l, r }; juce::AudioBuffer<float> buf(ch, 2, n);
        for (int i = 0; i < n; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]);      // guitarra mono
        proc->processBlock(buf, midi);
    }

private:
    void push() noexcept { for (int i = 0; i < kN; ++i) if (auto* a = proc->apvts.getRawParameterValue(ids()[i])) a->store(get(i), std::memory_order_relaxed); }   // so atomics: seguro no audio
    std::unique_ptr<ValveSoloAudioProcessor> proc; juce::MidiBuffer midi; uint32_t applied = 0; int latency = 0;
};

} // namespace pb
