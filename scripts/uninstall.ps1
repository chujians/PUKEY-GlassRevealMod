param(
    [string]$GameBinDir = ''
)

$ErrorActionPreference = 'Stop'

if (-not $GameBinDir) {
    $Candidates = @(
        'C:\Program Files (x86)\Steam\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64',
        'C:\SteamLibrary\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64',
        'D:\Steam\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64',
        'D:\SteamLibrary\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64',
        'E:\SteamLibrary\steamapps\common\PUKEY_GODDESS_SHOT_TRICK\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64'
    )
    foreach ($c in $Candidates) {
        if (Test-Path -LiteralPath $c) {
            $GameBinDir = $c
            break
        }
    }
}

if (-not $GameBinDir -or -not (Test-Path -LiteralPath $GameBinDir)) {
    throw '未自动找到游戏 Binaries\Win64 目录，请通过参数指定：.\uninstall.ps1 -GameBinDir "<你的游戏目录>\PUKEY_GODDESS_SHOT_TRICK\Binaries\Win64"'
}

$Files = @('version.dll', 'GlassRevealMod.ini', 'GlassRevealMod.log')
foreach ($f in $Files) {
    $p = Join-Path $GameBinDir $f
    if (Test-Path -LiteralPath $p) {
        Remove-Item -LiteralPath $p -Force
        Write-Host "Removed: $p"
    }
}

Write-Host 'Uninstall complete. Game restored to vanilla state.'
