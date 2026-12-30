#!/bin/bash
# ED AUDIO Valve Series (13 amps do Dot, 020-032): baixa os ZIPs das releases em rascunho (repositorios privados da conta kruelenterprise),
# confere o SHA256 contra o product.json de cada repositorio e envia para a loja como release EM TESTE.
# NADA e publicado para clientes: o produto nasce como rascunho/indisponivel/preco 0 e publicar continua sendo um clique seu no admin.
# Chave de publicacao: a mesma do PEDAL BOARD (Chaveiro do macOS, item "ed-store-publish-token"); se nao existir, e pedida uma vez.
# Requisito: GitHub CLI logado na conta kruelenterprise (brew install gh && gh auth login). A conta Edkruel pode receber 404.
# Uso: bash "Enviar Valve Series para a loja (Mac).command"            (todos os 13)
#      bash "Enviar Valve Series para a loja (Mac).command" 020 032    (so os numeros listados)
#      DRY=1 bash "..."   (baixa e confere tudo, mas NAO envia nada para a loja)
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
OWNER="kruelenterprise"
STORE="https://edaudio.kruelenterprise.com"
KC="ed-store-publish-token"
WORK="$(mktemp -d)"
HDR="$WORK/hdr"
ALL="020-classic-british-30 021-classic-british-50 022-classic-british-100 023-british-lead-100 024-british-modern-100 025-british-multichannel-100 026-heavy-british-50 027-american-rectified-100 028-american-lead-100 029-american-extreme-120 030-american-precision-100 031-german-precision-100 032-american-progressive-90"
pausa() { echo; echo "Aperte Enter para fechar esta janela."; read -r _; }
erro()  { echo; echo "ERRO: $1"; echo "Tire uma captura desta janela e mande para o Claude."; rm -rf "$WORK" 2>/dev/null; pausa; exit 1; }

echo "=== ED AUDIO Valve Series: enviar para a loja (em teste) ==="
for c in gh curl python3 shasum; do command -v $c >/dev/null || erro "'$c' nao encontrado. Para o gh: brew install gh && gh auth login"; done
gh auth status >/dev/null 2>&1 || echo "AVISO: o gh pode nao estar logado (gh auth login, conta kruelenterprise). Se der 404 abaixo, e isso."

