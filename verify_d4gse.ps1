<#
.SYNOPSIS
    D4GSE Automated Verification Test Suite (TC-01 through TC-08).
.DESCRIPTION
    Comprehensive 8-suite test harness for Democracy 4: Grand Strategy Expansion.
    Validates manifest, 22-column policy schema, mathematical equation bounds for x in [0, 1],
    XML SVG vector icons, complete localization coverage, dilemmas and events schemas,
    scenario configurations, base game non-destructive isolation, and packaging integrity.
    Scales dynamically to support Phase 1 (15 policies) and future 100+ policy expansions.
    Returns exit code 0 on complete pass, exit code 1 on any failure.
#>

[CmdletBinding()]
param(
    [string]$ModPath = "",
    [string]$BasePath = "C:\Program Files (x86)\Steam\steamapps\common\Democracy 4",
    [string]$StagingPath = ""
)

$ErrorActionPreference = "Continue"

# 1. Path Auto-Resolution
if (-not $StagingPath) {
    if ($PSScriptRoot) {
        $StagingPath = $PSScriptRoot
    } else {
        $StagingPath = "c:\Users\damia\OneDrive\Pulpit\mod"
    }
}

if (-not $ModPath) {
    $docs = [Environment]::GetFolderPath([Environment+SpecialFolder]::MyDocuments)
    $candidates = @(
        "C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse",
        (Join-Path $docs "My Games\Democracy4\mods\d4gse"),
        "$env:USERPROFILE\Documents\My Games\Democracy4\mods\d4gse"
    )

    foreach ($cand in $candidates) {
        if (Test-Path (Join-Path $cand "config.txt")) {
            $ModPath = $cand
            break
        }
    }

    if (-not $ModPath) {
        $ModPath = "C:\Users\damia\OneDrive\Dokumenty\My Games\Democracy4\mods\d4gse"
    }
}

$TotalTests = 0
$PassedTests = 0
$FailedTests = 0
$TestResults = [System.Collections.Generic.List[PSObject]]::new()

function Record-TestResult {
    param(
        [string]$TestID,
        [string]$Description,
        [bool]$Success,
        [string]$Details = ""
    )
    $script:TotalTests++
    if ($Success) {
        $script:PassedTests++
        Write-Host "  [PASS] $($TestID): $Description" -ForegroundColor Green
    } else {
        $script:FailedTests++
        Write-Host "  [FAIL] $($TestID): $Description" -ForegroundColor Red
        if ($Details) {
            Write-Host "         Details: $Details" -ForegroundColor DarkRed
        }
    }
    $script:TestResults.Add([PSCustomObject]@{
        TestID = $TestID
        Description = $Description
        Status = if ($Success) { "PASS" } else { "FAIL" }
        Details = $Details
    })
}

function Test-D4Equation {
    param([string]$eq)
    if ([string]::IsNullOrWhiteSpace($eq)) { return $true }
    
    # Check balanced parentheses
    $openParen = ($eq.ToCharArray() | Where-Object { $_ -eq '(' }).Count
    $closeParen = ($eq.ToCharArray() | Where-Object { $_ -eq ')' }).Count
    if ($openParen -ne $closeParen) { return $false }
    
    # Sample evaluation at x = 0.0, 0.25, 0.5, 0.75, 1.0
    foreach ($testVal in @(0.0, 0.25, 0.5, 0.75, 1.0)) {
        try {
            $expr = $eq -replace '\bx\b', "$testVal"
            # Replace semicolon multiplier syntax with multiplication
            $expr = $expr.Replace(";", "*")
            # Replace other variable identifiers with 0.5
            $expr = [regex]::Replace($expr, '\b(?!(?:math|pow)\b)[a-zA-Z_][a-zA-Z0-9_]*\b', "0.5")
            # Replace power syntax
            while ($expr -match '(\([^\(\)]+\)|[0-9\.]+)\^([0-9\.]+)') {
                $b = $matches[1]
                $e = $matches[2]
                $expr = $expr.Replace("$b^$e", "[Math]::Pow($b, $e)")
            }
            $result = [double](Invoke-Expression $expr)
            if ([Double]::IsNaN($result) -or [Double]::IsInfinity($result)) {
                return $false
            }
            # Bounds check: effect magnitude must not exceed extreme bound (|val| <= 5.0)
            if ([Math]::Abs($result) -gt 5.0) {
                return $false
            }
        } catch {
            return $false
        }
    }
    return $true
}

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host " Democracy 4: Grand Strategy Expansion Automated Test Suite " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "Mod Target Directory   : $ModPath" -ForegroundColor Gray
Write-Host "Staging Workspace Path : $StagingPath" -ForegroundColor Gray
Write-Host "Base Game Installation : $BasePath" -ForegroundColor Gray
Write-Host ""

