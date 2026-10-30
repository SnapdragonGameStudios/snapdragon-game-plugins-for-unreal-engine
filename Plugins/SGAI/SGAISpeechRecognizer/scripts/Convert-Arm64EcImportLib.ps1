<#
.SYNOPSIS
Converts an ARM64EC import library (.lib) into an x64 import library for the same DLL.

.DESCRIPTION
ARM64EC exported code uses the x64 calling convention and x64 name mangling, so an
ARM64EC export is directly callable from a pure x64 image. Producing an x64 import
library is therefore a metadata-only operation - the DLL is never touched.

The conversion runs in three steps:
  1. dumpbin /exports  - recover the exported symbol names.
  2. dumpbin /headers  - recover the real DLL name and each symbol's code/data type
                         from the short-form import members (authoritative).
  3. lib.exe /def:... /machine:x64 - emit a standard x64 import library.

ARM64EC mangled names carry a "$$h" tag that the x64 mangling does not. Every
occurrence is stripped so the emitted names match what an x64 linker resolves,
e.g. ??0InputStream@WhisperFunction@@$$hQEAA@XZ becomes
     ??0InputStream@WhisperFunction@@QEAA@XZ

.PARAMETER InputLib
The ARM64EC/ARM64X .lib file to convert. Must exist.

.PARAMETER OutputLib
Destination path for the generated x64 .lib. The parent directory is created if
needed. Refuses to overwrite an existing file unless -Force is specified.

.PARAMETER DllName
Override the LIBRARY name written into the generated .def. This is the name the
loader will bind to at runtime, so it must match the DLL's actual filename. When
omitted it is taken from the import members, falling back to the input lib's
basename with a .dll extension.

.PARAMETER KeepDef
Preserve the intermediate .def next to -OutputLib instead of deleting it.

.PARAMETER KeepExp
Preserve the .exp file lib.exe emits as a side effect.

.PARAMETER Force
Overwrite -OutputLib if it already exists.

