#!/bin/bash
# Baixa uma copia NOVA do PEDAL BOARD (branch com o VALVE SOLO DISTORTION), compila e abre. Nao mexe em ~/PEDALBOARD-git.
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
BRANCH="claude/admiring-archimedes-2rvx6j"; REPO="$HOME/PEDALBOARD-vsd"
erro() { echo; echo "ERRO: $1"; echo "Tire uma captura desta janela e mande para o Claude."; exit 1; }
command -v cmake >/dev/null || { command -v brew >/dev/null && brew install cmake || erro "cmake nao encontrado."; }
rm -rf "$REPO"
git clone --recurse-submodules -b "$BRANCH" https://github.com/kruelenterprise/pedalboard.git "$REPO" || erro "nao consegui baixar (se pedir login: gh auth login)."
cd "$REPO" || exit 1
mkdir -p build; LOGB="$PWD/build/b.log"
echo "Compilando (alguns minutos)..."
{ cmake -S . -B build -G Xcode && cmake --build build --config Release --target PedalBoard -j 4; } >"$LOGB" 2>&1 || { grep -iE "error|fatal|No such file" -B1 -A4 "$LOGB" | head -60; erro "a compilacao falhou (log: $LOGB)."; }
APP="$(find build -name 'PEDAL BOARD.app' -path '*Release*' | head -1)"
[ -n "$APP" ] || erro "app nao encontrado."
pkill -x "PEDAL BOARD" 2>/dev/null; open "$APP"
echo "Pronto. No PEDAL BOARD: biblioteca -> DISTORTION -> VALVE SOLO DISTORTION."