# -----------------------------------------------------------------------------
# TC-01: Manifest & Directory Structure Audit
# -----------------------------------------------------------------------------
Write-Host "==> Executing TC-01: Manifest & Directory Structure Audit..." -ForegroundColor Yellow
$cfgPath = Join-Path $ModPath "config.txt"
$tc01_cfgExists = Test-Path $cfgPath
Record-TestResult "TC-01.1" "Manifest config.txt existence" $tc01_cfgExists

if ($tc01_cfgExists) {
    $cfgContent = Get-Content $cfgPath -Raw
    $hasSection = $cfgContent -match '\[config\]'
    $hasName = $cfgContent -match 'name\s*=\s*d4gse'
    $hasGuiName = $cfgContent -match 'guiname\s*=\s*Democracy 4: Grand Strategy Expansion'
    $hasAuthor = $cfgContent -match 'author\s*=\s*.+'
    $hasDesc = $cfgContent -match 'description\s*=\s*.+'

    Record-TestResult "TC-01.2" "Manifest [config] section" $hasSection
    Record-TestResult "TC-01.3" "Manifest mod ID name = d4gse" $hasName
    Record-TestResult "TC-01.4" "Manifest display title guiname" $hasGuiName
    Record-TestResult "TC-01.5" "Manifest author and description presence" ($hasAuthor -and $hasDesc)
}

$dirsToCheck = @(
    "data\simulation",
    "data\simulation\dilemmas",
    "data\simulation\events",
    "data\missions\d4gse_contemporary",
    "data\svg",
    "translations\English"
)
$allDirsExist = $true
foreach ($d in $dirsToCheck) {
    $targetDir = Join-Path $ModPath $d
    if (-not (Test-Path $targetDir)) {
        $allDirsExist = $false
        break
    }
}
Record-TestResult "TC-01.6" "Required mod directory hierarchy" $allDirsExist

# -----------------------------------------------------------------------------
# TC-02: Policy Schema & Mathematical Equation Bounds
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-02: Policy Schema & Mathematical Equation Bounds..." -ForegroundColor Yellow
$policyCsvPath = Join-Path $ModPath "data\simulation\policies.csv"
$tc02_csvExists = Test-Path $policyCsvPath
Record-TestResult "TC-02.1" "policies.csv existence" $tc02_csvExists

$policyTokens = [System.Collections.Generic.List[string]]::new()

