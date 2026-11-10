#Requires -Version 5.1
<#
.SYNOPSIS
    为本机生成 CMakeUserPresets.json：定位 Visual Studio 与 MSYS2，写入 MSVC / MinGW 两套预设。

.DESCRIPTION
    共享的 CMakePresets.json 只保留可移植配置；本机专属的编译器路径与
    INCLUDE/LIB/PATH 由本脚本生成到 CMakeUserPresets.json（已被 gitignore）。

    生成的预设：
        msvc-debug    MSVC + Ninja (Debug)
        msvc-release  MSVC + Ninja (Release)
        mingw-debug   MSYS2 MinGW g++ + Ninja (Debug)
        mingw-release MSYS2 MinGW g++ + Ninja (Release)

    找不到 VS 时只生成 MinGW 预设；找不到 MSYS2 时只生成 MSVC 预设。

.PARAMETER VsPath
    手动指定 Visual Studio 安装根目录（含 VC\Auxiliary\Build\vcvars64.bat）。

.PARAMETER MingwBin
    手动指定 MinGW 的 bin 目录（含 g++.exe / gcc.exe）。

.PARAMETER Configure
    生成后立即执行 cmake --preset msvc-debug（若 VS 可用）。

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\setup-msvc.ps1
    powershell -ExecutionPolicy Bypass -File scripts\setup-msvc.ps1 -Configure
#>
[CmdletBinding()]
param(
    [string]$VsPath,
    [string]$MingwBin,
    [switch]$Configure
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'vs-env.ps1')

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

try {
    $configurePresets = [System.Collections.Generic.List[object]]::new()
    $buildPresets = [System.Collections.Generic.List[object]]::new()
    $testPresets = [System.Collections.Generic.List[object]]::new()

    $vsRoot = Resolve-VsRoot -Hint $VsPath
    if ($vsRoot) {
        $msvcVersion = Resolve-MsvcVersion -VsRoot $vsRoot
        $cl = Join-Path $vsRoot "VC\Tools\MSVC\$msvcVersion\bin\Hostx64\x64\cl.exe"
        if (-not (Test-Path $cl)) { throw "找不到 cl.exe：$cl" }

        $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
        Write-Host "Visual Studio : $vsRoot"
        Write-Host "MSVC          : $msvcVersion"

        $vcEnv = Get-VcVarsEnvironment -VcVarsBat $vcvars
        $ninjaDir = Resolve-NinjaDir

        $envBlock = [ordered]@{
            INCLUDE = $vcEnv['INCLUDE']
            LIB     = $vcEnv['LIB']
            PATH    = "$ninjaDir;$($vcEnv['PATH'])"
        }
        $clForward = $cl -replace '\\', '/'
        $clCache = [ordered]@{
            CMAKE_C_COMPILER   = $clForward
            CMAKE_CXX_COMPILER = $clForward
        }

        foreach ($cfg in @(
                @{ Name = 'msvc-debug'; Inherits = 'debug'; Display = 'MSVC + Ninja (Debug)' },
                @{ Name = 'msvc-release'; Inherits = 'release'; Display = 'MSVC + Ninja (Release)' }
            )) {
            $configurePresets.Add([ordered]@{
                    name           = $cfg.Name
                    displayName    = $cfg.Display
                    inherits       = $cfg.Inherits
                    environment    = $envBlock
                    cacheVariables = $clCache
                })
            $buildPresets.Add([ordered]@{ name = $cfg.Name; configurePreset = $cfg.Name; environment = $envBlock })
            $testPresets.Add([ordered]@{
                    name            = $cfg.Name
                    configurePreset = $cfg.Name
                    environment     = $envBlock
                    output          = [ordered]@{ outputOnFailure = $true }
                })
        }
    } else {
        Write-Warning '没找到含 VC\Auxiliary\Build\vcvars64.bat 的 Visual Studio，跳过 MSVC 预设。'
    }

    $mingw = Resolve-MingwBin -Hint $MingwBin
    if ($mingw) {
        Write-Host "MinGW         : $mingw"
        $gcc = (Join-Path $mingw 'gcc.exe') -replace '\\', '/'
        $gxx = (Join-Path $mingw 'g++.exe') -replace '\\', '/'
        $mingwEnv = [ordered]@{
            PATH = "$mingw;$env:PATH"
        }
        $mingwCache = [ordered]@{
            CMAKE_C_COMPILER   = $gcc
            CMAKE_CXX_COMPILER = $gxx
        }

        foreach ($cfg in @(
                @{ Name = 'mingw-debug'; Inherits = 'debug'; Display = 'MinGW g++ + Ninja (Debug)' },
                @{ Name = 'mingw-release'; Inherits = 'release'; Display = 'MinGW g++ + Ninja (Release)' }
            )) {
            $configurePresets.Add([ordered]@{
                    name           = $cfg.Name
                    displayName    = $cfg.Display
                    inherits       = $cfg.Inherits
                    environment    = $mingwEnv
                    cacheVariables = $mingwCache
                })
            $buildPresets.Add([ordered]@{ name = $cfg.Name; configurePreset = $cfg.Name; environment = $mingwEnv })
            $testPresets.Add([ordered]@{
                    name            = $cfg.Name
                    configurePreset = $cfg.Name
                    environment     = $mingwEnv
                    output          = [ordered]@{ outputOnFailure = $true }
                })
        }
    } else {
        Write-Warning '没找到 MSYS2 的 mingw64\bin（g++.exe），跳过 MinGW 预设。'
    }

    if ($configurePresets.Count -eq 0) {
        throw '既没找到 Visual Studio，也没找到 MinGW，无法生成预设。可用 -VsPath / -MingwBin 手动指定。'
    }

    $userPresets = [ordered]@{
        version              = 6
        cmakeMinimumRequired = [ordered]@{ major = 3; minor = 25; patch = 0 }
        configurePresets     = $configurePresets
        buildPresets         = $buildPresets
        testPresets          = $testPresets
    }

    $outFile = Join-Path $root 'CMakeUserPresets.json'
    $userPresets | ConvertTo-Json -Depth 12 | Set-Content -Path $outFile -Encoding utf8
    Write-Host "已写入      : $outFile"

    $msvcPreset = if ($vsRoot) { 'msvc-debug' } else { $null }
    if ($Configure -and $msvcPreset) {
        Push-Location $root
        try { & cmake --preset $msvcPreset }
        finally { Pop-Location }
    } else {
        Write-Host ''
        Write-Host '下一步（任选一种工具链）：'
        Write-Host '    cmake --preset msvc-debug    && cmake --build --preset msvc-debug'
        Write-Host '    cmake --preset mingw-debug   && cmake --build --preset mingw-debug'
    }
} catch {
    Write-Error $_
    exit 1
}
