#!/bin/bash
# PEDAL BOARD: compila NO SEU MAC (universal: Apple Silicon + Intel, macOS 11 ou superior) e envia para a loja ED AUDIO
# como release EM TESTE. Faz o mesmo que .github/workflows/release-mac.yml, sem gastar minutos do GitHub Actions.
# Nada e publicado para clientes: publicar continua sendo um clique seu no admin da loja.
# A chave de publicacao e a mesma do Valve Solo (Chaveiro do macOS, item "ed-store-publish-token"); se nao existir, e pedida
# uma vez (nao aparece na tela) e guardada no Chaveiro.
# Uso: bash "Publicar na loja (Mac).command"   (versao padrao = a do CMakeLists.txt da main)
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
URL="https://github.com/kruelenterprise/pedalboard.git"
BRANCH="${PB_BRANCH:-main}"
REPO="$HOME/PEDALBOARD-git"
STORE="https://edaudio.kruelenterprise.com"
SLUG="pedal-board"
KC="ed-store-publish-token"
pausa() { echo; echo "Aperte Enter para fechar esta janela."; read -r _; }
erro()  { echo; echo "ERRO: $1"; echo "Tire uma captura desta janela e mande para o Claude."; rm -f "$HDR" 2>/dev/null; pausa; exit 1; }

echo "=== PEDAL BOARD: compilar no Mac e enviar para a loja (em teste) ==="
for c in git clang++ cmake ditto codesign curl; do command -v $c >/dev/null || erro "'$c' nao encontrado. Rode 'xcode-select --install' (e 'brew install cmake' se for o cmake)."; done

[ -d "$REPO/.git" ] || git clone "$URL" "$REPO" || erro "nao consegui baixar o projeto."
cd "$REPO" || exit 1
git fetch origin --prune || erro "nao consegui buscar o projeto no GitHub."
git checkout -B "$BRANCH" "origin/$BRANCH" 2>&1 | tail -1 || erro "nao consegui atualizar o projeto (alteracoes locais em $REPO?)."
git submodule sync --recursive >/dev/null; git submodule update --init --recursive || erro "nao consegui baixar os pedais (submodulos external/*)."
COMMIT=$(git rev-parse --short HEAD)
ONMAIN=no; git merge-base --is-ancestor HEAD origin/main 2>/dev/null && ONMAIN=yes   # o admin mostra se este build ja esta na main
VERSION=$(sed -n 's/^project(PEDALBOARD VERSION \([0-9.]*\)).*/\1/p' CMakeLists.txt)
[ -n "${1:-}" ] && VERSION="$1"
[ -n "$VERSION" ] || erro "nao achei a versao no CMakeLists.txt."
APPV=$(sed -n 's/.*getApplicationVersion() override { return "\([^"]*\)".*/\1/p' Source/App/Main.cpp)
[ "$APPV" = "$VERSION" ] || echo "AVISO: o app diz versao '$APPV' e o pacote vai como '$VERSION'."