if ($tc02_csvExists) {
    $lines = Get-Content $policyCsvPath | Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
    $headerValid = $lines[0].TrimStart(',').StartsWith("name,slider,flags,opposites,introduce,cancel,raise,lower,department,prereqs,mincost,maxcost,costfunction")
    Record-TestResult "TC-02.2" "policies.csv standardized header columns" $headerValid

    $validDepartments = @("FOREIGNPOLICY", "WELFARE", "ECONOMY", "TAX", "PUBLICSERVICES", "LAWANDORDER", "TRANSPORT")
    $policyRowsValid = $true
    $equationsValid = $true
    $targetsValid = $true
    $invalidReason = ""
    $targetInvalidReason = ""

    # Load Base Game Simulation Symbols for Effect Target Validation
    $baseGameSymbols = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    $simFolder = Join-Path $BasePath "data\simulation"
    if (Test-Path $simFolder) {
        foreach ($simCsv in @("votertypes.csv", "simulation.csv", "situations.csv", "policies.csv")) {
            $simPath = Join-Path $simFolder $simCsv
            if (Test-Path $simPath) {
                Get-Content $simPath | ForEach-Object {
                    if ($_.StartsWith("#,")) {
                        $parts = $_ -split ','
                        if ($parts.Count -gt 1) {
                            $sym = $parts[1].Trim()
                            [void]$baseGameSymbols.Add($sym)
                            if ($simCsv -eq "policies.csv") {
                                [void]$baseGameSymbols.Add("$sym`_cost")
                            }
                        }
                    }
                }
            }
        }
        # Expand voter type sub-variables (e.g. Farmers_freq, StateEmployees_income_fixed)
        $voterCsv = Join-Path $simFolder "votertypes.csv"
        if (Test-Path $voterCsv) {
            Get-Content $voterCsv | ForEach-Object {
                if ($_.StartsWith("#,")) {
                    $vt = ($_ -split ',')[1].Trim()
                    foreach ($suf in @("_freq", "_perc", "_income", "_income_fixed", "_cynicism")) {
                        [void]$baseGameSymbols.Add("$vt$suf")
                    }
                }
            }
        }
    }
    # Load Mod Situations
    $modSitPath = Join-Path $ModPath "data\simulation\situations.csv"
    if (Test-Path $modSitPath) {
        Get-Content $modSitPath | ForEach-Object {
            if ($_.StartsWith("#,")) {
                $sit = ($_ -split ',')[1].Trim()
                [void]$baseGameSymbols.Add($sit)
            }
        }
    }
    # Built-in engine special pseudo-variables
    foreach ($specialVar in @("_security_", "_all_", "_all__income", "_all__income_fixed", "_global_liberalism", "_global_liberalism_", "_global_socialism", "_global_socialism_", "_globaleconomy_", "_effectivedebt_", "_percept_strength", "_percept_trust", "_percept_compassion", "_terrorism", "_terrorism_", "_campaigneffectiveness", "_turnout", "_turnout_retired", "_turnout_youth", "_highincome", "_lowincome", "_middleincome")) {
        [void]$baseGameSymbols.Add($specialVar)
    }

    # Pre-populate all mod policies and mod policy cost neurons into the symbol table
    for ($i = 1; $i -lt $lines.Count; $i++) {
        if ($lines[$i].StartsWith("#,")) {
            $parts = $lines[$i] -split ','
            if ($parts.Count -gt 1) {
                $modP = $parts[1].Trim()
                [void]$baseGameSymbols.Add($modP)
                [void]$baseGameSymbols.Add("$modP`_cost")
            }
        }
    }

    for ($i = 1; $i -lt $lines.Count; $i++) {
        $row = $lines[$i]
        if (-not $row.StartsWith("#,")) {
            $policyRowsValid = $false
            $invalidReason = "Row $i does not start with '#,'"
            break
        }

        # Check for #Effects delimiter
        if (-not ($row -match ',#Effects,')) {
            $policyRowsValid = $false
            $invalidReason = "Row $i missing '#Effects' delimiter"
            break
        }

        # Parse full row respecting quotes
        $pattern = ',(?=(?:[^"]*"[^"]*")*[^"]*$)'
        $allCols = [System.Collections.Generic.List[string]]::new()
        $row -split $pattern | ForEach-Object { $allCols.Add($_.Trim()) }

        # STRICT ASSERTION: #Effects must be at column index 21
        if ($allCols.Count -le 21 -or $allCols[21] -ne "#Effects") {
            $policyRowsValid = $false
            $actualIdx = $allCols.IndexOf("#Effects")
            $tokenName = if ($allCols.Count -gt 1) { $allCols[1] } else { "Row $i" }
            $invalidReason = "Policy $tokenName has '#Effects' at index $actualIdx instead of 21"
            break
        }

        $token = $allCols[1]
        $policyTokens.Add($token)
        $slider = $allCols[2]
        $introduce = [int]$allCols[5]
        $cancel = [int]$allCols[6]
        $raise = [int]$allCols[7]
        $lower = [int]$allCols[8]
        $dept = $allCols[9]
        $mincost = [double]$allCols[11]
        $maxcost = [double]$allCols[12]
        $costfunc = $allCols[13].Trim('"')
        $impl = [int]$allCols[15]
        $minincome = [double]$allCols[16]
        $maxincome = [double]$allCols[17]
        $incomefunc = $allCols[18].Trim('"')

        # Department validation
        if ($dept -notin $validDepartments) {
            $policyRowsValid = $false
            $invalidReason = "Policy $token has invalid department: $dept"
            break
        }

        # PC Cost validation
        if ($introduce -le 0 -or $cancel -le 0 -or $raise -le 0 -or $lower -le 0) {
            $policyRowsValid = $false
            $invalidReason = "Policy $token has non-positive PC costs"
            break
        }

        # Financial monotonicity
        if ($mincost -gt $maxcost -or $minincome -gt $maxincome) {
            $policyRowsValid = $false
            $invalidReason = "Policy $token has inverted min/max financial bounds"
            break
        }

        # Validate cost and income equations
        if (-not (Test-D4Equation $costfunc) -or -not (Test-D4Equation $incomefunc)) {
            $equationsValid = $false
            $invalidReason = "Policy $token cost/income function failed mathematical validation"
            break
        }

        # Parse effects tuples (all columns following index 21)
        $effectMatches = [System.Collections.Generic.List[PSObject]]::new()
        for ($colIdx = 22; $colIdx -lt $allCols.Count; $colIdx++) {
            $cell = $allCols[$colIdx].Trim('"')
            if ([string]::IsNullOrWhiteSpace($cell)) { continue }
            $m = [regex]::Match($cell, '^([^,]+),([^,]+)(?:,([0-9]+))?$')
            if ($m.Success) {
                $effectMatches.Add([PSCustomObject]@{
                    Target = $m.Groups[1].Value.Trim()
                    Equation = $m.Groups[2].Value.Trim()
                    Inertia = $m.Groups[3].Value.Trim()
                })
            }
        }

        if ($effectMatches.Count -eq 0) {
            $policyRowsValid = $false
            $invalidReason = "Policy $token has no valid effect tuples"
            break
        }

        foreach ($eff in $effectMatches) {
            $targetNeuron = $eff.Target
            $eq = $eff.Equation

            # Validate target neuron against base-game symbol table
            if ($baseGameSymbols.Count -gt 0) {
                if (-not $baseGameSymbols.Contains($targetNeuron) -and -not $policyTokens.Contains($targetNeuron)) {
                    $targetsValid = $false
                    $targetInvalidReason = "Policy $token references unknown simulation target: '$targetNeuron'"
                    break
                }
            }

            if (-not (Test-D4Equation $eq)) {
                $equationsValid = $false
                $invalidReason = "Policy $token effect on '$targetNeuron' ($eq) failed mathematical bounds check"
                break
            }
        }

        if (-not $policyRowsValid -or -not $equationsValid -or -not $targetsValid) { break }
    }

    Record-TestResult "TC-02.3" "Policy rows schema and department validation ($($policyTokens.Count) policies)" $policyRowsValid $invalidReason
    Record-TestResult "TC-02.4" "Mathematical equations bounds check (x in [0, 1])" $equationsValid $invalidReason
    Record-TestResult "TC-02.5" "Grand strategy policy threshold (>= 100 policies)" ($policyTokens.Count -ge 100) "Count = $($policyTokens.Count)"
    Record-TestResult "TC-02.6" "Effect target symbols validation against base-game symbol table" $targetsValid $targetInvalidReason
}

