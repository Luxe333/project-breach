# Copies Epic's template assets, which this project uses but may not share, from your own Unreal Engine 5.9.
# Files that are already in the project are left alone.
#   powershell -ExecutionPolicy Bypass -File Tools\Get-EpicContent.ps1 [-Engine "D:\UE_5.9"]
param([string]$Engine)
$ErrorActionPreference = 'Stop'
$content = Join-Path (Split-Path $PSScriptRoot) 'Content'

if (-not $Engine) {
    $list = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $list) {
        $Engine = (Get-Content $list -Raw | ConvertFrom-Json).InstallationList |
            Where-Object { $_.AppName -like 'UE_5.9*' } | Select-Object -First 1 -ExpandProperty InstallLocation
    }
}
if (-not $Engine) {
    # Engines registered some other way, such as one built from source
    $builds = Get-ItemProperty 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    $folders = @($builds.PSObject.Properties | Where-Object { $_.Name -notlike 'PS*' } | ForEach-Object { $_.Value })
    $folders += (Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue).InstalledDirectory
    $Engine = $folders | Where-Object { $_ } | Where-Object {
        $version = Join-Path $_ 'Engine\Build\Build.version'
        (Test-Path $version) -and ((Get-Content $version -Raw | ConvertFrom-Json).MajorVersion -eq 5) -and ((Get-Content $version -Raw | ConvertFrom-Json).MinorVersion -eq 9)
    } | Select-Object -First 1
}
if (-not $Engine -or -not (Test-Path (Join-Path $Engine 'Templates'))) {
    throw 'Unreal Engine 5.9 was not found. Pass its folder with -Engine, and check that it was installed with Templates and Feature Packs.'
}

# Folder in Templates -> folder in Content
$sources = @(
    @('TemplateResources\High\Characters\Content', 'Characters'),
    @('TemplateResources\High\Input\Content', 'Input'),
    @('TemplateResources\High\LevelPrototyping\Content', 'LevelPrototyping')
)

$copied = 0
foreach ($pair in $sources) {
    $from = Join-Path $Engine "Templates\$($pair[0])"
    if (-not (Test-Path $from)) { throw "Missing $from. Install Templates and Feature Packs for Unreal Engine 5.9 in the Epic Games Launcher." }
    foreach ($file in Get-ChildItem -LiteralPath $from -Recurse -File) {
        $target = Join-Path $content (Join-Path $pair[1] $file.FullName.Substring($from.Length + 1))
        if (Test-Path -LiteralPath $target) { continue }
        New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
        $copied++
    }
}
"Copied $copied files from $Engine."
