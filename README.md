# PEDAL BOARD (Kruel Enterprise)

App que encadeia os pedais virtuais da Kruel Enterprise: **guitarra → pedal 1 → pedal 2 → … → saída**.
É o "Lego": cada pedal é um produto com repositório próprio e entra aqui por um adaptador.

## Estado (v0.2)
- Interface **ED AUDIO** (a arte que você enviou) com duas páginas: **PEDALBOARD** (6 slots entre IN e OUT, snapshots 1–6, CPU/taxa de amostragem reais, botão de volume de saída) e **EFFECTS LIBRARY** (só os efeitos que existem hoje: SUSTAIN e VALORIA; busca; categorias com contagem real).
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
- SUSTAIN ganhou o modo **INFINITE SUSTAIN** (padrão, sem pedal).

## Atualização (01/12): INPUT/OUTPUT, microfonia, RECORDER e LEARN TONE
Arte nova (faixa superior `INPUT | RECORDER | LEARN TONE | OUTPUT`), usada nas duas páginas.

**"Só microfonia / sem som" — o que foi encontrado e feito**
- O caminho sem pedais já era passagem direta; agora há teste: sem pedais a saída é **idêntica** à entrada (48 000 amostras, ganhos em 0 dB).
- Na captura de tela que você enviou, a entrada era o **microfone embutido do MacBook** e a saída a interface USB. É a causa mais provável (o microfone capta a caixa). Não consegui reproduzir isso aqui (não há áudio real no ambiente): é uma hipótese pela captura, não uma certeza. O app agora avisa quando a entrada é o microfone do computador.
- **Proteção contra microfonia** (`Source/Board/Guard.h`): se a entrada ficar forte (> −12 dBFS), com forma de onda de seno (fator de crista < 1,8) e nível constante por ~2 s, a saída é silenciada com rampa (MUTE no OUTPUT) e só volta quando você clica no knob OUTPUT. Medido: seno de 1,2 kHz a −6 dBFS dispara aos 2,0 s; nota de guitarra com decaimento, ruído forte e acorde de 6 notas distorcido e sustentado **não** disparam. Limite: um tom puro, alto e constante (gerador de tom, vogal muito estável) também dispara; dá para desligar na engrenagem do LEARN TONE. Não medi voz real nem guitarra real.

**INPUT / OUTPUT:** knobs de −24 a +24 dB (arraste; duplo clique = 0 dB) com medidores L/R e indicador de clip. Tooltip em todos os controles.

**RECORDER** (reusa o gravador do PRISM/AETHER): REC grava a entrada (DRY) e a saída final (WET) juntas, até 10 min; PLAY toca o DRY **pela cadeia** (reamp) ou o WET como gravado; PAUSE/STOP/LOOP; onda e barra clicáveis; pasta = escolher/importar WAV/exportar DRY e WET (24 bits)/modo; lixeira apaga com confirmação. Takes ficam em `…/PEDALBOARD/recorder` e sobrevivem ao app. Testado em `test_guard`: gravar 1 s, tocar com ruído na entrada → 99,8 % da energia é o take. Não testado: gravação com dispositivo de áudio real, takes longos, Mac.