.EXAMPLE
.\Convert-Arm64EcImportLib.ps1 -InputLib lib\windows\ARM64X\WhisperComponent.lib `
  -OutputLib lib\windows\x64\WhisperComponent.lib -Force
#>

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string] $InputLib,

    [Parameter(Mandatory = $true)]
    [string] $OutputLib,

    [Parameter(Mandatory = $false)]
    [string] $DllName,

    [switch] $KeepDef,
    [switch] $KeepExp,
    [switch] $Force
)

$ErrorActionPreference = 'Stop'

# ARM64EC mangled names carry a "$$h" tag absent from the x64 mangling. It is not
# always adjacent to the "@@" name terminator (free functions and template forms
# place it elsewhere), so strip every occurrence rather than one anchored pattern.
function ConvertTo-X64SymbolName {
    param([string] $SymbolName)
    return ($SymbolName -replace '\$\$h', '')
}

function Resolve-VsTool {
    param([Parameter(Mandatory = $true)][string] $ToolName)

    # A Developer Command Prompt already has these on PATH.
    $onPath = Get-Command $ToolName -CommandType Application -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($onPath) { return $onPath.Source }

    $vsWhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vsWhere)) {
        throw "$ToolName not found on PATH, and vswhere.exe not found at '$vsWhere'. Run this from a Developer Command Prompt."
    }

    $found = & $vsWhere -latest -products * -find "VC\Tools\MSVC\*\bin\Hostx64\x64\$ToolName" |
        Select-Object -Last 1
    if (-not $found) {
        throw "$ToolName not found on PATH, and vswhere found no MSVC toolset providing it."
    }
    return $found
}

# Invokes a native tool and returns its output lines, shielding the caller from
# PowerShell 5.1's habit of turning native stderr into a terminating error.
function Invoke-NativeTool {
    param(
        [Parameter(Mandatory = $true)][string] $Exe,
        [Parameter(Mandatory = $true)][string[]] $Arguments
    )

    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $output = & $Exe @Arguments
        return [pscustomobject]@{
            ExitCode = $LASTEXITCODE
            Lines    = @($output)
        }
    }
    finally {
        $ErrorActionPreference = $previous
    }
}

# Decides code vs data from the undecorated form dumpbin prints beside a mangled
# symbol. A function's readable form always ends in a parameter list; a variable's
# never does:
#   (public: __cdecl WhisperFunction::InputStream::InputStream(void))  -> code
#   (public: static int const WhisperFunction::...::CODE_VALID_TOKEN)  -> data
#
# Only consulted when the import members are unavailable. Do not be tempted to read
# the mangled name instead: MSVC emits numeric back-references for repeated name
# fragments, so a digit can follow "@@" in any signature carrying a template
# (e.g. ...@std@@V?$allocator@D@2@@...), which misreads ordinary functions as data.
function Get-SymbolTypeFromUndecoratedName {
    param([string] $UndecoratedName)

    if ([string]::IsNullOrWhiteSpace($UndecoratedName)) { return 'code' }

    $text = $UndecoratedName.Trim()

    # dumpbin wraps the whole undecorated form in parentheses; unwrap it first.
    if ($text.StartsWith('(') -and $text.EndsWith(')')) {
        $text = $text.Substring(1, $text.Length - 2).Trim()
    }

    # On member functions, cv- and ref-qualifiers follow the parameter list.
    $text = ($text -replace '(\s+(const|volatile))+\s*$', '').Trim()
    $text = ($text -replace '\s*&&?\s*$', '').Trim()

    if ($text.EndsWith(')')) { return 'code' }
    return 'data'
}

# Parses "dumpbin /exports" output. For a .lib this is an "Exports" section listing
# one symbol per line, followed for mangled symbols by the undecorated form:
#
#         ordinal    name
#
#                    #whisper_create
#                    ??0InputStream@WhisperFunction@@$$hQEAA@XZ (public: __cdecl ...)
function Get-ExportedSymbol {
    # Not Mandatory: dumpbin output contains blank lines, and mandatory binding
    # rejects empty string elements inside a [string[]].
    param(
        [AllowNull()]
        [AllowEmptyCollection()]
        [AllowEmptyString()]
        [string[]] $Lines
    )

    $symbols = New-Object System.Collections.Generic.List[object]
    $inExports = $false

    foreach ($line in $Lines) {
        if ($line -match '^\s*Exports\s*$') {
            $inExports = $true
            Write-Verbose 'Entered an Exports section'
            continue
        }
        if (-not $inExports) { continue }

        # dumpbin closes the dump with a Summary section.
        if ($line -match '^\s*Summary\s*$') {
            $inExports = $false
            continue
        }

        # The blank line separating the column header from the first entry arrives
        # before any symbol, so a blank line only terminates the table once we have
        # started collecting.
        if ($line -match '^\s*$') {
            if ($symbols.Count -gt 0) { $inExports = $false }
            continue
        }

        # Column header, e.g. "ordinal    name" or "ordinal hint RVA name".
        if ($line -match '^\s*ordinal\b') { continue }

        # Capture into a local Match so nothing downstream can clobber $Matches.
        # Anything trailing the symbol is its undecorated form, used to tell code
        # from data when the import members cannot be read.
        $entry = [regex]::Match($line, '^\s+(?<sym>\S+)(?<undecorated>.*)$')
        if (-not $entry.Success) { continue }
        $symbolName = $entry.Groups['sym'].Value
        $undecorated = $entry.Groups['undecorated'].Value

        # "#name" is the native-ARM64 entry point for the export "name". An x64
        # caller binds to the bare EC name instead, so these aliases are dropped.
        if ($symbolName.StartsWith('#')) {
            Write-Verbose "Skipping native-ARM64 entry alias: $symbolName"
            continue
        }

        # A .lib export table carries no ordinals; keep the parse tolerant in case a
        # DLL is ever passed instead, where the ordinal is the first column.
        $ordinal = $null
        $ordinalMatch = [regex]::Match($line, '^\s+(?<ord>\d+)\s+\S')
        if ($ordinalMatch.Success) {
            $ordinal = [int]$ordinalMatch.Groups['ord'].Value
        }

        $symbols.Add([pscustomobject]@{
            SymbolName  = $symbolName
            Ordinal     = $ordinal
            Undecorated = $undecorated
        })
    }

    return $symbols
}

# Parses "dumpbin /headers" output. Each short-form import member reports the DLL it
# belongs to and whether the symbol is code or data:
#
#   Machine      : A641 (ARM64EC)
#   DLL name     : WhisperComponent.dll
#   Symbol name  : ??0InputStream@WhisperFunction@@$$hQEAA@XZ
#   Type         : code
#
# Returns the DLL name plus a normalized-symbol -> "code"/"data" map. Symbol names
# are normalized so lookups match the names emitted from the /exports pass.
function Get-ImportMemberInfo {
    # See Get-ExportedSymbol: blank lines in the input rule out Mandatory binding.
    param(
        [AllowNull()]
        [AllowEmptyCollection()]
        [AllowEmptyString()]
        [string[]] $Lines
    )

    $types = @{}
    $dllNames = New-Object System.Collections.Generic.List[string]
    $pendingSymbol = $null

    foreach ($line in $Lines) {
        $dllMatch = [regex]::Match($line, '^\s*DLL name\s*:\s*(?<dll>\S.*?)\s*$')
        if ($dllMatch.Success) {
            $dllNames.Add($dllMatch.Groups['dll'].Value)
            continue
        }

        $symbolMatch = [regex]::Match($line, '^\s*Symbol name\s*:\s*(?<sym>\S.*?)\s*$')
        if ($symbolMatch.Success) {
            $raw = $symbolMatch.Groups['sym'].Value -replace '^__imp_', ''
            $pendingSymbol = ConvertTo-X64SymbolName $raw
            continue
        }

        $typeMatch = [regex]::Match($line, '^\s*Type\s*:\s*(?<type>code|data)\s*$')
        if ($typeMatch.Success -and $pendingSymbol) {
            $types[$pendingSymbol] = $typeMatch.Groups['type'].Value
            $pendingSymbol = $null
        }
    }

    $distinctDlls = @($dllNames | Sort-Object -Unique)
    return [pscustomobject]@{
        DllNames = $distinctDlls
        Types    = $types
    }
}

# ---------------------------------------------------------------------------
# Validate inputs
# ---------------------------------------------------------------------------

$resolvedInput = (Resolve-Path -LiteralPath $InputLib).Path
if (-not (Test-Path -LiteralPath $resolvedInput -PathType Leaf)) {
    throw "InputLib is not a file: $resolvedInput"
}

$resolvedOutput = [System.IO.Path]::GetFullPath($OutputLib)
$outputParent = Split-Path -Parent $resolvedOutput
if (-not (Test-Path -LiteralPath $outputParent)) {
    New-Item -ItemType Directory -Path $outputParent -Force | Out-Null
}
if ((Test-Path -LiteralPath $resolvedOutput) -and -not $Force) {
    throw "OutputLib already exists: $resolvedOutput (use -Force to overwrite)"
}

$dumpbin = Resolve-VsTool -ToolName 'dumpbin.exe'
$libExe = Resolve-VsTool -ToolName 'lib.exe'
Write-Verbose "dumpbin: $dumpbin"
Write-Verbose "lib.exe: $libExe"

# ---------------------------------------------------------------------------
# Recover exports
# ---------------------------------------------------------------------------

Write-Host "Reading exports from $resolvedInput"
$exportsRun = Invoke-NativeTool -Exe $dumpbin -Arguments @('/nologo', '/exports', $resolvedInput)
if ($exportsRun.ExitCode -ne 0) {
    throw "dumpbin /exports failed with exit code $($exportsRun.ExitCode):`n$($exportsRun.Lines -join [Environment]::NewLine)"
}

