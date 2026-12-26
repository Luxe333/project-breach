# Locates Unreal Engine 5.9: UE_ROOT, then the per-user and machine registrations, then the launcher manifest.
function Find-Engine {
    $candidates = @($env:UE_ROOT)
    $builds = Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
    if ($builds) { $candidates += $builds.'5.9' }
    $machine = Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue
    if ($machine) { $candidates += $machine.InstalledDirectory }
    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $manifest) {
        $candidates += ((Get-Content $manifest -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' }).InstallLocation
    }
    foreach ($path in $candidates) {
        if ($path -and (Test-Path "$path\Engine\Binaries\Win64\UnrealEditor-Cmd.exe")) { return $path }
    }
    throw 'Unreal Engine 5.9 not found. Set UE_ROOT to its folder.'
}