**LEARN TONE:** (1) análise **local** do áudio (MP3/WAV/FLAC/AIFF, trecho do meio de até 120 s): nível, crista, bandas por oitava, centroide, rolloff, planura, largura estéreo, saturação e ambiência (estimativas grosseiras); (2) com a sua chave da API a IA monta a cadeia **só com efeitos e parâmetros que existem no app** (cada valor é limitado à faixa do controle, no máximo 6 pedais, ids desconhecidos são ignorados e listados); (3) sem chave, ou em modo offline, um plano simples por palavras-chave + medidas; (4) antes de aplicar o app mostra o plano e pergunta; a cadeia anterior volta em engrenagem → Desfazer; um snapshot aceso é desligado (não alterado).
- **Privacidade:** o arquivo de áudio nunca sai do computador. Com IA ligada saem só o texto do pedido, ~25 números e a lista de efeitos. A chave fica em `…/PEDALBOARD/learntone.json` (texto simples, permissão só do dono; ou variável `ANTHROPIC_API_KEY`), nunca no repositório.
- **Testado:** decodificação real de WAV/AIFF/FLAC/MP3 (`PEDAL BOARD --selftest-audio --mp3=arquivo.mp3`), análise (escuro × claro, estéreo, silêncio, NaN), prompt, leitura/validação/aplicação do JSON com respostas prontas (valor fora da faixa, efeito inexistente, parâmetro inexistente, choice por nome, excesso de pedais), plano offline (todos os ids válidos). **NÃO testado: a chamada real à API** (sem chave nem rede aqui; o código HTTP usa `juce::URL`, que no Linux deste ambiente está sem libcurl) — a primeira chamada real será no seu Mac. A qualidade musical do timbre gerado pela IA também não foi medida; a análise descreve a música inteira, não isola a guitarra.

Testes: `test_board`, `test_guard` (caminho limpo, microfonia, gravador), `test_learntone`.

## Atualização (02/12): LEARN TONE com ajuste automático e remover referência
- **Remover o áudio:** "x" na caixa de upload (e engrenagem → Remover áudio de referência). Sem referência, o LEARN TONE usa só o texto do pedido.
- **Ajuste automático:** depois de montar a cadeia (IA ou offline), o app roda uma **cópia** da cadeia com ruído rosa de teste, mede a energia por oitava e ajusta as 6 bandas do MORPH-EQ (3 iterações, 80 % de força, ±14 dB) para aproximar o balanço espectral da referência; se não melhorar, mantém o plano. Medido em `test_learntone`: erro de perfil 3,3 → 1,1 dB (referência escura) e 4,1 → 1,7 dB (clara), em ruídos sintéticos. **Limites:** a referência é uma mistura inteira e o teste usa ruído rosa, não guitarra; aproxima brilho/corpo, não clona o timbre; só o EQ é ajustado automaticamente (ganho, saturação e ambiente vêm do plano). Não ouvido com instrumento.
- **Aplica direto** (economiza tempo) com **Desfazer** na engrenagem; "Perguntar antes de aplicar" liga o diálogo de confirmação.

## Atualização (03/12): VALORIA com QUALITY (zero latência / 2x / 4x) e leitura de latência
- **Medido:** o VALORIA **já tinha latência zero** (0 amostras, sem oversampling), o que também significa que a distorção pesada gerava **aliasing**: 1,5–3,4 % da energia caía fora dos harmônicos a 48 kHz (modos III, IV e V, gain 10) contra 0,1–0,2 % a 192 kHz.
- **Novo parâmetro QUALITY** (menu na barra do editor do VALORIA e no editor genérico): `ZERO LATENCY` (como era, 0 amostras), `LIVE 2x` (padrão novo; 0,12 ms; aliasing 0,3–0,6 %) e `PERFORMANCE 4x` (0,33 ms; 0,08–0,18 %). Usa o oversampler FIR do VALVE ARCHITECT; o motor do VALORIA (repositório `valoria`) não foi alterado: roda a 2x/4x a taxa por fora. Custo de CPU medido (um núcleo, 48 kHz): ~0,5 % / ~2 % / ~4 %. A latência é a medida por correlação cruzada contra o modo zero (6 e 16 amostras a 48 kHz).
- **Latência no rodapé:** buffer da interface, total estimado (entrada + saída informadas pelo driver + atraso dos pedais) e a parte dos pedais. `Pedal::latencySamples()` virou virtual; GATE, EQ e VALORIA passaram a informar. Pedais cujos motores não expõem latência contam 0.
- **Não resolvido/ não medido:** o "som de algodão" não vem do VALORIA (latência 0 e, no FURY, o espectro é até **brilhante**); pode ser buffer da interface (veja o rodapé), modo III/IV (têm shelf de agudos −4/−6 dB) ou o EQ. O "embolado" por **intermodulação** (várias notas) e o corte do **gate** não foram alterados; nada foi ouvido com guitarra.

