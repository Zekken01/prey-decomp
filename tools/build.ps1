# Build one module and report errors.
# Usage: pwsh tools/build.ps1 game|engine [-Check]
#   game   -> build/game,   config/game/build_list.txt, tools/flags.txt,        orig/game_i386.so
#   engine -> build/engine, config/PREY/build_list.txt, tools/flags_engine.txt, orig/PREY_i386
param([Parameter(Mandatory)][ValidateSet("game", "engine")][string]$Module, [switch]$Check)
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root
if ($Module -eq "game") {
    $list = "config/game/build_list.txt"; $flags = "tools/flags.txt"; $orig = "orig/game_i386.so"; $cfg = "config/game"
    $env:DEFS = "-DMACOS_X -D__DOOM__ -DGAME_DLL -DHUMANHEAD -DNDEBUG"
} else {
    $list = "config/PREY/build_list.txt"; $flags = "tools/flags_engine.txt"; $orig = "orig/PREY_i386"; $cfg = "config/PREY"
    $env:DEFS = "-DMACOS_X -D__DOOM_DLL__ -DID_ENABLE_CURL=1 -DHUMANHEAD -DNDEBUG"
}
$out = Join-Path $root "build\$Module"
# WSL view of the repository root, so any checkout builds itself
$wsl = "/mnt/" + $root.Substring(0,1).ToLower() + ($root.Substring(2) -replace "\\", "/")
$env:WSLENV = "OUTDIR/p:DEFS:CCBUILD:FLAGDIRS/p"
$env:FLAGDIRS = Join-Path $root "$cfg\flags_dirs.txt"
$env:OUTDIR = $out
$a = @("-d", "prey-decomp", "-u", "root", "--", "bash", "$wsl/tools/compile_all.sh", $list) + ((Get-Content $flags) -split ' ')
& wsl @a 2>&1 | Select-Object -First 1
$errs = Get-ChildItem $out -Recurse -Filter *.err | Get-Content | Select-String "error:" | ForEach-Object { ($_.Line -replace '^[^:]+:\d+:(\d+:)? ', '') }
if ($errs) {
    "top errors:"
    $errs | Group-Object | Sort-Object Count -Descending | Select-Object -First 30 Count, Name | Format-Table -AutoSize | Out-String -Width 250
}
if ($Check) {
    python tools/clean_stale.py $out $list
    python tools/check.py $out $orig --list 2>$null | Set-Content -Encoding ascii "$out\_list.txt"
    Get-Content "$out\_list.txt" | Select-String "^== unique"
    python tools/progress.py $cfg "$out\_list.txt"
}
