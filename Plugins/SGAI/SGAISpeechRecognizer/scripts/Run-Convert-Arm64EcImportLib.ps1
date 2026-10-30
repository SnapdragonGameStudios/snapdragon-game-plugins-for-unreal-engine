# Launch-Convert-Arm64EcImportLib.ps1

$ErrorActionPreference = 'Stop'

# Hardcoded build input directory
$inputlib = '..\Source\VoiceAIASR\ThirdParty\VoiceAIASRLib\lib\windows\ARM64X\WhisperComponent.lib'
$outputlib = '..\Source\VoiceAIASR\ThirdParty\VoiceAIASRLib\lib\windows\x64\WhisperComponent.lib'

# Actual build script
$buildScript = Join-Path $PSScriptRoot 'Convert-Arm64EcImportLib.ps1'

if (-not (Test-Path $buildScript)) {
    throw "Build script was not found: $buildScript"
}

# Locate vswhere.exe
$vswhere = Join-Path ${env:ProgramFiles(x86)} `
    'Microsoft Visual Studio\Installer\vswhere.exe'

if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe was not found. Is Visual Studio installed?"
}

# Find the latest Visual Studio installation
$vsInstallPath = & $vswhere `
    -latest `
    -products '*' `
    -property installationPath

$vsInstallPath = $vsInstallPath.Trim()

if ([string]::IsNullOrWhiteSpace($vsInstallPath)) {
    throw "No Visual Studio installation was found."
}

Write-Host "Visual Studio: $vsInstallPath" -ForegroundColor DarkGray

# Import Visual Studio Developer PowerShell support
$devShellModule = Join-Path $vsInstallPath `
    'Common7\Tools\Microsoft.VisualStudio.DevShell.dll'

if (-not (Test-Path $devShellModule)) {
    throw "Visual Studio Developer PowerShell module was not found: $devShellModule"
}

Import-Module $devShellModule

# Enter the Visual Studio Developer PowerShell environment
Enter-VsDevShell `
    -VsInstallPath $vsInstallPath `
    -SkipAutomaticLocation

Write-Host "Running Build.ps1 with InputDir: $inputDir" -ForegroundColor Cyan

# Run the actual build script
& $buildScript -InputLib $inputlib -OutputLib $outputlib