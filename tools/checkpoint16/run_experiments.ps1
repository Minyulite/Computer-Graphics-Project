<#
.SYNOPSIS
Checkpoint 16 final experiments on a GPU with Vulkan ray queries and FP64 shaders
(NVIDIA RTX 20xx or newer, AMD RX 6000 or newer). Windows PowerShell 5.1+.

.DESCRIPTION
Run from any folder; the script works in the repository root:

    powershell -ExecutionPolicy Bypass -File tools\checkpoint16\run_experiments.ps1

Everything is logged under results\checkpoint16\<timestamp>\ and zipped at the end.

  1. Configure and build Release (validation off for every run below).
  2. Accuracy (--evaluate, FP64 Vulkan reference, distance-filtered metrics):
     every base case and variant except res-* (whose larger extent changes the
     slice itself, see testcases/README.md), each on its saved samples (when it
     has them) and on its own 64 x 36 slice. Each query set runs the manifest
     pair and a second pair so brute_force, paper_robust and ray_retry are all
     measured against the reference. Exit code 1 with a summary JSON is a
     recorded accuracy failure, not a script failure.
  3. Resolution ablation at a fixed physical extent (base manifests plus
     --resolution): accuracy at 64x36, 128x72, 256x144 (manifest pair) and warm
     benchmarks of brute_force/paper_base and paper_robust/ray_retry on the ladder
     64x36 -> 128x72 -> 256x144 -> 480x270 -> 960x540 -> 1920x1080. A step whose
     estimate exceeds its budget is skipped and recorded with the estimate.
  4. Scaling and robustness sweeps at 64 x 36: warm benchmarks of both pairs for
     every non-res-* variant (triangle count, boundary ratio, slice offset).
  5. tools/checkpoint16/make_report.py: tables, figures and results.md, then a zip.

Close every winding_lab window before running. Plug in the laptop, use the
high-performance power mode and do not run other GPU work during the benchmarks.

