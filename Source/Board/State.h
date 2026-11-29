#pragma once
// PEDAL BOARD - salvar/restaurar a cadeia (quais pedais em quais slots, bypass, todos os parametros, ganhos) em XML.
// Tambem serve de "snapshot": um snapshot e o estado da cadeia inteira naquele momento.
#include "Board.h"
#include "Effects.h"

namespace pb {

inline std::unique_ptr<juce::XmlElement> saveState(const Board& b) {
    auto x = std::make_unique<juce::XmlElement>("PEDALBOARD_STATE"); x->setAttribute("versao", 2);
    x->setAttribute("entradaDb", (double) b.inGainDb.load()); x->setAttribute("saidaDb", (double) b.outGainDb.load());
    for (int s = 0; s < Board::kSlots; ++s) { const Pedal* p = b.pedal(s); if (!p) continue; auto* e = x->createNewChildElement("PEDAL");
        e->setAttribute("slot", s); e->setAttribute("id", p->id()); e->setAttribute("bypass", p->bypass.load());
        for (int k = 0; k < p->numParams(); ++k) e->setAttribute(p->desc(k).id, (double) p->get(k));
        const auto blob = p->saveBlob(); if (!blob.empty()) e->setAttribute("blob", juce::String(blob)); }
    return x;
}

// false se nao for um estado do PEDAL BOARD. Substitui a cadeia atual. Pedais desconhecidos, slots invalidos/repetidos e
// parametros desconhecidos sao ignorados; valores invalidos viram o padrao/sao limitados (Pedal::set).
inline bool loadState(Board& b, const juce::XmlElement& x) {
    if (!x.hasTagName("PEDALBOARD_STATE")) return false;
    auto finite = [](double v, double def) { return std::isfinite(v) ? v : def; };
    b.inGainDb.store((float) std::clamp(finite(x.getDoubleAttribute("entradaDb", 0.0), 0.0), -24.0, 24.0));
    b.outGainDb.store((float) std::clamp(finite(x.getDoubleAttribute("saidaDb", 0.0), 0.0), -24.0, 24.0));
    std::array<std::unique_ptr<Pedal>, Board::kSlots> novos;          // monta tudo fora da cadeia viva
    for (auto* e : x.getChildWithTagNameIterator("PEDAL")) {
        const int slot = e->getIntAttribute("slot", -1); const auto* info = findEffect(e->getStringAttribute("id"));
        if (!info || slot < 0 || slot >= Board::kSlots || novos[(size_t) slot]) continue;
        auto p = info->make(); if (!p) continue; p->bypass.store(e->getBoolAttribute("bypass", false));
        for (int k = 0; k < p->numParams(); ++k) if (e->hasAttribute(p->desc(k).id)) p->set(k, (float) e->getDoubleAttribute(p->desc(k).id));
        if (e->hasAttribute("blob")) p->loadBlob(e->getStringAttribute("blob").toStdString());
        novos[(size_t) slot] = std::move(p);
    }
    b.clear();
    for (int s = 0; s < Board::kSlots; ++s) if (novos[(size_t) s]) b.insert(s, std::move(novos[(size_t) s]));
    return true;
}

} // namespace pb
