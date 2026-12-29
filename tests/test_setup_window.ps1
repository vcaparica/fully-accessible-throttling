# Presses the installer's buttons in a made-up game folder and checks what a screen reader gets to read.
#   powershell -File tests\test_setup_window.ps1 -Setup dist\FullyAccessibleThrottling-0.1-Setup.exe -Package dist\FullyAccessibleThrottling
# Small windows open and close by themselves for some seconds. Nothing outside the temporary folder is touched:
# the installer is always started with /dir.
param([Parameter(Mandatory)][string]$Setup, [Parameter(Mandatory)][string]$Package, [string]$Game)
$number = (Get-Content (Join-Path (Split-Path $PSScriptRoot) 'version.txt') -TotalCount 1).Trim()
$ErrorActionPreference = 'Stop'
$Setup = (Resolve-Path $Setup).Path; $Package = (Resolve-Path $Package).Path
# The window is read through MSAA, as NVDA reads standard buttons and fields.
Add-Type -ReferencedAssemblies Accessibility @'
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices; using Accessibility;
public static class Win {
  [DllImport("oleacc.dll")] static extern int AccessibleObjectFromWindow(IntPtr w, uint id, ref Guid iid, [MarshalAs(UnmanagedType.Interface)] out object o);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr w, uint m, IntPtr a, StringBuilder b);
  // role, name, access key, state and value of a control, as a screen reader gets them
  public static string[] Told(IntPtr w) {
    Guid iid = new Guid("618736E0-3C3D-11CF-810C-00AA00389B71"); object o;
    if (AccessibleObjectFromWindow(w, 0xFFFFFFFC, ref iid, out o) != 0) return new string[] { "", "", "", "0", "" };
    var a = (IAccessible)o; string key = "", value = "";
    try { key = a.get_accKeyboardShortcut(0); } catch {}
    try { value = a.get_accValue(0); } catch {}
    return new string[] { Convert.ToString(a.get_accRole(0)), a.get_accName(0), key, Convert.ToString(a.get_accState(0)), value };
  }
  // The text of a field in another program: only the message gets it, not GetDlgItemText.
  public static string Field(IntPtr w, int id) { var s = new StringBuilder(4096); SendMessage(GetDlgItem(w, id), 0xD, (IntPtr)4096, s); return s.ToString(); }
  public delegate bool Each(IntPtr w, IntPtr p);
  [DllImport("user32.dll")] public static extern bool EnumWindows(Each f, IntPtr p);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr w, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassName(IntPtr w, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr w, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern uint GetDlgItemText(IntPtr w, int id, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr w, int id);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr w);
  [DllImport("user32.dll")] public static extern IntPtr GetNextDlgTabItem(IntPtr dialog, IntPtr from, bool back);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr w);
  public static List<IntPtr> Dialogs(uint pid) {
    var found = new List<IntPtr>();
    EnumWindows((w, p) => {
      uint owner; GetWindowThreadProcessId(w, out owner);
      var name = new StringBuilder(64); GetClassName(w, name, 64);
      if (owner == pid && IsWindowVisible(w) && name.ToString() == "#32770") found.Add(w);
      return true;
    }, IntPtr.Zero);
    return found;
  }
  public static string Text(IntPtr w, int id) { var s = new StringBuilder(4096); GetDlgItemText(w, id, s, 4096); return s.ToString(); }
  public static string Title(IntPtr w) { var s = new StringBuilder(512); GetWindowText(w, s, 512); return s.ToString(); }
}
'@
$failed = 0
function Check([bool]$ok, [string]$what) { if ($ok) { Write-Host "ok    $what" } else { Write-Host "WRONG $what"; $script:failed++ } }
$WM_COMMAND = 0x111; $WM_KEYDOWN = 0x100
$ids = @{ status = 103; install = 104; uninstall = 105; updates = 106; close = 2 }

