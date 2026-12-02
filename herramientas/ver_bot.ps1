# Abre swarm jugado por un bot del simulador, para mirarlo (herramienta de desarrollo).
# Es una copia aparte del widget (nombre interno swarmbot): no toca tu partida guardada
# ni tu record. Elige el ataque inicial y las tarjetas solo y empieza otra partida al
# terminar. Esc o clic pausan como en el widget; clic central lo cierra.
#
# Uso:  .\herramientas\ver_bot.ps1                         (bot 4, el que mira adelante, con reaccion humana)
#       .\herramientas\ver_bot.ps1 -Bot 3 -Reaccion 44     (el que arrastra al grupo, con sus reflejos de 44 ms)
#       .\herramientas\ver_bot.ps1 -Bot 1 -Humano "lag=0"  (el jugador de antes)
#       .\herramientas\ver_bot.ps1 -Velocidad 3            (3 pasos de juego por cuadro)
#       .\herramientas\ver_bot.ps1 -Ataque 1 -Jefe 1 -Desde 8 -Build "..." -Estrategia "l_safe=30"
param([int]$Bot = 4, [string]$Humano = "lag=200,jump=150", [string]$Estrategia = "", [int]$Reaccion = 0,
      [int]$Ataque = -1, [int]$Velocidad = 1, [int]$Jefe = -1, [int]$Desde = 0, [string]$Build = "")

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
if (-not (Get-Command zig -ErrorAction SilentlyContinue)) {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'User') + ';' + $env:Path
}
$exe = Join-Path $env:TEMP "fidgets_swarm_ver.exe"
& zig cc -target x86_64-windows-gnu -O2 -std=c11 -fno-math-errno -Wall -Wno-missing-braces "-Wl,--subsystem,windows" `
    -I (Join-Path $root "common") (Join-Path $PSScriptRoot "swarm_sim.c") (Join-Path $root "common\widget.c") `
    -luser32 -lgdi32 -lwtsapi32 -o $exe
if ($LASTEXITCODE -ne 0) { throw "no compilo swarm_sim.c" }

$vars = @{ SIM_VER = "$Bot"; SIM_HUMANO = $Humano; SIM_ESTRATEGIA = $Estrategia; SIM_VER_X = "$Velocidad"
           SIM_VER_ATK = $(if ($Ataque -ge 0) { "$Ataque" } else { "" }); SWARM_BOSS = $(if ($Jefe -ge 0) { "$Jefe" } else { "" })
           SWARM_START = $(if ($Desde -gt 0) { "$Desde" } else { "" }); SWARM_BUILD = $Build }
foreach ($k in $vars.Keys) { if ($vars[$k]) { Set-Item "Env:$k" $vars[$k] } else { Remove-Item "Env:$k" -ErrorAction SilentlyContinue } }
$argList = if ($Reaccion -gt 0) { "0 0 $Reaccion" } else { "0 0 0" }
Start-Process $exe -ArgumentList $argList
foreach ($k in $vars.Keys) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
