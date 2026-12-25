#!/bin/bash
# Sincroniza vendor/aurelio com a origem (Edkruel/edaudio, signature-series/aurelio-louzada) e reaplica as 2 alteracoes de vendor/aurelio/ORIGEM.md.
# Uso: scripts/sync-aurelio.sh /caminho/para/edaudio/signature-series/aurelio-louzada
set -e
A="${1:?informe a pasta aurelio-louzada da origem}"; V="$(cd "$(dirname "$0")/.." && pwd)/vendor/aurelio"
rm -rf "$V/Source" "$V/assets"; mkdir -p "$V/Source" "$V/assets/brand" "$V/assets/skin"
cp -r "$A/Source/Dsp" "$V/Source/Dsp"; for f in PluginProcessor.h PluginProcessor.cpp PluginEditor.h PluginEditor.cpp Parameters.h PresetLogic.h UpdateCheck.h; do cp "$A/Source/$f" "$V/Source/$f"; done
cp "$A/assets/brand/logo-horizontal-claro.png" "$V/assets/brand/"; for f in plate fader_cap mode_cap ab_lit ab_unlit q_lit q_unlit; do cp "$A/assets/skin/$f.png" "$V/assets/skin/"; done
cp "$A/product.json" "$V/product.json"
sed -i.bak 's/#include <BinaryData.h>/#include <AldData.h>/; s/BinaryData::/AldData::/g' "$V/Source/PluginEditor.cpp"
sed -i.bak '/^juce::AudioProcessor\* JUCE_CALLTYPE createPluginFilter() { return new AurelioProcessor(); }$/d' "$V/Source/PluginProcessor.cpp"
rm -f "$V"/Source/*.bak; echo "vendor/aurelio sincronizado."
