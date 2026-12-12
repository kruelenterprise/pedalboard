#pragma once
// Texto do menu de ajuda (botao ? AJUDA) em 3 idiomas. Manter fiel ao que o app realmente faz.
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

6) ADICIONAR EFEITOS NOVOS
- Na biblioteca, o cartao ADICIONAR EFEITO carrega um plugin VST3 ou AU, sem mexer no codigo.

Nada aqui foi medido com guitarra real em todos os casos: ajuste de ouvido e me conte o que soar errado.
)";
inline const char* kHelpText_en = u8R"(PEDAL BOARD - HELP

1) HOW TO BUILD YOUR TONE
- The guitar comes in on the left (IN) and the sound leaves on the right (OUT). Effects sit in slots: 6 at the start, up to 12 with the ADD PEDAL button (Ctrl+click or right-click on it removes the last empty slot), in the order the signal flows: the leftmost one processes first.
- Open EFFECTS LIBRARY and click an effect: it goes into the first free slot. If you clicked an empty slot (+) first, it goes into that slot.
- Each click adds ONE effect. Drag a pedal to another slot to change the order. The x on the pedal's corner removes it. Right-click (or Ctrl+click) opens a menu.
- Order changes the sound: distortion before or after the compressor sounds very different.

2) TURN ON, TURN OFF AND OPEN
- Click the FOOTSWITCH (the circle at the bottom) to turn the effect on or off. LED lit = on.
- Click the pedal body to open its panel, with the real controls.
- Each effect works in here and also as a standalone app.

3) LIVE SNAPSHOTS (your setups) - ON/OFF SWITCHES
- A snapshot stores the WHOLE chain: which effects, in what order, on or off, and all settings.
- EMPTY snapshot (dark, no outline): click RECORDS the current chain into it and it turns on.
- RECORDED, off snapshot (faint orange outline): click TURNS ON - recalls that setup; whatever was on turns off.
- Snapshot ON (filled, orange): EVERYTHING you change (any effect's settings, order, on/off) is SAVED INTO IT AUTOMATICALLY, ~0.5 s after you stop (it shows 'SAVED AUTOMATICALLY'). Click it to TURN OFF: the chain goes back to what it was before you turned the snapshot on.
- To re-record a snapshot: Ctrl+click or right-click.
- Pedal Board opens empty. Turn on a snapshot to get back to a setup. Snapshots are kept.

4) PREFERENCES AND AUDIO (SETUP)
- In SETUP choose the audio interface (input and output), the guitar channel and the input gain.
- Preferences are saved automatically (every 10 s, when you change the device and when you quit). There is also a SAVE PREFERENCES button.
- BLUETOOTH: Bluetooth headphones/speakers have high latency (100 ms or more; the footer turns red above 30 ms) and a low sample rate (16 kHz): the sound comes out well after the pick. To play, use a USB/cable interface and choose it in SETUP.
- The footer shows the sample rate, the CPU and the devices in use (IN and OUT). The bars under IN and OUT show the signal level: if the IN bar doesn't move when you play, the signal isn't arriving (check the device, the channel and the microphone permission on macOS).
- Turn off your interface's Direct Monitor, otherwise you hear the clean guitar outside the app.
- INPUT (left, top) and OUTPUT (right, top): input gain and output volume knobs, -24 to +24 dB (drag; double-click resets to 0 dB), each with a meter. Red meter = clipping: turn it down.
- WITH NO PEDALS the sound passes CLEAN (0 dB gain, no processing at all).
- ONLY FEEDBACK / NO SOUND? Look at the footer: IN should be your guitar/bass interface. If IN is the computer microphone and the output is a speaker, the microphone picks up the speaker and feedback happens. In SETUP choose the interface, or use headphones. The app detects a strong, constant tone at the input and MUTES the output (MUTE on OUTPUT); click the OUTPUT knob to release it. The protection is turned on/off in the LEARN TONE gear menu (a loud sustained pure tone can also trigger it).

