#pragma once
// PEDAL BOARD - catalogo dos efeitos que EXISTEM (cada um vem de um repositorio proprio). A biblioteca da interface mostra so estes.
#include "SustainPedal.h"
#include "ValoriaPedal.h"
#include <functional>

namespace pb {

enum class Category { Dynamics, Distortion, Equalizers, Amplifiers, Cabinets, Delay, Reverb, Modulation, Pitch, Filters, Routing, Utilities };
inline const char* categoryName(Category c) {
    static const char* n[] = { "DYNAMICS", "DISTORTION", "EQUALIZERS", "AMPLIFIERS", "CABINETS & IR", "DELAY", "REVERB", "MODULATION", "PITCH", "FILTERS", "ROUTING", "UTILITIES" };
    return n[(int) c];
}
constexpr int kNumCategories = 12;

struct EffectInfo { const char* id; const char* name; const char* subtitle; Category category; std::function<std::unique_ptr<Pedal>()> make; };

inline const std::vector<EffectInfo>& effects() {
    static const std::vector<EffectInfo> list = {
        { "sustain", "SUSTAIN", "COMPRESSOR + INFINITE SUSTAIN", Category::Dynamics, [] { return std::unique_ptr<Pedal>(new SustainPedal()); } },
        { "valoria", "VALORIA", "TUBE MULTI-DISTORTION", Category::Distortion, [] { return std::unique_ptr<Pedal>(new ValoriaPedal()); } },
    };
    return list;
}
inline const EffectInfo* findEffect(const juce::String& id) {
    for (auto& e : effects()) if (id == e.id) return &e;
    return nullptr;
}

} // namespace pb
