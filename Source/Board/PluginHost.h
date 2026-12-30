#pragma once
// PEDAL BOARD - efeitos EXTERNOS (VST3 / AU): o campo "ADICIONAR EFEITO" da biblioteca carrega um plugin sem mexer no codigo.
// Cada efeito novo que a gente criar so precisa ser compilado como plugin VST3/AU; o PEDAL BOARD o carrega, mostra na biblioteca
// e o poe na cadeia como qualquer outro pedal. Precisa de juce_audio_processors com JUCE_PLUGINHOST_VST3 (e _AU no Mac).
#include "Effects.h"
#include "EdAudioCatalog.h"
#include <deque>
#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>

namespace pb {

// Um plugin externo dentro da cadeia. Parametros do plugin viram parametros genericos (0..100 %, chaves, listas).
class PluginPedal : public Pedal {
public:
    PluginPedal(std::unique_ptr<juce::AudioPluginInstance> p, std::string effectId, std::string displayName)
        : inst(std::move(p)), pid(std::move(effectId)), pname(std::move(displayName)) {
        std::vector<ParamDesc> d;
        for (auto* prm : inst->getParameters()) {
            if (d.size() >= 64) break;
            if (!prm->isAutomatable() && !prm->isBoolean()) continue;
            if (prm == inst->getBypassParameter() || prm->getName(40).equalsIgnoreCase("bypass")) continue;   // o contorno e do PEDAL BOARD
            params.push_back(prm);
            ids.push_back("p" + std::to_string(params.size() - 1)); names.push_back(prm->getName(40).toStdString());
            ParamDesc pd { ids.back().c_str(), names.back().c_str(), 0.f, 100.f, prm->getDefaultValue() * 100.f, Kind::Continuous, "", "%" };
            const int steps = prm->getNumSteps();
            if (prm->isBoolean() || (prm->isDiscrete() && steps == 2)) { pd.lo = 0; pd.hi = 1; pd.def = prm->getDefaultValue() >= 0.5f ? 1.f : 0.f; pd.kind = Kind::Toggle; pd.unit = ""; }
            else if (prm->isDiscrete() && steps >= 2 && steps <= 16) {
                juce::StringArray opts; for (int i = 0; i < steps; ++i) { auto t = prm->getText((float) i / (float) (steps - 1), 24); opts.add(t.isNotEmpty() ? t.replace("|", "/") : juce::String(i)); }
                choices.push_back(opts.joinIntoString("|").toStdString()); pd.choices = choices.back().c_str(); pd.kind = Kind::Choice; pd.lo = 0; pd.hi = (float) steps - 1.f; pd.def = std::round(prm->getDefaultValue() * (float) (steps - 1)); pd.unit = ""; }
            steps_.push_back(steps); d.push_back(pd);
        }
        define(std::move(d));
    }
    const char* name() const override { return pname.c_str(); }
    const char* id() const override { return pid.c_str(); }