4b) RECORDER
- REC records the INPUT (DRY, already with the INPUT gain) and the chain's final OUTPUT (WET), up to 10 minutes. Click REC again or STOP to stop: the take is saved to disk (it isn't lost when you close the app).
- PLAY plays the take: in DRY mode (default) the take GOES THROUGH the chain, so you hear your current tone on the recording and can turn the pedals while it plays (reamp); in WET mode it plays as recorded. Choose with the folder icon. PAUSE, STOP and LOOP work as expected; click the waveform or drag the bar to jump to another point.
- VOL (button next to the waveform): the recorder's output volume, ONLY for the take being played (live sound is controlled by INPUT/OUTPUT). All dark = MUTE; all lit = +12 dB; 0 dB sits at 83 %. If the recording is quiet, turn it up here (above 0 dB the peak may clip). Double-click resets to 0 dB.
- Folder: opens the TAKES panel (inside the app): click a row to select, the triangle plays, the row's trash deletes (the row asks YES/NO), DELETE ALL asks for a second tap; it also imports WAV, exports DRY/WET (24-bit WAV) and switches the playback mode. The strip's trash opens the panel already asking to confirm the selected take.
- Above the folder button, a line says what you are hearing: LIVE (recorder stopped), RECORDING or PLAYING THE TAKE (with VOL MUTE if so).

4c) LEARN TONE (tone from a reference)
- Click Upload and choose a song/audio (MP3, WAV, FLAC, AIFF). The analysis runs on your computer. Write the tone you want in the field (e.g. clean guitar, Pink Floyd style, with reverb) and click ANALYZE AND CREATE.
- With the AI key (gear icon) the AI builds the chain using ONLY this app's effects and parameters, clamped to each control's range. With no key (or in offline mode) it uses a simple offline plan based on keywords and measurements. Before applying, it shows the result and asks; the previous chain can be recovered from gear > Undo.
- Only this leaves the computer: your text, about 25 measured numbers and the list of effects. The audio is NEVER sent. It describes the whole song (not just the guitar): it is guidance, not a clone of the tone.

4d) VALORIA: QUALITY, SMART GATE AND TIGHT (buttons on VALORIA's panel bar)
- QUALITY: ZERO LATENCY (0 ms, more aliasing), LIVE 2x (~0.12 ms, default) or PERFORMANCE 4x (~0.33 ms, the cleanest, more CPU).
- GATE / TIGHT: the SMART GATE decides by LEVEL and by PITCH (a note has a period, hiss doesn't), so it can hold open a note that has already dropped below the hiss. LEARN NOISE: keep the guitar MUTED, click, and in 1.5 s the threshold is set automatically (VALORIA's panel GATE knob and the GATE / TIGHT panel one are the SAME control; the engine's old gate was turned off, only this one exists). TONE HOLD: how long it holds the note (0 = level only). HUM: 50/60 Hz, turn it on if there is mains hum (without it the hum fools the detector). HOLD/RELEASE/RANGE: times and depth. TIGHT: cuts lows before distortion.
- Measured only on synthetic signals (white noise + hum + note); real pickup/amp noise may need adjusting. If the gate doesn't close, turn on HUM; if it cuts a note, raise RELEASE/HOLD or TONE HOLD.

5) SUSTAIN: HOW IT WORKS
SUSTAIN is a compressor plus a sustain engine. The three mode buttons are ON/OFF (one at a time; pressing the lit one turns sustain off and leaves only the compressor):
- INFINITE SUSTAIN (default): prolongs the note you played, with no pedal, no loop and no sampler. It is only automatic gain: while the note decays, the volume is held; the pick attack passes naturally. The NOISE GATE is the FLOOR: above it the volume is held, below it the note fades out smoothly in about half a second (it is not a door cutting off). For the note to last LONGER, lower the NOISE GATE (more hiss comes in); for less hiss, raise it. TAIL = how far the gain can rise; SUSTAIN LEVEL = volume; TONE = darkens. Duration is the range between the note level and the floor divided by the string's natural decay (e.g. note at -16 dBFS, floor -62 dB, decay of 8 dB/s = about 5 s).
- PIANO SUSTAIN: like a piano's sustain pedal. It needs a pedal: with the pedal pressed, what you play is repeated in a loop and new notes add to the old ones. Release the pedal and the sound fades out (DAMPER = speed).
- SOSTENUTO: when you press the pedal, it freezes only what was already sounding; notes played afterwards don't enter.
- Pedal = the on-screen SUSTAIN / HOLD button or a real MIDI pedal (CC#64, with half-pedal).
- NOISE GATE: cuts the hiss between notes. Sustain amplifies everything; if it hisses, raise the gate. It also stops the leveler from amplifying signal below the threshold.
- Organic Drift, Shimmer and Chorus only act in Piano and Sostenuto modes.
- Piano and Sostenuto are the only modes that use a loop (they repeat the sound); they can sound like a pad and the volume may fluctuate right after the note.

6) ADDING NEW EFFECTS
- In the library, the ADD EFFECT card loads a VST3 or AU plugin, with no code changes.

Not everything here was measured with a real guitar in every case: adjust by ear and tell me what sounds wrong.
)";
inline const char* kHelpText_es = u8R"(PEDAL BOARD - AYUDA

