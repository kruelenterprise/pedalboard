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
- BLUETOOTH: fones/caixas Bluetooth tem latencia alta (100 ms ou mais, o rodape fica vermelho acima de 30 ms) e taxa baixa (16 kHz): o som sai bem depois da palhetada. Para tocar use interface USB/cabo e escolha em SETUP.
- No rodape aparecem a taxa, o CPU e os dispositivos em uso (IN e OUT). As barras sob IN e OUT mostram o nivel do sinal: se a barra do IN nao mexe quando voce toca, o sinal nao esta chegando (confira o dispositivo, o canal e a permissao do microfone no macOS).
- Desligue o Direct Monitor da interface, senao voce escuta a guitarra limpa por fora do app.
- INPUT (esquerda, no alto) e OUTPUT (direita, no alto): knob de ganho de entrada e de volume de saida, de -24 a +24 dB (arraste; duplo clique volta a 0 dB), cada um com medidor. Medidor vermelho = estourando: abaixe.
- SEM PEDAIS o som passa LIMPO (ganho 0 dB, sem processamento nenhum).
- SO MICROFONIA / SEM SOM? Olhe o rodape: IN deve ser a interface da guitarra/baixo. Se IN for o microfone do computador e a saida for uma caixa, o microfone capta a caixa e ocorre microfonia. Em SETUP escolha a interface, ou use fones. O app detecta um tom forte e constante na entrada e SILENCIA a saida (MUTE no OUTPUT); clique no knob OUTPUT para liberar. A protecao se liga/desliga na engrenagem do LEARN TONE (um tom puro sustentado e alto tambem a dispara).

4b) GRAVADOR (RECORDER)
- REC grava a ENTRADA (DRY, ja com o ganho do INPUT) e a SAIDA final (WET) da cadeia, ate 10 minutos. Clique REC de novo ou STOP para parar: o take e salvo no disco (nao se perde ao fechar o app).
- PLAY toca o take: no modo DRY (padrao) o take ENTRA na cadeia, entao voce ouve o timbre atual com a gravacao e pode girar os pedais enquanto toca (reamp); no modo WET toca como foi gravado. Escolha no icone da pasta. PAUSE, STOP e LOOP funcionam como esperado; clique na onda ou arraste a barra para ir a outro ponto.
- VOL (botao ao lado da onda): volume de saida do gravador, SO do take que esta tocando (o som ao vivo e controlado pelo INPUT/OUTPUT). Todo apagado = MUDO; todo aceso = +12 dB; 0 dB fica a 83 %. Se a gravacao esta baixa, suba aqui (acima de 0 dB o pico pode cortar). Duplo clique volta a 0 dB.
- Pasta: abre o painel TAKES (no proprio app): clique na linha para selecionar, o triangulo toca, a lixeira da linha apaga (a linha pede SIM/NAO), APAGAR TODOS pede um segundo toque; tambem importa WAV, exporta DRY/WET (WAV 24 bits) e troca o modo de reproducao. A lixeira da faixa abre o painel ja pedindo confirmacao do take selecionado.
- Acima do botao da pasta, uma linha diz o que voce esta ouvindo: AO VIVO (gravador parado), GRAVANDO ou TOCANDO O TAKE (com VOL MUDO se for o caso).

4c) LEARN TONE (timbre a partir de uma referencia)
- Clique em Upload e escolha uma musica/audio (MP3, WAV, FLAC, AIFF). A analise e feita no seu computador. Escreva no campo o timbre que voce quer (ex.: guitarra limpa estilo Pink Floyd, com reverb) e clique ANALISAR E CRIAR.
- Com a chave da IA (engrenagem) a IA monta a cadeia usando SO os efeitos e parametros deste app, limitados as faixas de cada controle. Sem chave (ou em modo offline) usa um plano offline simples por palavras-chave e medidas. Antes de aplicar, mostra o resultado e pergunta; a cadeia anterior pode ser recuperada em engrenagem > Desfazer.
- So saem do computador: o seu texto, cerca de 25 numeros medidos e a lista de efeitos. O audio NUNCA e enviado. Ele descreve a musica inteira (nao so a guitarra): e uma orientacao, nao um clone do timbre.

4d) VALORIA: QUALITY, SMART GATE E TIGHT (botoes na barra do painel do VALORIA)
- QUALITY: ZERO LATENCY (0 ms, mais aliasing), LIVE 2x (~0,12 ms, padrao) ou PERFORMANCE 4x (~0,33 ms, o mais limpo, mais CPU).
- GATE / TIGHT: o SMART GATE decide por NIVEL e por TONALIDADE (uma nota tem periodo, o chiado nao), entao pode segurar aberta uma nota que ja caiu abaixo do chiado. LEARN NOISE: guitarra MUDA, clique e em 1,5 s o limiar e ajustado sozinho (o knob GATE do painel do VALORIA e o do painel GATE / TIGHT sao o MESMO controle; o gate antigo do motor foi desligado, so existe este). TONE HOLD: quanto segura a nota (0 = so nivel). HUM: 50/60 Hz, ligue se ha zumbido de rede (sem isso o hum engana o detector). HOLD/RELEASE/RANGE: tempos e profundidade. TIGHT: corta graves antes da distorcao.
- Medido so em sinais sinteticos (chiado branco + hum + nota); ruido real de captador/amplificador pode pedir ajuste. Se o gate nao fechar, ligue HUM; se cortar nota, suba RELEASE/HOLD ou o TONE HOLD.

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
