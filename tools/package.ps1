# Builds the version for the player, from nothing, into dist\FullyAccessibleThrottling. No probe, no scene starting.
# Then the installer, which holds that folder, and the source as a zip: the two files of a release.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
if (git -C $root status --porcelain) { 'refused: there are changes that are not committed'; exit 1 }
$build = Join-Path $root 'build-release'; $again = Join-Path $root 'build-release2'; $out = Join-Path $root 'dist\FullyAccessibleThrottling'
$version = (Get-Content (Join-Path $root 'version.txt') -TotalCount 1).Trim()
$setup = "FullyAccessibleThrottling-$version-Setup.exe"; $source = Join-Path $root "dist\FullyAccessibleThrottling-$version-source.zip"
foreach ($d in $build, $again, $out) { if (Test-Path $d) { Remove-Item $d -Recurse -Force -Confirm:$false } }
# Built twice and compared, because the builder's computer has made random errors while compiling.
foreach ($d in $build, $again) {
  $env:FTA_BUILD = Split-Path $d -Leaf
  # A crashed compiler may be started again; a wrong result would still show in the comparison.
  for ($try = 1; $try -le 3; $try++) { cmd /c "$root\build.bat -DFTA_PROBE=OFF"; if (-not $LASTEXITCODE) { break } }
  if ($LASTEXITCODE) { 'refused: the build or a test failed'; exit 1 }
}
Remove-Item Env:FTA_BUILD
foreach ($f in 'version.dll', 'A11y\Tolk.dll') {
  if ((Get-FileHash "$build\deploy\$f").Hash -ne (Get-FileHash "$again\deploy\$f").Hash) { "refused: two builds of $f differ"; exit 1 }
}
'both builds are identical'
New-Item -ItemType Directory "$out\A11y\licences" | Out-Null
Copy-Item "$build\deploy\version.dll" $out
foreach ($f in 'Tolk.dll', 'nvdaControllerClient32.dll', 'text') { Copy-Item "$build\deploy\A11y\$f" "$out\A11y" -Recurse }
Copy-Item "$root\README*.md", "$root\THIRD-PARTY-NOTICES.txt" $out
Copy-Item "$root\third_party\tolk\LICENSE.txt" "$out\A11y\licences\Tolk-LICENSE.txt"
Copy-Item "$root\third_party\tolk\LICENSE-GPL-3.txt" "$out\A11y\licences\GPL-3.txt"
Copy-Item "$root\third_party\tolk\LICENSE-NVDA.txt" "$out\A11y\licences\Tolk-LICENSE-NVDA.txt"
Copy-Item "$root\third_party\minhook\LICENSE.txt" "$out\A11y\licences\MinHook-LICENSE.txt"
Copy-Item "$root\LICENSE" "$out\A11y\licences\FullyAccessibleThrottling-LICENSE.txt"
# The test-only parts must not be in it.
$text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$out\version.dll"))
foreach ($s in 'scene.txt', 'probe:') { if ($text.Contains($s)) { "refused: test code found ($s)"; Remove-Item $out -Recurse -Force -Confirm:$false; exit 1 } }
Get-ChildItem $out -Recurse -File | ForEach-Object { "$($_.Length)`t$($_.FullName.Substring($out.Length + 1))" }

# The installer, built twice and compared like the mod.
foreach ($d in 'build-setup', 'build-setup2') {
  if (Test-Path "$root\$d") { Remove-Item "$root\$d" -Recurse -Force -Confirm:$false }
  for ($try = 1; $try -le 3; $try++) { cmd /c "$root\installer\build.bat $d dist/FullyAccessibleThrottling"; if (-not $LASTEXITCODE) { break } }
  if ($LASTEXITCODE) { 'refused: the installer could not be built'; exit 1 }
}
if ((Get-FileHash "$root\build-setup\$setup").Hash -ne (Get-FileHash "$root\build-setup2\$setup").Hash) { 'refused: two builds of the installer differ'; exit 1 }
'both builds of the installer are identical'
Copy-Item "$root\build-setup\$setup" "$root\dist\$setup" -Force
# The source, without what .gitattributes keeps private.
if (Test-Path $source) { Remove-Item $source -Confirm:$false }
git -C $root archive --format=zip --prefix="fully-accessible-throttling-$version/" -o $source HEAD
if ($LASTEXITCODE) { 'refused: the source could not be packed'; exit 1 }
foreach ($f in "$root\dist\$setup", $source) { "$((Get-Item $f).Length)`t$f`t$((Get-FileHash $f).Hash)" }