## Atualização (04/12): SMART GATE e TIGHT no VALORIA
- **Achado:** o VALORIA no FURY no máximo, com só chiado + hum de entrada (−50 dBFS RMS), **amplifica o ruído para −2,8 dBFS**. O gate antigo (só por pico de nível, limiar −90…−30 dB) precisava do limiar acima dos picos do ruído (~−38 dB) para calar o chiado, e então cortava a nota cedo.
- **SMART GATE** (`Source/Board/SmartGate.h`, gate do motor do VALORIA desligado; o app gateia por fora): detector de **nível** + detector de **tonalidade** (autocorrelação normalizada 68–1200 Hz, janela de ~43 ms, hum de 50/60 Hz filtrado só na análise). Parâmetros: limiar (`gate`, até −20 dB), `gate_tone` (TONE HOLD), `gate_hum`, `gate_hold`, `gate_release`, `gate_range`, `gate_learn` (**LEARN NOISE**: mede 1,5 s de ruído e ajusta o limiar; falha se houver som forte) e indicador ao vivo no painel **GATE / TIGHT**.
- **TIGHT:** passa-altas de 2ª ordem (0–300 Hz, 0 = off) antes da distorção; mede-se 18,5 dB de atenuação a 40 Hz e 0,0 dB a 1 kHz com TIGHT em 150 Hz.
- **Medido (`test_gate`, sinais sintéticos):** confiança de tom — só chiado branco: média 0,10 (máx 0,16); chiado + hum com filtro: 0,11 (máx 0,16); **hum sem filtro: 0,45–0,54 (engana)**; nota a +0 dB sobre o ruído: 0,68; a −6 dB: 0,44 (mín 0,33); a −9 dB: 0,31 (mín 0,23). FURY no máximo com só ruído: **−2,8 dBFS sem gate → −80,0 dBFS com o gate**. Nota decaindo: TONE HOLD 100 % mantém saída audível ~0,5 s a mais que só nível. Ataque: 96 % da energia dos primeiros 5 ms da nota é preservada. CPU do detector: ~1,7 % de um núcleo (48 kHz). Taxas 44,1 e 96 kHz testadas.
- **Limites:** nada ouvido com guitarra; ruído real de captador/amplificador pode se comportar diferente do sintético; o detector de tom assume nota única (acordes/palm mute pesado podem ter confiança menor — não medido); a decisão do detector tem até ~43 ms de atraso, mas o áudio não ganha atraso. **Ainda não aplicado ao PRECISION GATE** (outro repositório/adaptador).

## Atualização (05/12): atraso, visual da marca, takes e volume do gravador
- **"Toco e o som sai 1 s depois":** auditoria em `test_latency`: com os padrões, **todos os 9 efeitos respondem a uma rajada em ≤ 0,5 ms** (VALORIA 0,12 ms; nenhum passa de 100 ms), então esse atraso não vem do código dos pedais. No print enviado, o dispositivo era **MONITOR BLUETOOTH** (16 kHz, buffer 512 = 32 ms, latência total informada ~116 ms; Bluetooth costuma atrasar mais do que o driver informa). O app agora **avisa** quando entrada/saída é Bluetooth e pinta a latência de vermelho acima de 30 ms. Solução: interface USB/cabo em SETUP. Não consegui reproduzir o seu atraso aqui (sem dispositivo real); é diagnóstico pelo print, não confirmação.
- **Visual da marca:** menus, janelas de confirmação, botões, listas e balões agora usam grafite + laranja (`BrandLook.h`); janelas de escolha de arquivo deixam de ser as nativas do macOS e passam a ser as do app (menos polidas, mas da marca). Corrigido o balão do rodapé que mostrava "Ã¡udio" (texto UTF-8 gravado errado).
- **Takes:** menu da pasta ganhou **Apagar take...** (escolhe qual) e **Apagar TODOS os takes...**, sempre com confirmação.
- **VOL do gravador:** botão −24…+24 dB ao lado da onda; atua só com take tocando (testado: +12 dB = +12,0 dB medido; −12 dB = −12,0; ao vivo inalterado). Salvo nas preferências.

