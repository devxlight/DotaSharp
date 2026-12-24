# Run from the repository root after the Windows workflow succeeds.
param([Parameter(Mandatory)][long]$RunId, [switch]$ReadLog)
$ErrorActionPreference = 'Stop'
$game = 'C:\Program Files (x86)\Steam\steamapps\common\dota 2 beta\game\dota'
$exe = Join-Path $game '..\bin\win64\dota2.exe'
$log = Join-Path $game 'console.log'
$repo = 'devxlight/DotaSharp'
$sha = git rev-parse HEAD
if ($LASTEXITCODE -or $sha -notmatch '^[a-f0-9]{40}$') { throw 'Cannot identify HEAD.' }
$short = $sha.Substring(0,12)
$base = Join-Path $PWD "build\listen-$RunId-$short"
if ($ReadLog) { $stage = Get-Content "$base\latest.txt" }
else { $stage = Join-Path $base (Get-Date -Format 'yyyyMMddHHmmss') }
$batch = "dotasharp_${RunId}_$(Split-Path $stage -Leaf)"
$cfg = Join-Path $game "cfg\$batch.cfg"
if ($ReadLog) {
    $offset = [long](Get-Content "$stage\offset.txt")
    $file = [IO.File]::Open($log, 'Open', 'Read', 'ReadWrite')
    try {
        if ($file.Length -lt $offset) { throw 'Console log rotated. Inspect the new log manually.' }
        $file.Position = $offset
        $reader = [IO.StreamReader]::new($file)
        $text = $reader.ReadToEnd()
    } finally { $file.Dispose() }
    $text | Set-Content "$stage\console.log" -Encoding UTF8
    $text -split '\r?\n' | Select-String 'DotaSharp|HelloPlugin|DS_TEST|build|version|unknown command|collision|failed'
    if (!$text.Contains("DS_TEST_BEGIN_$short") -or !$text.Contains("DS_TEST_END_$short")) {
        throw 'Incomplete log. Check console capture and batch execution.'
    }
    return
}
function Assert-DotaClosed {
    if (Get-Process dota2 -ErrorAction SilentlyContinue) { throw 'Ask the user to close Dota first.' }
}
Assert-DotaClosed
if (!(Get-Process steam -ErrorAction SilentlyContinue)) { throw 'Steam must already be running.' }
if (!(Test-Path $exe) -or (Test-Path $cfg)) { throw 'Missing game executable or test cfg already exists.' }
Get-Command gh -ErrorAction Stop | Out-Null
gh auth status --hostname github.com
if ($LASTEXITCODE) { throw 'Authenticate with gh auth login.' }
$run = gh api "repos/$repo/actions/runs/$RunId" | ConvertFrom-Json
if ($LASTEXITCODE -or $run.head_sha -ne $sha -or $run.head_branch -ne 'main' -or
    $run.path -ne '.github/workflows/build.yml' -or $run.conclusion -ne 'success' -or
    $run.event -ne 'push' -or $run.head_repository.full_name -ne $repo) {
    throw 'Expected a successful main push build for HEAD.'
}
New-Item -ItemType Directory -Path $stage | Out-Null
foreach ($name in 'dotasharp-win64','HelloPlugin') {
    gh run download $RunId --repo $repo --name $name --dir "$stage\$name"
    if ($LASTEXITCODE) { throw "Download failed for $name." }
}
$bin = "$stage\dotasharp-win64\addons\dotasharp\bin\win64"
foreach ($item in 'dotasharp.dll','nethost.dll','DotaSharp.API.dll','DotaSharp.Core.dll','DotaSharp.Core.deps.json','DotaSharp.Core.runtimeconfig.json') {
    if (!(Get-Item "$bin\$item").Length) { throw "Missing or empty $item" }
}
$sample = "$stage\HelloPlugin\addons\dotasharp\plugins\HelloPlugin"
foreach ($path in "$stage\dotasharp-win64\addons\metamod\dotasharp.vdf","$sample\HelloPlugin.dll","$sample\HelloPlugin.deps.json") {
    if (!(Get-Item $path).Length) { throw "Missing or empty $path" }
}
Assert-DotaClosed
foreach ($name in 'dotasharp-win64','HelloPlugin') {
    $root = "$stage\$name\"
    foreach ($item in Get-ChildItem $root -File -Recurse) {
        $relative = $item.FullName.Substring($root.Length)
        if ($relative -notmatch '^addons\\(dotasharp\\|metamod\\dotasharp\.vdf$)' -or $item.Name -eq 'gameinfo.gi') {
            throw "Unexpected artifact path $relative"
        }
        $dest = Join-Path $game $relative
        New-Item -ItemType Directory -Force -Path (Split-Path $dest) | Out-Null
        Copy-Item -LiteralPath $item.FullName -Destination $dest -Force
        if ((Get-FileHash $dest).Hash -ne (Get-FileHash $item.FullName).Hash) { throw "Copy failed for $relative" }
    }
}
@"
echo DS_TEST_BEGIN_$short
version
ds_version
ds_dotnet
ds_ping $short
ds_greeting "Smoke$short"
ds_hello "Dota server"
echo DS_TEST_PLUGIN_$short
ds_plugins reload HelloPlugin
ds_hello Light
echo DS_TEST_META_$short
meta unload dotasharp
meta load addons/dotasharp/bin/win64/dotasharp
ds_version
ds_dotnet
ds_ping after_$short
ds_plugins list
ds_greeting "Final$short"
ds_hello Light
echo DS_TEST_END_$short
"@ | Set-Content $cfg -Encoding ascii
$offset = if (Test-Path $log) { (Get-Item $log).Length } else { 0 }
$offset | Set-Content "$stage\offset.txt"
$stage | Set-Content "$base\latest.txt"
Assert-DotaClosed
$process = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -ArgumentList '-insecure -console -condebug +map dota' -PassThru
Write-Output "Started PID $($process.Id). Verify local map readiness before console input."
Write-Output "Console command: exec $batch"
Write-Output "Read evidence: .\tests\ListenServer.ps1 -RunId $RunId -ReadLog"
