# ses.ps1 -N NAME [options of tools\play.ps1]: one test session in the copy of the game, unless somebody is using the computer.
param([Parameter(Mandatory)][string]$N,[string]$Keys,[int]$Secs=40,[int]$Scene=0,[string]$Goto='',[string]$Order='',[string]$Place='',[int]$Rider=-1,[int]$Fail=0,[string]$Dll='build-probe\deploy\version.dll',[string]$Extra='',[string]$From='')
Add-Type 'using System;using System.Runtime.InteropServices;public class Idle{[StructLayout(LayoutKind.Sequential)]struct L{public uint s,t;}[DllImport("user32.dll")]static extern bool GetLastInputInfo(ref L l);public static double Sec(){L l=new L();l.s=8;GetLastInputInfo(ref l);return unchecked((uint)Environment.TickCount-l.t)/1000.0;}}'
$root = Split-Path (Split-Path $PSScriptRoot)
$t = if ($env:FT_WORK) { $env:FT_WORK } else { "$root\sessions\work" }
if (-not (Test-Path "$t\game\Throttle.exe")) { "refused: no copy of the game. Make one: tools\copy_game.ps1 -To $t\game"; exit 1 }
$mark = "$t\last_session.txt"
$since = if (Test-Path $mark) { ((Get-Date) - (Get-Item $mark).LastWriteTime).TotalSeconds } else { 1e9 }
$idle = [Idle]::Sec()
# The last input may be the previous session's own: then it is older than that session's end.
if ($idle -lt 45 -and $idle -lt $since - 1) { "refused: somebody used the computer $([int]$idle) seconds ago"; exit 1 }
Set-Location $root
$env:FT_COPY = "$t\game"
try { & tools\play.ps1 -Dll $Dll -Out "$t\$N" -Secs $Secs -Keys $Keys -Scene $Scene -Order $Order -Place $Place -Goto $Goto -Rider $Rider -Fail $Fail -Extra $Extra -From $From
} finally { Set-Content $mark x }
