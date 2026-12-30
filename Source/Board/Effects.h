#pragma once
// PEDAL BOARD - catalogo dos efeitos que EXISTEM (cada um vem de um repositorio proprio). A biblioteca da interface mostra so estes.
#ifndef PB_BUILTIN_EFFECTS
#define PB_BUILTIN_EFFECTS 1
#endif
#if PB_BUILTIN_EFFECTS
#include "SustainPedal.h"
#include "ChronosPedal.h"
#include "ValoriaPedal.h"
#include "GatePedal.h"
#include "EqPedal.h"
#include "ValvePedal.h"
#include "BassPedal.h"
#include "VocalPedal.h"
#include "PrismPedal.h"
#include "AetherPedal.h"
#include "ValveSoloPedal.h"
#include "AurelioPedal.h"
#endif
#include <functional>
#include <string>
#include <algorithm>
#include <juce_core/juce_core.h>

namespace pb {

enum class Category { Dynamics, Distortion, Equalizers, Preamps, Cabinets, Delay, Reverb, Modulation, Pitch, Filters, Routing, Utilities, Amplifiers, Speakers };   // Amplifiers e Speakers ficam no fim: o numero salvo das categorias dos plugins externos nao muda
inline const char* categoryName(Category c) {
    static const char* n[] = { "DYNAMICS", "DISTORTION", "EQUALIZERS", "PREAMPS", "CABINETS & IR", "DELAY", "REVERB", "MODULATION", "PITCH", "FILTERS", "ROUTING", "UTILITIES", "AMPLIFIERS", "SPEAKERS" };
    return n[(int) c];
}
constexpr int kNumCategories = 14;

struct EffectInfo {
    std::string id, name, subtitle; Category category = Category::Utilities;
    std::function<std::unique_ptr<Pedal>()> make; bool external = false;   // external = carregado de um plugin VST3/AU adicionado pelo usuario
};

// Catalogo: os efeitos embutidos (SUSTAIN, VALORIA) + os externos adicionados pelo campo "ADICIONAR EFEITO" (thread da interface).
class Registry {
public:
    static Registry& get() { static Registry r; return r; }
    const std::vector<EffectInfo>& list() const { return items; }
    const EffectInfo* find(const std::string& id) const { for (auto& e : items) if (e.id == id) return &e; return nullptr; }
    void addExternal(EffectInfo e) { e.external = true; for (auto& x : items) if (x.id == e.id) { x = std::move(e); return; } items.push_back(std::move(e)); }
    bool removeExternal(const std::string& id) { for (size_t i = 0; i < items.size(); ++i) if (items[i].id == id && items[i].external) { items.erase(items.begin() + (long) i); return true; } return false; }
    void clearExternals() { items.erase(std::remove_if(items.begin(), items.end(), [](const EffectInfo& e) { return e.external; }), items.end()); }
private:
    Registry() {
#if PB_BUILTIN_EFFECTS
        items.push_back({ "sustain", "SUSTAIN", "COMPRESSOR + INFINITE SUSTAIN", Category::Dynamics, [] { return std::unique_ptr<Pedal>(new SustainPedal()); }, false });
        items.push_back({ "valoria", "VALORIA", "TUBE MULTI-DISTORTION", Category::Distortion, [] { return std::unique_ptr<Pedal>(new ValoriaPedal()); }, false });
        items.push_back({ "equalizer", "MORPH-EQ", "VACUUM TUBE PARAMETRIC EQ", Category::Equalizers, [] { return std::unique_ptr<Pedal>(new EqPedal()); }, false });
        items.push_back({ "gate", "PRECISION GATE", "NOISE GATE & SUPPRESSOR", Category::Dynamics, [] { return std::unique_ptr<Pedal>(new GatePedal()); }, false });
        items.push_back({ "valve", "VALVE ARCHITECT", "ADVANCED GUITAR TUBE PREAMP", Category::Preamps, [] { return std::unique_ptr<Pedal>(new ValvePedal()); }, false });
        items.push_back({ "bass", "VALVE ARCHITECT BASS", "ADVANCED BASS TUBE PREAMP", Category::Preamps, [] { return std::unique_ptr<Pedal>(new BassPedal()); }, false });
        items.push_back({ "prism", "PRISM", "MULTIDIMENSIONAL VALVE CHORUS", Category::Modulation, [] { return std::unique_ptr<Pedal>(new PrismPedal()); }, false });
        items.push_back({ "aether", "AETHER", "HYBRID MULTIDIMENSIONAL VALVE REVERB", Category::Reverb, [] { return std::unique_ptr<Pedal>(new AetherPedal()); }, false });
        items.push_back({ "chronos", "CHRONOS DELAY", "TEMPORAL MULTIDIMENSIONAL VALVE ENGINE", Category::Delay, [] { return std::unique_ptr<Pedal>(new ChronosPedal()); }, false });
        items.push_back({ "vsd", "VALVE SOLO DISTORTION", "SIGNATURE SERIES - SOLO DISTORTION", Category::Distortion, [] { return std::unique_ptr<Pedal>(new ValveSoloPedal()); }, false });
        items.push_back({ "aurelio", "AURELIO LOUZADA DISTORTION", "SIGNATURE SERIES - HIGH-GAIN VALVE DISTORTION", Category::Distortion, [] { return std::unique_ptr<Pedal>(new AurelioPedal()); }, false });
        items.push_back({ "vocal", "VALVE ARCHITECT VOCAL", "ADVANCED VOCAL TUBE PREAMP", Category::Preamps, [] { return std::unique_ptr<Pedal>(new VocalPedal()); }, false });
#endif
    }
    std::vector<EffectInfo> items;
};
inline const std::vector<EffectInfo>& effects() { return Registry::get().list(); }
inline const EffectInfo* findEffect(const juce::String& id) { return Registry::get().find(id.toStdString()); }

} // namespace pb
