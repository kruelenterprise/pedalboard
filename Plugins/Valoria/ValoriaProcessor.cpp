#include "ValoriaProcessor.h"
#include "ValoriaEditor.h"

ValoriaProcessor::ValoriaProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true).withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    for (int i = 0; i < ped.numParams(); ++i) {
        const auto& d = ped.desc(i); if (std::strcmp(d.id, "gate_learn") == 0) continue;            // LEARN NOISE e um botao de acao, nao um parametro automatizavel
        auto s = std::make_unique<Slot>(); s->idx = i; const juce::ParameterID pid(d.id, 1); const juce::String name(d.name);
        if (d.kind == pb::Kind::Choice) { s->param = new juce::AudioParameterChoice(pid, name, juce::StringArray::fromTokens(d.choices, "|", ""), (int) d.def); }
        else if (d.kind == pb::Kind::Toggle) { s->param = new juce::AudioParameterBool(pid, name, d.def >= 0.5f); }
        else { juce::NormalisableRange<float> r(d.lo, d.hi); if (d.logScale && d.lo > 0.f) r.setSkewForCentre(std::sqrt(d.lo * d.hi)); s->param = new juce::AudioParameterFloat(pid, name, r, d.def, juce::AudioParameterFloatAttributes().withLabel(d.unit)); }
        addParameter(s->param); s->lastHost.store(d.def); s->lastPed.store(d.def); if (std::strcmp(d.id, "quality") == 0) qualityIdx = i; slots.push_back(std::move(s));
    }
    bypassParam = new juce::AudioParameterBool(juce::ParameterID("bypass", 1), "Bypass", false); addParameter(bypassParam);
}

void ValoriaProcessor::pushHostToPedal() noexcept {
    for (auto& sp : slots) { const float h = hostValue(*sp); if (h != sp->lastHost.load(std::memory_order_relaxed)) { sp->lastHost.store(h); ped.set(sp->idx, h); sp->lastPed.store(ped.get(sp->idx)); } }
}

void ValoriaProcessor::prepareToPlay(double rate, int block) {
    sampleRate = rate; const int n = std::max(64, block); bufL.assign((size_t) n, 0.f); bufR.assign((size_t) n, 0.f);
    pushHostToPedal(); ped.prepare(rate, n);   // o pedal ja com os valores do host (QUALITY define a latencia informada) setLatencySamples(ped.latencySamples()); lastLatency = ped.latencySamples();
}

void ValoriaProcessor::processBlock(juce::AudioBuffer<float>& buf, juce::MidiBuffer&) {
    juce::ScopedNoDenormals nd; const int nch = buf.getNumChannels(), total = buf.getNumSamples(); if (nch < 1 || total < 1) return;
    pushHostToPedal();                                                                                                                       // automacao do host -> pedal
    const int lat = ped.latencySamples(); if (lat != lastLatency) { lastLatency = lat; triggerAsyncUpdate(); }                                              // QUALITY mudou: avisa o host da nova latencia
    float* L = buf.getWritePointer(0); float* R = nch > 1 ? buf.getWritePointer(1) : nullptr; const int cap = (int) bufL.size();
    for (int off = 0; off < total; off += cap) {
        const int n = std::min(cap, total - off); std::memcpy(bufL.data(), L + off, sizeof(float) * (size_t) n); std::memcpy(bufR.data(), R ? R + off : L + off, sizeof(float) * (size_t) n);
        ped.process(bufL.data(), bufR.data(), n); std::memcpy(L + off, bufL.data(), sizeof(float) * (size_t) n); if (R) std::memcpy(R + off, bufR.data(), sizeof(float) * (size_t) n);
    }
}

void ValoriaProcessor::pullFromPedal() {
    for (auto& sp : slots) { const float v = ped.get(sp->idx); if (v != sp->lastPed.load()) { sp->lastPed.store(v); sp->param->setValueNotifyingHost(sp->param->convertTo0to1(v)); sp->lastHost.store(hostValue(*sp)); } }
}

void ValoriaProcessor::getStateInformation(juce::MemoryBlock& out) {
    juce::XmlElement x("ED_VALORIA"); x.setAttribute("v", 1); for (auto& sp : slots) x.setAttribute(ped.desc(sp->idx).id, (double) hostValue(*sp));   // o host e a fonte da verdade x.setAttribute("bypass", bypassed()); copyXmlToBinary(x, out);
}
void ValoriaProcessor::setStateInformation(const void* data, int size) {
    auto x = getXmlFromBinary(data, size); if (!x || !x->hasTagName("ED_VALORIA")) return;
    for (auto& sp : slots) { const char* id = ped.desc(sp->idx).id; if (!x->hasAttribute(id)) continue; const float v = (float) x->getDoubleAttribute(id); ped.set(sp->idx, v); const float real = ped.get(sp->idx); sp->lastPed.store(real); sp->param->setValueNotifyingHost(sp->param->convertTo0to1(real)); sp->lastHost.store(hostValue(*sp)); }
    bypassParam->setValueNotifyingHost(x->getBoolAttribute("bypass") ? 1.f : 0.f);
}

juce::AudioProcessorEditor* ValoriaProcessor::createEditor() { return new ValoriaEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ValoriaProcessor(); }
