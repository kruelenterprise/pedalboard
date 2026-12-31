#!/bin/bash
# PEDAL BOARD: atualiza (inclusive os pedais SUSTAIN e VALORIA), compila, testa e abre o app. Usado pelo icone da Mesa e pelo "Atualizar e Abrir PEDAL BOARD.command".
# Sem perguntas. Em erro, imprime o motivo (inclusive os erros do compilador) e sai com codigo diferente de zero.
set -euo pipefail
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
URL="https://github.com/kruelenterprise/pedalboard.git"
REPO="$HOME/PEDALBOARD-git"
[ -d "$REPO/.git" ] || git clone "$URL" "$REPO"
cd "$REPO"

# Abertura rapida (icone da Mesa): se o app ja foi compilado, abre NA HORA. A atualizacao so roda com --update
# (o "Atualizar e Abrir PEDAL BOARD.command" usa). Em segundo plano, avisa se existe versao nova.
MODE="${1:-}"
APP_EXISTENTE="$(find build -name 'ED Pedal Board.app' -path '*Release*' 2>/dev/null | head -1 || true)"
# O icone da Mesa SEMPRE atualiza sozinho: se ha versao nova no GitHub, baixa, compila e abre a nova. Se nao ha (ou esta sem internet), abre na hora.
if [ "$MODE" != "--update" ] && [ -n "$APP_EXISTENTE" ]; then
  NOVA=0
  if ( git fetch -q origin ) >/dev/null 2>&1 && [ "$(git rev-parse HEAD)" != "$(git rev-parse origin/main)" ]; then NOVA=1; fi
  # Tambem e "nova" quando o codigo local mudou depois da ultima compilacao (ex.: git pull sem compilar, compilacao interrompida):
  # o app que esta em build/ so vale se foi compilado EXATAMENTE deste codigo (build/.stamp). Antes abria uma versao antiga (0.5.7).
  if [ "$(cat build/.stamp 2>/dev/null || true)" != "$(git rev-parse HEAD; git submodule status | awk '{print $1}')" ]; then NOVA=1; fi
  if [ "$NOVA" = 0 ]; then open "$APP_EXISTENTE"; exit 0; fi
fi

# Fase 1: atualiza o codigo e RECARREGA este script (o git pode ter trocado este proprio arquivo)
if [ "${PEDALBOARD_UPDATED:-0}" != 1 ]; then
  [ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "Existem alteracoes locais na pasta do projeto; nada foi alterado."; exit 1; }
  git fetch origin --prune
  git switch main 2>/dev/null || true
  git merge --ff-only origin/main
  git submodule sync --recursive
  git submodule update --init --recursive      # baixa os pedais (repositorios sustain e valoria) nos commits fixados
  export PEDALBOARD_UPDATED=1
  exec /bin/bash ./launch_pedalboard_mac.sh --update
fi

# Fase 2: compila, testa e abre
/usr/bin/osascript -e 'display dialog "Atualizando e compilando o PEDAL BOARD..." & return & return & "Pode levar alguns minutos na primeira vez. Nao precisa fazer nada: o app abre sozinho quando terminar." with title "PEDAL BOARD" buttons {"OK"} default button "OK" with icon note giving up after 3600' >/dev/null 2>&1 &
AVISO=$!
trap 'kill $AVISO 2>/dev/null || true' EXIT
pkill -x "ED Pedal Board" 2>/dev/null || true
echo "Versao: $(git log --oneline -1)"
mkdir -p build
STAMP="$(git rev-parse HEAD; git submodule status | awk '{print $1}')"
LOGB="$PWD/build/pedalboard-build.log"
falha() {   # mostra os erros do compilador no fim da saida (o Xcode os enterra no meio de centenas de linhas)
  echo; echo "=================== ERROS DE COMPILACAO ==================="
  echo "Pasta: $PWD | Branch: $(git branch --show-current)"
  echo "Pedais presentes? $(ls -d external/sustain/Source external/valoria/Source 2>&1 | tr '\n' ' ')"
  grep -iE "error|fatal|Unhandled|Can't|Could not|No such file|FAILED" -B1 -A5 "$LOGB" | grep -v "^note: Run script" | head -90
  echo "=========================================================="
  echo "Log completo: $LOGB"
  exit 1
}
# Nada mudou desde a ultima compilacao e o app existe: abre sem recompilar.
if [ -n "$APP_EXISTENTE" ] && [ "$(cat build/.stamp 2>/dev/null || true)" = "$STAMP" ]; then kill $AVISO 2>/dev/null || true; open "$APP_EXISTENTE"; echo "Sem mudancas desde a ultima compilacao: aberto."; exit 0; fi
if [ -f build/CMakeCache.txt ]; then cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DPEDALBOARD_STORE=ON >"$LOGB" 2>&1 || falha; else cmake -S . -B build -G Xcode -DPEDALBOARD_STORE=ON >"$LOGB" 2>&1 || falha; fi
cmake --build build --config Release --target PedalBoard -j 4 >>"$LOGB" 2>&1 || falha
APP="$(find build -name 'ED Pedal Board.app' -path '*Release*' | head -1)"
[ -n "$APP" ] || { echo "ED Pedal Board.app nao encontrado depois da compilacao."; exit 1; }
printf "%s" "$STAMP" > build/.stamp
kill $AVISO 2>/dev/null || true
open "$APP"
echo "PEDAL BOARD aberto: $APP"
# Os testes automaticos rodam DEPOIS de abrir (em segundo plano), para o app abrir mais rapido. Se algum falhar, avisa na tela.
TLOG="$HOME/Library/Logs/PEDALBOARD-tests.log"; mkdir -p "$HOME/Library/Logs"
( cmake --build build --config Release --target test_board -j 4 >"$TLOG" 2>&1 && ctest --test-dir build -C Release --output-on-failure >>"$TLOG" 2>&1 ) \
  || /usr/bin/osascript -e 'display notification "Os testes automaticos falharam nesta versao. Veja ~/Library/Logs/PEDALBOARD-tests.log" with title "PEDAL BOARD"' >/dev/null 2>&1 &
