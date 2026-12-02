# Simula partidas de swarm con un bot, sin ventana, y resume cuanto duran por ataque
# inicial (percentiles) y cuando llegan los hitos de nivel. Sirve para ajustar la
# curva de dificultad (ver ideas/swarm.md). Usa la misma logica que el widget:
# compila herramientas\swarm_sim.c, que incluye widgets\swarm\swarm.c.
#
# Uso:  .\herramientas\simular.ps1            (100 partidas por ataque inicial)
#       .\herramientas\simular.ps1 400 7      (400 por ataque, semilla 7)
#       .\herramientas\simular.ps1 100 0 200  (el bot decide cada 200 ms; sin esto, ~175 ms: calibrado con partidas reales)
#       .\herramientas\simular.ps1 -Desde 10  (empieza en el min 10, como SWARM_START)
#       .\herramientas\simular.ps1 -Bots 3    (solo el bot que arrastra al grupo; 1 = jugador, 2 = solo huye, 4 = mira adelante, 0 = todos)
#       .\herramientas\simular.ps1 -SinEsquivar  (los bots no esquivan los avisos del jefe: la linea y el circulo)
#       .\herramientas\simular.ps1 -Jefe 1  (todos los jefes de un tipo: 0 embestidor, 1 saltador; sin esto, la bolsa)
#       .\herramientas\simular.ps1 -Build "shot4,wave4,rate3,health3,-speed"  (los bots eligen primero esas
#                                  tarjetas; con "-", una que no sale nunca; con -Desde, empiezan con esa build)
#       .\herramientas\simular.ps1 -Humano "lag=200,miss=10"  (limites de una persona: period, lag, charge,
#                                  jump, miss, err, jitter, sat, lapse, lapse_s; ver HU en swarm_sim.c)
#       .\herramientas\simular.ps1 -Estrategia "kite_scare=50"  (forma de jugar: ver ST en swarm_sim.c)
param([int]$Partidas = 100, [int]$Semilla = 0, [int]$Reaccion = 0, [int]$Desde = 0, [int]$Bots = 0, [switch]$SinEsquivar, [int]$Jefe = -1, [string]$Build = "",
      [string]$Humano = "", [string]$Estrategia = "")

$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
if (-not (Get-Command zig -ErrorAction SilentlyContinue)) {
    $env:Path = [Environment]::GetEnvironmentVariable('Path', 'User') + ';' + $env:Path
}
$exe = Join-Path $env:TEMP "fidgets_swarm_sim.exe"
& zig cc -target x86_64-windows-gnu -O2 -std=c11 -fno-math-errno -Wall -Wno-missing-braces `
    -I (Join-Path $root "common") (Join-Path $PSScriptRoot "swarm_sim.c") (Join-Path $root "common\widget.c") `
    -luser32 -lgdi32 -lwtsapi32 -o $exe
if ($LASTEXITCODE -ne 0) { throw "no compilo swarm_sim.c" }
if ($Jefe -ge 0) { $env:SWARM_BOSS = "$Jefe" } else { Remove-Item Env:SWARM_BOSS -ErrorAction SilentlyContinue }
if ($Build) { $env:SWARM_BUILD = $Build } else { Remove-Item Env:SWARM_BUILD -ErrorAction SilentlyContinue }
if ($Humano) { $env:SIM_HUMANO = $Humano } else { Remove-Item Env:SIM_HUMANO -ErrorAction SilentlyContinue }
if ($Estrategia) { $env:SIM_ESTRATEGIA = $Estrategia } else { Remove-Item Env:SIM_ESTRATEGIA -ErrorAction SilentlyContinue }
& $exe $Partidas $Semilla $Reaccion $Desde $Bots ([int](-not $SinEsquivar))
Remove-Item Env:SWARM_BOSS, Env:SWARM_BUILD, Env:SIM_HUMANO, Env:SIM_ESTRATEGIA -ErrorAction SilentlyContinue
