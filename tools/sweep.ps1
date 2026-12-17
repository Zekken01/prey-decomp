# Compile a source directory with several flag sets and report unique-function match counts.
# Usage: pwsh tools/sweep.ps1 <dir under src/game> <original binary> "<flags 1>" "<flags 2>" ...
param([string]$Dir, [string]$Orig, [Parameter(ValueFromRemainingArguments)][string[]]$FlagSets)
$root = Split-Path -Parent $PSScriptRoot
$i = 0
foreach ($f in $FlagSets) {
    $i++
    $out = Join-Path $root "build\sweep\$i"
    if (Test-Path $out) { Remove-Item -Recurse -Force $out }
    $env:WSLENV = "OUTDIR/p:CCBUILD"
    $env:OUTDIR = $out
    $args2 = @("-d", "prey-decomp", "-u", "root", "--", "bash", ((wsl -d prey-decomp -u root -- wslpath -u ($root -replace '\\','/')).Trim() + "/tools/compile_all.sh"), $Dir) + ($f -split ' ')
    $c = & wsl @args2 2>&1 | Select-String "compiled clean"
    $r = python (Join-Path $root "tools\check.py") $out (Join-Path $root $Orig) 2>$null | Select-String "unique functions"
    "{0} | {1} | {2}" -f $f, $c, $r
}
