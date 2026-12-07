param(
    [ValidateSet('Install', 'Uninstall')][string]$Action = 'Install',
    [string]$GamePath
)

$ErrorActionPreference = 'Stop'
$packageRoot = $PSScriptRoot
$stateName = '.crimson-chinese-install.json'
$appId = '5237110'

function Find-GamePath {
    $steamPaths = @(
        (Get-ItemProperty 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction SilentlyContinue).SteamPath,
        (Get-ItemProperty 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam' -Name InstallPath -ErrorAction SilentlyContinue).InstallPath,
        (Join-Path ${env:ProgramFiles(x86)} 'Steam')
    ) | Where-Object { $_ } | Select-Object -Unique

    $libraries = foreach ($steamPath in $steamPaths) {
        $steamPath
        $foldersFile = Join-Path $steamPath 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $foldersFile) {
            $folders = [IO.File]::ReadAllText($foldersFile)
            foreach ($hit in [regex]::Matches($folders, '(?m)^\s*"path"\s+"(?<dir>[^\r\n"]+)"')) {
                $hit.Groups['dir'].Value.Replace('\\', '\')
            }
        }
    }

    $paths = @(
        foreach ($library in $libraries | Select-Object -Unique) {
            $steamApps = Join-Path $library 'steamapps'
            $manifest = Join-Path $steamApps "appmanifest_$appId.acf"
            if (!(Test-Path -LiteralPath $manifest)) { continue }
            $match = [regex]::Match([IO.File]::ReadAllText($manifest), '(?m)^\s*"installdir"\s+"(?<dir>[^/\\:\r\n"]+)"')
            if (!$match.Success) { continue }
            $candidate = Join-Path (Join-Path $steamApps 'common') $match.Groups['dir'].Value
            if (Test-Path -LiteralPath (Join-Path $candidate 'CrimsonPandemic.exe')) {
                (Resolve-Path -LiteralPath $candidate).Path
            }
        }
    ) | Select-Object -Unique
    if (@($paths).Count -eq 1) { return @($paths)[0] }
    if ($paths) { $paths | ForEach-Object { Write-Host $_ } }
    return Read-Host 'Enter the full path to the CRIMSON PANDEMIC Demo folder'
}

function Resolve-GameFile([string]$RelativePath) {
    if ([IO.Path]::IsPathRooted($RelativePath) -or $RelativePath -match '(^|[/\\])\.\.([/\\]|$)') {
        throw "Invalid relative path: $RelativePath"
    }
    $fullPath = [IO.Path]::GetFullPath((Join-Path $gameRoot $RelativePath))
    if (!$fullPath.StartsWith($gamePrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Path outside the game folder: $RelativePath"
    }
    $ancestor = $fullPath
    while ($ancestor -ne $gameRoot) {
        if (Test-Path -LiteralPath $ancestor) {
            $item = Get-Item -LiteralPath $ancestor -Force
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "The package cannot manage a linked path: $ancestor"
            }
        }
        $ancestor = Split-Path -Parent $ancestor
    }
    return $fullPath
}

if (!$GamePath) { $GamePath = Find-GamePath }
$gameRoot = (Resolve-Path -LiteralPath $GamePath.Trim('"')).Path.TrimEnd('\')
$gamePrefix = $gameRoot + '\'
$gameExe = Join-Path $gameRoot 'CrimsonPandemic.exe'
if (!(Test-Path -LiteralPath $gameExe -PathType Leaf)) { throw "Could not find CrimsonPandemic.exe in $gameRoot" }
if (Get-Process -Name CrimsonPandemic -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $gameExe }) {
    throw 'Close CRIMSON PANDEMIC Demo before continuing.'
}

$stateFile = Resolve-GameFile $stateName
if ($Action -eq 'Uninstall') {
    if (!(Test-Path -LiteralPath $stateFile)) { throw 'No installation record was found in this game folder.' }
    $state = Get-Content -LiteralPath $stateFile -Raw | ConvertFrom-Json
    if ($state.package -ne 'local.crimsonpandemic.zh-hans') { throw 'Invalid installation record.' }
    $remaining = @()
    foreach ($entry in $state.files) {
        if ($entry.path -notmatch '^(CrimsonChinese[/\\](zh-Hans\.bin|NotoSansSC\.ttf)|version\.dll)$') {
            throw "Unexpected path in the installation record: $($entry.path)"
        }
        $path = Resolve-GameFile $entry.path
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) { continue }
        if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $entry.sha256) {
            $remaining += $entry
            Write-Warning "Kept a changed file: $($entry.path)"
            continue
        }
        Remove-Item -LiteralPath $path -Force
    }
    if ($remaining.Count) {
        $state.files = $remaining
        $state | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $stateFile -Encoding UTF8
    } else {
        Remove-Item -LiteralPath $stateFile -Force
    }
    Write-Host "Chinese mod removed from $gameRoot"
    return
}

if (Test-Path -LiteralPath $stateFile) { throw 'This game folder already has this mod. Uninstall the previous copy first.' }
$release = Get-Content -LiteralPath (Join-Path $packageRoot 'release.json') -Raw | ConvertFrom-Json
$gameAssembly = Resolve-GameFile 'GameAssembly.dll'
if (!(Test-Path -LiteralPath $gameAssembly) -or (Get-FileHash -LiteralPath $gameAssembly -Algorithm SHA256).Hash -ne $release.gameAssemblySha256) {
    throw "This package was built for Steam Demo build $($release.steamBuild), App ID $appId. The game assembly does not match."
}
$payload = Join-Path $packageRoot 'payload'
$plan = foreach ($relative in 'version.dll', 'CrimsonChinese\zh-Hans.bin', 'CrimsonChinese\NotoSansSC.ttf') {
    $source = Join-Path $payload $relative
    if (!(Test-Path -LiteralPath $source -PathType Leaf)) { throw "Extract the complete ZIP. Missing: $relative" }
    $target = Resolve-GameFile $relative
    if (Test-Path -LiteralPath $target) { throw "A file from another installation already exists: $relative" }
    [pscustomobject]@{ Source = $source; FullPath = $target; RelativePath = $relative }
}

$installed = @()
try {
    foreach ($file in $plan) {
        $targetFolder = Split-Path -Parent $file.FullPath
        $null = New-Item -ItemType Directory -Path $targetFolder -Force
        [IO.File]::Copy($file.Source, $file.FullPath, $false)
        $installed += [pscustomobject]@{ path = $file.RelativePath; sha256 = (Get-FileHash -LiteralPath $file.FullPath -Algorithm SHA256).Hash }
    }
    @{ package = 'local.crimsonpandemic.zh-hans'; steamBuild = $release.steamBuild; files = $installed } |
        ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $stateFile -Encoding UTF8
} catch {
    foreach ($entry in $installed) {
        Remove-Item -LiteralPath (Resolve-GameFile $entry.path) -Force -ErrorAction SilentlyContinue
    }
    throw
}
Write-Host 'Installed. Start CRIMSON PANDEMIC Demo and choose Simplified Chinese in the Language dropdown.'
