#pragma once
// PEDAL BOARD - regra de ligacao como num equipamento real: um CABECOTE (ou estagio de potencia) so se liga a uma CAIXA/alto-falante,
// nunca a um COMBO nem a outro cabecote. Combo ja tem caixa. Funcao pura (testavel): a interface so pergunta e mostra o aviso.
#include "Effects.h"
#include <juce_core/juce_core.h>
#include <set>
#include <string>
#include <vector>

namespace pb {

enum class RigKind { Other, Head, Combo, Cabinet };

// Nome canonico: minusculas, so letras/numeros, sem "ed audio" no comeco nem sufixos de produto ("valve series", "instrument").
inline std::string rigName(const std::string& n) {
    juce::String t = juce::String(n).toLowerCase().replace(juce::String::fromUTF8("\xc3\x97"), "x"); juce::String o;
    for (auto c : t) if (juce::CharacterFunctions::isLetterOrDigit(c)) o << juce::String::charToString(c);
    o = o.fromFirstOccurrenceOf("edaudio", false, false); for (auto suf : { "valveseries", "instrument" }) if (o.endsWith(suf)) o = o.dropLastCharacters((int) std::strlen(suf));
    return o.toStdString();
}

inline RigKind rigKindOf(const std::string& name, Category cat) {
    if (cat == Category::Cabinets || cat == Category::Speakers) return RigKind::Cabinet;
    if (cat != Category::Amplifiers) return RigKind::Other;
    static const std::set<std::string> heads = { "classicbritish30", "classicbritish50", "classicbritish100", "britishlead100", "britishmodern100", "britishmultichannel100", "heavybritish50",
        "americanrectified100", "americanlead100", "americanextreme120", "americanprecision100", "germanprecision100", "americanprogressive90",
        "bassclassic300", "bassfusion500", "bassprecision800", "basshybrid900", "bassextreme1200" };
    const auto n = rigName(name);
    if (heads.count(n) || n.rfind("power", 0) == 0) return RigKind::Head;          // cabecotes de guitarra/baixo e estagios de potencia
    for (auto pre : { "mini", "studio", "stage", "bassvintage", "bassstudio" }) if (n.rfind(pre, 0) == 0) return RigKind::Combo;
    return RigKind::Other;   // acusticos (041-045) e demais: sem regra ate o Dot confirmar se tem caixa
}

// Vazio = cadeia valida. Percorre da entrada para a saida: depois de um cabecote so pode vir caixa (ou efeito qualquer, como no loop de efeitos), nunca combo/outro cabecote.
inline juce::String rigProblem(const std::vector<RigKind>& chain) {
    bool open = false;
    for (auto k : chain) {
        if (k == RigKind::Head) { if (open) return "A head connects to a cabinet, not to another head. Put a cabinet after the first head."; open = true; }
        else if (k == RigKind::Combo) { if (open) return "A head connects to a cabinet, not to a combo (the combo already has its own speaker). Put a cabinet after the head first."; }
        else if (k == RigKind::Cabinet) open = false;
    }
    return {};
}
inline bool headWithoutCabinet(const std::vector<RigKind>& chain) { bool open = false; for (auto k : chain) { if (k == RigKind::Head) open = true; else if (k == RigKind::Cabinet) open = false; } return open; }

} // namespace pb
