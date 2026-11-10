#Requires -Version 5.1
<#
.SYNOPSIS
    在当前 PowerShell 会话里切换 C++ 工具链（MinGW 或 MSVC）。

.DESCRIPTION
    MinGW 与 MSVC 的差别主要在环境变量：
      - MinGW：靠 PATH 找到 g++ / gcc，头文件搜索相对 MSYS2 安装目录，不需要 INCLUDE/LIB；
      - MSVC ：必须由 vcvars64.bat 设置 INCLUDE / LIB / PATH，否则 cl 会报 C1034。

    要让它影响当前终端，请用点号导入（dot-source）：
        . .\scripts\use-toolchain.ps1 -Toolchain mingw
        . .\scripts\use-toolchain.ps1 -Toolchain msvc
    直接执行（不加点号）只会改那个子进程，脚本退出后当前终端不变。

.PARAMETER Toolchain
    mingw 或 msvc。

.PARAMETER VsPath
    MSVC 模式下手动指定 Visual Studio 根目录。

.PARAMETER MingwBin
    MinGW 模式下手动指定 mingw64\bin 目录。

.EXAMPLE
    . .\scripts\use-toolchain.ps1 -Toolchain msvc
    g++ --version   # 此时是 C:\... 的 cl？不会，msvc 模式下 cl 在 PATH
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('mingw', 'msvc')]
    [string]$Toolchain,
    [string]$VsPath,
    [string]$MingwBin
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'vs-env.ps1')

function Resolve-MingwBin {
    param([string]$Hint)
    $candidates = [System.Collections.Generic.List[string]]::new()
    if ($Hint) { $candidates.Add($Hint) }
    foreach ($guess in 'E:\msys64\mingw64\bin', 'C:\msys64\mingw64\bin') { $candidates.Add($guess) }
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path (Join-Path $dir 'g++.exe')) -and (Test-Path (Join-Path $dir 'gcc.exe'))) {
            return (Resolve-Path $dir).Path
        }
    }
    return $null
}

if ($Toolchain -eq 'msvc') {
    $vsRoot = Resolve-VsRoot -Hint $VsPath
    if (-not $vsRoot) {
        throw '找不到含 vcvars64.bat 的 Visual Studio。用 -VsPath 指定安装根目录。'
    }
    $msvcVersion = Resolve-MsvcVersion -VsRoot $vsRoot
    $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
    $vcEnv = Get-VcVarsEnvironment -VcVarsBat $vcvars

    $env:INCLUDE = $vcEnv['INCLUDE']
    $env:LIB = $vcEnv['LIB']
    $env:PATH = "$(Resolve-NinjaDir);$($vcEnv['PATH'])"

    Write-Host "已切换到 MSVC $msvcVersion"
    Write-Host "  cl : $(Get-Command cl -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)"
} else {
    $mingw = Resolve-MingwBin -Hint $MingwBin
    if (-not $mingw) {
        throw '找不到 MSYS2 的 mingw64\bin（g++.exe）。用 -MingwBin 指定。'
    }

    # g++ 不读 INCLUDE/LIB；清掉可避免上一步 MSVC 环境造成误会
    Remove-Item Env:INCLUDE -ErrorAction SilentlyContinue
    Remove-Item Env:LIB -ErrorAction SilentlyContinue
    $env:PATH = "$mingw;$env:PATH"

    Write-Host "已切换到 MinGW"
    Write-Host "  g++: $(Get-Command g++ -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)"
    Write-Host "  gdb: $(Get-Command gdb -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)"
}