1) CÓMO MONTAR TU TIMBRE
- La guitarra entra por la izquierda (IN) y el sonido sale por la derecha (OUT). Los efectos van en espacios (slots): 6 al inicio, hasta 12 con el botón ADD PEDAL (Ctrl+clic o clic derecho en él quita el último slot vacío), en el orden en que pasa la señal: el de la izquierda procesa primero.
- Abre EFFECTS LIBRARY y haz clic en un efecto: entra en el primer slot libre. Si antes hiciste clic en un slot vacío (+), entra en ese slot.
- Cada clic añade UN efecto. Arrastra un pedal a otro slot para cambiar el orden. La x en la esquina del pedal lo quita. Clic derecho (o Ctrl+clic) abre un menú.
- El orden cambia el sonido: la distorsión antes o después del compresor suena muy distinto.

2) ENCENDER, APAGAR Y ABRIR
- Haz clic en el PEDAL DE PIE (el círculo de abajo) para encender o apagar el efecto. LED encendido = activo.
- Haz clic en el cuerpo del pedal para abrir su panel, con los controles reales.
- Cada efecto funciona aquí dentro y también como aplicación independiente.

3) LIVE SNAPSHOTS (tus configuraciones) - INTERRUPTORES ON/OFF
- Un snapshot guarda la cadena COMPLETA: qué efectos, en qué orden, encendidos o apagados y todos los ajustes.
- Snapshot VACÍO (apagado y sin contorno): clic GRABA en él la cadena actual y queda encendido.
- Snapshot GRABADO y apagado (contorno naranja tenue): clic ENCIENDE - recupera esa configuración; lo que estaba encendido se apaga.
- Snapshot ENCENDIDO (lleno, naranja): TODO lo que muevas (ajustes de cualquier efecto, orden, encendido/apagado) se GUARDA EN ÉL SOLO, ~0,5 s después de parar (aparece 'GUARDADO AUTOMÁTICAMENTE'). Clic en él APAGA: la cadena vuelve a lo que había antes de encender el snapshot.
- Para regrabar un snapshot: Ctrl+clic o clic derecho.
- Pedal Board abre vacío. Enciende un snapshot para volver a un montaje. Los snapshots se conservan.

