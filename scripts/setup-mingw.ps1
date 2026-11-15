#Requires -Version 5.1
<#
.SYNOPSIS
    为本机生成/更新 CMakeUserPresets.json 中的 MinGW 预设（mingw-debug / mingw-release）。

.DESCRIPTION
    共享的 CMakePresets.json 只保留可移植配置；本机专属的 gcc/g++ 路径与 PATH
    由本脚本写入 CMakeUserPresets.json（已被 gitignore）。

    脚本只负责“配置构建预设”，不改变当前终端的环境变量；
    需要在终端里直接使用 g++ 时，请使用 MSYS2 MinGW 终端，或自行把
    mingw64\bin 加入 PATH。

    已存在的其它预设（如 setup-msvc.ps1 生成的 msvc-*）会被保留。

.PARAMETER MingwBin
    手动指定 MinGW 的 bin 目录（含 g++.exe / gcc.exe）。

.PARAMETER Configure
    生成后立即执行 cmake --preset mingw-debug。

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\setup-mingw.ps1
    powershell -ExecutionPolicy Bypass -File scripts\setup-mingw.ps1 -Configure
#>
[CmdletBinding()]
param(
    [string]$MingwBin,
    [switch]$Configure
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Resolve-MingwBin {
    param([string]$Hint)

    $candidates = [System.Collections.Generic.List[string]]::new()
    if ($Hint) { $candidates.Add($Hint) }
    foreach ($guess in 'E:\msys64\mingw64\bin', 'C:\msys64\mingw64\bin') { $candidates.Add($guess) }
    if ($env:MSYS2_ROOT) { $candidates.Add((Join-Path $env:MSYS2_ROOT 'mingw64\bin')) }

    foreach ($dir in $candidates) {
        if (-not $dir) { continue }
        if ((Test-Path (Join-Path $dir 'g++.exe')) -and (Test-Path (Join-Path $dir 'gcc.exe'))) {
            return (Resolve-Path $dir).Path
        }
    }
    return $null
}

function Resolve-NinjaDir {
    $ninja = Get-Command ninja -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($ninja) { return (Split-Path -Parent $ninja.Source) }

    foreach ($guess in 'E:\msys64\mingw64\bin', 'C:\msys64\mingw64\bin') {
        if (Test-Path (Join-Path $guess 'ninja.exe')) { return $guess }
    }
    throw '找不到 ninja.exe：请安装 Ninja，或把其所在目录加入 PATH 后重试。'
}

function Read-ExistingPresets {
    param([string]$Path)

    if (-not (Test-Path -LiteralPath $Path)) { return $null }
    try {
        return (Get-Content -LiteralPath $Path -Raw -Encoding UTF8 | ConvertFrom-Json)
    } catch {
        Write-Warning "已有 CMakeUserPresets.json 无法解析，将重建：$_"
        return $null
    }
}

function Get-PresetsToKeep {
    param($Existing, [string]$Key, [string[]]$OwnedNames)

    if ($null -eq $Existing) { return @() }
    return @($Existing.$Key | Where-Object { $_ -and ($_.name -notin $OwnedNames) })
}

try {
    $mingw = Resolve-MingwBin -Hint $MingwBin
    if (-not $mingw) {
        throw '找不到 MSYS2 的 mingw64\bin（g++.exe）。用 -MingwBin 指定。'
    }
    Write-Host "MinGW         : $mingw"

    $ninjaDir = Resolve-NinjaDir
    $pathPrefix = $mingw
    if ($ninjaDir -and ($ninjaDir -ne $mingw)) { $pathPrefix = "$mingw;$ninjaDir" }

    $gcc = (Join-Path $mingw 'gcc.exe') -replace '\\', '/'
    $gxx = (Join-Path $mingw 'g++.exe') -replace '\\', '/'
    $mingwEnv = [ordered]@{
        PATH = "$pathPrefix;$env:PATH"
    }
    $mingwCache = [ordered]@{
        CMAKE_C_COMPILER   = $gcc
        CMAKE_CXX_COMPILER = $gxx
    }

    $newConfigure = @()
    $newBuild = @()
    $newTest = @()
    foreach ($cfg in @(
            @{ Name = 'mingw-debug'; Inherits = 'debug'; Display = 'MinGW g++ + Ninja (Debug)' },
            @{ Name = 'mingw-release'; Inherits = 'release'; Display = 'MinGW g++ + Ninja (Release)' }
        )) {
        $newConfigure += [ordered]@{
            name           = $cfg.Name
            displayName    = $cfg.Display
            inherits       = $cfg.Inherits
            environment    = $mingwEnv
            cacheVariables = $mingwCache
        }
        $newBuild += [ordered]@{ name = $cfg.Name; configurePreset = $cfg.Name; environment = $mingwEnv }
        $newTest += [ordered]@{
            name            = $cfg.Name
            configurePreset = $cfg.Name
            environment     = $mingwEnv
            output          = [ordered]@{ outputOnFailure = $true }
        }
    }

    $outFile = Join-Path $root 'CMakeUserPresets.json'
    $existing = Read-ExistingPresets -Path $outFile
    $owned = @('mingw-debug', 'mingw-release')

    $userPresets = [ordered]@{
        version              = 6
        cmakeMinimumRequired = [ordered]@{ major = 3; minor = 25; patch = 0 }
        configurePresets     = @(Get-PresetsToKeep -Existing $existing -Key 'configurePresets' -OwnedNames $owned) + $newConfigure
        buildPresets         = @(Get-PresetsToKeep -Existing $existing -Key 'buildPresets' -OwnedNames $owned) + $newBuild
        testPresets          = @(Get-PresetsToKeep -Existing $existing -Key 'testPresets' -OwnedNames $owned) + $newTest
    }

    $userPresets | ConvertTo-Json -Depth 12 | Set-Content -Path $outFile -Encoding utf8
    Write-Host "已写入      : $outFile"

    if ($Configure) {
        Push-Location $root
        try { & cmake --preset mingw-debug }
        finally { Pop-Location }
    } else {
        Write-Host ''
        Write-Host '下一步：cmake --preset mingw-debug && cmake --build --preset mingw-debug'
    }
} catch {
    Write-Error $_
    exit 1
}
