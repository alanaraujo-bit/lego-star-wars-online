#!/bin/bash
# Fecha o jogo, reinstala a DLL na cópia de trabalho, abre o jogo, põe em janela, dá New Game
# e espera o hub (~45 s). Rodar da raiz do repositório no Git Bash: bash tools/teste/abre-jogo.sh
# O jogo é a cópia de trabalho (nunca a instalação original). Saída do processo em tools/teste/saida.txt.
cd "$(dirname "$0")/../.."
JOGO='C:\Games\LEGO Star Wars - work'
powershell -NoProfile -Command "Get-Process LEGOStarWarsSaga -ErrorAction SilentlyContinue | Stop-Process -Confirm:\$false; Start-Sleep 3"
powershell -NoProfile -ExecutionPolicy Bypass -File tools/install-mod.ps1 >/dev/null || exit 1
P=$(powershell -NoProfile -Command "(Start-Process -FilePath '$JOGO\LEGOStarWarsSaga.exe' -WorkingDirectory '$JOGO' -PassThru).Id" | tr -d "\r")
(python -u tools/teste/exitwatch.py $P > tools/teste/saida.txt 2>&1 &)
sleep 18; python tools/gamectl.py janela; sleep 1
python tools/gamectl.py key enter; sleep 2; python tools/gamectl.py key enter; sleep 22