4) PREFERENCIAS Y AUDIO (SETUP)
- En SETUP elige la interfaz de audio (entrada y salida), el canal de la guitarra y la ganancia de entrada.
- Las preferencias se guardan solas (cada 10 s, al cambiar de dispositivo y al cerrar). También existe el botón GUARDAR PREFERENCIAS.
- BLUETOOTH: los auriculares/altavoces Bluetooth tienen latencia alta (100 ms o más; el pie se pone rojo por encima de 30 ms) y frecuencia baja (16 kHz): el sonido sale bastante después de la púa. Para tocar usa una interfaz USB/cable y elígela en SETUP.
- En el pie aparecen la frecuencia, la CPU y los dispositivos en uso (IN y OUT). Las barras bajo IN y OUT muestran el nivel de la señal: si la barra de IN no se mueve cuando tocas, la señal no está llegando (revisa el dispositivo, el canal y el permiso del micrófono en macOS).
- Desactiva el Direct Monitor de la interfaz; si no, oyes la guitarra limpia por fuera de la app.
- INPUT (izquierda, arriba) y OUTPUT (derecha, arriba): perillas de ganancia de entrada y de volumen de salida, de -24 a +24 dB (arrastra; doble clic vuelve a 0 dB), cada una con medidor. Medidor rojo = saturando: bájala.
- SIN PEDALES el sonido pasa LIMPIO (ganancia 0 dB, sin ningún procesamiento).
- ¿SOLO FEEDBACK / SIN SONIDO? Mira el pie: IN debe ser la interfaz de la guitarra/bajo. Si IN es el micrófono del ordenador y la salida es un altavoz, el micrófono capta el altavoz y se produce feedback. En SETUP elige la interfaz, o usa auriculares. La app detecta un tono fuerte y constante en la entrada y SILENCIA la salida (MUTE en OUTPUT); haz clic en la perilla OUTPUT para liberarla. La protección se activa/desactiva en el engranaje de LEARN TONE (un tono puro sostenido y alto también la dispara).

4b) GRABADOR (RECORDER)
- REC graba la ENTRADA (DRY, ya con la ganancia de INPUT) y la SALIDA final (WET) de la cadena, hasta 10 minutos. Haz clic de nuevo en REC o en STOP para parar: la toma se guarda en el disco (no se pierde al cerrar la app).
- PLAY reproduce la toma: en modo DRY (por defecto) la toma ENTRA en la cadena, así que oyes el timbre actual con la grabación y puedes girar los pedales mientras suena (reamp); en modo WET suena tal como se grabó. Elige con el icono de la carpeta. PAUSE, STOP y LOOP funcionan como se espera; haz clic en la onda o arrastra la barra para ir a otro punto.
- VOL (botón junto a la onda): volumen de salida del grabador, SOLO de la toma que suena (el sonido en vivo lo controlan INPUT/OUTPUT). Todo apagado = SILENCIO; todo encendido = +12 dB; 0 dB está al 83 %. Si la grabación suena baja, súbela aquí (por encima de 0 dB el pico puede saturar). Doble clic vuelve a 0 dB.
- Carpeta: abre el panel TOMAS (dentro de la app): haz clic en la fila para seleccionar, el triángulo reproduce, la papelera de la fila borra (la fila pide SÍ/NO), BORRAR TODO pide un segundo toque; también importa WAV, exporta DRY/WET (WAV de 24 bits) y cambia el modo de reproducción. La papelera de la franja abre el panel ya pidiendo confirmación de la toma seleccionada.
- Encima del botón de la carpeta, una línea dice qué estás escuchando: EN VIVO (grabador parado), GRABANDO o REPRODUCIENDO LA TOMA (con VOL SILENCIO si es el caso).

4c) LEARN TONE (timbre a partir de una referencia)
- Haz clic en Subir y elige una canción/audio (MP3, WAV, FLAC, AIFF). El análisis se hace en tu ordenador. Escribe en el campo el timbre que quieres (p. ej.: guitarra limpia estilo Pink Floyd, con reverb) y haz clic en ANALIZAR Y CREAR.
- Con la clave de la IA (engranaje) la IA monta la cadena usando SOLO los efectos y parámetros de esta app, limitados al rango de cada control. Sin clave (o en modo offline) usa un plan offline simple por palabras clave y medidas. Antes de aplicar, muestra el resultado y pregunta; la cadena anterior se puede recuperar en engranaje > Deshacer.
- Solo salen del ordenador: tu texto, unos 25 números medidos y la lista de efectos. El audio NUNCA se envía. Describe toda la canción (no solo la guitarra): es una orientación, no un clon del timbre.

