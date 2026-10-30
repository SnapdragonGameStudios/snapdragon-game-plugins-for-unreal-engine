# Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
# SPDX-License-Identifier: BSD-3-Clause

<#
.SYNOPSIS
    Wires the LLMPipelines plugin into an existing Unreal Engine project.
.DESCRIPTION
    Run from inside this plugin's own folder -- it locates itself from its own path, so
    it works wherever this plugin ends up (clone, submodule, or junction). Creates a
    directory junction for the LLMPipelines plugin in the target project (skipped if the
    plugin was cloned directly into that project's Plugins folder), then prints the
    remaining manual steps (Build.cs dependency, optional provider flags, QAIRT plugin,
    Android allocator fix). Safe to re-run (idempotent).
    Requires a C++ project -- Blueprint-only projects must be converted first
    (the script detects this and prints instructions if needed).
.PARAMETER ProjectPath
    Path to the target .uproject file, or the directory that contains it.
.EXAMPLE
    .\add-to-project.ps1 -ProjectPath "C:\MyGame"
#>
param(
    [Parameter(Mandatory)]
    [string]$ProjectPath
)

$ErrorActionPreference = "Stop"

$LLMPlugin    = Split-Path -Parent $MyInvocation.MyCommand.Path

# --- [1/2] Validate ---

Write-Host "[1/2] Validating project..." -ForegroundColor Cyan

if ($ProjectPath -match '\.uproject$') {
    if (-not (Test-Path $ProjectPath)) {
        Write-Host "      [ERROR] .uproject file not found: $ProjectPath" -ForegroundColor Red
        exit 1
    }
    $UProjectFile = $ProjectPath
} else {
    $found = @(Get-Item (Join-Path $ProjectPath "*.uproject") -ErrorAction SilentlyContinue)
    if ($found.Count -eq 0) {
        Write-Host "      [ERROR] No .uproject file found in: $ProjectPath" -ForegroundColor Red
        exit 1
    }
    if ($found.Count -gt 1) {
        Write-Host "      [ERROR] Multiple .uproject files found in: $ProjectPath" -ForegroundColor Red
        Write-Host "              Pass the exact .uproject path instead." -ForegroundColor Yellow
        exit 1
    }
    $UProjectFile = $found[0].FullName
}

$ProjectRoot = Split-Path -Parent $UProjectFile
$ProjectName = [System.IO.Path]::GetFileNameWithoutExtension($UProjectFile)
Write-Host "      Project: $ProjectName" -ForegroundColor White

$isBlueprintOnly = -not (Test-Path (Join-Path $ProjectRoot "Source"))
if ($isBlueprintOnly) {
    Write-Host "      [NOTE] Blueprint-only project -- setup will complete." -ForegroundColor Yellow
    Write-Host "             C++ conversion instructions will be shown at the end." -ForegroundColor Yellow
}

$ProjectPlugins = Join-Path $ProjectRoot "Plugins"
New-Item -ItemType Directory -Path $ProjectPlugins -Force | Out-Null

# --- [2/2] Junction: LLMPipelines ---

$LLMJunction = Join-Path $ProjectPlugins "LLMPipelines"
$alreadyInPlace = (Test-Path -LiteralPath $LLMJunction) -and
    ((Get-Item -LiteralPath $LLMJunction).FullName -eq (Get-Item -LiteralPath $LLMPlugin).FullName)

if ($alreadyInPlace) {
    Write-Host "[2/2] Plugin already present at $LLMJunction -- no junction needed." -ForegroundColor Cyan
} else {
    Write-Host "[2/2] Creating junction: $LLMJunction -> $LLMPlugin" -ForegroundColor Cyan
    if (Test-Path -LiteralPath $LLMJunction) { Remove-Item -LiteralPath $LLMJunction -Force -Recurse }
    cmd /c mklink /J "$LLMJunction" "$LLMPlugin" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "mklink /J failed: $LLMJunction -> $LLMPlugin" }
}

$qairtPresent = Test-Path (Join-Path $ProjectPlugins "QAIRT\QAIRT.uplugin")

# --- Done ---

Write-Host ""
Write-Host "Setup complete." -ForegroundColor Green
Write-Host "  Open $ProjectName.uproject and build." -ForegroundColor White

if ($isBlueprintOnly) {
    Write-Host ""
    Write-Host "  Blueprint-only project detected -- LLMPipelines is a C++ plugin that must be" -ForegroundColor Yellow
    Write-Host "  compiled. Convert to a C++ project first:" -ForegroundColor Yellow
    Write-Host "    1. Open $ProjectName.uproject in Unreal Editor." -ForegroundColor White
    Write-Host "       If UE prompts to rebuild plugins, click No to open the editor anyway." -ForegroundColor White
    Write-Host "    2. File -> New C++ Class -> None (Empty C++) -> Create Class (any name)." -ForegroundColor White
    Write-Host "       UE auto-generates project files and opens your IDE." -ForegroundColor White
    Write-Host "    3. Build from your IDE (Visual Studio / Rider)." -ForegroundColor White
    Write-Host "       This compiles the plugin as part of the initial game build." -ForegroundColor White
} else {
    Write-Host ""
    Write-Host "  C++ project detected -- also add to your module's Build.cs:" -ForegroundColor White
    Write-Host "    PublicDependencyModuleNames.Add(`"LLMPipelines`");" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "  Enable it in your .uproject's Plugins list:" -ForegroundColor White
    Write-Host "    { `"Name`": `"LLMPipelines`", `"Enabled`": true }" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "  If targeting Android, add to your game's .Target.cs (prevents MTE allocator-mismatch crashes):" -ForegroundColor White
    Write-Host "    if (Target.Platform == UnrealTargetPlatform.Android)" -ForegroundColor Cyan
    Write-Host "    {" -ForegroundColor Cyan
    Write-Host "        bOverrideBuildEnvironment = true;" -ForegroundColor Cyan
    Write-Host "        StaticAllocator = StaticAllocatorType.Ansi;" -ForegroundColor Cyan
    Write-Host "    }" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "  Optional providers -- enable whichever you plan to use:" -ForegroundColor White
    Write-Host ""
    Write-Host "    Genie provider (Qualcomm-accelerated on-device LLM inference):" -ForegroundColor White
    if ($qairtPresent) {
        Write-Host "      1. QAIRT plugin already present at Plugins/QAIRT." -ForegroundColor White
    } else {
        Write-Host "      1. Obtain the QAIRT plugin, place it at Plugins/QAIRT, and follow" -ForegroundColor White
        Write-Host "         its own README to install the AI Runtime SDK." -ForegroundColor White
    }
    Write-Host "      2. Enable it in your .uproject's Plugins list:" -ForegroundColor White
    Write-Host "           { `"Name`": `"QAIRT`", `"Enabled`": true }" -ForegroundColor Cyan
    Write-Host "      3. Add to Build.cs:" -ForegroundColor White
    Write-Host "           System.Environment.SetEnvironmentVariable(`"LLMP_ENABLE_GENIE_PROVIDER`", `"1`");" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "    VectorDB provider (local vector search for RAG):" -ForegroundColor White
    Write-Host "      Add to Build.cs:" -ForegroundColor White
    Write-Host "           System.Environment.SetEnvironmentVariable(`"LLMP_ENABLE_VECTORDB_PROVIDER`", `"1`");" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "  Tip: this printed output can be fed to a coding agent to help automate" -ForegroundColor DarkGray
    Write-Host "  the remaining Build.cs/.Target.cs/.uproject edits above." -ForegroundColor DarkGray
}
