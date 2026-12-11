# Monta uma pasta de jogo SEPARADA com a tradução pt-BR (D-013), sem tocar na instalação original nem na cópia de
# trabalho: os arquivos grandes do jogo viram hardlinks (não ocupam espaço), o exe e o mod ficam ao lado, e a pasta
# ptbr\ recebe os arquivos gerados por tools/lswtrans.py e tools/lswfont.py.
#
#   powershell -File tools\install-ptbr.ps1                      (cria/atualiza C:\Games\LEGO Star Wars - ptbr)
#   powershell -File tools\install-ptbr.ps1 -Remove              (apaga essa pasta; os hardlinks não afetam a origem)
#
# Regras:
#   - a origem é a cópia de trabalho (D-002); a instalação original é recusada como origem e como destino;
#   - o exe precisa ser a build-alvo (SHA-256, D-001);
#   - se o jogo estiver aberto na pasta destino, recusa (feche antes).
param(
    [string]$Dest = "C:\Games\LEGO Star Wars - ptbr",
    [string]$Source = "C:\Games\LEGO Star Wars - work",
    [string]$Work = "C:\Games\_lsw_ptbr_work",
    [switch]$Remove
)
$ErrorActionPreference = "Stop"
$Original = "C:\Games\LEGO Star Wars"
$ExeHash = "239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113"
$root = Split-Path -Parent $PSScriptRoot

foreach ($p in @($Dest, $Source)) {
    if ((Resolve-Path -LiteralPath $p -ErrorAction SilentlyContinue) -and ((Resolve-Path -LiteralPath $p).Path.TrimEnd('\') -ieq $Original)) {
        throw "Recusado: $Original é a instalação original e não pode ser origem nem destino (D-002)."
    }
}
if ($Dest.TrimEnd('\') -ieq $Original -or $Dest.TrimEnd('\') -ieq $Source.TrimEnd('\')) { throw "Destino inválido: $Dest" }
$exeDest = Join-Path $Dest "LEGOStarWarsSaga.exe"
if (Get-Process LEGOStarWarsSaga -ErrorAction SilentlyContinue | Where-Object { $_.Path -ieq $exeDest }) {
    throw "O jogo está aberto em $Dest; feche antes."
}
if ($Remove) {
    if (Test-Path $Dest) { Remove-Item -LiteralPath $Dest -Recurse -Force; "Removido: $Dest" } else { "Nada a remover." }
    return
}

$exeSrc = Join-Path $Source "LEGOStarWarsSaga.exe"
if (-not (Test-Path $exeSrc)) { throw "Não achei $exeSrc" }
if ((Get-FileHash $exeSrc -Algorithm SHA256).Hash -ne $ExeHash) { throw "O exe de $Source não é a build-alvo (SHA-256)." }

New-Item -ItemType Directory -Force $Dest | Out-Null
$skip = @("dinput8.dll", "lsw-online.ini", "lsw-online.log", "unins000.dat", "unins000.exe", "unins000.msg", "unins000.ini")
$n = 0
Get-ChildItem -LiteralPath $Source -Recurse -File | ForEach-Object {
    $rel = $_.FullName.Substring($Source.TrimEnd('\').Length + 1)
    if (($rel -notmatch '\\') -and ($skip -contains $_.Name)) { return }
    if ($rel -like 'ptbr\*') { return }
    $to = Join-Path $Dest $rel
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    if (-not (Test-Path -LiteralPath $to)) {
        try { New-Item -ItemType HardLink -Path $to -Target $_.FullName | Out-Null }
        catch { Copy-Item -LiteralPath $_.FullName -Destination $to }
        $n++
    }
}
"Arquivos novos em ${Dest}: $n (hardlinks)"

# mod e configuração (cópias próprias)
$dll = Join-Path $root "build\dinput8.dll"
if (-not (Test-Path $dll)) { throw "Compile antes: powershell -File src\build.ps1" }
Copy-Item $dll (Join-Path $Dest "dinput8.dll") -Force
$ini = Join-Path $Dest "lsw-online.ini"
if (-not (Test-Path $ini)) { Copy-Item (Join-Path $root "src\mod\lsw-online.ini") $ini }

# tradução
$dist = Join-Path $Work "dist\ptbr"
if (-not (Test-Path $dist)) { throw "Gere a tradução antes (tools\lswtrans.py build/cbuild e tools\lswfont.py build)." }
$pt = Join-Path $Dest "ptbr"
if (Test-Path $pt) { Remove-Item -LiteralPath $pt -Recurse -Force }
Copy-Item -LiteralPath $dist -Destination $pt -Recurse
Get-ChildItem -LiteralPath $pt -Recurse -File | ForEach-Object { "  ptbr\" + $_.FullName.Substring($pt.Length + 1) + "  ($($_.Length) bytes)" }
"Pronto: $Dest"