    void prepare(double sr, int maxBlock) override {
        inst->releaseResources();
        juce::AudioProcessor::BusesLayout st; st.inputBuses.add(juce::AudioChannelSet::stereo()); st.outputBuses.add(juce::AudioChannelSet::stereo());
        if (inst->getBusCount(false) == 0) st.outputBuses.clear(); if (inst->getBusCount(true) == 0) st.inputBuses.clear();
        if (!inst->setBusesLayout(st)) { juce::AudioProcessor::BusesLayout mo; if (inst->getBusCount(true) > 0) mo.inputBuses.add(juce::AudioChannelSet::mono()); if (inst->getBusCount(false) > 0) mo.outputBuses.add(juce::AudioChannelSet::mono()); inst->setBusesLayout(mo); }
        inst->setRateAndBufferSizeDetails(sr, maxBlock); inst->prepareToPlay(sr, maxBlock);
        nIn = std::max(1, inst->getTotalNumInputChannels()); nOut = std::max(1, inst->getTotalNumOutputChannels());
        work.setSize(std::max(2, std::max(nIn, nOut)), maxBlock, false, true, false); midi.ensureSize(256); applied = 0;
        latency = std::max(0, inst->getLatencySamples());   // plugins com oversampling (ex.: Valve Series, 32 amostras) informam a latencia: o PEDAL BOARD a soma e informa ao host
    }
    int latencySamples() const noexcept override { return latency; }
    void process(float* l, float* r, int n) noexcept override {
        if (version() != applied) applyParams();
        const int chans = std::max(nIn, nOut);
        if (n > work.getNumSamples()) return;                           // maior que o previsto (nao deveria ocorrer): deixa passar
        if (nIn == 1) { float* w = work.getWritePointer(0); for (int i = 0; i < n; ++i) w[i] = 0.5f * (l[i] + r[i]); for (int c = 1; c < chans; ++c) work.clear(c, 0, n); }
        else { std::memcpy(work.getWritePointer(0), l, sizeof(float) * (size_t) n); std::memcpy(work.getWritePointer(1), r, sizeof(float) * (size_t) n); for (int c = 2; c < chans; ++c) work.clear(c, 0, n); }
        midi.clear();
        { juce::AudioBuffer<float> view(work.getArrayOfWritePointers(), chans, n); inst->processBlock(view, midi); }
        if (nOut == 1) { const float* w = work.getReadPointer(0); std::memcpy(l, w, sizeof(float) * (size_t) n); std::memcpy(r, w, sizeof(float) * (size_t) n); }
        else { std::memcpy(l, work.getReadPointer(0), sizeof(float) * (size_t) n); std::memcpy(r, work.getReadPointer(1), sizeof(float) * (size_t) n); }
    }
    std::string saveBlob() const override { const_cast<PluginPedal*>(this)->applyParams();   // garante que o preset do plugin reflete os controles atuais
        juce::MemoryBlock mb; inst->getStateInformation(mb); return mb.toBase64Encoding().toStdString(); }
    void loadBlob(const std::string& b64) override {
        juce::MemoryBlock mb; if (!mb.fromBase64Encoding(juce::String(b64)) || mb.getSize() == 0) return;
        inst->setStateInformation(mb.getData(), (int) mb.getSize());
        for (size_t i = 0; i < params.size(); ++i) { const float v = params[i]->getValue(); set((int) i, toNatural((int) i, v)); }   // reflete o preset restaurado nos controles
    }
    juce::AudioPluginInstance& plugin() { return *inst; }

private:
    float toNatural(int i, float norm) const { const auto& d = desc(i); if (d.kind == Kind::Toggle) return norm >= 0.5f ? 1.f : 0.f; if (d.kind == Kind::Choice) return std::round(norm * (float) (steps_[(size_t) i] - 1)); return norm * 100.f; }
    float toNormal(int i, float nat) const { const auto& d = desc(i); if (d.kind == Kind::Toggle) return nat >= 0.5f ? 1.f : 0.f; if (d.kind == Kind::Choice) return nat / (float) std::max(1, steps_[(size_t) i] - 1); return nat / 100.f; }
    void applyParams() noexcept { applied = version(); for (size_t i = 0; i < params.size(); ++i) { const float v = std::clamp(toNormal((int) i, get((int) i)), 0.f, 1.f); if (std::fabs(params[i]->getValue() - v) > 1e-5f) params[i]->setValue(v); } }

    std::unique_ptr<juce::AudioPluginInstance> inst; std::string pid, pname;
    std::deque<std::string> ids, names, choices; std::vector<juce::AudioProcessorParameter*> params; std::vector<int> steps_;
    juce::AudioBuffer<float> work; juce::MidiBuffer midi; int nIn = 2, nOut = 2, latency = 0; uint32_t applied = 0;
};

// Gerencia os efeitos externos: escanear um arquivo de plugin, registrar na biblioteca e lembrar entre execucoes.
class ExternalEffects {
public:
    explicit ExternalEffects(juce::File store) : storeFile(std::move(store)) { formats.addDefaultFormats(); }