function Wait-For([scriptblock]$test, [int]$seconds = 15) {
  $end = (Get-Date).AddSeconds($seconds)
  while ((Get-Date) -lt $end) { $r = & $test; if ($r) { return $r }; Start-Sleep -Milliseconds 100 }
  return $null
}
# The message box that is open over the main window. It is answered with the button whose number is given.
function Answer-Box([int]$button, [string]$expect) {
  $box = Wait-For { [Win]::Dialogs($proc.Id) | Where-Object { $_ -ne $main -and [Win]::Text($_, 0xFFFF) } | Select-Object -First 1 }
  if (-not $box) { Check $false "a message was expected: $expect"; return }
  $text = [Win]::Text($box, 0xFFFF)
  if ($env:FAT_DEBUG) { Write-Host ("      {0:HH:mm:ss.fff} box {1} of {2}: {3}" -f (Get-Date), $box, (([Win]::Dialogs($proc.Id) | ForEach-Object { "$_" }) -join ','), $text.Substring(0, [Math]::Min(30, $text.Length))) }
  Check ($text -like "*$expect*") "message: $expect"
  if ($text -notlike "*$expect*") { Write-Host "      it said: $text" }
  # The button of a message with OK alone has the number 2, not 1.
  if ($button -eq 1 -and [Win]::GetDlgItem($box, 1) -eq [IntPtr]::Zero) { $button = 2 }
  [void][Win]::PostMessage($box, $WM_COMMAND, [IntPtr]$button, [IntPtr]::Zero)
  # Gone, or its number already given to the next message.
  [void](Wait-For { -not ([Win]::Dialogs($proc.Id) -contains $box) -or [Win]::Text($box, 0xFFFF) -ne $text })
}
# True once the main window takes keys again: the last message is closed and its work is done.
function Settle { [void](Wait-For { [Win]::IsWindowEnabled($main) -and @([Win]::Dialogs($proc.Id)).Count -eq 1 }); Start-Sleep -Milliseconds 200 }
function Press([string]$name) { [void][Win]::PostMessage($main, $WM_COMMAND, [IntPtr]$ids[$name], [IntPtr]::Zero) }
function Files([string]$root) { Get-ChildItem $root -Recurse -File | ForEach-Object { $_.FullName.Substring($root.Length + 1) } | Sort-Object }

