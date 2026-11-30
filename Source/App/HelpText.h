#pragma once
// Texto do menu de ajuda (botao ? AJUDA). Escrito em portugues; manter fiel ao que o app realmente faz.
inline const char* kHelpText = u8R"(PEDAL BOARD - AJUDA

1) COMO MONTAR O SEU TIMBRE
- A guitarra entra pela esquerda (IN) e o som sai pela direita (OUT). Os efeitos ficam em espacos (slots): 6 no inicio, ate 12 com o botao ADD PEDAL (clique com Ctrl ou botao direito nele remove o ultimo slot vazio), na ordem em que o sinal passa: o da esquerda processa primeiro.
- Abra EFFECTS LIBRARY e clique num efeito: ele entra no primeiro slot livre. Se voce clicou antes num slot vazio (+), ele entra naquele slot.
- Cada clique adiciona UM efeito. Arraste um pedal para outro slot para trocar a ordem. O x no canto do pedal remove. Botao direito (ou Ctrl+clique) abre um menu.
- A ordem muda o som: distorcao antes ou depois do compressor soam bem diferentes.

2) LIGAR, DESLIGAR E ABRIR
- Clique no PEDAL DE PE (o circulo de baixo) para ligar ou desligar o efeito. LED aceso = ligado.
- Clique no corpo do pedal para abrir o painel dele, com os controles de verdade.
- Cada efeito funciona aqui dentro e tambem como aplicativo separado.

3) LIVE SNAPSHOTS (suas configuracoes) - CHAVES LIGA/DESLIGA
- Um snapshot guarda a cadeia INTEIRA: quais efeitos, em que ordem, ligados ou desligados e todos os ajustes.
- Snapshot VAZIO (apagado e sem contorno): clique GRAVA a cadeia atual nele e ele fica ligado.
- Snapshot GRAVADO e apagado (contorno laranja fraco): clique LIGA - chama aquela configuracao; o que estava ligado apaga.
- Snapshot LIGADO (cheio, laranja): TUDO o que voce mexer (ajustes de qualquer efeito, ordem, liga/desliga) e SALVO NELE SOZINHO, ~0,5 s depois de parar de mexer (aparece 'SALVO AUTOMATICAMENTE'). Clique nele DESLIGA: a cadeia volta ao que estava antes de ligar o snapshot.
- Para regravar um snapshot: Ctrl+clique ou botao direito.
- O Pedal Board abre vazio. Ligue um snapshot para voltar a uma montagem. Os snapshots ficam salvos.

4) PREFERENCIAS E AUDIO (SETUP)
- Em SETUP escolha a interface de audio (entrada e saida), o canal da guitarra e o ganho de entrada.
- As preferencias sao salvas sozinhas (a cada 10 s, ao mudar o dispositivo e ao fechar). Tem tambem o botao SALVAR PREFERENCIAS.
- No rodape aparecem a taxa, o CPU e os dispositivos em uso (IN e OUT). As barras sob IN e OUT mostram o nivel do sinal: se a barra do IN nao mexe quando voce toca, o sinal nao esta chegando (confira o dispositivo, o canal e a permissao do microfone no macOS).
- Desligue o Direct Monitor da interface, senao voce escuta a guitarra limpa por fora do app.
- O botao grande do rodape e o volume de saida: arraste para cima ou para baixo; duplo clique volta a 0 dB.

5) SUSTAIN: COMO FUNCIONA
O SUSTAIN e um compressor mais um motor de sustain. Os tres botoes de modo sao LIGA/DESLIGA (um de cada vez; apertar o que esta aceso desliga o sustain e fica so o compressor):
- INFINITE SUSTAIN (padrao): prolonga a nota que voce tocou, sem pedal, sem loop e sem sampler. E so ganho automatico: enquanto a nota decai, o volume e mantido; o ataque da palhetada passa natural. O NOISE GATE e o PISO: acima dele o volume e mantido, abaixo dele a nota se apaga suavemente em cerca de meio segundo (nao e uma porta cortando). Para a nota durar MAIS, baixe o NOISE GATE (entra mais chiado); para menos chiado, suba. TAIL = ate quanto o ganho pode subir; SUSTAIN LEVEL = volume; TONE = escurece. A duracao e a faixa entre o nivel da nota e o piso dividida pela queda natural da corda (ex.: nota a -16 dBFS, piso -62 dB, queda de 8 dB/s = uns 5 s).
- PIANO SUSTAIN: como o pedal de sustain de um piano. Exige pedal: com o pedal apertado o que voce toca e repetido em laco e notas novas se somam as antigas. Solte o pedal e o som se apaga (DAMPER = velocidade).
- SOSTENUTO: ao apertar o pedal, congela so o que ja estava soando; notas tocadas depois nao entram.
- Pedal = botao SUSTAIN / HOLD da tela ou pedal MIDI real (CC#64, com meio-pedal).
- NOISE GATE: corta o chiado entre as notas. O sustain amplifica tudo; se chiar, suba o gate. Ele tambem impede o nivelador de amplificar sinal abaixo do limiar.
- Organic Drift, Shimmer e Chorus so atuam nos modos Piano e Sostenuto.
- Piano e Sostenuto sao os unicos modos que usam laco (repetem o som); podem soar como pad e o volume pode oscilar logo apos a nota.

6) ICONES DOS PEDAIS
- Voce pode trocar a arte de cada efeito colocando um arquivo PNG (id do efeito + .png, por exemplo sustain.png e valoria.png) na pasta Application Support/PEDALBOARD/icons. Tamanho e posicao do pedal de pe: veja docs/ICONES.md no repositorio.

7) ADICIONAR EFEITOS NOVOS
- Na biblioteca, o cartao ADICIONAR EFEITO carrega um plugin VST3 ou AU, sem mexer no codigo.

Nada aqui foi medido com guitarra real em todos os casos: ajuste de ouvido e me conte o que soar errado.
)";