    // Le o plugin (arquivo .vst3/.component/.dll...). So efeitos; instrumentos sao ignorados. 'error' explica a falha.
    juce::Array<juce::PluginDescription> scan(const juce::File& f, juce::String& error) {
        juce::Array<juce::PluginDescription> out; error.clear();
        if (!f.exists()) { error = "Arquivo nao encontrado."; return out; }
        for (auto* fmt : formats.getFormats()) if (fmt->fileMightContainThisPluginType(f.getFullPathName())) {
            juce::OwnedArray<juce::PluginDescription> found; fmt->findAllTypesForFile(found, f.getFullPathName());
            for (auto* d : found) { if (!d->isInstrument) out.add(*d); }
        }
        if (out.isEmpty()) error = "Nenhum efeito (VST3/AU) encontrado nesse arquivo. Instrumentos nao entram na cadeia.";
        return out;
    }
    // Cria o efeito no catalogo (e grava). Retorna o id do catalogo.
    std::string add(const juce::PluginDescription& d, Category cat, bool persist = true) {
        const std::string id = "ext:" + d.createIdentifierString().toStdString();
        EffectInfo e; e.id = id; e.name = d.name.toUpperCase().toStdString(); e.subtitle = (d.manufacturerName.isNotEmpty() ? d.manufacturerName.toUpperCase() : juce::String("PLUGIN EXTERNO")).toStdString(); e.category = cat;
        auto* self = this; const juce::PluginDescription desc = d; const std::string name = e.name;
        e.make = [self, desc, id, name]() -> std::unique_ptr<Pedal> { juce::String err; std::unique_ptr<juce::AudioPluginInstance> p(self->formats.createPluginInstance(desc, self->sr, self->block, err)); if (!p) return nullptr; return std::make_unique<PluginPedal>(std::move(p), id, name); };
        Registry::get().addExternal(std::move(e));
        entries.removeIf([&](const Entry& x) { return x.desc.createIdentifierString() == d.createIdentifierString(); }); entries.add({ d, cat });
        if (persist) save();
        return id;
    }
    bool remove(const std::string& id) { const bool ok = Registry::get().removeExternal(id); entries.removeIf([&](const Entry& x) { return "ext:" + x.desc.createIdentifierString().toStdString() == id; }); if (ok) save(); return ok; }
    void loadAll() {   // ao abrir o app: recria o catalogo externo salvo (arquivos que sumiram ficam de fora, sem erro)
        auto x = juce::parseXML(storeFile); if (!x || !x->hasTagName("PEDALBOARD_EFFECTS")) return;
        for (auto* e : x->getChildWithTagNameIterator("EFFECT")) {
            juce::PluginDescription d; if (auto* dx = e->getChildByName("PLUGIN")) if (!d.loadFromXml(*dx)) continue;
            if (d.name.isEmpty() || !juce::File(d.fileOrIdentifier).exists()) continue;
            add(d, (Category) juce::jlimit(0, kNumCategories - 1, e->getIntAttribute("categoria", (int) Category::Utilities)), false);
        }
    }
    // Produtos ED AUDIO instalados (.pkg da loja): acha o VST3 pelo nome do pacote e devolve os ainda nao registrados, ja com a categoria certa.
    // Pode rodar fora da thread de interface (so le disco e abre o plugin para ler a descricao).
    struct Found { juce::PluginDescription desc; Category cat; };
    static juce::Array<juce::File> edAudioFolders() {
        juce::Array<juce::File> f;
#if JUCE_MAC
        f.add(juce::File("/Library/Audio/Plug-Ins/VST3")); f.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Library/Audio/Plug-Ins/VST3"));
#elif JUCE_WINDOWS
        f.add(juce::File("C:\\Program Files\\Common Files\\VST3"));
#else
        f.add(juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".vst3")); f.add(juce::File("/usr/lib/vst3"));
#endif
        return f;
    }
    juce::StringArray registeredPaths() const { juce::StringArray a; for (auto& e : entries) a.add(e.desc.fileOrIdentifier); return a; }   // chamar na thread da interface
    juce::Array<Found> discoverEdAudio(const juce::Array<juce::File>& folders, const juce::StringArray& registered, const std::function<bool()>& shouldExit) {
        juce::Array<Found> out;
        for (auto& dir : folders) {
            if (!dir.isDirectory()) continue;
            for (auto& f : dir.findChildFiles(juce::File::findFilesAndDirectories, false, "ED AUDIO*.vst3")) {
                if (shouldExit && shouldExit()) return out;
                const int cat = edAudioCategory(f.getFileNameWithoutExtension()); if (cat < 0 || registered.contains(f.getFullPathName())) continue;
                juce::String err; auto d = scan(f, err); for (auto& x : d) out.add({ x, (Category) cat });
            }
        }
        return out;
    }
    void setConfig(double sampleRate, int blockSize) { sr = sampleRate; block = blockSize; }
    juce::AudioPluginFormatManager formats;
private:
    struct Entry { juce::PluginDescription desc; Category cat; };
    void save() const { juce::XmlElement x("PEDALBOARD_EFFECTS"); for (auto& e : entries) { auto* c = x.createNewChildElement("EFFECT"); c->setAttribute("categoria", (int) e.cat); c->addChildElement(e.desc.createXml().release()); } storeFile.getParentDirectory().createDirectory(); x.writeTo(storeFile); }
    juce::File storeFile; juce::Array<Entry> entries; double sr = 48000.0; int block = 512;
};

} // namespace pb
