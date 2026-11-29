#!/bin/bash
# PEDAL BOARD: duplo clique = baixa a versao mais nova, CRIA O ICONE "PEDAL BOARD" NA MESA, compila, testa e abre o app.
# (Uma janela de Terminal abre sozinha. Depois da 1a vez, use o icone da Mesa.)
export PATH="/usr/local/bin:/opt/homebrew/bin:/usr/bin:/bin:/usr/sbin:/sbin:$PATH"
URL="https://github.com/kruelenterprise/pedalboard.git"
REPO="$HOME/PEDALBOARD-git"
pausa() { echo; echo "Aperte Enter para fechar esta janela."; read -r _; }
erro()  { echo; echo "ERRO: $1"; echo "Tire uma captura desta janela e mande para o Claude."; pausa; exit 1; }
echo "=== PEDAL BOARD: atualizar, criar icone e abrir ==="
[ -d "$REPO/.git" ] || git clone "$URL" "$REPO" || erro "nao consegui baixar o projeto do GitHub. Se pedir autenticacao, rode 'gh auth login' uma vez."
cd "$REPO" || exit 1
git fetch origin --prune && git switch main 2>/dev/null; git merge --ff-only origin/main || erro "nao consegui atualizar o projeto (alteracoes locais?)."
git submodule sync --recursive >/dev/null; git submodule update --init --recursive || erro "nao consegui baixar os pedais (repositorios sustain e valoria)."
if [ -d Launchers/PEDALBOARD.app ]; then
  rm -rf "$HOME/Desktop/PEDALBOARD.app" && cp -R Launchers/PEDALBOARD.app "$HOME/Desktop/PEDALBOARD.app" && touch "$HOME/Desktop/PEDALBOARD.app" && echo "Icone PEDAL BOARD criado na Mesa."
fi
[ -d "$HOME/Desktop/PEDALBOARD.app" ] && /usr/bin/open -R "$HOME/Desktop/PEDALBOARD.app"   # mostra o icone no Finder (a Mesa pode estar cheia)
bash ./launch_pedalboard_mac.sh --update || erro "nao foi possivel compilar ou abrir o PEDAL BOARD (veja as ultimas linhas acima)."
echo; echo "Pronto. O PEDAL BOARD deve estar aberto e o icone esta na Mesa. Esta janela pode ser fechada."
sleep 3
