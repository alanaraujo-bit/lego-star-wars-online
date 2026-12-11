# Ambiente para REA + Ghidra nesta sessão do PowerShell (dot-source: . .\tools\rea-env.ps1)
# JAVA_HOME fica restrito à sessão para não trocar o JDK 17 global da máquina (ver docs/decisoes.md, D-004).
$env:GHIDRA_INSTALL_DIR = 'C:\tools\ghidra_12.2_PUBLIC'
$env:JAVA_HOME = 'C:\tools\jdk-25.0.5.1+2'
$env:REA_ANALYSIS_PROVIDER = 'ghidra'
$env:REA_GHIDRA_STARTUP_TIMEOUT_MS = '1800000'   # importação a frio de um exe de 5 MB passa do padrão
Write-Host "REA: Ghidra=$env:GHIDRA_INSTALL_DIR  JDK=$env:JAVA_HOME  provider=$env:REA_ANALYSIS_PROVIDER"
