param(
    [string]$Compiler = '',
    [string]$OutDir = '',
    [string]$GameBinDir = ''
)

$ErrorActionPreference = 'Stop'

$RepoRoot = Split-Path -Parent $PSScriptRoot
$SrcDir   = Join-Path $RepoRoot 'src'
$CfgDir   = Join-Path $RepoRoot 'config'
if (-not $OutDir) { $OutDir = Join-Path $RepoRoot 'build' }
if (-not (Test-Path -LiteralPath $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

$OutDll = Join-Path $OutDir 'version.dll'

# 自动检测编译器（优先用户传入 -> gcc -> clang -> zig）
$Mode = ''
if ($Compiler) {
    if ($Compiler -match 'zig(\.exe)?$') { $Mode = 'zig' }
    elseif ($Compiler -match 'clang(\.exe)?$') { $Mode = 'clang' }
    else { $Mode = 'gcc' }
} else {
    if (Get-Command gcc -ErrorAction SilentlyContinue) {
        $Compiler = (Get-Command gcc).Source
        $Mode = 'gcc'
    } elseif (Get-Command clang -ErrorAction SilentlyContinue) {
        $Compiler = (Get-Command clang).Source
        $Mode = 'clang'
    } elseif (Get-Command zig -ErrorAction SilentlyContinue) {
        $Compiler = (Get-Command zig).Source
        $Mode = 'zig'
    } else {
        throw '未在 PATH 中找到 gcc、clang 或 zig，请安装 MinGW-w64 或 Zig，或通过 -Compiler 指定路径。'
    }
}

Write-Host "[Build] Compiler: $Compiler ($Mode)"
Write-Host "[Build] Output:   $OutDll"

$SrcProxy = Join-Path $SrcDir 'version_proxy.c'
$SrcMain  = Join-Path $SrcDir 'mod_main.c'
$DefFile  = Join-Path $SrcDir 'version.def'

if ($Mode -eq 'zig') {
    $ObjProxy = Join-Path $OutDir 'version_proxy.obj'
    $ObjMain  = Join-Path $OutDir 'mod_main.obj'
    $ZigDir   = Split-Path -Parent $Compiler
    $RtDir    = Join-Path $ZigDir 'rt'

    if (Test-Path -LiteralPath (Join-Path $RtDir 'kernel32.lib')) {
        & $Compiler cc -target x86_64-windows-gnu -O2 -fno-builtin -mno-stack-arg-probe -Wall -Wextra -c -o $ObjProxy $SrcProxy
        if ($LASTEXITCODE -ne 0) { throw "Compile failed ($LASTEXITCODE)" }
        & $Compiler cc -target x86_64-windows-gnu -O2 -fno-builtin -mno-stack-arg-probe -Wall -Wextra -c -o $ObjMain $SrcMain
        if ($LASTEXITCODE -ne 0) { throw "Compile failed ($LASTEXITCODE)" }
        & $Compiler lld-link -NOLOGO -MACHINE:X64 -DLL -ENTRY:DllMain -NOIMPLIB -BUILD-ID:NO `
            "-LIBPATH:$RtDir" "-DEF:$DefFile" "-OUT:$OutDll" $ObjProxy $ObjMain kernel32.lib user32.lib
        if ($LASTEXITCODE -ne 0) { throw "Link failed ($LASTEXITCODE)" }
        Remove-Item -LiteralPath $ObjProxy, $ObjMain -Force -ErrorAction SilentlyContinue
    } else {
        & $Compiler cc -target x86_64-windows-gnu -shared -O2 -fno-builtin -mno-stack-arg-probe -nostdlib `
            '-Wl,-e,DllMain' -Wall -Wextra -o $OutDll $SrcProxy $SrcMain $DefFile -lkernel32 -luser32
        if ($LASTEXITCODE -ne 0) { throw "Zig cc build failed ($LASTEXITCODE)" }
    }
} else {
    & $Compiler -shared -O2 -fno-builtin -mno-stack-arg-probe -nostdlib '-Wl,-e,DllMain' -Wall -Wextra `
        -o $OutDll $SrcProxy $SrcMain $DefFile -lkernel32 -luser32
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
}

Write-Host "[Build] Success: $OutDll"

if ($GameBinDir) {
    if (-not (Test-Path -LiteralPath $GameBinDir)) {
        throw "GameBinDir does not exist: $GameBinDir"
    }
    Copy-Item -LiteralPath $OutDll -Destination (Join-Path $GameBinDir 'version.dll') -Force
    $TargetIni = Join-Path $GameBinDir 'GlassRevealMod.ini'
    if (-not (Test-Path -LiteralPath $TargetIni)) {
        Copy-Item -LiteralPath (Join-Path $CfgDir 'GlassRevealMod.ini') -Destination $TargetIni
    }
    Write-Host "[Install] Deployed to $GameBinDir"
}
