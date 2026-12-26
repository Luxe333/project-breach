# Regenerates everything under /Game/Tac in headless editor processes.
#   powershell -ExecutionPolicy Bypass -File Tools\BuildContent.ps1 [step ...]
# Without steps the whole pipeline runs. See Tools\ContentBuild\README.md.
# Close the editor first when rebuilding assets it has open.
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Steps)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Find-Engine.ps1')
$editor = Join-Path (Find-Engine) 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

function Invoke-Pass([string]$Arguments, [string]$LogName) {
    $log = Join-Path $root "Saved\Logs\$LogName.log"
    $list = "`"$root\FPSgame.uproject`" $Arguments -unattended -nosplash -nosound `"-abslog=$log`""
    $process = Start-Process -FilePath $editor -ArgumentList $list -PassThru -Wait -WindowStyle Hidden
    Select-String -Path $log -Pattern '\[content\]|LogPython: Error|Traceback|Fatal error' |
        Where-Object { $_.Line -notmatch 'LogInit: Display' } |
        ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' } | Select-Object -Last 120 | Write-Output
    $script:failed = (Select-String -Path $log -Pattern 'LogPython: Error|LogPythonScriptCommandlet: Error|Fatal error' -Quiet) -or ($process.ExitCode -ne 0)
}

# Niagara systems cannot be replaced while data assets refer to them, so the generated files go first. The references
# are by path and resolve again as soon as the new systems exist.
if ($Steps.Count -eq 0 -or $Steps -contains 'fx') {
    Remove-Item -Path (Join-Path $root 'Content\Tac\FX\NS_*.uasset') -ErrorAction SilentlyContinue
}

# The commandlet resolves relative paths against the engine folder, and its parser cannot nest quotes. The steps
# therefore travel in an environment variable.
if (-not ($Steps.Count -eq 1 -and $Steps[0] -eq 'navigation')) {
    $script = (Join-Path $root 'Tools\ContentBuild\build_all.py') -replace '\\', '/'
    $env:TAC_CONTENT_STEPS = ($Steps | Where-Object { $_ -ne 'navigation' }) -join ' '
    Invoke-Pass "-run=pythonscript `"-script=$script`" -allowcommandletrendering" 'ContentBuild'
    if ($script:failed) { exit 1 }
}

# Navigation needs an editor that ticks, which a commandlet does not.
if ($Steps.Count -eq 0 -or $Steps -contains 'maps' -or $Steps -contains 'navigation') {
    $env:TAC_SCRIPT = (Join-Path $root 'Tools\ContentBuild\bake_navigation.py') -replace '\\', '/'
    Invoke-Pass "`"-ExecCmds=py exec(open(__import__('os').environ['TAC_SCRIPT']).read())`" -nullrhi -nolivecoding" 'ContentBuildNavigation'
    if ($script:failed) { exit 1 }
}
exit 0
