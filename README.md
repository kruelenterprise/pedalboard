# PEDAL BOARD (Kruel Enterprise)

App que encadeia os pedais virtuais da Kruel Enterprise: **guitarra → pedal 1 → pedal 2 → … → saída**.
É o "Lego": cada pedal é um produto com repositório próprio e entra aqui por um adaptador.

## Estado (v0.2)
- Interface **ED AUDIO SOVEREIGN** (a arte que você enviou) com duas páginas: **PEDALBOARD** (6 slots entre IN e OUT, snapshots 1–6, CPU/taxa de amostragem reais, botão de volume de saída) e **EFFECTS LIBRARY** (só os efeitos que existem hoje: SUSTAIN e VALORIA; busca; categorias com contagem real).
- Montagem "Lego": clique num efeito na biblioteca e ele entra no primeiro slot livre (ou no slot que você clicou). No slot: clique no corpo = editar; clique no LED/pedal = liga/desliga; arrastar = mudar de lugar; botão direito = menu (editar, ligar/desligar, mover, remover). Dá para trocar tudo com o áudio rodando.
- **Snapshots:** snapshot vazio = clique grava a cadeia atual; snapshot gravado = clique chama; Ctrl/Cmd ou botão direito = regrava. Guarda a cadeia inteira (quais pedais, onde, ligado/desligado e todos os parâmetros).
- SETUP abre áudio, MIDI, canal da guitarra e ganho de entrada. PRESETS e SETLISTS aparecem apagados: ainda não existem.
- Os pedais usam os motores dos repositórios originais sem alterá-los (submódulos em `external/`). Pedal MIDI CC#64 repassado ao SUSTAIN. Estado salvo ao fechar (`pedalboard-state.xml`).
- **Campo ADICIONAR EFEITO** (cartão tracejado na biblioteca): escolha um plugin **VST3 ou AU** e ele entra na biblioteca (você escolhe a categoria) e vai para a cadeia como qualquer pedal, **sem mexer no código**. Fica salvo para as próximas vezes (botão direito no cartão = remover da biblioteca). Cada efeito novo que a gente criar precisa ser compilado como plugin VST3/AU. Os controles do plugin aparecem no editor genérico; o preset interno do plugin é salvo junto com a cadeia/snapshots. Só efeitos (instrumentos são recusados). Testado em Linux com um VST3 de teste (`Tests/TestPlugin`); **AU e Mac não testados**.
- Primeira abertura: SUSTAIN e VALORIA já vêm na cadeia, ligados.
- **Cada pedal abre a própria interface (com a pele do produto)** ao clicar no corpo dele: o SUSTAIN abre a janela ED AUDIO e o VALORIA abre o castelo, com os controles de verdade. É o mesmo código de interface dos repositórios `sustain` e `valoria` (modo embutido, sem áudio próprio); os valores vão para os parâmetros do pedal (áudio, estado salvo, snapshots). Efeitos externos (VST3/AU) abrem um editor genérico de parâmetros. Limites: os medidores internos do painel (nível, redução de ganho) ficam parados no modo embutido; MIDI Learn e SETTINGS do SUSTAIN ficam desligados no painel (use SETUP do PEDAL BOARD); VALORIA sem SALVAR/entrada/áudio no painel.
- Remover um pedal: **x** no canto do pedal, ou botão direito (Ctrl+clique) → Remover. Cada clique na biblioteca adiciona **um** efeito e volta para a cadeia.
- Verificado só em Linux (testes automáticos + capturas da janela + cliques simulados em biblioteca, adicionar e abrir editor). **Não testado: Mac, guitarra, MIDI real, arrastar/snapshots/menu por clique real, latência.**

## Testes
`test_board` (12 grupos) e `test_host` (hospedagem VST3: escanear, catálogo persistente, processar na cadeia bit a bit contra a conta esperada, parâmetros/chaves/listas, preset interno, bypass; liga com `-DPEDALBOARD_HOST_TEST=ON`): cadeia vazia = passagem exata; faixas/NaN dos parâmetros; ordem só aceita permutações válidas; bypass total = passagem exata; VALORIA distorce na cadeia; SUSTAIN segura a nota (>10 dB); **a ordem muda o som**; CC#64 chega ao SUSTAIN; robustez (NaN/∞, blocos grandes); troca de bypass ao vivo sem salto; salvar/carregar estado e entradas inválidas; inserir/remover/trocar pedais em slots (inclusive com outra thread processando áudio ao mesmo tempo).

## Mac
Duplo clique em `Atualizar e Abrir PEDAL BOARD.command`: baixa tudo, cria o ícone na Mesa, compila, testa e abre. Depois, use o ícone.

## Como adicionar um pedal novo
**Sem código:** compile o efeito como plugin VST3/AU e use o campo ADICIONAR EFEITO na biblioteca.

**Embutido (com código)**, para pedais do próprio catálogo:
1. O produto fica no repositório dele (motor de DSP sem dependência da interface).
2. Adicione-o como submódulo em `external/<nome>`.
3. Crie `Source/Board/<Nome>Pedal.h` herdando de `pb::Pedal` (`define({...})` com os parâmetros, `prepare`, `process`).
4. Registre em `Source/Board/Effects.h` (nome, categoria, fábrica) e adicione um teste em `Tests/test_board.cpp`. Ele aparece sozinho na biblioteca.
Limite atual: 6 pedais na cadeia.

## Limites conhecidos / próximos passos
- Interfaces com a pele de cada produto dentro do app (exige separar a janela do áudio em SUSTAIN e VALORIA).
- PRESETS, SETLISTS, MIDI Learn; plugin VST3/AU.
- Trocar pedais/ordem com áudio rolando pode dar um pequeno estalo (sem crossfade na troca) e, raramente, um bloco sem processar.
- Ordenação/visualização em lista da biblioteca são só a arte (ainda sem função).

## Atualização (30/11)
- **Abre vazio**: a cadeia não volta sozinha; chame um **snapshot** (gravados em laranja). Snapshot vazio: clique grava; aceso: clique chama; Ctrl/botão direito: regrava.
- Anel do botão de volume de saída acompanha o giro. Liga/desliga **só no pedal de pé** (círculo). Ícones PNG próprios: `docs/ICONES.md`.
- **Menu ? AJUDA** (explica o app e o SUSTAIN). Preferências salvas sozinhas.
- SUSTAIN ganhou o modo **SUSTAIN NORMAL** (padrão, sem pedal).