# -----------------------------------------------------------------------------
# TC-03: VectorEngine SVG Asset Validation
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-03: VectorEngine SVG Asset Validation..." -ForegroundColor Yellow
$allSvgsValid = $true
$svgFailReason = ""

foreach ($token in $policyTokens) {
    $tokenLower = $token.ToLower()
    $svgFile = Join-Path $ModPath "data\svg\icons_$tokenLower.svg"
    if (-not (Test-Path $svgFile)) {
        $allSvgsValid = $false
        $svgFailReason = "Missing SVG icon: icons_$tokenLower.svg"
        break
    }

    try {
        [xml]$svgXml = Get-Content $svgFile -Raw
        $root = $svgXml.svg
        if ($null -eq $root) {
            $allSvgsValid = $false
            $svgFailReason = "Root <svg> element missing in icons_$token.svg"
            break
        }

        $viewBox = $root.viewBox
        $width = $root.width
        $height = $root.height

        $hasValidDimensions = ($viewBox -eq "0 0 100 100") -or ($width -eq "100" -and $height -eq "100")
        if (-not $hasValidDimensions) {
            $allSvgsValid = $false
            $svgFailReason = "Invalid dimensions in icons_$token.svg (viewBox='$viewBox', width='$width', height='$height')"
            break
        }
    } catch {
        $allSvgsValid = $false
        $svgFailReason = "XML parse error in icons_$token.svg: $_"
        break
    }
}
Record-TestResult "TC-03.1" "SVG asset existence and 100x100 viewBox validation ($($policyTokens.Count) icons)" $allSvgsValid $svgFailReason

