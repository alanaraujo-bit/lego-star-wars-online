<#
.SYNOPSIS
  Confere se uma instalação do jogo é a build-alvo oficial do mod.
.EXAMPLE
  .\tools\verify-build.ps1 -GameDir "C:\Games\LEGO Star Wars"
  .\tools\verify-build.ps1 -GameDir "C:\Games\LEGO Star Wars" -Full   # compara todos os arquivos com o manifesto
#>
param(
    [Parameter(Mandatory = $true)][string]$GameDir,
    [switch]$Full
)
$ErrorActionPreference = 'Stop'
$TargetSha256 = '239F6C09B73E5764CED7469F158B621FF34C9984B5B0A850FE77248ADD259113'
$exe = Join-Path $GameDir 'LEGOStarWarsSaga.exe'
if (-not (Test-Path $exe)) { Write-Error "Executável não encontrado: $exe" }

$hash = (Get-FileHash $exe -Algorithm SHA256).Hash
if ($hash -eq $TargetSha256) {
    Write-Host "OK  LEGOStarWarsSaga.exe é a build-alvo ($hash)" -ForegroundColor Green
} else {
    Write-Host "ERRO  build diferente: $hash (esperado $TargetSha256)" -ForegroundColor Red
    exit 1
}

if ($Full) {
    $manifest = Join-Path $PSScriptRoot '..\docs\build-alvo\manifest-sha256.tsv'
    $bad = 0
    Import-Csv $manifest -Delimiter "`t" | ForEach-Object {
        $p = Join-Path $GameDir $_.relpath
        if (-not (Test-Path $p)) { Write-Host "FALTA  $($_.relpath)" -ForegroundColor Yellow; $bad++; return }
        if ((Get-FileHash $p -Algorithm SHA256).Hash -ne $_.sha256.ToUpper()) { Write-Host "DIFERE $($_.relpath)" -ForegroundColor Red; $bad++ }
    }
    if ($bad) { Write-Host "$bad arquivo(s) diferem do manifesto." -ForegroundColor Red; exit 1 }
    Write-Host "OK  todos os arquivos conferem com o manifesto." -ForegroundColor Green
}