$made = -not $Game
if ($made) {
  $Game = Join-Path ([IO.Path]::GetTempPath()) ('fat_window_' + [guid]::NewGuid())
  New-Item -ItemType Directory "$Game\savedata" | Out-Null
  Set-Content "$Game\Throttle.exe" 'the game' -NoNewline; Set-Content "$Game\build.version" 'Throttle-1.1.891868' -NoNewline
  Set-Content "$Game\savedata\slot0" 'a save' -NoNewline
}
$before = Files $Game
$hashes = @{}; foreach ($f in $before) { $hashes[$f] = (Get-FileHash "$Game\$f").Hash }
$proc = Start-Process $Setup -ArgumentList '/dir', "`"$Game`"", '/lang', 'en' -PassThru
try {
  $main = Wait-For { [Win]::Dialogs($proc.Id) | Select-Object -First 1 }
  if (-not $main) { throw 'the installer did not open a window' }

  # What a screen reader is told.
  Check ([Win]::Title($main) -eq "Fully Accessible Throttling $number Setup") "window title: $([Win]::Title($main))"
  $told = @{}; foreach ($id in 103, 104, 105, 106, 2) { $told[$id] = [Win]::Told([Win]::GetDlgItem($main, $id)) }
  $names = @(104, 105, 106, 2 | ForEach-Object { $told[$_][1] })
  Check (($names -join '|') -eq 'Install Mod|Uninstall Mod|Check for Updates|Close') "buttons, in order: $($names -join ', ')"
  Check (@(104, 105, 106, 2 | Where-Object { $told[$_][0] -ne '43' }).Count -eq 0) 'all four are told as buttons'
  $keys = @(103, 104, 105, 106, 2 | ForEach-Object { $told[$_][2] })
  Check (($keys -join '|') -eq 'Alt+s|Alt+i|Alt+u|Alt+p|Alt+c') "access keys: $($keys -join ', ')"
  Check ($told[103][1] -eq 'Status:' -and $told[103][0] -eq '42') "the status is a field named: $($told[103][1])"
  Check (([int]$told[103][3] -band 0x40) -ne 0) 'the status field is read-only, so it can be read again with the arrow keys'
  Check (([int]$told[103][3] -band 0x4) -ne 0) 'the status field has the focus when the window opens'
  Check ($told[103][4] -like 'Game found in *') "its value is the status: $($told[103][4])"
  Check (([int]$told[104][3] -band 0x100) -eq 0) 'Install Mod is not the default button'
  [void][Win]::PostMessage([Win]::GetDlgItem($main, 103), $WM_KEYDOWN, [IntPtr]0x0D, [IntPtr]::Zero); Start-Sleep -Milliseconds 700   # Enter, in the status field
  Check (@([Win]::Dialogs($proc.Id)).Count -eq 1 -and -not (Test-Path "$Game\version.dll")) 'Enter in the status field does nothing'
  $order = @(); $at = [Win]::GetDlgItem($main, 103)
  for ($i = 0; $i -lt 5; $i++) { $order += [Win]::GetDlgCtrlID($at); $at = [Win]::GetNextDlgTabItem($main, $at, $false) }
  Check (($order -join ',') -eq '103,104,105,106,2') "Tab goes: status, Install, Uninstall, Updates, Close ($($order -join ','))"
  Check ([Win]::GetDlgCtrlID($at) -eq 103) 'and then back to the status'

  if ($made) {
    Check ([Win]::Field($main, 103) -like "Game found in $Game. The mod is not installed.") 'status: game found, mod not installed'

    Press install; (Answer-Box 1 'The mod is installed')
    Settle
    $want = Files $Package | ForEach-Object { if ($_ -eq 'version.dll' -or $_ -like 'A11y\*') { $_ } else { "A11y\$_" } }
    $same = $true
    foreach ($f in Files $Package) {
      $to = if ($f -eq 'version.dll' -or $f -like 'A11y\*') { $f } else { "A11y\$f" }
      if (-not (Test-Path "$Game\$to") -or (Get-FileHash "$Package\$f").Hash -ne (Get-FileHash "$Game\$to").Hash) { $same = $false; "      differs: $to" }
    }
    Check $same "all $(@($want).Count) files of the package are in place, byte for byte"
    $extra = Files $Game | Where-Object { $_ -notin $want -and $_ -notin $before }
    Check (($extra -join ',') -eq 'A11y\installed.txt') "nothing else was written but A11y\installed.txt ($($extra -join ','))"
    Check ([Win]::Field($main, 103) -like "*Version $number of the mod is installed.") 'status: this version is installed'

    # Settings and logs outlive a second installation.
    Set-Content "$Game\A11y\config.ini" 'mine' -NoNewline; Set-Content "$Game\A11y\a11y.log" 'log' -NoNewline
    Press install; (Answer-Box 1 'The mod is installed')
    Settle
    Check ((Get-Content "$Game\A11y\config.ini" -Raw) -eq 'mine' -and (Get-Content "$Game\A11y\a11y.log" -Raw) -eq 'log') 'config.ini and the log are kept'

    Press uninstall; (Answer-Box 7 'Remove the mod from')   # No
    Settle
    Check (Test-Path "$Game\version.dll") 'answering No removes nothing'
    Press uninstall; (Answer-Box 6 'Remove the mod from'); (Answer-Box 1 'The mod was removed')
    Settle
    Check (((Files $Game) -join '|') -eq ($before -join '|')) 'after uninstalling, the folder holds what it held before'
    Press uninstall; (Answer-Box 1 'The mod is not installed')
    Settle

    # Another build, and another program's version.dll.
    Set-Content "$Game\build.version" 'Throttle-1.2.0' -NoNewline; Set-Content "$Game\version.dll" 'foreign' -NoNewline
    Check ([Win]::Field($main, 103) -notlike '*is installed.') 'a foreign version.dll is not taken for the mod'
    Press install; (Answer-Box 7 'is not build 1.1.891868')   # No
    Settle
    Check ((Get-Content "$Game\version.dll" -Raw) -eq 'foreign') 'No to another build changes nothing'
    Press install; (Answer-Box 6 'is not build 1.1.891868'); (Answer-Box 7 'already a version.dll')   # Yes, then No
    Settle
    Check ((Get-Content "$Game\version.dll" -Raw) -eq 'foreign') 'No to replacing changes nothing'
    Press install; (Answer-Box 6 'is not build 1.1.891868'); (Answer-Box 6 'already a version.dll'); (Answer-Box 1 'The mod is installed')
    Settle
    Check ((Get-Content "$Game\version.dll.before-mod" -Raw) -eq 'foreign') 'the foreign file is kept aside'
    Press uninstall; (Answer-Box 6 'Remove the mod from'); (Answer-Box 1 'The mod was removed')
    Settle
    Check ((Get-Content "$Game\version.dll" -Raw) -eq 'foreign' -and -not (Test-Path "$Game\A11y")) 'and comes back on uninstalling'
    Set-Content "$Game\build.version" 'Throttle-1.1.891868' -NoNewline; Remove-Item "$Game\version.dll" -Confirm:$false
  } else {
    # A real copy of the game: install, compare, uninstall, compare.
    Press install; (Answer-Box 1 'The mod is installed')
    Settle
    $same = $true
    foreach ($f in Files $Package) {
      $to = if ($f -eq 'version.dll' -or $f -like 'A11y\*') { $f } else { "A11y\$f" }
      if (-not (Test-Path "$Game\$to") -or (Get-FileHash "$Package\$f").Hash -ne (Get-FileHash "$Game\$to").Hash) { $same = $false; "      differs: $to" }
    }
    Check $same 'all files of the package are in place, byte for byte'
    Press uninstall; (Answer-Box 6 'Remove the mod from'); (Answer-Box 1 'The mod was removed')
    Settle
    Check (((Files $Game) -join '|') -eq ($before -join '|')) 'after uninstalling, the folder holds the same files as before'
  }
  $changed = @($before | Where-Object { (Test-Path "$Game\$_") -and (Get-FileHash "$Game\$_").Hash -ne $hashes[$_] })
  Check ($changed.Count -eq 0) "no file that was there before has changed ($($changed -join ','))"

  # Escape closes the window.
  [void][Win]::PostMessage([Win]::GetDlgItem($main, 103), $WM_KEYDOWN, [IntPtr]0x1B, [IntPtr]::Zero)
  Check ($proc.WaitForExit(5000)) 'Escape closes the installer'
} finally {
  if (-not $proc.HasExited) { $proc.Kill() }
  if ($made) { Remove-Item $Game -Recurse -Force -Confirm:$false }
}
if ($failed) { "$failed wrong"; exit 1 } else { 'all as it should be' }