# -----------------------------------------------------------------------------
# TC-04: Localization String Binding & Complete Coverage
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-04: Localization String Binding & Coverage..." -ForegroundColor Yellow
$locPoliciesPath = Join-Path $ModPath "translations\English\policies.csv"
$locDilemmasPath = Join-Path $ModPath "translations\English\dilemmas.csv"
$locEventsPath   = Join-Path $ModPath "translations\English\events.csv"
$locMissionPath  = Join-Path $ModPath "translations\English\missions\d4gse_contemporary.txt"

$locPoliciesExist = Test-Path $locPoliciesPath
$locDilemmasExist = Test-Path $locDilemmasPath
$locEventsExist   = Test-Path $locEventsPath
$locMissionExist  = Test-Path $locMissionPath

Record-TestResult "TC-04.1" "English translation files presence" ($locPoliciesExist -and $locDilemmasExist -and $locEventsExist -and $locMissionExist)

$allPoliciesLocalized = $true
$missingLocTokens = @()
if ($locPoliciesExist) {
    $locPoliciesContent = Get-Content $locPoliciesPath | Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
    foreach ($token in $policyTokens) {
        $found = $false
        foreach ($line in $locPoliciesContent) {
            if ($line -match "^#,$token,") {
                $found = $true
                break
            }
        }
        if (-not $found) {
            $allPoliciesLocalized = $false
            $missingLocTokens += $token
        }
    }
} else {
    $allPoliciesLocalized = $false
}
Record-TestResult "TC-04.2" "100% Policy localization coverage" $allPoliciesLocalized "Missing: $($missingLocTokens -join ', ')"

# -----------------------------------------------------------------------------
# TC-05: Dilemma & Event Schema & Logic Validation
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-05: Dilemma & Event Schema & Logic Validation..." -ForegroundColor Yellow
$dilemmaFiles = Get-ChildItem -Path (Join-Path $ModPath "data\simulation\dilemmas") -Filter "*.txt" -File
$dilemmasValid = ($dilemmaFiles.Count -ge 9)
$dilemmaFailReason = ""

