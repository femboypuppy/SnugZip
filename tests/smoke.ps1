# Tests of the built programs. usage: tests\smoke.ps1 -Dir dist\x64
param([Parameter(Mandatory)][string]$Dir)
$ErrorActionPreference = 'Stop'
$Dir = (Resolve-Path $Dir).Path
$7z = "$Dir\7z.exe"
$tmp = Join-Path ([IO.Path]::GetTempPath()) "snugzip-test-$PID"
New-Item -ItemType Directory "$tmp\src\sub" | Out-Null

function Run([string[]]$Arguments, [int]$Expected = 0) {
  $log = & $7z @Arguments 2>&1
  if ($LASTEXITCODE -ne $Expected) { throw "7z $Arguments : exit code $LASTEXITCODE`n$($log -join "`n")" }
  $log
}
function Compare-Tree([string]$Path) {
  foreach ($f in Get-ChildItem -Recurse -File "$tmp\src") {
    $other = $Path + $f.FullName.Substring("$tmp\src".Length)
    if ((Get-FileHash $f).Hash -ne (Get-FileHash $other).Hash) { throw "different: $other" }
  }
}

$random = New-Object byte[] 3000000
(New-Object Random 1).NextBytes($random)
[IO.File]::WriteAllBytes("$tmp\src\random.bin", $random)
[IO.File]::WriteAllText("$tmp\src\sub\text é 猫.txt", 'SnugZip ' * 50000)
Copy-Item $7z "$tmp\src\sub\code.exe"  # for the BCJ2 / ARM64 filters

foreach ($type in '7z', 'zip', 'tar', 'wim') {
  Run 'a', "-t$type", "$tmp\a.$type", "$tmp\src\*" | Out-Null
  Run 't', "$tmp\a.$type" | Out-Null
  Run 'x', "$tmp\a.$type", "-o$tmp\out-$type" | Out-Null
  Compare-Tree "$tmp\out-$type"
  "ok $type"
}
foreach ($type in 'gzip', 'bzip2', 'xz') {
  Run 'a', "-t$type", "$tmp\a.$type", "$tmp\src\random.bin" | Out-Null
  Run 't', "$tmp\a.$type" | Out-Null
  "ok $type"
}
foreach ($m in 'LZMA', 'LZMA2', 'PPMd', 'BZip2', 'Deflate') {
  Run 'a', "-m0=$m", "$tmp\m-$m.7z", "$tmp\src\*" | Out-Null
  Run 't', "$tmp\m-$m.7z" | Out-Null
  "ok 7z $m"
}
Run 'a', '-psecret', '-mhe=on', "$tmp\enc.7z", "$tmp\src\*" | Out-Null
Run 't', '-psecret', "$tmp\enc.7z" | Out-Null
Run 't', '-pwrong', "$tmp\enc.7z" 2 | Out-Null
Run 'a', '-psecret', '-mem=AES256', "$tmp\enc.zip", "$tmp\src\*" | Out-Null
Run 'x', '-psecret', "$tmp\enc.zip", "-o$tmp\out-enc" | Out-Null
Compare-Tree "$tmp\out-enc"
'ok encryption'

Run 'a', '-v1m', "$tmp\vol.7z", "$tmp\src\*" | Out-Null
Run 't', "$tmp\vol.7z.001" | Out-Null
'ok volumes'

# the archives are made for the original program too
$original = "$env:ProgramFiles\7-Zip\7z.exe"
if (Test-Path $original) {
  foreach ($a in 'a.7z', 'a.zip', 'enc.7z') {
    & $original t -psecret "$tmp\$a" | Out-Null
    if ($LASTEXITCODE) { throw "7-Zip can't read $a" }
  }
  'ok original 7-Zip reads the archives'
}

Run 'a', "-sfx7zCon.sfx", "$tmp\sfx.exe", "$tmp\src\*" | Out-Null
& "$tmp\sfx.exe" "-o$tmp\out-sfx" -y | Out-Null
if ($LASTEXITCODE) { throw "sfx: $LASTEXITCODE" }
Compare-Tree "$tmp\out-sfx"
'ok sfx'

Run 'b', '1', '-md22' | Select-Object -Last 3
$p = Start-Process -PassThru -Wait "$Dir\SnugZipG.exe" "a `"$tmp\gui.7z`" `"$tmp\src\*`""
if ($p.ExitCode) { throw "SnugZipG: $($p.ExitCode)" }
Run 't', "$tmp\gui.7z" | Out-Null
'ok SnugZipG'
# the notice about new versions reads the latest release: 66048 is 1.2.0
if (Test-Path "$Dir\SnugZip.exe") {
  $p = Start-Process -PassThru -Wait "$Dir\SnugZip.exe" '--latest-version'
  if ($p.ExitCode -lt 66048) { throw "latest version: $($p.ExitCode)" }
  "ok latest version $($p.ExitCode)"
}
Remove-Item -Recurse -Force $tmp
