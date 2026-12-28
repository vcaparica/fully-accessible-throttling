# Puts the present commit into the public repository, as one new commit there.
#   tools\publish.ps1 -Message "what changed"          prepares the commit in dist\public-repo and shows it
#   tools\publish.ps1 -Message "what changed" -Push    also sends it to GitHub
# The public repository is a second one, in dist\public-repo. This one has no remote and must never get one:
# its history holds the author's private address. What .gitattributes marks export-ignore is left out.
param([Parameter(Mandatory)][string]$Message, [switch]$Push)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$public = Join-Path $root 'dist\public-repo'
$address = 'https://github.com/vcaparica/fully-accessible-throttling.git'
$author = 'vcaparica'; $mail = '69790162+vcaparica@users.noreply.github.com'
if (git -C $root status --porcelain) { 'refused: there are changes that are not committed'; exit 1 }
if (git -C $root remote) { 'refused: this repository has a remote; the private history could be sent by mistake'; exit 1 }
if (-not (Test-Path "$public\.git")) {
  New-Item -ItemType Directory $public -Force | Out-Null
  git -C $public init -q -b main
  git -C $public remote add origin $address
}
# From here on every command must work in the public repository and in no other. If dist\public-repo were not
# a repository of its own, git would climb to this one, with its private history.
$top = git -C $public rev-parse --show-toplevel
if ($LASTEXITCODE -or -not $top -or ((Resolve-Path $top).Path -ne (Resolve-Path $public).Path)) { 'refused: dist\public-repo is not a repository of its own'; exit 1 }
git -C $public config user.name $author
git -C $public config user.email $mail
git -C $public config core.autocrlf false
# Everything but .git goes, so that a file deleted here is deleted there too.
Get-ChildItem $public -Force | Where-Object Name -ne '.git' | Remove-Item -Recurse -Force -Confirm:$false
$tar = Join-Path ([IO.Path]::GetTempPath()) ('fat_publish_' + [guid]::NewGuid() + '.tar')
git -C $root archive --format=tar -o $tar HEAD
if ($LASTEXITCODE) { 'refused: git archive failed'; exit 1 }
# Windows' own tar: the one that comes with git takes C: for the name of another computer.
& "$env:SystemRoot\System32\tar.exe" -xf $tar -C $public
$unpacked = $LASTEXITCODE
Remove-Item $tar -Confirm:$false
if ($unpacked -or -not (Test-Path "$public\README.md") -or -not (Test-Path "$public\src")) { 'refused: the files could not be unpacked'; exit 1 }
# Nothing private may be in it.
$bad = @()
foreach ($name in 'CLAUDE.md', 'docs') { if (Test-Path "$public\$name") { $bad += "$name is there" } }
# Put together here, so that this file does not hold them itself.
$private = ('@' + 'gmail'), ('C:\' + 'Users\'), ('C:/' + 'Users/')
Get-ChildItem $public -Recurse -File -Force | Where-Object { $_.FullName -notlike "$public\.git\*" } | ForEach-Object {
  $text = [Text.Encoding]::UTF8.GetString([IO.File]::ReadAllBytes($_.FullName))
  foreach ($p in $private) { if ($text.IndexOf($p, [StringComparison]::OrdinalIgnoreCase) -ge 0) { $bad += "$($_.FullName.Substring($public.Length + 1)) holds $p" } }
}
if ($bad) { 'refused:'; $bad; exit 1 }
git -C $public add -A
if (git -C $public status --porcelain) {
  git -C $public commit -q -m $Message
  if ($LASTEXITCODE) { 'refused: the commit failed'; exit 1 }
} else { 'nothing has changed since the last commit there' }
git -C $public log -1 --format='%h %an <%ae> %s'
# Author and committer of every commit there, not only of this one.
$who = @(git -C $public log --format='%ae %ce' | ForEach-Object { $_ -split ' ' } | Sort-Object -Unique)
if ($who.Count -ne 1 -or $who[0] -ne $mail) { "refused: a commit there carries another address: $($who -join ', ')"; exit 1 }
if (git -C $root remote) { 'refused: this repository has got a remote'; exit 1 }
"$((git -C $public ls-files).Count) files"
if ($Push) {
  git -C $public push -u origin main
  if ($LASTEXITCODE) { 'the push failed'; exit 1 }
  'sent to GitHub'
} else { 'not sent. Call again with -Push to send it.' }
