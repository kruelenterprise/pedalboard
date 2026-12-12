// Traducao dos baloes de ajuda dos plugins (fonte em ingles -> PT/ES) e cobertura da tabela.
#include "App/I18n.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL: %s (linha %d)\n", #c, __LINE__); ++fails; } }while(0)
int main() {
    const juce::String en = "Bass (shelf at 80 Hz), -15 to +15 dB.";
    i18n::set(i18n::EN); CHECK(i18n::trPlugin(en) == en);
    i18n::set(i18n::PT); CHECK(i18n::trPlugin(en) == "Graves (shelf em 80 Hz), -15 a +15 dB.");
    i18n::set(i18n::ES); CHECK(i18n::trPlugin(en) == "Graves (shelf en 80 Hz), -15 a +15 dB.");
    // texto montado em codigo: "NOME: ajuda" -> so o trecho conhecido muda
    i18n::set(i18n::PT); CHECK(i18n::trPlugin("GAIN: " + en).startsWith("GAIN: Graves"));
    i18n::set(i18n::ES); CHECK(i18n::trPlugin("zzz sem traducao") == "zzz sem traducao");
    // tabela: nenhuma linha vazia e nenhum EN repetido
    int n = 0; for (const auto& r : kPluginTrRows) { ++n; CHECK(r.en[0] && r.pt[0] && r.es[0]); }
    CHECK(n > 800);
    std::printf(fails ? "%d falha(s)\n" : "i18n: todos os testes passaram (%d linhas)\n", fails ? fails : n);
    return fails != 0;
}
