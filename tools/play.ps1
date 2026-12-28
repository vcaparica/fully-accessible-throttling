# One test session: installs the mod, starts the game, sends keys, closes it, puts everything back.
# With -Scene, it presses Enter through the menu until the scene starts; times count from then on.
# "seconds:MOVE:x:y" puts the mouse at a place given in 640 by 360 units of the screen.
# -Rider, for bike fights: Ben takes no damage, and the rider with this number (0 to 8) turns up. -Extra: 1 gives Ben every weapon, 2 leaves the opponent almost beaten, 4 goes straight to a fight, 8 Ben can be hurt, 16 keeps Ben on the road; add them up.
# -Swap sets an installed mod aside for the session and puts it back afterwards.
# -Order gives the game orders, "seconds:action:object:second", comma separated, counted from the first room.
# -Place puts cars of the derby somewhere, "seconds:car:x:y:heading", comma separated; the orange car, 6, is stalled as well.
# With FT_COPY set to a copy of the game made by copy_game.ps1, the session runs there and the player's own folder is only read.
# -From is a folder with the savedata of an earlier session, to go on from there; only in a copy.
# A file named stop.txt in the output folder ends the session early.
# Keys: "seconds:KEY[:hold ms]", comma separated. KEY is a name below, a letter, or CLICK / RCLICK.
param([Parameter(Mandatory)][string]$Dll, [int]$Scene = 0, [string]$Goto = '', [string]$Place = '', [string]$Keys = '', [string]$Order = '', [int]$Rider = -1, [string]$Extra = '', [int]$Fail = 0, [int]$Secs = 30, [switch]$Swap, [string]$From = '', [Parameter(Mandatory)][string]$Out)
$ErrorActionPreference = 'Stop'
$real = if ($env:FT_GAME) { $env:FT_GAME } else { 'C:\Program Files (x86)\Steam\steamapps\common\Full Throttle Remastered' }
$game = if ($env:FT_COPY) { $env:FT_COPY } else { $real }
if ($env:FT_COPY -and ((Resolve-Path $game).Path -eq (Resolve-Path $real).Path -or -not (Test-Path "$game\steam_appid.txt"))) { 'refused: FT_COPY is not a copy made by copy_game.ps1'; exit 1 }
$save = Join-Path $game 'savedata'
$src = Split-Path (Resolve-Path $Dll)
if (Get-Process Throttle -ErrorAction SilentlyContinue) { 'refused: the game is already running'; exit 1 }
$items = @(Get-ChildItem $src | Where-Object { $_.PSIsContainer -or $_.Extension -in '.dll', '.ini', '.txt' })
if (-not $Swap) { foreach ($i in $items) { if (Test-Path (Join-Path $game $i.Name)) { "refused: $($i.Name) is already in the game folder"; exit 1 } } }
if (-not $Swap -and (Test-Path (Join-Path $game 'A11y'))) { 'refused: A11y is already in the game folder'; exit 1 }
if (Get-ChildItem $save -Filter 'savegame.*') { 'refused: savedata holds a saved game, and Steam Cloud could replace it with a test one'; exit 1 }
if (Test-Path $Out) { "refused: $Out already exists"; exit 1 }
$before = Join-Path $Out 'savedata_before'
New-Item -ItemType Directory $Out | Out-Null
Copy-Item $save $before -Recurse
# Test autosaves leave while the game still runs, so that Steam Cloud does not keep them.
function Move-TestSaves {
  foreach ($f in @(Get-ChildItem $save -Filter 'savegame.*')) {
    $to = "$Out\savedata_new"; New-Item -ItemType Directory -Force $to | Out-Null
    try { Move-Item $f.FullName (Join-Path $to ("{0:HHmmss}_{1}" -f (Get-Date), $f.Name)) -ErrorAction Stop } catch { "could not move $($f.Name) yet" }
  }
}
. (Join-Path $PSScriptRoot 'restore.ps1')
# In a copy, nothing can write to the player's own saves while the session lasts: they are held open for reading.
$held = @(); $own = $null
if ($env:FT_COPY) {
  $own = Get-Hashes "$real\savedata"
  $held = @(Get-ChildItem "$real\savedata" -File | ForEach-Object { [IO.File]::Open($_.FullName, 'Open', 'Read', 'Read') })
}
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Kb {
  [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern void keybd_event(byte v, byte s, uint f, IntPtr e);
  [DllImport("user32.dll")] static extern uint MapVirtualKey(uint c, uint t);
  [DllImport("user32.dll")] static extern void mouse_event(uint f, int x, int y, uint d, IntPtr e);
  public static uint Front() { uint p; GetWindowThreadProcessId(GetForegroundWindow(), out p); return p; }
  public static void Key(byte v, bool down) { uint e = (v >= 0x21 && v <= 0x2E) ? 1u : 0u; keybd_event(v, (byte)MapVirtualKey(v, 0), e | (down ? 0u : 2u), IntPtr.Zero); }
  [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
  [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool on);
  [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int how);
  // Windows lets only the thread that has the input hand it over.
  public static void ToFront(IntPtr h) {
    uint p, front = GetWindowThreadProcessId(GetForegroundWindow(), out p), me = GetCurrentThreadId();
    Key(18, true); Key(18, false);  // Windows lets a window come forward after a key
    AttachThreadInput(me, front, true); ShowWindow(h, 9); SetForegroundWindow(h); AttachThreadInput(me, front, false);
  }
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] static extern int GetSystemMetrics(int n);
  public static void Move(int x, int y) { SetCursorPos(x * GetSystemMetrics(0) / 640, y * GetSystemMetrics(1) / 360); mouse_event(1u, 1, 0, 0, IntPtr.Zero); }
  [DllImport("user32.dll")] static extern short GetAsyncKeyState(int v);
  // Another program (a screen reader, for one) can swallow a key; true if Windows really has it down.
  public static bool Press(byte v) { for (int i = 0; i < 8; i++) { Key(v, true); System.Threading.Thread.Sleep(30); if (GetAsyncKeyState(v) < 0) return true; Key(v, false); System.Threading.Thread.Sleep(20); } return false; }
  public static void Btn(bool right, bool down) { mouse_event(right ? (down ? 8u : 16u) : (down ? 2u : 4u), 0, 0, 0, IntPtr.Zero); }
}
'@
$vk = @{ PGUP = 33; PGDN = 34; ENTER = 13; ESC = 27; SPACE = 32; TAB = 9; LEFT = 37; UP = 38; RIGHT = 39; DOWN = 40; F1 = 112; F2 = 113; F3 = 114; F4 = 115; E = 69; T = 84; K = 75; P = 80; W = 87; I = 73; D = 68; PERIOD = 190; SHIFT = 16; CTRL = 17; ALT = 18; HOME = 36; END = 35; INS = 45; DEL = 46; BACK = 8; NUM0 = 96; NUM5 = 101 }
function Send([string]$name, [bool]$down) {
  if ($name -like 'MOVE *') { $m = $name -split ' '; [Kb]::Move([int]$m[1], [int]$m[2]); return }
  if ($name -eq 'CLICK') { [Kb]::Btn($false, $down) } elseif ($name -eq 'RCLICK') { [Kb]::Btn($true, $down) }
  else {
    $v = if ($vk.ContainsKey($name)) { $vk[$name] } else { [byte][char]$name.ToUpper()[0] }
    if (-not $down) { [Kb]::Key($v, $false) } elseif (-not [Kb]::Press($v)) { "key $name was swallowed by another program" }
  }
}
$events = @()
foreach ($k in ($Keys -split ',' | Where-Object { $_ })) {
  $a = $k -split ':'; $t = [double]$a[0]
  if ($a[1] -eq 'MOVE') { $events += [pscustomobject]@{ T = $t; K = "MOVE $($a[2]) $($a[3])"; D = $true }; continue }
  $hold = if ($a.Count -gt 2) { [int]$a[2] } else { 80 }
  $events += [pscustomobject]@{ T = $t; K = $a[1]; D = $true }; $events += [pscustomobject]@{ T = $t + $hold / 1000; K = $a[1]; D = $false }
}
$events = $events | Sort-Object T
if ($From -and -not $env:FT_COPY) { 'refused: -From is only for a copy'; exit 1 }
try {
  if ($From) { Copy-Item "$From\*" $save -Recurse -Force }
  if ($Swap) { Move-InstalledMod $game $Out }
  $items | Copy-Item -Destination $game -Recurse
  if ($Scene) { New-Item -ItemType Directory -Force "$game\A11y" | Out-Null; Set-Content "$game\A11y\scene.txt" $Scene -Encoding ascii }
  if ($Place) { Set-Content "$game\A11y\place.txt" (($Place -split ',') -replace ':', ' ') -Encoding ascii }
  if ($Extra) { Set-Content "$game\A11y\extra.txt" $Extra -Encoding ascii }
  if ($Rider -ge 0) { Set-Content "$game\A11y\rider.txt" $Rider -Encoding ascii }
  if ($Fail) { Set-Content "$game\A11y\fail.txt" $Fail -Encoding ascii }
  if ($Goto) { Set-Content "$game\A11y\goto.txt" $Goto -Encoding ascii }
  if ($Order) { Set-Content "$game\A11y\order.txt" (($Order -split ',') -replace ':', ' ') -Encoding ascii }
  if ($env:FT_COPY) { Start-Process "$game\Throttle.exe" -WorkingDirectory $game } else { Start-Process 'steam://rungameid/228360' }
  $sw = [Diagnostics.Stopwatch]::StartNew(); $pr = $null
  while (-not $pr -and $sw.Elapsed.TotalSeconds -lt 90) { Start-Sleep -Milliseconds 200; $pr = Get-Process Throttle -ErrorAction SilentlyContinue }
  if (-not $pr) { throw 'the game did not start' }
  if (-not $From) { Move-TestSaves }
  $sw.Restart(); $skipped = 0
  if ($Scene) {
    $log = "$game\A11y\a11y.log"; $next = 6.0
    while (-not ((Test-Path $log) -and (Select-String $log -Pattern ' room [1-9]' -Quiet))) {
      if ($sw.Elapsed.TotalSeconds -gt 35) { throw 'the scene did not start' }
      if ($sw.Elapsed.TotalSeconds -gt 4 -and $sw.Elapsed.TotalSeconds -lt 25 -and [Kb]::Front() -ne $pr.Id) { $pr.Refresh(); if ($pr.MainWindowHandle -ne 0) { [Kb]::ToFront($pr.MainWindowHandle) }; Start-Sleep -Milliseconds 400 }
      if ($sw.Elapsed.TotalSeconds -gt $next -and [Kb]::Front() -eq $pr.Id) { Send 'ENTER' $true; Start-Sleep -Milliseconds 80; Send 'ENTER' $false; $next = $sw.Elapsed.TotalSeconds + 1.5 }
      Start-Sleep -Milliseconds 100
    }
    "scene started after $([int]$sw.Elapsed.TotalSeconds) seconds"; $sw.Restart()
  }
  # Once only: after that, a player who leaves the game is left alone, and the keys are not sent.
  if (-not $Scene -and $events) {
    while ($sw.Elapsed.TotalSeconds -lt 12 -and [Kb]::Front() -ne $pr.Id) { $pr.Refresh(); if ($sw.Elapsed.TotalSeconds -gt 4 -and $pr.MainWindowHandle -ne 0) { [Kb]::ToFront($pr.MainWindowHandle) }; Start-Sleep -Milliseconds 500 }
    "in front: $([Kb]::Front() -eq $pr.Id)"
  }
  foreach ($e in $events) {
    $w = $e.T - $sw.Elapsed.TotalSeconds; if ($w -gt 0) { Start-Sleep -Milliseconds ($w * 1000) }
    if ($e.D -and [Kb]::Front() -ne $pr.Id) { $skipped++; continue }
    Send $e.K $e.D
  }
  if ($skipped) { "$skipped keys not sent: game not in front" }
  while ($sw.Elapsed.TotalSeconds -lt $Secs -and -not $pr.HasExited -and -not (Test-Path "$Out\stop.txt")) { Start-Sleep -Milliseconds 200 }
  if ($pr.HasExited) { 'the game had already exited' }
} finally {
  # Whatever happens while closing the game, the player's files are put back.
  try {
    $pr = Get-Process Throttle -ErrorAction SilentlyContinue
    if ($pr) {
      try { Move-TestSaves } catch { "$_" }
      try { [void]$pr.CloseMainWindow() } catch { "$_" }
      # Asked by name: a process that is just closing refuses to be waited for.
      function Wait-Closed($seconds) { for ($i = 0; $i -lt $seconds * 5; $i++) { if (-not (Get-Process Throttle -ErrorAction SilentlyContinue)) { return $true }; Start-Sleep -Milliseconds 200 }; $false }
      if (Wait-Closed 6) { 'game closed normally' } else { Stop-Process -Id $pr.Id -Force -ErrorAction SilentlyContinue; [void](Wait-Closed 5); 'game closed by force' }
    }
  } catch { "while closing the game: $_" }
  Restore-Game $game $items $before $Out
  if ($env:FT_COPY) {
    foreach ($h in $held) { $h.Close() }
    $now = Get-Hashes "$real\savedata"
    $diff = @($own.Keys | Where-Object { $now[$_] -ne $own[$_] }) + @($now.Keys | Where-Object { -not $own.ContainsKey($_) })
    if ($diff.Count) { "PLAYER'S OWN SAVES CHANGED: $($diff -join ', ')" } else { "player's own saves unchanged: yes" }
  }
}
