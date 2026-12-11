# Instala/remove a DLL do mod (proxy dinput8.dll) numa pasta do jogo. Ver D-002 e D-005.
#
#   powershell -File tools\install-mod.ps1                 instala na cópia de trabalho
#   powershell -File tools\install-mod.ps1 -Uninstall      remove
#   powershell -File tools\install-mod.ps1 -GameDir "D:\Jogos\LEGO Star Wars"
#
# Regras:
#   - Recusa a instalação original (C:\Games\LEGO Star Wars), que nunca é modificada (D-002).
#   - Confere o SHA-256 do exe da pasta (build-alvo, D-001).
#   - Só apaga/sobrescreve dinput8.dll se ela tiver a marca do mod: nunca uma dinput8.dll de terceiros.
#   - Não sobrescreve um lsw-online.ini que já exista (é a configuração do jogador).
param(
    [string]$GameDir = "C:\Games\LEGO Star Wars - work",
    [switch]$Uninstall
)
$ErrorActionPreference = "Stop"
$Original = "C:\Games\LEGO Star Wars"
$ExeHash  = "239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113"
$Marker   = [Text.Encoding]::ASCII.GetBytes("LSW-ONLINE-MOD")

$dir = (Resolve-Path $GameDir).Path.TrimEnd('\')
if ($dir -ieq $Original) { throw "Recusado: $Original é a instalação original e não pode ser modificada (D-002)." }
$exe = Join-Path $dir "LEGOStarWarsSaga.exe"
if (-not (Test-Path $exe)) { throw "LEGOStarWarsSaga.exe não encontrado em $dir" }
if ((Get-FileHash $exe -Algorithm SHA256).Hash -ne $ExeHash) { throw "O exe em $dir não é a build-alvo (SHA-256 diferente)." }
if (Get-Process LEGOStarWarsSaga -ErrorAction SilentlyContinue | Where-Object { $_.Path -ieq $exe }) {
    throw "O jogo está aberto nesta pasta; feche antes de instalar/remover."
}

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

$dst = Join-Path $dir "dinput8.dll"
if ($Uninstall) {
    if (-not (Test-Path $dst)) { "Nada a remover: não há dinput8.dll em $dir"; return }
    if (-not (Test-ModDll $dst)) { throw "$dst não é a DLL do mod (sem a marca); não apaguei." }
    Remove-Item $dst
    "Removido: $dst (lsw-online.ini e lsw-online.log ficaram)"
    return
}

$root = Split-Path -Parent $PSScriptRoot
$src = Join-Path $root "build\dinput8.dll"
if (-not (Test-Path $src)) { throw "Compile antes: powershell -File src\build.ps1" }
if ((Test-Path $dst) -and -not (Test-ModDll $dst)) { throw "$dst já existe e não é do mod; não sobrescrevi." }
Copy-Item $src $dst -Force
$ini = Join-Path $dir "lsw-online.ini"
if (-not (Test-Path $ini)) { Copy-Item (Join-Path $root "src\mod\lsw-online.ini") $ini }
"Instalado: $dst"
"Config:    $ini"
