# Puts the game folder back as it was before a test session. Used by play.ps1.
function Get-Hashes($root) {
  $h = @{}; $root = (Resolve-Path $root).Path
  Get-ChildItem $root -Recurse -File | ForEach-Object { $h[$_.FullName.Substring($root.Length + 1)] = (Get-FileHash $_.FullName).Hash }
  $h
}
# Sets the player's own copy of the mod aside. Nothing is removed before the copy is proved equal.
function Move-InstalledMod($game, $Out) {
  $to = Join-Path $Out 'installed'; New-Item -ItemType Directory -Force $to | Out-Null
  $names = @('version.dll', 'A11y' | Where-Object { Test-Path "$game\$_" })
  foreach ($n in $names) { Copy-Item "$game\$n" $to -Recurse }
  $copy = Get-Hashes $to; $was = @{}
  if (Test-Path "$game\version.dll") { $was['version.dll'] = (Get-FileHash "$game\version.dll").Hash }
  if (Test-Path "$game\A11y") { $a = Get-Hashes "$game\A11y"; foreach ($f in $a.Keys) { $was["A11y\$f"] = $a[$f] } }
  foreach ($f in $was.Keys) { if ($copy[$f] -ne $was[$f]) { throw "could not copy $f of the installed mod" } }
  Set-Content "$Out\installed_copied" 'yes'  # from here on Restore-Game may remove and put back
  foreach ($n in $names) { Remove-Item "$game\$n" -Recurse -Force -Confirm:$false }
}
# Each step stands alone: if one fails, the others are still done. The saves come first.
function Restore-Game($game, $items, $before, $Out) {
  $save = Join-Path $game 'savedata'
  function Step($what, [scriptblock]$do) {
    for ($try = 1; $true; $try++) {
      try { & $do; return } catch { if ($try -eq 3) { "could not ${what}: $($_.Exception.Message)"; return }; Start-Sleep -Milliseconds 500 }
    }
  }
  Start-Sleep -Milliseconds 500
  $old = Get-Hashes $before; $now = Get-Hashes $save
  foreach ($f in $now.Keys) { if (-not $old.ContainsKey($f)) {
      Step "move $f away" { $to = Join-Path "$Out\savedata_new" $f; New-Item -ItemType Directory -Force (Split-Path $to) -ErrorAction Stop | Out-Null; Move-Item (Join-Path $save $f) $to -ErrorAction Stop } } }
  foreach ($f in $old.Keys) { if ($now[$f] -ne $old[$f]) { Step "restore $f" { Copy-Item (Join-Path $before $f) (Join-Path $save $f) -Force -ErrorAction Stop } } }
  try {
    $now = Get-Hashes $save
    $diff = @($old.Keys | Where-Object { $now[$_] -ne $old[$_] }) + @($now.Keys | Where-Object { -not $old.ContainsKey($_) })
    if ($diff.Count) { "savedata restored: NO, differs: $($diff -join ', '). The backup is in $before" } else { 'savedata restored: yes' }
  } catch { "savedata restored: NOT KNOWN, $($_.Exception.Message). The backup is in $before" }
  if (Test-Path "$game\A11y") { Step 'copy the log' { Copy-Item "$game\A11y" $Out -Recurse -Force -ErrorAction Stop } }
  $mine = Join-Path $Out 'installed'
  if ((Test-Path $mine) -and -not (Test-Path "$Out\installed_copied")) { 'installed mod: never moved'; return }
  # Only what the session put there: the player's own copy, if any, is in $mine.
  $ours = @($items | ForEach-Object { $_.Name }) + 'A11y' | Select-Object -Unique
  foreach ($n in $ours) { if (Test-Path "$game\$n") { Step "remove $n" { Remove-Item "$game\$n" -Recurse -Force -Confirm:$false -ErrorAction Stop } } }
  $left = @($ours | Where-Object { Test-Path "$game\$_" })
  if ($left.Count) { "STILL IN THE GAME FOLDER: $($left -join ', ')" }
  if (Test-Path $mine) {
    if (-not $left.Count) { foreach ($i in Get-ChildItem $mine) { Step "put $($i.Name) back" { Copy-Item $i.FullName $game -Recurse -Force -ErrorAction Stop } } }
    try {
      $was = Get-Hashes $mine
      $bad = @($was.Keys | Where-Object { -not (Test-Path "$game\$_") -or (Get-FileHash "$game\$_").Hash -ne $was[$_] })
      if ($bad.Count) { "installed mod restored: NO, differs: $($bad -join ', '). The backup is in $mine" } else { 'installed mod restored: yes' }
    } catch { "installed mod restored: NOT KNOWN, $($_.Exception.Message). The backup is in $mine" }
  }
}
