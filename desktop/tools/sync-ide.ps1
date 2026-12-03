# Reconstruct an analysis-only database from Zig's own include search and macros.
# Never use this database to build; CMake's original compile_commands stays unchanged.
param([ValidateSet('debug','release','relwithdebinfo','sanitize')][string]$Preset='debug')
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$source=Join-Path $project "out/build/$Preset/compile_commands.json"
$destination=Join-Path $project 'out/ide'
if(!(Test-Path $source)){throw "Configure $Preset first: $source"}

$llvm=Join-Path $HOME 'scoop/apps/llvm/current/bin'
$llvmResource=(& (Join-Path $llvm 'clang.exe') -print-resource-dir).Trim()
$llvmBuiltinInclude=Join-Path $llvmResource 'include'
$commands=Get-Content -Raw $source | ConvertFrom-Json
if($commands[0].command -notmatch '^(".*?zig\.exe"|\S+zig\.exe)\s+'){throw 'Could not locate Zig from compile database'}
$zig=$Matches[1].Trim('"')
$flags=@{}
foreach($mode in @('cc','c++')){
    $lang=if($mode -eq 'cc'){'c'}else{'c++'}
    $std=if($mode -eq 'cc'){'-std=c17'}else{'-std=c++23'}
    $tmp=New-TemporaryFile; $preprocessed=New-TemporaryFile
    try {
        $raw=& $zig $mode -target x86_64-windows-gnu $std -E -v -x $lang -o $preprocessed.FullName $tmp.FullName 2>&1 | ForEach-Object ToString
        if($LASTEXITCODE){throw "Zig header probe failed: $raw"}
        $includes=@()
        $active=$false
        foreach($line in $raw){
            if($line -match '^#include <\.\.\.> search starts here:'){$active=$true;continue}
            if($line -match '^End of search list'){$active=$false;break}
            if($active){
                $p=(Resolve-Path -LiteralPath $line.Trim()).Path
                if($p -match '\\zig\\[^\\]+\\lib\\include$' -and (Test-Path $llvmBuiltinInclude)){$p=$llvmBuiltinInclude}
                $includes+=$p
            }
        }
        if(!$includes){throw 'Zig returned no include paths'}
        $cc1=$raw | Where-Object {$_ -match '\s-cc1\s'} | Select-Object -First 1
        $defs=[regex]::Matches($cc1,'(?:^|\s)-D\s+(\S+)') | ForEach-Object { '-D'+$_.Groups[1].Value }
        $flags[$mode]=(@('-nostdinc')+($includes | ForEach-Object {'-isystem "'+$_+'"'})+$defs) -join ' '
    } finally {Remove-Item -LiteralPath $tmp.FullName,$preprocessed.FullName}
}
$filtered=@()
foreach($entry in $commands){
    if($entry.file -match '\.rc$'){continue}
    if($entry.command -notmatch '^(".*?zig\.exe"|\S+zig\.exe)\s+(cc|c\+\+)\s+(.+)$'){throw "Unrecognized Zig compile command: $($entry.command)"}
    $mode=$Matches[2];$rest=$Matches[3]
    $driver=if($mode -eq 'cc'){'clang.exe'}else{'clang++.exe'}
    $entry.command='"'+(Join-Path $llvm $driver)+'" '+$flags[$mode]+' '+$rest
    $filtered+=$entry
}
New-Item -ItemType Directory -Force $destination | Out-Null
ConvertTo-Json -InputObject @($filtered) -Depth 8 | Set-Content -Encoding utf8 (Join-Path $destination 'compile_commands.json')
Write-Host "IDE database generated: $destination"
