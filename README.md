# PEDAL BOARD (Kruel Enterprise)

App que encadeia os pedais virtuais da Kruel Enterprise: **guitarra → pedal 1 → pedal 2 → … → saída**.
É o "Lego": cada pedal é um produto com repositório próprio e entra aqui por um adaptador.

## Estado (v0.1)
- Pedais na cadeia: **SUSTAIN** (compressor + sustain infinito) e **VALORIA** (multi-distorção valvulada), usando os motores dos repositórios originais sem alterá-los (submódulos em `external/`, fixos em commits conhecidos).
- Ordem trocável (botões `<` `>`), ON/OFF por pedal com crossfade (sem estalo), ganhos de entrada/saída, medidores, pedal de sustain MIDI (CC#64) repassado ao SUSTAIN, estado salvo/restaurado ao fechar/abrir (`pedalboard-state.xml`).
- **Interface genérica**: todos os controles de cada pedal em sliders/chaves. As interfaces com a pele de cada produto ("ED AUDIO", castelo do VALORIA) ainda **não** estão aqui; os apps originais continuam existindo separados.
- Verificado só em Linux (testes automáticos + captura da janela). **Não testado no Mac, com guitarra, nem com MIDI real.** Latência não medida.

## Testes
`test_board` (11 grupos): cadeia vazia = passagem exata; faixas/NaN dos parâmetros; ordem só aceita permutações válidas; bypass total = passagem exata; VALORIA distorce na cadeia; SUSTAIN segura a nota (>10 dB); **a ordem muda o som**; CC#64 chega ao SUSTAIN; robustez (NaN/∞, blocos grandes); troca de bypass ao vivo sem salto; salvar/carregar estado e entradas inválidas.

## Mac
Duplo clique em `Atualizar e Abrir PEDAL BOARD.command`: baixa tudo, cria o ícone na Mesa, compila, testa e abre. Depois, use o ícone.

## Como adicionar um pedal novo
1. O produto fica no repositório dele (motor de DSP sem dependência da interface).
2. Adicione-o como submódulo em `external/<nome>`.
3. Crie `Source/Board/<Nome>Pedal.h` herdando de `pb::Pedal` (`define({...})` com os parâmetros, `prepare`, `process`).
4. Registre em `MainComponent` (`board.add(...)`) e adicione um teste em `Tests/test_board.cpp`.
Limite atual: 8 pedais na cadeia.

## Limites conhecidos / próximos passos
- Interfaces com a pele de cada produto dentro do app (exige separar a janela do áudio em SUSTAIN e VALORIA).
- Presets/cenas da cadeia inteira; MIDI Learn; plugin VST3/AU.
- Ordem trocada com áudio rolando pode dar um pequeno estalo (sem crossfade na troca de ordem).