## Atualização (06/12): correção do LEARN NOISE, VOL do gravador e dúvidas do gate
- **Bug real encontrado e corrigido:** o painel nativo do VALORIA sincroniza com o pedal a cada 50 ms e **regravava o valor antigo do knob GATE por cima** do limiar aprendido (ou ajustado no painel GATE / TIGHT). Resultado: LEARN NOISE "não adiantava" e o gate voltava a −90 (= desligado). Reproduzido em `test_gate` (sem a sincronia o gate volta a −90) e corrigido com `ValoriaPedal::syncGate` (quem mudou por último vence; o painel nativo vence se ambos mudaram). O LEARN também nunca resulta em −90: o mínimo é −89 dB (com ruído a ~−100 dBFS aprende −88,8 dB).
- **"Agora tem 2 gates?"** Não: o gate do motor do VALORIA foi **desligado** no pedal e o SMART GATE o substitui; o knob GATE do painel nativo e o do painel GATE / TIGHT são o mesmo parâmetro. O PRECISION GATE é outro pedal, só se você o colocar na cadeia. **Ataque/sustain:** no FURY com o gate ligado, 88 % da energia dos primeiros 5 ms da palhetada é preservada e 100 % dos 5–55 ms seguintes; o TONE HOLD segura o sustain (ver 04/12). "−90 = off" continua: o limiar mais sensível útil é −89 dB.
- **VOL do gravador redesenhado:** zerado = **MUDO** (sem LED no contorno; medido −200 dBFS em −60 dB) e no máximo = **+12 dB com o contorno todo aceso**; 0 dB fica a 83 %. O VOL só age no take que toca: se ainda sai som com ele zerado, é o **som ao vivo** (INPUT/OUTPUT), não o take.

## Atualização (07/12): seletor de arquivos e painel de takes próprios; VOL verificado
- **Janela de arquivos do app** (`Pickers.h`): no lugar da janela do sistema (e da versão genérica do JUCE que ficou feia) há um seletor grafite/laranja com lugares (Música, Mesa, Documentos, Downloads, Pasta pessoal, Discos), lista com ícones, busca, nome do arquivo (ao exportar, com aviso de substituição) e botões em português. Usado em: referência do LEARN TONE, importar/exportar WAV e adicionar plugin VST3/AU (pacotes `.vst3`/`.component` são escolhíveis).
- **Painel TAKES** (no lugar do menu + janelas de confirmação): lista com seleção, ▶ ouvir, lixeira com confirmação **na própria linha** (SIM/NÃO, 5 s), APAGAR TODOS com 2º toque, importar/exportar e modo de reprodução. A lixeira da faixa abre o painel já pedindo confirmação do take selecionado.
- **"Volume do recorder zerado e ainda ouço":** `test_recleak` mede **−200 dBFS (silêncio)** com o VOL em MUDO, com som ao vivo na entrada, nos modos DRY e WET, com e sem loop e em pausa. Então, com um take tocando, MUDO silencia tudo. O VOL **só controla o take**; o que ainda sai é o som **ao vivo** (gravador parado ou GRAVANDO, que monitora a entrada) — controlado por INPUT/OUTPUT. Para ficar claro, uma linha na faixa do gravador mostra a fonte: `AO VIVO`, `GRAVANDO`, `TOCANDO O TAKE (DRY pela cadeia / WET) | VOL MUDO`. Não reproduzi o caso no Mac; se com essa linha dizendo "TOCANDO O TAKE | VOL MUDO" ainda houver som, é um defeito que preciso investigar com o seu caso exato.
