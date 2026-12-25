# vendor/aurelio — AURELIO LOUZADA DISTORTION (DSP + interface com skin)

Copia de `signature-series/aurelio-louzada` do repositorio `Edkruel/edaudio` (Source/ e assets/ usados pelo plugin). Existe aqui porque o
repositorio de origem esta em outra conta do GitHub e o app precisa compilar so com o acesso da conta kruelenterprise.

Alteracoes feitas na copia (so estas; refaca ao sincronizar, ver `scripts/sync-aurelio.sh`):
1. `Source/PluginEditor.cpp`: `#include <BinaryData.h>` e `BinaryData::` viram `<AldData.h>` e `AldData::` (o PEDAL BOARD ja tem um BinaryData proprio).
2. `Source/PluginProcessor.cpp`: removida a funcao `createPluginFilter()` (so o plugin precisa dela).

Nao edite o resto aqui: mude na origem e sincronize. Quando o produto tiver repositorio proprio em kruelenterprise, troque por submodulo.