4d) VALORIA: QUALITY, SMART GATE Y TIGHT (botones en la barra del panel de VALORIA)
- QUALITY: ZERO LATENCY (0 ms, más aliasing), LIVE 2x (~0,12 ms, por defecto) o PERFORMANCE 4x (~0,33 ms, el más limpio, más CPU).
- GATE / TIGHT: el SMART GATE decide por NIVEL y por TONALIDAD (una nota tiene periodo, el siseo no), así que puede mantener abierta una nota que ya cayó por debajo del siseo. LEARN NOISE: guitarra SILENCIADA, haz clic y en 1,5 s el umbral se ajusta solo (la perilla GATE del panel de VALORIA y la del panel GATE / TIGHT son el MISMO control; el gate antiguo del motor se desactivó, solo existe este). TONE HOLD: cuánto sostiene la nota (0 = solo nivel). HUM: 50/60 Hz, actívalo si hay zumbido de red (sin eso el hum engaña al detector). HOLD/RELEASE/RANGE: tiempos y profundidad. TIGHT: corta graves antes de la distorsión.
- Medido solo en señales sintéticas (ruido blanco + hum + nota); el ruido real de pastilla/amplificador puede pedir ajuste. Si el gate no cierra, activa HUM; si corta una nota, sube RELEASE/HOLD o TONE HOLD.

5) SUSTAIN: CÓMO FUNCIONA
SUSTAIN es un compresor más un motor de sustain. Los tres botones de modo son ON/OFF (uno a la vez; pulsar el encendido apaga el sustain y queda solo el compresor):
- INFINITE SUSTAIN (por defecto): prolonga la nota que tocaste, sin pedal, sin loop y sin sampler. Es solo ganancia automática: mientras la nota decae, se mantiene el volumen; el ataque de la púa pasa natural. El NOISE GATE es el PISO: por encima se mantiene el volumen, por debajo la nota se apaga suavemente en cerca de medio segundo (no es una puerta que corta). Para que la nota dure MÁS, baja el NOISE GATE (entra más siseo); para menos siseo, súbelo. TAIL = hasta cuánto puede subir la ganancia; SUSTAIN LEVEL = volumen; TONE = oscurece. La duración es el rango entre el nivel de la nota y el piso dividido por la caída natural de la cuerda (p. ej.: nota a -16 dBFS, piso -62 dB, caída de 8 dB/s = unos 5 s).
- PIANO SUSTAIN: como el pedal de sustain de un piano. Exige pedal: con el pedal pulsado lo que tocas se repite en bucle y las notas nuevas se suman a las antiguas. Suelta el pedal y el sonido se apaga (DAMPER = velocidad).
- SOSTENUTO: al pulsar el pedal, congela solo lo que ya estaba sonando; las notas tocadas después no entran.
- Pedal = el botón SUSTAIN / HOLD de la pantalla o un pedal MIDI real (CC#64, con medio pedal).
- NOISE GATE: corta el siseo entre notas. El sustain amplifica todo; si hay siseo, sube el gate. También impide que el nivelador amplifique señal por debajo del umbral.
- Organic Drift, Shimmer y Chorus solo actúan en los modos Piano y Sostenuto.
- Piano y Sostenuto son los únicos modos que usan bucle (repiten el sonido); pueden sonar como un pad y el volumen puede oscilar justo después de la nota.

6) AÑADIR EFECTOS NUEVOS
- En la biblioteca, la tarjeta AÑADIR EFECTO carga un plugin VST3 o AU, sin tocar el código.

No todo aquí se midió con una guitarra real en todos los casos: ajusta de oído y cuéntame qué suena mal.
)";
