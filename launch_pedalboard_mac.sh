#!/bin/bash
# PEDAL BOARD: atualiza (inclusive os pedais SUSTAIN e VALORIA), compila, testa e abre o app. Usado pelo icone da Mesa e pelo "Atualizar e Abrir PEDAL BOARD.command".
# Sem perguntas. Em erro, imprime o motivo (inclusive os erros do compilador) e sai com codigo diferente de zero.
set -euo pipefail
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
URL="https://github.com/kruelenterprise/pedalboard.git"
REPO="$HOME/PEDALBOARD-git"
[ -d "$REPO/.git" ] || git clone "$URL" "$REPO"
cd "$REPO"

# Fase 1: atualiza o codigo e RECARREGA este script (o git pode ter trocado este proprio arquivo)
if [ "${PEDALBOARD_UPDATED:-0}" != 1 ]; then
  [ -z "$(git status --porcelain --untracked-files=no)" ] || { echo "Existem alteracoes locais na pasta do projeto; nada foi alterado."; exit 1; }
  git fetch origin --prune
  git switch main 2>/dev/null || true
  git merge --ff-only origin/main
  git submodule sync --recursive
  git submodule update --init --recursive      # baixa os pedais (repositorios sustain e valoria) nos commits fixados
  export PEDALBOARD_UPDATED=1
  exec /bin/bash ./launch_pedalboard_mac.sh
fi

# Fase 2: compila, testa e abre
/usr/bin/osascript -e 'display dialog "Atualizando e compilando o PEDAL BOARD..." & return & return & "Pode levar alguns minutos na primeira vez. Nao precisa fazer nada: o app abre sozinho quando terminar." with title "PEDAL BOARD" buttons {"OK"} default button "OK" with icon note giving up after 3600' >/dev/null 2>&1 &
AVISO=$!
trap 'kill $AVISO 2>/dev/null || true' EXIT
pkill -x "PEDAL BOARD" 2>/dev/null || true
echo "Versao: $(git log --oneline -1)"
mkdir -p build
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
if [ -f build/CMakeCache.txt ]; then cmake -S . -B build -DCMAKE_BUILD_TYPE=Release >"$LOGB" 2>&1 || falha; else cmake -S . -B build -G Xcode >"$LOGB" 2>&1 || falha; fi
cmake --build build --config Release --target PedalBoard -j 4 >>"$LOGB" 2>&1 || falha
cmake --build build --config Release --target test_board -j 4 >>"$LOGB" 2>&1 || falha
ctest --test-dir build -C Release --output-on-failure
APP="$(find build -name 'PEDAL BOARD.app' -path '*Release*' | head -1)"
[ -n "$APP" ] || { echo "PEDAL BOARD.app nao encontrado depois da compilacao."; exit 1; }
kill $AVISO 2>/dev/null || true
open "$APP"
echo "PEDAL BOARD aberto: $APP"
