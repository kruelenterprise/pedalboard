#!/bin/bash
# uso: sheet_new.sh <prefixo-saida> <num> [num...]  -> folha de verificacao so com os slugs dados
S=/tmp/claude-0/s/811384747308/scratchpad; T=$S/m_tmp; rm -rf $T; mkdir -p $T; o=$1; shift
for n in "$@"; do cp Assets/DotSkins/ed-audio-$n-*.png $T/; cp Assets/DotSkins/ed-audio-$n-*.json $T/ 2>/dev/null; done
python3 scripts/verify_sheet.py $T $S/$o
