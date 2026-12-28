# Builds, cooks and packages a standalone game for Windows.
#   powershell -ExecutionPolicy Bypass -File Tools\Package.ps1 [-Config Development|Shipping] [-Output <folder>]
# The result can be copied to any Windows PC and started with FPSgame.exe. Close the editor first.
param(
    [ValidateSet('Development', 'Shipping')][string]$Config = 'Development',
    [string]$Output
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'Find-Engine.ps1')
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (-not $Output) { $Output = Join-Path $root "Builds\$Config" }
$uat = Join-Path (Find-Engine) 'Engine\Build\BatchFiles\RunUAT.bat'

# The maps to cook are listed in Config\DefaultGame.ini. Everything else is found through references.
& $uat BuildCookRun "-project=$root\FPSgame.uproject" -noP4 -utf8output -unattended `
    -target=FPSgame -platform=Win64 "-clientconfig=$Config" `
    -build -nocompileeditor -cook -stage -pak -iostore -compressed -prereqs -package -archive "-archivedirectory=$Output"
exit $LASTEXITCODE
