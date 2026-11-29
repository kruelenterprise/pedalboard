#pragma once
// PEDAL BOARD - salvar/restaurar o estado da cadeia (ordem, bypass, todos os parametros, ganhos) em XML.
#include "Board.h"
#include <juce_core/juce_core.h>

namespace pb {

inline std::unique_ptr<juce::XmlElement> saveState(const Board& b) {
    auto x = std::make_unique<juce::XmlElement>("PEDALBOARD_STATE"); x->setAttribute("versao", 1);
    x->setAttribute("entradaDb", (double) b.inGainDb.load()); x->setAttribute("saidaDb", (double) b.outGainDb.load());
    juce::StringArray ord; for (int idx : b.order()) ord.add(b.pedal(idx).id()); x->setAttribute("ordem", ord.joinIntoString(","));
    for (int i = 0; i < b.size(); ++i) { const auto& p = b.pedal(i); auto* e = x->createNewChildElement("PEDAL");
        e->setAttribute("id", p.id()); e->setAttribute("bypass", p.bypass.load());
        for (int k = 0; k < p.numParams(); ++k) e->setAttribute(p.desc(k).id, (double) p.get(k)); }
    return x;
}

// false se nao for um estado do PEDAL BOARD. Valores invalidos viram o padrao/sao limitados (Pedal::set); pedais/parametros desconhecidos sao ignorados.
inline bool loadState(Board& b, const juce::XmlElement& x) {
    if (!x.hasTagName("PEDALBOARD_STATE")) return false;
    auto finite = [](double v, double def) { return std::isfinite(v) ? v : def; };
    b.inGainDb.store((float) std::clamp(finite(x.getDoubleAttribute("entradaDb", 0.0), 0.0), -24.0, 24.0));
    b.outGainDb.store((float) std::clamp(finite(x.getDoubleAttribute("saidaDb", 0.0), 0.0), -24.0, 24.0));
    for (auto* e : x.getChildWithTagNameIterator("PEDAL")) {
        const auto pid = e->getStringAttribute("id");
        for (int i = 0; i < b.size(); ++i) { auto& p = b.pedal(i); if (pid != p.id()) continue;
            p.bypass.store(e->getBoolAttribute("bypass", false));
            for (int k = 0; k < p.numParams(); ++k) if (e->hasAttribute(p.desc(k).id)) p.set(k, (float) e->getDoubleAttribute(p.desc(k).id)); }
    }
    if (x.hasAttribute("ordem")) {   // pedais citados na ordem salva primeiro; os que faltam ficam no fim, na ordem atual
        std::vector<int> o; auto cur = b.order(); auto ids = juce::StringArray::fromTokens(x.getStringAttribute("ordem"), ",", "");
        for (auto& s : ids) for (int i = 0; i < b.size(); ++i) if (s == b.pedal(i).id() && std::find(o.begin(), o.end(), i) == o.end()) o.push_back(i);
        for (int i : cur) if (std::find(o.begin(), o.end(), i) == o.end()) o.push_back(i);
        b.setOrder(o);
    }
    return true;
}

} // namespace pb