if ($dilemmasValid) {
    foreach ($df in $dilemmaFiles) {
        $raw = Get-Content $df.FullName -Raw
        $hasName = $raw -match '\[dilemma\][\r\n]+name\s*=\s*'
        $hasInfluences = $raw -match '\[influences\]'
        $hasOpt0 = $raw -match '\[option0\][\r\n]+OnImplement\s*=\s*CreateGrudge\('
        $hasOpt1 = $raw -match '\[option1\][\r\n]+OnImplement\s*=\s*CreateGrudge\('

        if (-not ($hasName -and $hasInfluences -and $hasOpt0 -and $hasOpt1)) {
            $dilemmasValid = $false
            $dilemmaFailReason = "Dilemma $($df.Name) missing required INI schema sections"
            break
        }
    }
}
Record-TestResult "TC-05.1" "Dilemma INI schema and CreateGrudge logic ($($dilemmaFiles.Count) dilemmas)" $dilemmasValid $dilemmaFailReason

$eventFiles = Get-ChildItem -Path (Join-Path $ModPath "data\simulation\events") -Filter "*.txt" -File
$eventsValid = ($eventFiles.Count -ge 9)
$eventFailReason = ""

if ($eventsValid) {
    foreach ($ef in $eventFiles) {
        $raw = Get-Content $ef.FullName -Raw
        $hasName = $raw -match '\[config\][\r\n]+Name\s*=\s*'
        $hasInfluences = $raw -match '\[influences\]'
        $hasMinTurn = $raw -match 'MinimunTurn\s*=\s*[0-9]+'
        $eventName = [regex]::Match($raw, 'Name\s*=\s*([a-zA-Z0-9_]+)').Groups[1].Value
        $hasSelfGrudge = $raw -match "CreateGrudge\($eventName\s*,\s*-[0-9\.]+"

        if (-not ($hasName -and $hasInfluences -and $hasMinTurn -and $hasSelfGrudge)) {
            $eventsValid = $false
            $eventFailReason = "Event $($ef.Name) missing required INI schema, MinimunTurn, or self-refractory grudge"
            break
        }
    }
}
Record-TestResult "TC-05.2" "Event INI schema, turn gate, and self-grudge dampener ($($eventFiles.Count) events)" $eventsValid $eventFailReason

# -----------------------------------------------------------------------------
# TC-06: Scenario / Country Mission Schema Validation
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-06: Scenario / Country Mission Schema Validation..." -ForegroundColor Yellow
$scenarioPath = Join-Path $ModPath "data\missions\d4gse_contemporary\d4gse_contemporary.txt"
$scenarioExists = Test-Path $scenarioPath
Record-TestResult "TC-06.1" "Scenario d4gse_contemporary.txt existence" $scenarioExists

if ($scenarioExists) {
    $scRaw = Get-Content $scenarioPath -Raw
    $hasGuid = $scRaw -match 'GUID\s*=\s*1001'
    $hasStartingDebt = $scRaw -match 'starting_debt\s*=\s*[0-9]+'
    $hasPoliciesSec = $scRaw -match '\[policies\]'
    $hasPrereqs = ($scRaw -match '_prereq_sovereign_currency\s*=\s*1') -and ($scRaw -match '_prereq_nuclear_tech\s*=\s*1')

    # Verify baseline slider settings for all D4GSE policies
    $allSlidersAssigned = $true
    foreach ($tok in $policyTokens) {
        if (-not ($scRaw -match "$tok\s*=\s*[0-9\.]+")) {
            $allSlidersAssigned = $false
            break
        }
    }

    Record-TestResult "TC-06.2" "Scenario GUID 1001 and economic baselines" ($hasGuid -and $hasStartingDebt -and $hasPoliciesSec)
    Record-TestResult "TC-06.3" "Scenario prerequisite flags and policy baseline sliders" ($hasPrereqs -and $allSlidersAssigned)
}

