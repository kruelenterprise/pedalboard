# Ícones dos pedais (arte do cartão)

O cartão de um pedal no Pedal Board é uma imagem PNG sua, sem parâmetros: só o **pedal de pé** liga/desliga (o LED não clica).

## Onde colocar
`~/Library/Application Support/PEDALBOARD/icons/<id>.png` (a pasta é criada pelo app). Ids: `sustain.png`, `valoria.png`. Efeito externo (VST3/AU): o nome do arquivo é o id interno com `:` trocado por `_`. O app lê a pasta ao abrir e ao trocar de página; sem arquivo, usa o desenho padrão.

## Dimensões
- Cartão no slot: **150 × 232 px** na tela de referência 1672 × 941 (proporção 0,647).
- **Entregue em 450 × 696 px** (3×, para telas retina), **PNG com transparência**. Cantos arredondados com raio **42 px** (14 px na referência).
- O mesmo PNG é usado na biblioteca, reduzido para 135 × 212 (diferença de proporção de ~1,5%, imperceptível).

## Pontos fixos (em px do arquivo de 450 × 696)
- **Pedal de pé:** centro em **(225, 612)**, diâmetro de ~100 px. A zona que liga/desliga é um quadrado de 180 × 180 px centrado nesse ponto.
- **LED:** o app desenha o LED por cima, centro em **(225, 537)**, diâmetro 42 px. Deixe ali só um "soquete" escuro, sem LED desenhado.
- **Botão x (remover):** o app desenha um círculo de 72 px no canto superior direito (x 336–408, y 15–87). Evite detalhes importantes nessa área.
- **Margem segura:** textos e logotipos a pelo menos 24 px das bordas.
- Pedal desligado: o app escurece a imagem (45%) e apaga o LED. Não precisa entregar versão "off".

## Parâmetros
Os cartões não mostram knobs: se a arte tiver knobs, são só decoração. Os ajustes ficam no painel que abre ao clicar no corpo do pedal.
