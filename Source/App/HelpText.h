#pragma once
// Texto do menu de ajuda (botao ? AJUDA). Escrito em portugues; manter fiel ao que o app realmente faz.
inline const char* kHelpText = u8R"(PEDAL BOARD - AJUDA

1) COMO MONTAR O SEU TIMBRE
- A guitarra entra pela esquerda (IN) e o som sai pela direita (OUT). Os efeitos ficam em 6 espacos (slots), na ordem em que o sinal passa: o da esquerda processa primeiro.
- Abra EFFECTS LIBRARY e clique num efeito: ele entra no primeiro slot livre. Se voce clicou antes num slot vazio (+), ele entra naquele slot.
- Cada clique adiciona UM efeito. Arraste um pedal para outro slot para trocar a ordem. O x no canto do pedal remove. Botao direito (ou Ctrl+clique) abre um menu.
- A ordem muda o som: distorcao antes ou depois do compressor soam bem diferentes.

2) LIGAR, DESLIGAR E ABRIR
- Clique no PEDAL DE PE (o circulo de baixo) para ligar ou desligar o efeito. LED aceso = ligado.
- Clique no corpo do pedal para abrir o painel dele, com os controles de verdade.
- Cada efeito funciona aqui dentro e tambem como aplicativo separado.

3) LIVE SNAPSHOTS (suas configuracoes)
- Um snapshot guarda a cadeia INTEIRA: quais efeitos, em que ordem, ligados ou desligados e todos os ajustes.
- Snapshot apagado: clique para GRAVAR a cadeia atual nele (ele acende em laranja).
- Snapshot aceso: clique para CHAMAR aquela configuracao. O que esta em uso fica com o fundo laranja.
- Para regravar um snapshot aceso: Ctrl+clique ou botao direito.
- O Pedal Board abre vazio. Chame um snapshot para voltar a uma montagem. Os snapshots ficam salvos.

4) PREFERENCIAS E AUDIO (SETUP)
- Em SETUP escolha a interface de audio (entrada e saida), o canal da guitarra e o ganho de entrada.
- As preferencias sao salvas sozinhas (a cada 10 s, ao mudar o dispositivo e ao fechar). Tem tambem o botao SALVAR PREFERENCIAS.
- No rodape aparecem a taxa, o CPU e os dispositivos em uso (IN e OUT). As barras sob IN e OUT mostram o nivel do sinal: se a barra do IN nao mexe quando voce toca, o sinal nao esta chegando (confira o dispositivo, o canal e a permissao do microfone no macOS).
- Desligue o Direct Monitor da interface, senao voce escuta a guitarra limpa por fora do app.
- O botao grande do rodape e o volume de saida: arraste para cima ou para baixo; duplo clique volta a 0 dB.

5) SUSTAIN: COMO FUNCIONA
O SUSTAIN e um compressor mais um motor de sustain. Os tres botoes de modo sao LIGA/DESLIGA (um de cada vez; apertar o que esta aceso desliga o sustain e fica so o compressor):
- INFINITE SUSTAIN (padrao): segura a nota que voce tocou ate a PROXIMA PALHETADA, sem pedal. Primeiro um nivelador mantem o volume enquanto a nota decai (o ataque da palhetada passa natural). Quando a nota ja caiu uns 12 dB, o programa congela um trecho do som e o repete: se for uma nota so, repete um numero inteiro de periodos (sem clique e sem mudar o timbre); se for acorde, repete 0,3 s com emenda suave. Tocar outra nota troca o som sustentado. Se voce abafar a corda de repente, ele nao congela. TAIL = quanto tempo a nota congelada dura (10 s = infinito); SUSTAIN LEVEL = volume; TONE = escurece o som.
- PIANO SUSTAIN: como o pedal de sustain de um piano. Exige pedal: com o pedal apertado o que voce toca e repetido em laco e notas novas se somam as antigas. Solte o pedal e o som se apaga (DAMPER = velocidade).
- SOSTENUTO: ao apertar o pedal, congela so o que ja estava soando; notas tocadas depois nao entram.
- Pedal = botao SUSTAIN / HOLD da tela ou pedal MIDI real (CC#64, com meio-pedal).
- NOISE GATE: corta o chiado entre as notas. O sustain amplifica tudo; se chiar, suba o gate. Ele tambem impede o nivelador de amplificar sinal abaixo do limiar.
- Organic Drift, Shimmer e Chorus so atuam nos modos Piano e Sostenuto.
- Limite do metodo: o sustain repete o som (nao e a corda de verdade). Piano e Sostenuto podem soar como pad e o volume pode oscilar logo apos a nota.

6) ICONES DOS PEDAIS
- Voce pode trocar a arte de cada efeito colocando um arquivo PNG (id do efeito + .png, por exemplo sustain.png e valoria.png) na pasta Application Support/PEDALBOARD/icons. Tamanho e posicao do pedal de pe: veja docs/ICONES.md no repositorio.

7) ADICIONAR EFEITOS NOVOS
- Na biblioteca, o cartao ADICIONAR EFEITO carrega um plugin VST3 ou AU, sem mexer no codigo.

Nada aqui foi medido com guitarra real em todos os casos: ajuste de ouvido e me conte o que soar errado.
)";
