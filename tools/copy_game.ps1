# Makes a copy of the game for test sessions, without the player's saved games and without the mod.
param([Parameter(Mandatory)][string]$To)
$ErrorActionPreference = 'Stop'
$from = if ($env:FT_GAME) { $env:FT_GAME } else { 'C:\Program Files (x86)\Steam\steamapps\common\Full Throttle Remastered' }
if (Test-Path $To) { "refused: $To already exists"; exit 1 }
New-Item -ItemType Directory "$To\savedata" | Out-Null
foreach ($f in 'Throttle.exe', 'full.data', 'fmod.dll', 'steam_api.dll', 'gamecontrollerdb.txt', 'build.version') { Copy-Item "$from\$f" $To }
foreach ($f in 'settings.ini', 'global.gsv') { if (Test-Path "$from\savedata\$f") { Copy-Item "$from\savedata\$f" "$To\savedata" } }
# With this file the copy starts by itself, instead of asking Steam to start the installed game.
Set-Content "$To\steam_appid.txt" '228360' -Encoding ascii -NoNewline
'copied'