# --- escolha dos produtos
LIST="$ALL"
if [ $# -gt 0 ]; then LIST=""; for n in "$@"; do for r in $ALL; do [ "${r%%-*}" = "$n" ] && LIST="$LIST $r"; done; done; fi
[ -n "$(echo $LIST)" ] || erro "nenhum numero valido (use 020 a 032)."

# --- chave de publicacao: variavel de ambiente > Chaveiro > pergunta
if [ "${DRY:-}" != "1" ]; then
  kc_get() { security find-generic-password -a "$USER" -s "$KC" -w 2>/dev/null; }
  kc_save() { security add-generic-password -a "$USER" -s "$KC" -w "$1" -U >/dev/null 2>&1; }
  kc_del() { security delete-generic-password -a "$USER" -s "$KC" >/dev/null 2>&1; }
  TOKEN="${ED_STORE_PUBLISH_TOKEN:-}"; FROM=""; [ -n "$TOKEN" ] && FROM="env"
  if [ -z "$TOKEN" ]; then TOKEN="$(kc_get)"; [ -n "$TOKEN" ] && FROM="keychain"; fi
  if [ -z "$TOKEN" ]; then printf "Cole a chave de publicacao da loja (nao aparece enquanto voce cola) e aperte Enter: "; read -rs TOKEN; echo; FROM="prompt"; fi
  TOKEN="$(printf '%s' "$TOKEN" | tr -d '[:space:]')"; [ -n "$TOKEN" ] || erro "chave vazia."
  ( umask 077; printf 'Authorization: Bearer %s\n' "$TOKEN" > "$HDR" )
  [ "$FROM" = "prompt" ] && kc_save "$TOKEN" && echo "Chave guardada no Chaveiro do macOS."
  unset TOKEN
fi

OK=0; FALHAS=""
for R in $LIST; do
  REPO="$OWNER/ed-audio-valve-$R"; NUM="${R%%-*}"; D="$WORK/$R"; mkdir -p "$D"
  echo; echo "--- $NUM  $REPO ---"
  # 1) manifesto do repositorio (sem o campo media: a loja so aceita midia por URL https; as skins entram pelo PEDAL BOARD/loja)
  gh api "repos/$REPO/contents/product.json" --jq .content 2>"$D/err" | python3 -c 'import sys,base64; sys.stdout.buffer.write(base64.b64decode(sys.stdin.read()))' > "$D/product.json" || { FALHAS="$FALHAS $NUM"; echo "FALHA: nao li o product.json ($(head -c 150 "$D/err"))"; continue; }
  python3 - "$D/product.json" "$D/manifest.json" "$D/info" <<'PY' || { FALHAS="$FALHAS $NUM"; echo "FALHA: product.json invalido"; continue; }
import json, sys
j = json.load(open(sys.argv[1])); a = j["artifacts"][0]
m = {k: v for k, v in j.items() if k not in ("media", "validation", "parameters")}
json.dump(m, open(sys.argv[2], "w"))
open(sys.argv[3], "w").write("\n".join([j["id"], j["version"], a["filename"], a["sha256"], a["platform"], a["architecture"] if "architecture" in a else "universal"]))
PY
  SLUG=$(sed -n 1p "$D/info"); VER=$(sed -n 2p "$D/info"); FNAME=$(sed -n 3p "$D/info"); SHA=$(sed -n 4p "$D/info")
  # 2) ZIP da release em rascunho (nao esta no clone do codigo)
  AID=$(gh api "repos/$REPO/releases?per_page=10" --jq '[.[]|select(.draft)][0].assets[0].id' 2>"$D/err") || { FALHAS="$FALHAS $NUM"; echo "FALHA: nao achei a release em rascunho"; continue; }
  [ -n "$AID" ] && [ "$AID" != "null" ] || { FALHAS="$FALHAS $NUM"; echo "FALHA: release sem arquivo"; continue; }
  gh api -H "Accept: application/octet-stream" "repos/$REPO/releases/assets/$AID" > "$D/$FNAME" 2>"$D/err" || { FALHAS="$FALHAS $NUM"; echo "FALHA: download ($(head -c 150 "$D/err"))"; continue; }
  GOT=$(shasum -a 256 "$D/$FNAME" | cut -d' ' -f1)
  [ "$GOT" = "$SHA" ] || { FALHAS="$FALHAS $NUM"; echo "FALHA: SHA256 diferente do product.json (esperado ${SHA:0:12}..., veio ${GOT:0:12}...). NAO enviado."; continue; }
  echo "ZIP conferido: $FNAME ($(du -h "$D/$FNAME" | cut -f1)), SHA256 ok, versao $VER"
  if [ "${DRY:-}" = "1" ]; then echo "(DRY) nada enviado."; OK=$((OK+1)); continue; fi
  # 3) cria/atualiza o produto (nasce rascunho, indisponivel, preco 0) e envia o ZIP como TESTING
  C1=$(curl -sS -o "$D/r1" -w '%{http_code}' -X POST "$STORE/api/factory/publish" -H @"$HDR" -H "Content-Type: application/json" --data-binary @"$D/manifest.json")
  if [ "$C1" = "401" ] || [ "$C1" = "403" ]; then [ "${FROM:-}" = "keychain" ] && kc_del; erro "a loja recusou a chave ($C1). Rode de novo e cole a chave de /admin/factory."; fi
  { [ "$C1" = "200" ] || [ "$C1" = "201" ]; } || { FALHAS="$FALHAS $NUM"; echo "FALHA no cadastro do produto ($C1): $(head -c 300 "$D/r1")"; continue; }
  C2=$(curl -sS -o "$D/r2" -w '%{http_code}' -X POST "$STORE/api/factory/upload" -H @"$HDR" \
    -H "x-product-slug: $SLUG" -H "x-file-name: $FNAME" -H "x-platform: macos" -H "x-arch: universal" -H "x-format: vst3" \
    -H "x-version: $VER" -H "x-release-status: testing" -H "x-min-os: macOS 11" -H "x-build-edition: Valve Series (Dot), Intel verified, Apple Silicon pending" \
    -H "Content-Type: application/zip" --data-binary @"$D/$FNAME")
  { [ "$C2" = "200" ] || [ "$C2" = "201" ]; } && { echo "Enviado como TESTING: $(head -c 200 "$D/r2")"; OK=$((OK+1)); } || { FALHAS="$FALHAS $NUM"; echo "FALHA no envio ($C2): $(head -c 300 "$D/r2")"; }
  rm -f "$D/$FNAME"
done
rm -rf "$WORK"
echo
echo "=============================================================="
echo " Valve Series: $OK enviado(s) com sucesso${FALHAS:+; falharam:$FALHAS}."
[ "${DRY:-}" = "1" ] && echo " (modo DRY: nada foi enviado para a loja)" || echo " No admin da loja: Testing -> filtrar Amplifiers -> baixar, testar e registrar o resultado."
echo " NADA foi publicado para clientes."
echo "=============================================================="
pausa
