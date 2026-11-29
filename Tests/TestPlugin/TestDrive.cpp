// Plugin de teste (VST3): "TestDrive". Serve para provar que o PEDAL BOARD carrega efeitos externos. Nao e um produto.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

class TestDrive : public juce::AudioProcessor {
public:
    TestDrive() : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
        addParameter(drive = new juce::AudioParameterFloat({ "drive", 1 }, "Drive", 0.f, 1.f, 0.5f));
        addParameter(level = new juce::AudioParameterFloat({ "level", 1 }, "Level", 0.f, 1.f, 1.f));
        addParameter(invert = new juce::AudioParameterBool({ "invert", 1 }, "Invert", false));
        addParameter(mode = new juce::AudioParameterChoice({ "mode", 1 }, "Mode", juce::StringArray { "SOFT", "HARD", "FOLD" }, 0));
    }
    const juce::String getName() const override { return "TestDrive"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) override {
        const float g = 1.f + 20.f * drive->get(); const int m = mode->getIndex(); const float sgn = invert->get() ? -1.f : 1.f;
        for (int c = 0; c < b.getNumChannels(); ++c) { auto* x = b.getWritePointer(c);
            for (int i = 0; i < b.getNumSamples(); ++i) { float y = x[i] * g; y = m == 0 ? std::tanh(y) : (m == 1 ? juce::jlimit(-1.f, 1.f, y) : std::sin(y)); x[i] = sgn * level->get() * y; } }
    }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& d) override { juce::MemoryOutputStream o(d, true); o.writeFloat(drive->get()); o.writeFloat(level->get()); o.writeBool(invert->get()); o.writeInt(mode->getIndex()); o.writeString("TestDrive-estado-1"); }
    void setStateInformation(const void* data, int size) override { juce::MemoryInputStream in(data, (size_t) size, false); *drive = in.readFloat(); *level = in.readFloat(); *invert = in.readBool(); *mode = in.readInt(); }
private:
    juce::AudioParameterFloat *drive, *level; juce::AudioParameterBool* invert; juce::AudioParameterChoice* mode;
};
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TestDrive(); }
