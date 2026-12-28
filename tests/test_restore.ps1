# The saves must come back even when a file of the mod cannot be removed. Uses an invented game folder.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\tools\restore.ps1')
$t = Join-Path ([IO.Path]::GetTempPath()) ('fta_restore_' + [guid]::NewGuid()); $game = "$t\game"; $out = "$t\out"
New-Item -ItemType Directory "$game\savedata", "$game\A11y", $out | Out-Null
Set-Content "$game\savedata\settings.ini" 'player'; Copy-Item "$game\savedata" "$out\before" -Recurse
Set-Content "$game\savedata\settings.ini" 'test'; Set-Content "$game\savedata\savegame.000" 'test'; Set-Content "$game\version.dll" 'mod'; Set-Content "$game\A11y\scene.txt" '551'
$items = @(Get-Item "$game\version.dll")
$lock = [IO.File]::Open("$game\version.dll", 'Open', 'Read', 'None')
try { $said = @(Restore-Game $game $items "$out\before" $out) } catch { $said = @("stopped: $_") } finally { $lock.Close() }
$bad = 0
function Check($what, $ok) { if (-not $ok) { "FAILED: $what"; $script:bad++ } }
Check 'the settings are back' ((Get-Content "$game\savedata\settings.ini") -eq 'player')
Check 'the test save is gone' (-not (Test-Path "$game\savedata\savegame.000"))
Check 'the test save is kept aside' (Test-Path "$out\savedata_new\savegame.000")
Check 'A11y is gone' (-not (Test-Path "$game\A11y"))
Check 'it says the saves are back' ($said -contains 'savedata restored: yes')
Check 'it names what is left' (($said -join ' ') -match 'STILL IN THE GAME FOLDER: version.dll')
# The mod the player had installed comes back, unless a file is held; then the backup is named.
function Try-Swap($held) {
  $g = "$t\swap$held"; $o = "$g\out"
  New-Item -ItemType Directory "$g\savedata", "$g\A11y\text", "$o" | Out-Null
  Set-Content "$g\savedata\settings.ini" 'player'; Copy-Item "$g\savedata" "$o\before" -Recurse
  Set-Content "$g\version.dll" 'installed'; Set-Content "$g\A11y\config.ini" 'mine'; Set-Content "$g\A11y\text\en.txt" 'old words'
  Move-InstalledMod $g $o
  Check 'the installed mod is out of the way' (-not (Test-Path "$g\version.dll") -and -not (Test-Path "$g\A11y"))
  Set-Content "$g\version.dll" 'test'; New-Item -ItemType Directory "$g\A11y" | Out-Null; Set-Content "$g\A11y\a11y.log" 'test'
  $lock = if ($held) { [IO.File]::Open("$g\version.dll", 'Open', 'Read', 'None') }
  try { $script:said = @(Restore-Game $g @(Get-Item "$g\version.dll") "$o\before" $o) } catch { $script:said = @("stopped: $_") } finally { if ($lock) { $lock.Close() } }
  $g
}
$g = Try-Swap 0
Check 'the installed dll is back' ((Get-Content "$g\version.dll") -eq 'installed')
Check 'the installed config is back' ((Get-Content "$g\A11y\config.ini" -ErrorAction SilentlyContinue) -eq 'mine')
Check 'the installed words are back' ((Get-Content "$g\A11y\text\en.txt" -ErrorAction SilentlyContinue) -eq 'old words')
Check 'the test log did not stay' (-not (Test-Path "$g\A11y\a11y.log"))
Check 'the test log was kept' (Test-Path "$g\out\A11y\a11y.log")
Check 'it says the mod is back' ($said -contains 'installed mod restored: yes')
$g = Try-Swap 1
Check 'it says the mod is not back, and where it is' (($said -join ' ') -match ('installed mod restored: NO.*' + [regex]::Escape("$g\out\installed")))
Check 'the backup is still there' ((Get-Content "$g\out\installed\version.dll" -ErrorAction SilentlyContinue) -eq 'installed')
# If the installed mod could not be copied, it was never moved, so nothing of it may be removed.
$g = "$t\nocopy"; $o = "$g\out"
New-Item -ItemType Directory "$g\savedata", "$g\A11y", $o | Out-Null
Set-Content "$g\savedata\settings.ini" 'player'; Copy-Item "$g\savedata" "$o\before" -Recurse
Set-Content "$g\version.dll" 'installed'; Set-Content "$g\A11y\config.ini" 'mine'
$lock = [IO.File]::Open("$g\A11y\config.ini", 'Open', 'Read', 'None')
try { Move-InstalledMod $g $o; $threw = $false } catch { $threw = $true } finally { $lock.Close() }
$said = @(Restore-Game $g @(Get-Item "$g\version.dll") "$o\before" $o)
Check 'a failed copy stops the session' $threw
Check 'after a failed copy the dll is still there' ((Get-Content "$g\version.dll" -ErrorAction SilentlyContinue) -eq 'installed')
Check 'after a failed copy the config is still there' ((Get-Content "$g\A11y\config.ini" -ErrorAction SilentlyContinue) -eq 'mine')
Check 'it says the mod was never moved' ($said -contains 'installed mod: never moved')
Remove-Item $t -Recurse -Force -Confirm:$false
if ($bad) { exit 1 } else { 'restore: all passed' }
