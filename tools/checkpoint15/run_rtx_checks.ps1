<#
.SYNOPSIS
Checkpoint 15 verification and measurement on a GPU with Vulkan ray queries
(NVIDIA RTX 20xx or newer, AMD RX 6000 or newer). Windows PowerShell 5.1+.

.DESCRIPTION
Run from any folder; the script works in the repository root:

    powershell -ExecutionPolicy Bypass -File tools\checkpoint15\run_rtx_checks.ps1

Steps, each logged under results\checkpoint15-rtx\<timestamp>\:
  1. Configure with GPU tests, build Debug and Release.
  2. Run every CTest in Debug and Release (validation is enabled by the tests).
  3. Build the pre-change baseline (commit 5cebab0) in a separate worktree and
     export the same 64 x 36 slices from both builds: 3 cases x 4 methods.
     The CSVs must be identical (checkpoint 15 must not change any value).
  4. Warm benchmarks (Release, validation off) for each case's manifest pair and
     paper_robust/ray_retry, on a resolution ladder 64x36 -> 480x270 -> 1920x1080.
     Each step's run time is estimated from the previous step; a step that
     would exceed its budget is skipped and recorded with its estimate.
  5. Hidden viewer profiles (display/update latency, tracked memory).
  6. summary.md and a zip of the whole folder to send back.

Close every winding_lab window before running. Plug in the laptop, use the
high-performance power mode and do not run other GPU work during step 4.

