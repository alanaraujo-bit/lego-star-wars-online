# Compila a DLL do mod (proxy dinput8.dll, Win32/x86) com o zig cc (clang + mingw-w64). Ver D-007.
# Uso:  powershell -File src\build.ps1   [-Zig caminho\zig.exe]
param([string]$Zig = "C:\tools\zig\zig-x86_64-windows-0.17.1\zig.exe")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root "build"
New-Item -ItemType Directory -Force $out | Out-Null
$src = Join-Path $PSScriptRoot "mod"
$files = "main.c", "log.c", "config.c", "game.c", "d3d9hook.c", "net.c", "sync.c", "puppet.c", "actor.c", "text.c", "dinput8.def" | ForEach-Object { Join-Path $src $_ }
& $Zig cc -target x86-windows-gnu -shared -O2 -s -Wall -Wextra -Wno-unused-parameter `
    -o (Join-Path $out "dinput8.dll") @files -lgdi32 -luser32 -lws2_32 -lbcrypt
if ($LASTEXITCODE -ne 0) { throw "falha na compilação ($LASTEXITCODE)" }
Copy-Item (Join-Path $src "lsw-online.ini") $out -Force
Get-Item (Join-Path $out "dinput8.dll") | Select-Object Name, Length, LastWriteTime