# -----------------------------------------------------------------------------
# TC-07: Base Game Non-Destructive Isolation & Immutability
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-07: Base Game Non-Destructive Isolation & Immutability..." -ForegroundColor Yellow
$exePath = Join-Path $BasePath "Democracy4.exe"
$appIdPath = Join-Path $BasePath "steam_appid.txt"
$baseUntouched = $true
$baseFailReason = ""

if (Test-Path $exePath) {
    $exeItem = Get-Item $exePath
    if ($exeItem.Length -ne 3459584) {
        $baseUntouched = $false
        $baseFailReason = "Democracy4.exe size modified: $($exeItem.Length) bytes (expected 3459584)"
    }
} else {
    $baseUntouched = $false
    $baseFailReason = "Base Democracy4.exe not found at $exePath"
}

if ($baseUntouched -and (Test-Path $appIdPath)) {
    $appId = (Get-Content $appIdPath -Raw).Trim()
    if ($appId -ne "1410710") {
        $baseUntouched = $false
        $baseFailReason = "steam_appid.txt altered: '$appId' (expected 1410710)"
    }
}

# Ensure base game simulation files have no D4GSE tokens injected
if ($baseUntouched) {
    $basePolicyCsv = Join-Path $BasePath "data\simulation\policies.csv"
    if (Test-Path $basePolicyCsv) {
        $basePolicyContent = Get-Content $basePolicyCsv -Raw
        if ($basePolicyContent -match "NationalSemiconductorInitiative") {
            $baseUntouched = $false
            $baseFailReason = "CRITICAL: Base game policies.csv was modified with mod policy!"
        }
    }
}
Record-TestResult "TC-07.1" "Base game installation 100% UNTOUCHED and isolated" $baseUntouched $baseFailReason

# -----------------------------------------------------------------------------
# TC-08: Staging Synchronization & Packaging Integrity
# -----------------------------------------------------------------------------
Write-Host "`n==> Executing TC-08: Staging Synchronization & Packaging Integrity..." -ForegroundColor Yellow
$syncOk = $true
$syncFailReason = ""

$filesToCompare = @(
    "config.txt",
    "data\simulation\policies.csv",
    "data\simulation\situations.csv",
    "data\missions\d4gse_contemporary\d4gse_contemporary.txt",
    "translations\English\policies.csv",
    "translations\English\dilemmas.csv",
    "translations\English\events.csv"
)

foreach ($f in $filesToCompare) {
    $stgFile = Join-Path $StagingPath $f
    $modFile = Join-Path $ModPath $f

    if (-not (Test-Path $stgFile) -or -not (Test-Path $modFile)) {
        $syncOk = $false
        $syncFailReason = "File missing between staging and deployed mod: $f"
        break
    }

    $stgLen = (Get-Item $stgFile).Length
    $modLen = (Get-Item $modFile).Length
    if ($stgLen -ne $modLen) {
        $syncOk = $false
        $syncFailReason = "Length mismatch for $($f): Staging=$stgLen, Deployed=$modLen"
        break
    }
}
Record-TestResult "TC-08.1" "Workspace staging and game mod directory file synchronization" $syncOk $syncFailReason

# -----------------------------------------------------------------------------
# Final Test Summary & Exit Code
# -----------------------------------------------------------------------------
Write-Host "`n============================================================" -ForegroundColor Cyan
Write-Host "                  TEST EXECUTION SUMMARY                    " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host " Total Tests Executed : $TotalTests" -ForegroundColor Gray
Write-Host " Tests Passed         : $PassedTests" -ForegroundColor Green
Write-Host " Tests Failed         : $FailedTests" -ForegroundColor $(if ($FailedTests -eq 0) { "Gray" } else { "Red" })

if ($FailedTests -eq 0) {
    Write-Host "`n >>> STATUS: ALL TEST SUITES PASSED (EXIT CODE 0) <<<`n" -ForegroundColor Green
    exit 0
} else {
    Write-Host "`n >>> STATUS: TEST SUITE FAILURES DETECTED (EXIT CODE 1) <<<`n" -ForegroundColor Red
    exit 1
}