.PARAMETER Quick
Only the 64 x 36 benchmark step (for a fast first pass).
#>
param(
    [string]$Baseline = '5cebab0',
    [double]$StepBudgetMinutes = 10,
    [double]$FullResolutionBudgetMinutes = 30,
    [switch]$Quick,
    [switch]$SkipTests,
    [switch]$SkipBaseline,
    [switch]$SkipBenchmarks,
    [switch]$SkipViewer
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3

$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $root
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $root "results\checkpoint15-rtx\$stamp"
foreach ($d in 'build','ctest','numeric\before','numeric\after','benchmark','viewer') {
    New-Item -ItemType Directory -Force -Path (Join-Path $out $d) | Out-Null
}
$failures = New-Object System.Collections.Generic.List[string]
$cases = @('01-typical','02-edge-vertex','03-high-boundary')
$methodFlags = [ordered]@{ brute_force='--brute-force'; paper_base='--paper-base'; paper_robust='--paper-robust'; ray_retry='--ray-retry' }

function Write-Step([string]$Text) { Write-Host ''; Write-Host "=== $Text ===" -ForegroundColor Cyan }

function Join-Arguments([string[]]$Arguments) {
    ($Arguments | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"','\"') + '"' } else { $_ } }) -join ' '
}

# Runs a program, saves stdout+stderr to $Log and returns the exit code.
function Invoke-Logged([string]$Exe, [string[]]$Arguments, [string]$Log) {
    Write-Host ("  > {0} {1}" -f (Split-Path $Exe -Leaf), (Join-Arguments $Arguments))
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $Exe
    $info.Arguments = Join-Arguments $Arguments
    $info.WorkingDirectory = $root
    $info.UseShellExecute = $false
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $process = [System.Diagnostics.Process]::Start($info)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    $process.WaitForExit()
    [System.IO.File]::WriteAllText($Log, $stdout.Result + $stderr.Result)
    if ($process.ExitCode -ne 0) {
        Write-Host "    exit $($process.ExitCode); last lines of $Log :" -ForegroundColor Yellow
        Get-Content $Log -Tail 8 | ForEach-Object { Write-Host "    $_" }
    }
    return $process.ExitCode
}

function Find-Python {
    foreach ($name in 'python','py') {
        $command = Get-Command $name -ErrorAction SilentlyContinue
        if ($command) { return $command.Source }
    }
    throw 'Python 3 is required for the comparison and summary helpers.'
}

if (Get-Process winding_lab -ErrorAction SilentlyContinue) { throw 'Close every winding_lab window first; Windows locks the executable.' }
$python = Find-Python
$cmake = (Get-Command cmake).Source
$ctest = (Get-Command ctest).Source
$git = (Get-Command git).Source

$dirty = (& $git status --porcelain --untracked-files=no) -ne $null
[ordered]@{
    started = (Get-Date).ToString('s'); commit = (& $git rev-parse --short HEAD); branch = (& $git rev-parse --abbrev-ref HEAD)
    uncommitted_changes = [bool]$dirty; baseline = $Baseline; powershell = $PSVersionTable.PSVersion.ToString()
    step_budget_minutes = $StepBudgetMinutes; full_resolution_budget_minutes = $FullResolutionBudgetMinutes; quick = [bool]$Quick
} | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $out 'run.json')

# 1. Build -------------------------------------------------------------------
Write-Step 'Configure and build (Debug, Release) with GPU tests'
if ((Invoke-Logged $cmake @('--preset','windows-msvc','-DWINDING_ENABLE_GPU_TESTS=ON') "$out\build\configure.log") -ne 0) { throw 'CMake configure failed.' }
foreach ($config in 'debug','release') {
    if ((Invoke-Logged $cmake @('--build','--preset',$config,'--parallel') "$out\build\build-$config.log") -ne 0) { throw "The $config build failed; see $out\build." }
}
$lab = Join-Path $root 'build\msvc\bin\Release\winding_lab.exe'
Invoke-Logged $lab @('--info') "$out\build\device-info.log" | Out-Null
Get-Content "$out\build\device-info.log" -TotalCount 25 | ForEach-Object { Write-Host "  $_" }

# 2. Tests -------------------------------------------------------------------
if (-not $SkipTests) {
    Write-Step 'CTest Debug and Release (all tests, sequential)'
    foreach ($config in 'debug','release') {
        if ((Invoke-Logged $ctest @('--preset',$config,'--output-on-failure') "$out\ctest\ctest-$config.log") -ne 0) { $failures.Add("ctest $config") }
    }
}

# 3. Before/after numerical comparison ------------------------------------------
if (-not $SkipBaseline) {
    Write-Step "Baseline $Baseline vs this build: identical 64 x 36 slice exports"
    $worktree = Join-Path $root 'build\baseline-src'
    if (-not (Test-Path $worktree)) {
        if ((Invoke-Logged $git @('worktree','add','--detach',$worktree,$Baseline) "$out\build\baseline-worktree.log") -ne 0) { throw 'Could not create the baseline worktree.' }
    }
    $baseBuild = Join-Path $root 'build\baseline'
    if ((Invoke-Logged $cmake @('-S',$worktree,'-B',$baseBuild,'-G','Visual Studio 17 2022','-A','x64','-DBUILD_TESTING=OFF') "$out\build\baseline-configure.log") -ne 0) { throw 'Baseline configure failed.' }
    if ((Invoke-Logged $cmake @('--build',$baseBuild,'--config','Release','--parallel') "$out\build\baseline-build.log") -ne 0) { throw 'Baseline build failed.' }
    $before = Join-Path $baseBuild 'bin\Release\winding_lab.exe'
    foreach ($side in @(@{ name='before'; exe=$before }, @{ name='after'; exe=$lab })) {
        foreach ($case in $cases) {
            foreach ($method in $methodFlags.Keys) {
                $csv = "$out\numeric\$($side.name)\${case}__$method.csv"
                $code = Invoke-Logged $side.exe @($methodFlags[$method],'--case',"testcases/$case/case.json",'--slice','--resolution','64','36','--no-validation','--output',$csv) ($csv -replace '\.csv$','.log')
                if ($code -ne 0) { $failures.Add("$($side.name) $case $method export (exit $code)") }
            }
        }
    }
    if ((Invoke-Logged $python @("$PSScriptRoot\compare_csv.py","$out\numeric\before","$out\numeric\after","$out\numeric\compare.json") "$out\numeric\compare.log") -ne 0) { $failures.Add('before/after CSVs differ') }
    Get-Content "$out\numeric\compare.log" | ForEach-Object { Write-Host "  $_" }
}

# 4. Warm benchmarks on a resolution ladder -------------------------------------
function Invoke-Benchmark([string]$Case, [string[]]$Pair, [int]$Width, [int]$Height, [int]$Warmup, [int]$Iterations, [bool]$Manifest) {
    $tag = "{0}__{1}-{2}__{3}x{4}" -f $Case, $Pair[0], $Pair[1], $Width, $Height
    $json = "$out\benchmark\$tag.json"
    $arguments = @('--benchmark','--case',"testcases/$Case/case.json",'--resolution',"$Width","$Height",
                   '--warmup',"$Warmup",'--iterations',"$Iterations",'--no-validation','--output',$json)
    if (-not $Manifest) { $arguments += @('--methods',$Pair[0],$Pair[1]) }
    $started = Get-Date
    $code = Invoke-Logged $lab $arguments "$out\benchmark\$tag.log"
    Write-Host ("    {0:N1} min" -f ((Get-Date) - $started).TotalMinutes)
    if ($code -ne 0) { $script:failures.Add("benchmark $tag (exit $code)"); return $null }
    return $json
}
function Add-Ladder($Entry) { ($Entry | ConvertTo-Json -Compress) | Add-Content -Encoding UTF8 "$out\benchmark\ladder.jsonl" }

if (-not $SkipBenchmarks) {
    Write-Step 'Warm benchmarks (Release, validation off)'
    $ladder = @(@(480,270), @(1920,1080))
    if ($Quick) { $ladder = @() }
    foreach ($case in $cases) {
        $manifestPair = @((Get-Content "testcases/$case/case.json" -Raw | ConvertFrom-Json).comparison)
        $pairs = @(@{ pair=$manifestPair; manifest=$true })
        if (-not ($manifestPair[0] -eq 'paper_robust' -and $manifestPair[1] -eq 'ray_retry')) { $pairs += @{ pair=@('paper_robust','ray_retry'); manifest=$false } }
        foreach ($p in $pairs) {
            $name = $p.pair -join '/'
            $last = Invoke-Benchmark $case $p.pair 64 36 1 5 $p.manifest
            Add-Ladder ([ordered]@{ case=$case; pair=$name; resolution='64x36'; status= $(if ($last) { 'ran 1/5' } else { 'failed' }); estimate_minutes=$null })
            foreach ($step in $ladder) {
                $res = "$($step[0])x$($step[1])"
                if (-not $last) { Add-Ladder ([ordered]@{ case=$case; pair=$name; resolution=$res; status='skipped: previous step missing'; estimate_minutes=$null }); continue }
                $budget = $(if ($step[0] -eq 1920) { $FullResolutionBudgetMinutes } else { $StepBudgetMinutes })
                $chosen = $null; $estimate = $null
                foreach ($plan in @(@(1,5), @(1,3), @(1,1))) {
                    $estimate = [double](& $python "$PSScriptRoot\summarize.py" estimate $last $step[0] $step[1] $plan[0] $plan[1])
                    if ($estimate -le $budget) { $chosen = $plan; break }
                }
                if (-not $chosen) {
                    Write-Host ("    skip {0} {1} {2}: estimated {3:N1} min > {4} min budget" -f $case, $name, $res, $estimate, $budget) -ForegroundColor Yellow
                    Add-Ladder ([ordered]@{ case=$case; pair=$name; resolution=$res; status="skipped: over $budget min budget (estimate for 0 warmup/1 iteration)"; estimate_minutes=$estimate })
                    continue # Later steps are still estimated from the last completed run.
                }
                $last = Invoke-Benchmark $case $p.pair $step[0] $step[1] $chosen[0] $chosen[1] $p.manifest
                Add-Ladder ([ordered]@{ case=$case; pair=$name; resolution=$res; status= $(if ($last) { "ran $($chosen[0])/$($chosen[1])" } else { 'failed' }); estimate_minutes=$estimate })
            }
        }
    }
}

# 5. Viewer profiles -----------------------------------------------------------
if (-not $SkipViewer) {
    Write-Step 'Hidden viewer profiles (Release, 64 x 36 slice, slider exercise)'
    foreach ($case in $cases) {
        $code = Invoke-Logged $lab @('--viewer','--slider-test','--case',"testcases/$case/case.json",'--resolution','64','36','--hidden','--frames','60','--no-validation','--profile',"$out\viewer\$case.json") "$out\viewer\$case.log"
        if ($code -ne 0) { $failures.Add("viewer profile $case (exit $code)") }
    }
}

# 6. Summary --------------------------------------------------------------------
Write-Step 'Summary'
if ($failures.Count) { $failures | Set-Content -Encoding UTF8 "$out\failures.txt" }
& $python "$PSScriptRoot\summarize.py" report $out
if ($LASTEXITCODE -ne 0) { $failures.Add('summary.md was not written') }
Compress-Archive -Path "$out\*" -DestinationPath "$out.zip" -Force
Write-Host ''
if ($failures.Count) {
    Write-Host "Finished with $($failures.Count) problem(s):" -ForegroundColor Red
    $failures | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
} else { Write-Host 'All steps passed.' -ForegroundColor Green }
Write-Host "Summary: $out\summary.md"
Write-Host "Send back: $out.zip"
if ($failures.Count) { exit 1 }
