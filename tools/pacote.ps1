# Gera o pacote zip pronto para enviar a outro jogador (Etapa 8).
#
#   powershell -ExecutionPolicy Bypass -File tools\pacote.ps1
#
# Saída: build\lsw-online-<versao>.zip com dinput8.dll, lsw-online.ini,
# INSTALAR.bat, configurar-e-instalar.ps1 e LEIA-ME.txt.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$dll  = Join-Path $root "build\dinput8.dll"
$ini  = Join-Path $root "src\mod\lsw-online.ini"
$hdr  = Join-Path $root "src\mod\mod.h"

if (-not (Test-Path $dll)) { throw "DLL não encontrada em $dll. Compile antes com src\build.ps1." }

$ver = "0.4.0"
if ((Get-Content $hdr -Raw) -match '#define\s+MOD_VERSION\s+"([^"]+)"') { $ver = $Matches[1] }

$stage = Join-Path $root "build\pacote-$ver"
$zip   = Join-Path $root "build\lsw-online-$ver.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip)   { Remove-Item $zip -Force }
New-Item -ItemType Directory -Path $stage | Out-Null

Copy-Item $dll (Join-Path $stage "dinput8.dll")
Copy-Item $ini (Join-Path $stage "lsw-online.ini")

@'
@echo off
chcp 65001 >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0configurar-e-instalar.ps1"
echo.
pause
'@ | Set-Content -Path (Join-Path $stage "INSTALAR.bat") -Encoding ASCII

@'
# Instalador interativo do LSW Online (para uso no pacote .zip)
$ErrorActionPreference = "Stop"
$ExeHash = "239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113"
$Marker  = [Text.Encoding]::ASCII.GetBytes("LSW-ONLINE-MOD")
$here    = $PSScriptRoot

function Test-ModDll($path) {
    if (-not (Test-Path $path)) { return $false }
    $b = [IO.File]::ReadAllBytes($path)
    for ($i = 0; $i -le $b.Length - $Marker.Length; $i++) {
        if ($b[$i] -ne $Marker[0]) { continue }
        $ok = $true
        for ($k = 1; $k -lt $Marker.Length; $k++) { if ($b[$i + $k] -ne $Marker[$k]) { $ok = $false; break } }
        if ($ok) { return $true }
    }
    return $false
}

Write-Host "=== LSW Online — Instalador ===" -ForegroundColor Cyan
Write-Host ""

$candidatos = @(
    "C:\Games\LEGO Star Wars",
    "C:\GOG Games\LEGO Star Wars - The Complete Saga",
    "C:\Program Files (x86)\GOG Galaxy\Games\LEGO Star Wars - The Complete Saga",
    "C:\Program Files\GOG Galaxy\Games\LEGO Star Wars - The Complete Saga"
)
$achado = $candidatos | Where-Object { Test-Path (Join-Path $_ "LEGOStarWarsSaga.exe") } | Select-Object -First 1

if ($achado) {
    $resp = Read-Host "Pasta do jogo encontrada: [$achado]. Pressione Enter para usar ou cole outro caminho"
    $dir = if ([string]::IsNullOrWhiteSpace($resp)) { $achado } else { $resp.Trim('" ') }
} else {
    $dir = (Read-Host "Cole o caminho da pasta onde esta o LEGOStarWarsSaga.exe").Trim('" ')
}

if (-not (Test-Path $dir)) { throw "Pasta nao encontrada: $dir" }
$dir = (Resolve-Path $dir).Path.TrimEnd('\')
$exe = Join-Path $dir "LEGOStarWarsSaga.exe"
if (-not (Test-Path $exe)) { throw "LEGOStarWarsSaga.exe nao encontrado em $dir" }
$hash = (Get-FileHash $exe -Algorithm SHA256).Hash
if ($hash -ne $ExeHash) {
    throw "O exe em $dir tem SHA-256 diferente ($hash). Este mod funciona apenas com a build GOG esperada ($ExeHash)."
}
if (Get-Process LEGOStarWarsSaga -ErrorAction SilentlyContinue | Where-Object { $_.Path -ieq $exe }) {
    throw "O jogo esta aberto nesta pasta. Feche o jogo antes de instalar."
}

$dstDll = Join-Path $dir "dinput8.dll"
if ((Test-Path $dstDll) -and -not (Test-ModDll $dstDll)) {
    throw "Ja existe um dinput8.dll de terceiros em $dir; nao sobrescrevi."
}

Copy-Item (Join-Path $here "dinput8.dll") $dstDll -Force
$iniDst = Join-Path $dir "lsw-online.ini"
if (-not (Test-Path $iniDst)) {
    Copy-Item (Join-Path $here "lsw-online.ini") $iniDst
}

Write-Host ""
Write-Host "Instalado com sucesso em: $dir" -ForegroundColor Green
Write-Host "Agora abra o jogo (LEGOStarWarsSaga.exe) e escolha [1] Criar Sala ou [2] Entrar em Sala no menu da tela!"
Write-Host "F8 abre/fecha o menu online  |  F9 esconde/mostra o painel tecnico." -ForegroundColor Yellow
'@ | Set-Content -Path (Join-Path $stage "configurar-e-instalar.ps1") -Encoding UTF8

@'
LSW Online — Teste em 2 PCs
===========================

1. INSTALAR
   Extraia este zip em qualquer pasta e clique duas vezes em INSTALAR.bat.
   Ele copia a DLL do mod para a pasta do seu jogo (apenas na primeira vez).

2. JOGAR ONLINE (TUDO PELO MENU DO JOGO)
   - Abra o jogo normalmente. O menu "LSW Online" aparece no topo da tela (F8 abre/fecha).
   - Quem vai hospedar clica em [1] Criar Sala: o codigo da sala (XXXXX-XXXXX) e
     copiado automaticamente para voce mandar para o amigo.
   - Quem vai entrar clica em [2] Entrar em Sala, cola o codigo (Ctrl+V) e aperta Enter.
   - Entrem no save (ou Novo Jogo): o cliente segue o host e o boneco do amigo entra sozinho.

3. REDE (SE ESTIVEREM EM CASAS DIFERENTES)
   O jeito mais facil e usar uma VPN de LAN como Tailscale, ZeroTier ou Radmin VPN.
   Na primeira vez que o host criar uma sala, permita LEGOStarWarsSaga.exe no Firewall do Windows.

4. SE ALGO DER ERRADO
   Feche o jogo e envie o arquivo lsw-online.log (que fica na pasta do jogo) dos dois PCs.
'@ | Set-Content -Path (Join-Path $stage "LEIA-ME.txt") -Encoding UTF8

Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip -Force
Remove-Item $stage -Recurse -Force
Get-Item $zip | Format-Table Name, Length, LastWriteTime
