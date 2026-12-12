#pragma once
// Idiomas do app: 0 = English (US, padrao), 1 = Portugues, 2 = Espanol.
// O codigo guarda o texto em portugues e TR("...") devolve o texto no idioma escolhido
// (se nao houver traducao, devolve o proprio texto: nunca quebra).
#include <juce_core/juce_core.h>
#include <unordered_map>
#include <string>
#include "I18nTable.h"

namespace i18n {
enum Lang { EN = 0, PT = 1, ES = 2 };
inline int& current() { static int l = EN; return l; }
inline void set(int l) { current() = (l < 0 || l > 2) ? (int) EN : l; }
inline const char* code(int l) { return l == PT ? "pt" : l == ES ? "es" : "en"; }
inline int fromCode(const juce::String& c) { return c == "pt" ? (int) PT : c == "es" ? (int) ES : (int) EN; }
inline const char* name(int l) { return l == PT ? "Portugu\xc3\xaas" : l == ES ? "Espa\xc3\xb1ol" : "English (US)"; }
inline juce::String tr(const char* pt) {
    const int l = current();
    if (l == PT) return juce::String::fromUTF8(pt);
    static const std::unordered_map<std::string, const TrRow*> map = [] {
        std::unordered_map<std::string, const TrRow*> m;
        for (const auto& r : kTrRows) m.emplace(r.pt, &r);
        return m;
    }();
    auto it = map.find(pt);
    if (it == map.end()) return juce::String::fromUTF8(pt);
    return juce::String::fromUTF8(l == ES ? it->second->es : it->second->en);
}
inline std::string trs(const char* pt) { return tr(pt).toStdString(); }
} // namespace i18n
#define TRS(s) i18n::trs(s)
#define TR(s) i18n::tr(s)
