#pragma once
// Produtos ED AUDIO da loja (VST3 instalado pelo .pkg): nome do pacote -> categoria na biblioteca do PEDAL BOARD.
// Gerado a partir de catalogo.csv do lote do Dot (26/12/2026). Alto-falante tem categoria propria SPEAKERS (13); microfone fica em CABINETS & IR.
#include <juce_core/juce_core.h>
namespace pb {
struct EdAudioEntry { const char* bundle; int category; };   // category = indice de pb::Category (Cabinets = 4, Amplifiers = 12, Speakers = 13)
inline const EdAudioEntry* edAudioTable(int& n) {
    static const EdAudioEntry t[] = {
        { "ED AUDIO Mini 1", 12 },
        { "ED AUDIO Mini 4", 12 },
        { "ED AUDIO Mini 5", 12 },
        { "ED AUDIO Mini 10", 12 },
        { "ED AUDIO Mini Solid 10", 12 },
        { "ED AUDIO Studio American 12", 12 },
        { "ED AUDIO Studio British 15", 12 },
        { "ED AUDIO Studio Blues 15", 12 },
        { "ED AUDIO Studio British 18", 12 },
        { "ED AUDIO Studio Classic 22", 12 },
        { "ED AUDIO Studio British 30", 12 },
        { "ED AUDIO Studio Stereo 40", 12 },
        { "ED AUDIO Stage American 40", 12 },
        { "ED AUDIO Stage British 40", 12 },
        { "ED AUDIO Stage Heavy 50", 12 },
        { "ED AUDIO Stage American 60", 12 },
        { "ED AUDIO Stage American 85", 12 },
        { "ED AUDIO Stage Fusion 100", 12 },
        { "ED AUDIO Stage Stereo 120", 12 },
        { "ED AUDIO Classic British 30", 12 },
        { "ED AUDIO Classic British 50", 12 },
        { "ED AUDIO Classic British 100", 12 },
        { "ED AUDIO British Lead 100", 12 },
        { "ED AUDIO British Modern 100", 12 },
        { "ED AUDIO British Multichannel 100", 12 },
        { "ED AUDIO Heavy British 50", 12 },
        { "ED AUDIO American Rectified 100", 12 },
        { "ED AUDIO American Lead 100", 12 },
        { "ED AUDIO American Extreme 120", 12 },
        { "ED AUDIO American Precision 100", 12 },
        { "ED AUDIO German Precision 100", 12 },
        { "ED AUDIO American Progressive 90", 12 },
        { "ED AUDIO Bass Vintage 30", 12 },
        { "ED AUDIO Bass Studio 60", 12 },
        { "ED AUDIO Bass Studio 100", 12 },
        { "ED AUDIO Bass Classic 300", 12 },
        { "ED AUDIO Bass Fusion 500", 12 },
        { "ED AUDIO Bass Precision 800", 12 },
        { "ED AUDIO Bass Hybrid 900", 12 },
        { "ED AUDIO Bass Extreme 1200", 12 },
        { "ED AUDIO Acoustic Natural 30", 12 },
        { "ED AUDIO Acoustic Studio 60", 12 },
        { "ED AUDIO Acoustic Professional 100 Instrument", 12 },
        { "ED AUDIO Acoustic Concert 120", 12 },
        { "ED AUDIO Acoustic Stereo 200", 12 },
        { "ED AUDIO Power 6V6", 12 },
        { "ED AUDIO Power 6L6GC", 12 },
        { "ED AUDIO Power EL84", 12 },
        { "ED AUDIO Power EL34", 12 },
        { "ED AUDIO Power KT66", 12 },
        { "ED AUDIO Power KT88", 12 },
        { "ED AUDIO Power 6550", 12 },
        { "ED AUDIO Power Class AB", 12 },
        { "ED AUDIO Power Class D", 12 },
        { "ED AUDIO Power Reference", 12 },
        { "ED AUDIO 1x8 Mini", 4 },
        { "ED AUDIO 1x10 Compact", 4 },
        { "ED AUDIO 1x12 Studio", 4 },
        { "ED AUDIO 2x10 Classic", 4 },
        { "ED AUDIO 2x12 Professional", 4 },
        { "ED AUDIO 2x12 Vertical", 4 },
        { "ED AUDIO 4x10 Vintage", 4 },
        { "ED AUDIO 4x12 Straight", 4 },
        { "ED AUDIO 4x12 Angled", 4 },
        { "ED AUDIO 4x12 Oversized", 4 },
        { "ED AUDIO 1x15 Deep", 4 },
        { "ED AUDIO 8x10 Bass Tower", 4 },
        { "ED AUDIO Bass 1x10", 4 },
        { "ED AUDIO Bass 1x12", 4 },
        { "ED AUDIO Bass 1x18", 4 },
        { "ED AUDIO Bass 2x10", 4 },
        { "ED AUDIO Bass 2x12", 4 },
        { "ED AUDIO Bass 2x15", 4 },
        { "ED AUDIO Bass 4x10", 4 },
        { "ED AUDIO Bass 6x10", 4 },
        { "ED AUDIO Alnico Vintage 8 Speaker", 13 },
        { "ED AUDIO Alnico Vintage 8 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Alnico Classic 12 Speaker", 13 },
        { "ED AUDIO Alnico Classic 12 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Alnico Gold 12 Speaker", 13 },
        { "ED AUDIO Alnico Gold 12 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Vintage 25 Speaker", 13 },
        { "ED AUDIO Ceramic Vintage 25 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Classic 30 Speaker", 13 },
        { "ED AUDIO Ceramic Classic 30 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Lead 60 Speaker", 13 },
        { "ED AUDIO Ceramic Lead 60 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Warm 65 Speaker", 13 },
        { "ED AUDIO Ceramic Warm 65 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Rock 75 Speaker", 13 },
        { "ED AUDIO Ceramic Rock 75 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Ceramic Extreme 100 Speaker", 13 },
        { "ED AUDIO Ceramic Extreme 100 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO American Clean 100 Speaker", 13 },
        { "ED AUDIO American Clean 100 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Neo Studio 12 Speaker", 13 },
        { "ED AUDIO Neo Studio 12 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Bass Punch 10 Speaker", 13 },
        { "ED AUDIO Bass Punch 10 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Bass Deep 15 Speaker", 13 },
        { "ED AUDIO Bass Deep 15 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Bass Sub 18 Speaker", 13 },
        { "ED AUDIO Bass Sub 18 Cone Monitor", 13 },   // nome antigo (plugin ja instalado)
        { "ED AUDIO Dynamic 57 Reference Mic Monitor", 4 },
        { "ED AUDIO Dynamic 421 Reference Mic Monitor", 4 },
        { "ED AUDIO Dynamic 906 Reference Mic Monitor", 4 },
        { "ED AUDIO Ribbon 121 Reference Mic Monitor", 4 },
        { "ED AUDIO Condenser 87 Reference Mic Monitor", 4 },
        { "ED AUDIO Condenser 414 Reference Mic Monitor", 4 },
    };
    n = (int) (sizeof(t) / sizeof(t[0])); return t;
}
// -1 = nao e um produto ED AUDIO conhecido.
inline int edAudioCategory(const juce::String& bundleNameNoExt) { int n = 0; const auto* t = edAudioTable(n); for (int i = 0; i < n; ++i) if (bundleNameNoExt == t[i].bundle) return t[i].category; return -1; }
} // namespace pb
