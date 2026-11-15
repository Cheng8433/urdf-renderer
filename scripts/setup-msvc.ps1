#Requires -Version 5.1
<#
.SYNOPSIS
    为本机生成/更新 CMakeUserPresets.json 中的 MSVC 预设（msvc-debug / msvc-release）。

.DESCRIPTION
    共享的 CMakePresets.json 只保留可移植配置；本机专属的 cl.exe 路径与
    INCLUDE/LIB/PATH 由本脚本写入 CMakeUserPresets.json（已被 gitignore）。

    脚本只负责“配置构建预设”，不改变当前终端的环境变量；
    需要在终端里直接使用 cl 时，请自行运行 vcvars64.bat。

    已存在的其它预设（如 setup-mingw.ps1 生成的 mingw-*）会被保留。

.PARAMETER VsPath
    手动指定 Visual Studio 安装根目录（含 VC\Auxiliary\Build\vcvars64.bat）。

.PARAMETER Configure
    生成后立即执行 cmake --preset msvc-debug。

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\setup-msvc.ps1
    powershell -ExecutionPolicy Bypass -File scripts\setup-msvc.ps1 -Configure
#>
[CmdletBinding()]
param(
    [string]$VsPath,
    [switch]$Configure
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Resolve-VsRoot {
    param([string]$Hint)

    $candidates = [System.Collections.Generic.List[string]]::new()
    if ($Hint) { $candidates.Add($Hint) }

    $instances = 'HKLM:\SOFTWARE\Microsoft\VisualStudio\Setup\Instances'
    if (Test-Path $instances) {
        Get-ChildItem $instances | ForEach-Object {
            $p = (Get-ItemProperty -Path $_.PSPath -ErrorAction SilentlyContinue).InstallationPath
            if ($p) { $candidates.Add($p) }
        }
    }
    if ($env:VSINSTALLDIR) { $candidates.Add($env:VSINSTALLDIR) }

    $candidates.Add('E:\IDE Sources\Microsoft Visual Studio 2026')
    foreach ($edition in 'Community', 'Professional', 'Enterprise', 'BuildTools') {
        $candidates.Add("C:\Program Files\Microsoft Visual Studio\2026\$edition")
        $candidates.Add("C:\Program Files\Microsoft Visual Studio\2022\$edition")
    }

    foreach ($dir in $candidates) {
        if (-not $dir) { continue }
        $bat = Join-Path $dir 'VC\Auxiliary\Build\vcvars64.bat'
        if (Test-Path $bat) { return (Resolve-Path $dir).Path }
    }
    return $null
}

function Resolve-MsvcVersion {
    param([string]$VsRoot)

    $tools = Join-Path $VsRoot 'VC\Tools\MSVC'
    if (-not (Test-Path $tools)) { throw "找不到 MSVC 工具目录：$tools" }

    $versions = Get-ChildItem $tools -Directory | ForEach-Object {
        $parsed = $null
        if ([version]::TryParse($_.Name, [ref]$parsed)) { $parsed } else { $null }
    } | Where-Object { $_ } | Sort-Object -Descending

    if (-not $versions) { throw "$tools 下没有可识别的 MSVC 版本目录" }
    return $versions[0].ToString()
}

function Get-VcVarsEnvironment {
    param([string]$VcVarsBat)

    # 用 cmd 执行 vcvars64.bat 并导出环境；/s 保证引号按原样传递
    $cmdLine = 'call "' + $VcVarsBat + '" >nul && set'
    $raw = & $env:ComSpec /d /s /c $cmdLine
    if ($LASTEXITCODE -ne 0) { throw "vcvars64.bat 执行失败（exit=$LASTEXITCODE）：$VcVarsBat" }

    $map = @{}
    foreach ($line in $raw) {
        if ($line -match '^([^=]+)=(.*)$') { $map[$matches[1]] = $matches[2] }
    }
    foreach ($key in 'INCLUDE', 'LIB', 'PATH') {
        if (-not $map[$key]) { throw "vcvars64.bat 没有设置 $key" }
    }
    # 少数 vcvars 会把路径里的 \ 写成 \\，折叠成单个，避免生成的 JSON 难读
    foreach ($key in 'INCLUDE', 'LIB') {
        $map[$key] = $map[$key] -replace '\\\\+', '\'
    }
    return $map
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
    $vsRoot = Resolve-VsRoot -Hint $VsPath
    if (-not $vsRoot) {
        throw '找不到含 vcvars64.bat 的 Visual Studio。用 -VsPath 指定安装根目录。'
    }

    $msvcVersion = Resolve-MsvcVersion -VsRoot $vsRoot
    $cl = Join-Path $vsRoot "VC\Tools\MSVC\$msvcVersion\bin\HostX64\x64\cl.exe"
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

    $newConfigure = @()
    $newBuild = @()
    $newTest = @()
    foreach ($cfg in @(
            @{ Name = 'msvc-debug'; Inherits = 'debug'; Display = 'MSVC + Ninja (Debug)' },
            @{ Name = 'msvc-release'; Inherits = 'release'; Display = 'MSVC + Ninja (Release)' }
        )) {
        $newConfigure += [ordered]@{
            name           = $cfg.Name
            displayName    = $cfg.Display
            inherits       = $cfg.Inherits
            environment    = $envBlock
            cacheVariables = $clCache
        }
        $newBuild += [ordered]@{ name = $cfg.Name; configurePreset = $cfg.Name; environment = $envBlock }
        $newTest += [ordered]@{
            name            = $cfg.Name
            configurePreset = $cfg.Name
            environment     = $envBlock
            output          = [ordered]@{ outputOnFailure = $true }
        }
    }

    $outFile = Join-Path $root 'CMakeUserPresets.json'
    $existing = Read-ExistingPresets -Path $outFile
    $owned = @('msvc-debug', 'msvc-release')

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
        try { & cmake --preset msvc-debug }
        finally { Pop-Location }
    } else {
        Write-Host ''
        Write-Host '下一步：cmake --preset msvc-debug && cmake --build --preset msvc-debug'
    }
} catch {
    Write-Error $_
    exit 1
}