# Edicao da loja (decisao do dono, 14/12/2026): TODOS os efeitos embutidos, travados ate a compra (compra da conta ED AUDIO).
BUILTIN=ON; EDNAME="completa, efeitos travados ate a compra"
PUBHEX=$(curl -fsS "$STORE/api/license/public-key" | python3 -c "import json,sys,base64; pem=json.load(sys.stdin)['publicKeyPem']; der=base64.b64decode(''.join(l for l in pem.splitlines() if l and not l.startswith('-----'))); print(der[-32:].hex())") || erro "nao consegui ler a chave publica da loja."
[ ${#PUBHEX} -eq 64 ] || erro "chave publica da loja invalida."
echo "Chave publica da loja: ${PUBHEX:0:16}... (gravada no app para conferir as compras offline)"

# --- chave: variavel de ambiente > Chaveiro > pergunta.
kc_get() { security find-generic-password -a "$USER" -s "$KC" -w 2>/dev/null; }
kc_save() { security add-generic-password -a "$USER" -s "$KC" -w "$1" -U >/dev/null 2>&1; }
kc_del() { security delete-generic-password -a "$USER" -s "$KC" >/dev/null 2>&1; }
TOKEN="${ED_STORE_PUBLISH_TOKEN:-}"; FROM=""; [ -n "$TOKEN" ] && FROM="env"
if [ -z "$TOKEN" ]; then TOKEN="$(kc_get)"; [ -n "$TOKEN" ] && FROM="keychain"; fi
HDR="$(mktemp)"; chmod 600 "$HDR"
if [ -z "$TOKEN" ]; then printf "Cole a chave de publicacao da loja (nao aparece enquanto voce cola) e aperte Enter: "; read -rs TOKEN; echo; FROM="prompt"; fi
TOKEN="$(printf '%s' "$TOKEN" | tr -d '[:space:]')"; [ -n "$TOKEN" ] || erro "chave vazia."
printf 'Authorization: Bearer %s\n' "$TOKEN" > "$HDR"
[ "$FROM" = "prompt" ] && kc_save "$TOKEN" && echo "Chave guardada no Chaveiro do macOS."
unset TOKEN

if [ "$BUILTIN" = "ON" ]; then
  echo; echo "--- Testes do PEDAL BOARD (se falharem, nada e enviado) ---"
  cmake -S . -B build-loja-testes -DCMAKE_BUILD_TYPE=Release -DPEDALBOARD_BUILTIN_EFFECTS=ON -DPEDALBOARD_BUILD_APP=OFF >/dev/null || erro "cmake (testes) falhou."
  cmake --build build-loja-testes -j"$(sysctl -n hw.ncpu 2>/dev/null || echo 4)" >/dev/null || erro "a compilacao dos testes falhou."
  (cd build-loja-testes && ctest --output-on-failure) | tail -4
  (cd build-loja-testes && ctest >/dev/null 2>&1) || erro "os testes falharam: nada foi enviado."
fi

echo; echo "--- Compilando universal, edicao $EDNAME (leva alguns minutos) ---"
rm -rf build-loja
cmake -S . -B build-loja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DPEDALBOARD_BUILTIN_EFFECTS=$BUILTIN -DPEDALBOARD_BUILD_APP=ON -DPEDALBOARD_STORE=ON -DPEDALBOARD_STORE_PUBKEY_HEX=$PUBHEX || erro "cmake falhou ao configurar."
cmake --build build-loja --config Release --target PedalBoard -j"$(sysctl -n hw.ncpu 2>/dev/null || echo 4)" || erro "a compilacao falhou (veja as ultimas linhas acima)."
APP="$(find build-loja -name 'ED Pedal Board.app' -type d | head -1)"
[ -d "$APP" ] || erro "ED Pedal Board.app nao encontrado depois da compilacao."
echo "Arquiteturas: $(lipo -archs "$APP/Contents/MacOS/ED Pedal Board" 2>/dev/null)"

FILE="ED-Pedal-Board-$VERSION-macOS.zip"
rm -rf build-loja/stage "build-loja/$FILE"; mkdir -p build-loja/stage
ditto "$APP" "build-loja/stage/ED Pedal Board $VERSION.app"   # versao no nome (decisao do dono, 25/12; antes era sem versao)
codesign --force --deep -s - "build-loja/stage/ED Pedal Board $VERSION.app" >/dev/null 2>&1 || true
ditto -c -k --sequesterRsrc --keepParent "build-loja/stage/ED Pedal Board $VERSION.app" "build-loja/$FILE" || erro "nao consegui compactar."
ls -lh "build-loja/$FILE"

echo; echo "--- Enviando para a loja (release em teste): versao $VERSION, edicao $EDNAME, codigo $COMMIT ---"
CODE=$(curl -sS -o /tmp/pb_resp.txt -w '%{http_code}' -X POST "$STORE/api/factory/upload" \
  -H @"$HDR" -H "x-product-slug: $SLUG" -H "x-file-name: $FILE" -H "x-platform: macos" -H "x-arch: universal" \
  -H "x-version: $VERSION" -H "x-release-status: testing" -H "x-min-os: macOS 11" \
  -H "x-build-commit: $COMMIT" -H "x-build-branch: $BRANCH" -H "x-build-on-main: $ONMAIN" -H "x-build-edition: store: all effects locked" \
  -H "Content-Type: application/zip" --data-binary @"build-loja/$FILE")
cat /tmp/pb_resp.txt; echo
rm -f "$HDR"
if [ "$CODE" = "401" ] || [ "$CODE" = "403" ]; then [ "$FROM" = "keychain" ] && kc_del; erro "a loja recusou a chave ($CODE). Rode de novo e cole a chave de /admin/factory."; fi
[ "$CODE" = "200" ] || [ "$CODE" = "201" ] || erro "falha no envio (codigo $CODE)."
echo
echo "=============================================================="
echo " Pronto: PEDAL BOARD $VERSION ($EDNAME) enviado como release EM TESTE (codigo $COMMIT)."
echo " No admin: conferir que a $VERSION e a versao entregue e publicar. Windows NAO foi enviado."
echo "=============================================================="
pausa