.PARAMETER Quick
Base cases only, 64 x 36 only (a fast first pass, a few minutes).
#>
param(
    [double]$StepBudgetMinutes = 10,
    [double]$FullResolutionBudgetMinutes = 30,
    [string]$ResumeFrom,
    [ValidateRange(1,512)][int]$ScaleAccuracyWidth=16,
    [ValidateRange(1,512)][int]$ScaleAccuracyHeight=9,
    [switch]$Quick,
    [switch]$SkipBuild,
    [switch]$SkipAccuracy,
    [switch]$SkipAblation,
    [switch]$SkipSweeps,
    [switch]$SkipScale
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version 3

$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Set-Location $root
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $root "results\checkpoint16\$stamp"
if ($ResumeFrom) {
    $out=(Resolve-Path -LiteralPath $ResumeFrom).Path
    if (-not $out.StartsWith((Join-Path $root 'results\checkpoint16\'),[StringComparison]::OrdinalIgnoreCase)) { throw 'Resume folder must be under results/checkpoint16.' }
}
foreach ($d in 'build','accuracy','ablation','benchmark') { New-Item -ItemType Directory -Force -Path (Join-Path $out $d) | Out-Null }
$failures = New-Object System.Collections.Generic.List[string]
$bases = @('01-typical','02-edge-vertex','03-high-boundary')

function Write-Step([string]$Text) { Write-Host ''; Write-Host "=== $Text ===" -ForegroundColor Cyan }
function Join-Arguments([string[]]$Arguments) {
    ($Arguments | ForEach-Object { if ($_ -match '[\s"]') { '"' + ($_ -replace '"','\"') + '"' } else { $_ } }) -join ' '
}
# Runs a program, saves stdout+stderr to $Log and returns the exit code.
function Invoke-Logged([string]$Exe, [string[]]$Arguments, [string]$Log) {
    Write-Host ("  > {0} {1}" -f (Split-Path $Exe -Leaf), (Join-Arguments $Arguments))
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $Exe; $info.Arguments = Join-Arguments $Arguments; $info.WorkingDirectory = $root
    $info.UseShellExecute = $false; $info.RedirectStandardOutput = $true; $info.RedirectStandardError = $true
    $process = [System.Diagnostics.Process]::Start($info)
    $stdout = $process.StandardOutput.ReadToEndAsync(); $stderr = $process.StandardError.ReadToEndAsync()
    $process.WaitForExit()
    [System.IO.File]::WriteAllText($Log, $stdout.Result + $stderr.Result)
    if ($process.ExitCode -ne 0) {
        Write-Host "    exit $($process.ExitCode); last lines of $Log :" -ForegroundColor Yellow
        Get-Content $Log -Tail 6 | ForEach-Object { Write-Host "    $_" }
    }
    return $process.ExitCode
}
function Find-Python {
    foreach ($name in 'python','py') { $c = Get-Command $name -ErrorAction SilentlyContinue; if ($c) { return $c.Source } }
    throw 'Python 3 with numpy and matplotlib is required for the report.'
}
function Add-Line([string]$File, $Entry) { ($Entry | ConvertTo-Json -Compress) | Add-Content -Encoding UTF8 $File }
# A tag safe for file names: 03-high-boundary/unweld-r0.1 -> 03-high-boundary__unweld-r0.1
function Get-Tag([string]$Id) { $Id -replace '[\\/]','__' }

if (Get-Process winding_lab -ErrorAction SilentlyContinue) { throw 'Close every winding_lab window first; Windows locks the executable.' }
$python = Find-Python
& $python -c "import numpy, matplotlib" 2>$null
if ($LASTEXITCODE -ne 0) { throw 'Install the report dependencies first: python -m pip install numpy matplotlib' }
$cmake = (Get-Command cmake).Source
$git = (Get-Command git).Source

# Manifests: base cases, then their variants (res-* excluded, see above).
$manifests = New-Object System.Collections.Generic.List[object]
$skippedManifests = New-Object System.Collections.Generic.List[string]
foreach ($b in $bases) {
    $manifests.Add([ordered]@{ path="testcases/$b/case.json"; base=$b; variant=$null })
    if ($Quick) { continue }
    foreach ($v in Get-ChildItem "testcases/$b/variants" -Directory | Sort-Object Name) {
        if ($v.Name -like 'res-*') { continue }
        if ($SkipScale -and $v.Name -like 'scale-*') { continue }
        $manifest = "testcases/$b/variants/$($v.Name)/case.json"
        # Scaling meshes are git-ignored: python tools/generate_testcases/generate.py --parts scaling
        $mesh = Join-Path $v.FullName (Get-Content $manifest -Raw | ConvertFrom-Json).mesh
        if (-not (Test-Path $mesh)) { $skippedManifests.Add("$manifest (mesh not generated)"); continue }
        $manifests.Add([ordered]@{ path=$manifest; base=$b; variant=$v.Name })
    }
}

$runSettings=[ordered]@{
    started = (Get-Date).ToString('s'); commit = (& $git rev-parse --short HEAD); branch = (& $git rev-parse --abbrev-ref HEAD)
    uncommitted_changes = [bool]((& $git status --porcelain --untracked-files=no) -ne $null); powershell = $PSVersionTable.PSVersion.ToString()
    quick = [bool]$Quick; skip_scale = [bool]$SkipScale; step_budget_minutes = $StepBudgetMinutes
    full_resolution_budget_minutes = $FullResolutionBudgetMinutes; manifests = @($manifests | ForEach-Object { $_.path })
    skipped_manifests = @($skippedManifests); scale_accuracy_resolution=@($ScaleAccuracyWidth,$ScaleAccuracyHeight)
}
if ($ResumeFrom) { Add-Line (Join-Path $out 'resumes.jsonl') $runSettings }
else { $runSettings | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $out 'run.json') }
foreach ($s in $skippedManifests) { Write-Host "  skipping $s" -ForegroundColor Yellow }

# 1. Build ---------------------------------------------------------------------
$lab = Join-Path $root 'build\msvc\bin\Release\winding_lab.exe'
if (-not $SkipBuild) {
    Write-Step 'Configure and build Release'
    if ((Invoke-Logged $cmake @('--preset','windows-msvc') "$out\build\configure.log") -ne 0) { throw 'CMake configure failed.' }
    if ((Invoke-Logged $cmake @('--build','--preset','release','--parallel') "$out\build\build-release.log") -ne 0) { throw "The Release build failed; see $out\build." }
}
if (-not (Test-Path $lab)) { throw "Missing $lab; run without -SkipBuild." }
if ($ResumeFrom) {
    $previousHash=(Get-Content "$out\build\binary-sha256.json" -Raw | ConvertFrom-Json).Hash
    if ($previousHash -ne (Get-FileHash -LiteralPath $lab -Algorithm SHA256).Hash) { throw 'Resume binary differs from the original run; start a new results folder.' }
}
if ((Invoke-Logged $lab @('--info','--no-validation') "$out\build\device-info.log") -ne 0) {
    throw "No GPU here meets the requirements (Vulkan ray query + FP64 shaders); see $out\build\device-info.log."
}
$sourceHashes = Get-ChildItem (Join-Path $root 'src'),(Join-Path $root 'shaders') -Recurse -File | Sort-Object FullName | ForEach-Object {
    [ordered]@{path=$_.FullName.Substring($root.Length+1).Replace('\','/');sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLower()}
}
@($sourceHashes) | ConvertTo-Json | Set-Content -Encoding UTF8 "$out\source-sha256.json"
Get-FileHash -LiteralPath $lab -Algorithm SHA256 | ConvertTo-Json | Set-Content -Encoding UTF8 "$out\build\binary-sha256.json"
$telemetry=Get-Command nvidia-smi -ErrorAction SilentlyContinue
if ($telemetry) { & $telemetry.Source --query-gpu=name,driver_version,pstate,clocks.sm,clocks.mem,temperature.gpu,power.draw --format=csv | Set-Content -Encoding UTF8 "$out\build\gpu-start.csv" }

# Pairs: the manifest pair, plus one more so all three accuracy methods appear.
function Get-Pairs([string]$Manifest) {
    $pair = @((Get-Content $Manifest -Raw | ConvertFrom-Json).comparison)
    $second = $(if ($pair -contains 'paper_robust' -and $pair -contains 'ray_retry') { @('brute_force','paper_robust') } else { @('paper_robust','ray_retry') })
    return @(@{ pair=$pair; manifest=$true }, @{ pair=$second; manifest=$false })
}

function Invoke-Evaluate($Entry, [string]$Source, [int]$Width, [int]$Height, $Pair, [string]$Directory, [string]$Index) {
    $id = $(if ($Entry.variant) { "$($Entry.base)/$($Entry.variant)" } else { $Entry.base })
    $query = $(if ($Source -eq 'samples') { 'samples' } else { "slice${Width}x${Height}" })
    $tag = "{0}__{1}__{2}-{3}" -f (Get-Tag $id), $query, $Pair.pair[0], $Pair.pair[1]
    $csv = "$Directory\$tag.csv"
    if ($ResumeFrom -and (Test-Path "$csv.summary.json") -and (Test-Path $Index)) {
        $completed=Get-Content $Index | ForEach-Object { $_ | ConvertFrom-Json } | Where-Object { $_.tag -eq $tag -and $_.status -ne 'error' }
        if ($completed) { Write-Host "  resume: $tag already complete"; return }
    }
    $arguments = @('--evaluate','--case',$Entry.path,'--no-validation','--output',$csv)
    if ($Source -eq 'slice') { $arguments += @('--slice','--resolution',"$Width","$Height") }
    if (-not $Pair.manifest) { $arguments += @('--methods',$Pair.pair[0],$Pair.pair[1]) }
    $code = Invoke-Logged $lab $arguments "$Directory\$tag.log"
    $summary = Test-Path "$csv.summary.json"
    $status = $(if ($code -eq 0) { 'passed' } elseif ($summary) { 'accuracy target missed' } else { 'error' })
    if ($status -eq 'error') { $script:failures.Add("evaluate $tag (exit $code)") }
    Add-Line $Index ([ordered]@{ tag=$tag; case=$id; base=$Entry.base; variant=$Entry.variant; source=$query
        pair=($Pair.pair -join '/'); manifest_pair=$Pair.manifest; exit_code=$code; status=$status; csv=(Split-Path $csv -Leaf) })
}

function Test-Samples([string]$Manifest) { $null -ne (Get-Content $Manifest -Raw | ConvertFrom-Json).evaluation.expected_samples }

# 2. Accuracy -------------------------------------------------------------------
if (-not $SkipAccuracy) {
    Write-Step "Accuracy: $($manifests.Count) manifests, saved samples and 64 x 36 slices"
    foreach ($m in $manifests) {
        foreach ($p in (Get-Pairs $m.path)) {
            if (Test-Samples $m.path) { Invoke-Evaluate $m 'samples' 0 0 $p "$out\accuracy" "$out\accuracy\index.jsonl" }
            if ($m.variant -like 'scale-*') { Invoke-Evaluate $m 'slice' $ScaleAccuracyWidth $ScaleAccuracyHeight $p "$out\accuracy" "$out\accuracy\index.jsonl" }
            else { Invoke-Evaluate $m 'slice' 64 36 $p "$out\accuracy" "$out\accuracy\index.jsonl" }
        }
    }
}

# Warm benchmark of one pair; returns the JSON path or $null.
function Invoke-Benchmark([string]$Manifest, [string]$Id, [string[]]$Pair, [int]$Width, [int]$Height, [int]$Warmup, [int]$Iterations) {
    $tag = "{0}__{1}-{2}__{3}x{4}" -f (Get-Tag $Id), $Pair[0], $Pair[1], $Width, $Height
    $json = "$out\benchmark\$tag.json"
    if ($ResumeFrom -and (Test-Path $json)) { Write-Host "  resume: $tag already complete"; return $json }
    $arguments = @('--benchmark','--case',$Manifest,'--resolution',"$Width","$Height",'--methods',$Pair[0],$Pair[1],
                   '--warmup',"$Warmup",'--iterations',"$Iterations",'--no-validation','--output',$json)
    $started = Get-Date
    $code = Invoke-Logged $lab $arguments "$out\benchmark\$tag.log"
    Write-Host ("    {0:N1} min" -f ((Get-Date) - $started).TotalMinutes)
    if ($code -ne 0) { $script:failures.Add("benchmark $tag (exit $code)"); return $null }
    return $json
}
$perfPairs = @(@('brute_force','paper_base'), @('paper_robust','ray_retry'))
$ladderIndex = "$out\benchmark\ladder.jsonl"

# 3. Resolution ablation (fixed extent) -------------------------------------------
if (-not $SkipAblation) {
    Write-Step 'Resolution ablation at a fixed extent'
    $accuracyLadder = $(if ($Quick) { @(,@(64,36)) } else { @(@(64,36), @(128,72), @(256,144)) })
    foreach ($b in $bases) {
        $entry = [ordered]@{ path="testcases/$b/case.json"; base=$b; variant=$null }
        $manifestPair = (Get-Pairs $entry.path)[0]
        foreach ($r in $accuracyLadder) { Invoke-Evaluate $entry 'slice' $r[0] $r[1] $manifestPair "$out\ablation" "$out\ablation\index.jsonl" }
    }
    $ladder = $(if ($Quick) { @() } else { @(@(128,72), @(256,144), @(480,270), @(960,540), @(1920,1080)) })
    foreach ($b in $bases) {
        foreach ($pair in $perfPairs) {
            $name = $pair -join '/'
            $last = Invoke-Benchmark "testcases/$b/case.json" $b $pair 64 36 1 5
            Add-Line $ladderIndex ([ordered]@{ case=$b; pair=$name; resolution='64x36'; status=$(if ($last) { 'ran 1/5' } else { 'failed' }); estimate_minutes=$null })
            foreach ($step in $ladder) {
                $res = "$($step[0])x$($step[1])"
                if (-not $last) { Add-Line $ladderIndex ([ordered]@{ case=$b; pair=$name; resolution=$res; status='skipped: previous step missing'; estimate_minutes=$null }); continue }
                $budget = $(if ($step[0] -eq 1920) { $FullResolutionBudgetMinutes } else { $StepBudgetMinutes })
                $chosen = $null; $estimate = $null
                foreach ($plan in @(@(1,5), @(1,3), @(1,1))) {
                    $estimate = [double](& $python "$root\tools\checkpoint15\summarize.py" estimate $last $step[0] $step[1] $plan[0] $plan[1])
                    if ($estimate -le $budget) { $chosen = $plan; break }
                }
                if (-not $chosen) {
                    Write-Host ("    skip {0} {1} {2}: estimated {3:N1} min > {4} min" -f $b, $name, $res, $estimate, $budget) -ForegroundColor Yellow
                    Add-Line $ladderIndex ([ordered]@{ case=$b; pair=$name; resolution=$res; status="skipped: over $budget min budget"; estimate_minutes=$estimate })
                    continue
                }
                $last = Invoke-Benchmark "testcases/$b/case.json" $b $pair $step[0] $step[1] $chosen[0] $chosen[1]
                Add-Line $ladderIndex ([ordered]@{ case=$b; pair=$name; resolution=$res; status=$(if ($last) { "ran $($chosen[0])/$($chosen[1])" } else { 'failed' }); estimate_minutes=$estimate })
            }
        }
    }
}

# 4. Scaling and robustness sweeps (64 x 36) ----------------------------------------
if (-not $SkipSweeps) {
    Write-Step 'Variant sweeps at 64 x 36 (triangle count, boundary ratio, offsets)'
    foreach ($m in $manifests) {
        if (-not $m.variant) { continue } # Base cases ran in the ablation ladder.
        foreach ($pair in $perfPairs) { Invoke-Benchmark $m.path "$($m.base)/$($m.variant)" $pair 64 36 1 5 | Out-Null }
    }
}

# 5. Report ---------------------------------------------------------------------
Write-Step 'Report'
if ($failures.Count) { $failures | Set-Content -Encoding UTF8 "$out\failures.txt" }
& $python "$PSScriptRoot\make_report.py" $out
if ($LASTEXITCODE -ne 0) { $failures.Add('make_report.py failed') }
Compress-Archive -Path "$out\*" -DestinationPath "$out.zip" -Force
Write-Host ''
if ($failures.Count) {
    Write-Host "Finished with $($failures.Count) problem(s):" -ForegroundColor Red
    $failures | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
} else { Write-Host 'All runs completed (accuracy outcomes are in the report).' -ForegroundColor Green }
Write-Host "Report: $out\results.md"
Write-Host "Send back: $out.zip"
if ($failures.Count) { exit 1 }