$symbols = Get-ExportedSymbol -Lines $exportsRun.Lines
if ($symbols.Count -eq 0) {
    throw "No exports found in $resolvedInput - dumpbin /exports reported no export table."
}
Write-Verbose "Recovered $($symbols.Count) export(s) from the export table"

# ---------------------------------------------------------------------------
# Recover DLL name and code/data types from the import members
# ---------------------------------------------------------------------------

$memberInfo = [pscustomobject]@{ DllNames = @(); Types = @{} }
$headersRun = Invoke-NativeTool -Exe $dumpbin -Arguments @('/nologo', '/headers', $resolvedInput)
if ($headersRun.ExitCode -eq 0) {
    $memberInfo = Get-ImportMemberInfo -Lines $headersRun.Lines
    Write-Verbose "Import members: $($memberInfo.Types.Count) typed symbol(s), DLL name(s): $($memberInfo.DllNames -join ', ')"
    if ($memberInfo.Types.Count -eq 0) {
        Write-Warning "dumpbin /headers reported no typed import members; code/data will be read from the undecorated names instead."
    }
} else {
    Write-Warning "dumpbin /headers failed with exit code $($headersRun.ExitCode); code/data will be read from the undecorated names instead."
}

# Resolve the DLL name. This is what the loader binds to at runtime, so an override
# always wins; otherwise trust the import members, and fall back to the lib basename.
$resolvedDllName = $null
if ($DllName) {
    $resolvedDllName = $DllName
    Write-Verbose "Using DLL name from -DllName: $resolvedDllName"
} elseif ($memberInfo.DllNames.Count -eq 1) {
    $resolvedDllName = $memberInfo.DllNames[0]
    Write-Verbose "Using DLL name from import members: $resolvedDllName"
} elseif ($memberInfo.DllNames.Count -gt 1) {
    throw "Import members name more than one DLL ($($memberInfo.DllNames -join ', ')). Pass -DllName to choose."
} else {
    $resolvedDllName = [System.IO.Path]::GetFileNameWithoutExtension($resolvedInput) + '.dll'
    Write-Warning "No DLL name found in the import members; assuming '$resolvedDllName' from the lib filename. Pass -DllName if that is wrong."
}

