#include "PluginProcessor.h"
#include "PluginEditor.h"

AurelioProcessor::AurelioProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", ald::createLayout()) {
    auto f = userFile(); if (f.existsAsFile()) user.merge(f.loadFileAsString().toStdString());
}

ald::dsp::EngineParams AurelioProcessor::readParams() const {
    auto v = [this](const char* i) { return (double) apvts.getRawParameterValue(i)->load(); };
    ald::dsp::EngineParams p;
    p.inputDb = v(ald::id::input); p.gain = v(ald::id::gain); p.tight = v(ald::id::tight); p.boostDb = v(ald::id::boost); p.bias = v(ald::id::bias);
    p.bass = v(ald::id::bass); p.middle = v(ald::id::middle); p.treble = v(ald::id::treble); p.presence = v(ald::id::presence); p.depth = v(ald::id::depth);
    p.master = v(ald::id::master); p.sag = v(ald::id::sag); p.resonance = v(ald::id::resonance); p.outputDb = v(ald::id::output);
    p.gateThresholdDb = v(ald::id::gateThreshold); p.gateReleaseMs = v(ald::id::gateRelease); p.gateAdaptive = v(ald::id::gateAdaptive) > 0.5;
    p.bypass = v(ald::id::bypass) > 0.5; p.boostEnable = v(ald::id::boostEnable) > 0.5;
    p.mode = (ald::dsp::Mode) juce::jlimit(0, 2, (int) std::lround(v(ald::id::mode))); p.quality = (ald::dsp::Quality) juce::jlimit(0, 3, (int) std::lround(v(ald::id::quality)));
    return p;
}

void AurelioProcessor::prepareToPlay(double sampleRate, int maxBlock) {
    inScratch.assign((size_t) std::max(maxBlock, 1), 0.f);
    engine.prepare(sampleRate, 1);          // the amp is mono: one engine channel, copied to both outputs
    autoMono.prepare(sampleRate);
    reportedLatency = engine.latencySamples(); setLatencySamples(reportedLatency);
}

void AurelioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples(), chs = buffer.getNumChannels(); const bool canScope = (size_t) n <= inScratch.size();   // never allocate on the audio thread
    if (chs < 1 || n < 1) return;
    // Automatic guitar input: no channel menu. See Dsp/AutoMono.h.
    if (chs >= 2) autoMono.process(buffer.getWritePointer(0), buffer.getReadPointer(1), n);
    if (canScope) std::copy(buffer.getReadPointer(0), buffer.getReadPointer(0) + n, inScratch.begin());
    const float pin = buffer.getMagnitude(0, 0, n);
    { juce::AudioBuffer<float> mono(buffer.getArrayOfWritePointers(), 1, n); engine.process(mono, readParams()); }
    for (int c = 1; c < chs; ++c) buffer.copyFrom(c, 0, buffer, 0, 0, n);
    float pout = 0.f; for (int c = 0; c < chs; ++c) pout = std::max(pout, buffer.getMagnitude(c, 0, n));
    telemetry.inPeak.store(std::max(pin, telemetry.inPeak.load() * 0.9f)); telemetry.outPeak.store(std::max(pout, telemetry.outPeak.load() * 0.9f));
    if (canScope) telemetry.push(inScratch.data(), buffer.getReadPointer(0), n);
    if (engine.latencySamples() != reportedLatency) { reportedLatency = engine.latencySamples(); setLatencySamples(reportedLatency); }
}

ald::presets::Values AurelioProcessor::currentValues() const {
    auto v = ald::presets::baseline();
    for (auto& kv : v) if (auto* r = apvts.getRawParameterValue(kv.first)) kv.second = r->load();
    return v;
}
void AurelioProcessor::applyValues(const ald::presets::Values& v) {
    for (auto& kv : v) if (auto* prm = apvts.getParameter(kv.first)) prm->setValueNotifyingHost(prm->convertTo0to1(kv.second));
}
juce::File AurelioProcessor::userFile() { return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("ED AUDIO/Aurelio Louzada Distortion/user-presets.txt"); }
void AurelioProcessor::persistUser() { auto f = userFile(); f.getParentDirectory().createDirectory(); f.replaceWithText(juce::String(user.serialize())); }
const juce::String AurelioProcessor::getProgramName(int i) {
    const int nf = (int) ald::presets::kPresets.size();
    if (i >= 0 && i < nf) return ald::presets::kPresets[(size_t) i].name;
    if (i >= nf && i < getNumPrograms()) return juce::String::fromUTF8(user.list[(size_t) (i - nf)].name.c_str());
    return {};
}
int AurelioProcessor::saveCurrentAs(const juce::String& name) {
    const int r = user.add(name.toStdString(), currentValues());
    if (r >= 0) { persistUser(); const auto clean = ald::presets::UserPresets::cleanName(name.toStdString()); for (size_t k = 0; k < user.list.size(); ++k) if (user.list[k].name == clean) currentProgram = (int) (ald::presets::kPresets.size() + k); ab.init(currentValues()); updateHostDisplay(); }
    return r;
}
void AurelioProcessor::setCurrentProgram(int i) {
    if (i < 0 || i >= getNumPrograms()) return;
    const int nf = (int) ald::presets::kPresets.size();
    currentProgram = i; applyValues(i < nf ? ald::presets::presetValues(i) : user.list[(size_t) (i - nf)].values); ab.init(currentValues());   // a new preset restarts A/B from it
}
void AurelioProcessor::toggleAB() { applyValues(ab.toggle(currentValues())); }

static juce::String encode(const ald::presets::Values& v) { juce::String s; for (auto& kv : v) s << kv.first << "=" << kv.second << ";"; return s; }
static ald::presets::Values decode(const juce::String& s) {
    ald::presets::Values v; for (auto& item : juce::StringArray::fromTokens(s, ";", "")) { auto kv = juce::StringArray::fromTokens(item, "=", ""); if (kv.size() == 2) v[kv[0].toStdString()] = kv[1].getFloatValue(); } return v;
}

void AurelioProcessor::getStateInformation(juce::MemoryBlock& d) {
    auto state = apvts.copyState();
    juce::ValueTree extra("ALD");   // versioned extras: active preset and both A/B memories
    extra.setProperty("v", 1, nullptr); extra.setProperty("userPresets", juce::String(user.serialize()), nullptr); extra.setProperty("program", currentProgram, nullptr); extra.setProperty("abActive", ab.active, nullptr);
    if (ab.initialised) { extra.setProperty("slotA", encode(ab.slot[0]), nullptr); extra.setProperty("slotB", encode(ab.slot[1]), nullptr); }
    state.removeChild(state.getChildWithName("ALD"), nullptr); state.appendChild(extra, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, d);
}
void AurelioProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size); if (!xml) return;
    auto state = juce::ValueTree::fromXml(*xml); auto extra = state.getChildWithName("ALD"); state.removeChild(extra, nullptr);
    apvts.replaceState(state);
    if (extra.isValid() && extra.hasProperty("userPresets")) user.merge(extra["userPresets"].toString().toStdString());   // keeps the project portable
    if (extra.isValid() && extra.hasProperty("slotA")) {
        currentProgram = juce::jlimit(0, getNumPrograms() - 1, (int) extra["program"]); ab.slot[0] = decode(extra["slotA"]); ab.slot[1] = decode(extra["slotB"]);
        ab.active = (int) extra["abActive"] == 1 ? 1 : 0; ab.initialised = true;
    } else { ab.init(currentValues()); }
}

juce::AudioProcessorEditor* AurelioProcessor::createEditor() { return new AurelioEditor(*this); }
