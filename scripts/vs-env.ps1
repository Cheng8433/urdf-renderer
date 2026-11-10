#Requires -Version 5.1
<#
.SYNOPSIS
    VS / vcvars64 相关的公共函数，供 setup-msvc.ps1 与 use-toolchain.ps1 复用（dot-source 引入）。
#>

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