# ---------------------------------------------------------------------------
# Normalize, classify, de-duplicate
# ---------------------------------------------------------------------------

$seen = @{}
$exports = New-Object System.Collections.Generic.List[object]
$dataCount = 0

foreach ($symbol in $symbols) {
    $name = ConvertTo-X64SymbolName $symbol.SymbolName
    if ($name -ne $symbol.SymbolName) {
        Write-Verbose "Normalized $($symbol.SymbolName) -> $name"
    }

    # Stripping $$h can collapse an EC name onto a plain one already collected.
    if ($seen.ContainsKey($name)) {
        Write-Verbose "Duplicate after normalization, skipping: $name"
        continue
    }
    $seen[$name] = $true

    # The import members are authoritative. Without them, read the undecorated form
    # printed beside the symbol; a plain C export with no undecorated form is code.
    if ($memberInfo.Types.ContainsKey($name)) {
        $type = $memberInfo.Types[$name]
    } else {
        $type = Get-SymbolTypeFromUndecoratedName $symbol.Undecorated
        Write-Verbose "No import member for $name; read '$type' from the undecorated form"
    }
    if ($type -eq 'data') { $dataCount++ }

    $exports.Add([pscustomobject]@{
        SymbolName = $name
        Ordinal    = $symbol.Ordinal
        Type       = $type
    })
}

Write-Verbose "$($exports.Count) unique export(s) after normalization; $dataCount classified as data"

# ---------------------------------------------------------------------------
# Emit the .def and build the import library
# ---------------------------------------------------------------------------

$defLines = New-Object System.Collections.Generic.List[string]
$defLines.Add("LIBRARY $resolvedDllName")
$defLines.Add('EXPORTS')
foreach ($export in $exports) {
    $entry = "    $($export.SymbolName)"
    if ($export.Type -eq 'data') { $entry += ' DATA' }
    # An "@n" with no NONAME is an ordinal hint; by-name binding still works.
    if ($null -ne $export.Ordinal) { $entry += " @$($export.Ordinal)" }
    $defLines.Add($entry)
}

$defPath = if ($KeepDef) {
    [System.IO.Path]::ChangeExtension($resolvedOutput, '.def')
} else {
    Join-Path $env:TEMP ("convert-arm64ec-{0}.def" -f [System.IO.Path]::GetRandomFileName())
}

Write-Host "Writing $($exports.Count) export(s) to $defPath"
Set-Content -LiteralPath $defPath -Value $defLines -Encoding ASCII

try {
    Write-Host "Building x64 import library: $resolvedOutput"
    $libRun = Invoke-NativeTool -Exe $libExe -Arguments @(
        '/nologo'
        "/def:$defPath"
        '/machine:x64'
        "/out:$resolvedOutput"
    )
    if ($libRun.ExitCode -ne 0) {
        throw "lib.exe failed with exit code $($libRun.ExitCode):`n$($libRun.Lines -join [Environment]::NewLine)"
    }

    if (-not $KeepExp) {
        $expPath = [System.IO.Path]::ChangeExtension($resolvedOutput, '.exp')
        if (Test-Path -LiteralPath $expPath) {
            Remove-Item -LiteralPath $expPath -Force
        }
    }

    Write-Host "Converted $($exports.Count) export(s) ($dataCount data) against $resolvedDllName"
    Write-Host "Output: $resolvedOutput"
}
finally {
    if (-not $KeepDef -and (Test-Path -LiteralPath $defPath)) {
        Remove-Item -LiteralPath $defPath -Force -ErrorAction SilentlyContinue
    }
}
