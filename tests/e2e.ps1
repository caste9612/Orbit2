# The whole round, with a stand-in for Claude (tests/fake-claude.ps1): a chat is opened, works, ends its turn; the
# program closes and opens again, and the same conversation is resumed. In a window in the background: nothing appears.
#
#     ./tests/e2e.ps1 [-Config release]
param([string]$Config = 'release')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$exe = Join-Path $root "build\$Config\orbit2.exe"
$work = Join-Path $root 'build\e2e'
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
$null = New-Item -ItemType Directory -Force "$work\config", "$work\data", "$work\Misure", "$work\Altro"
$fake = "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\fake-claude.ps1" # without quotation marks: the framework does not read \" in an argument
$failed = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok      $what" } else { "FAILED  $what"; $script:failed++ } }

# Runs it with those actions; answers with the titles its window has had, in order.
function Run([string[]]$actions, [string]$name) {
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in @('--background', '--play', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data") + $actions) { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.RedirectStandardError = $true
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $start.Environment['CLAUDECODE'] = '1' # as if a chat had started it
    $p = [Diagnostics.Process]::Start($start)
    $log = $p.StandardError.ReadToEndAsync()
    $titles = [Collections.Generic.List[string]]::new()
    $until = [DateTime]::Now.AddSeconds(40)
    while (-not $p.HasExited -and [DateTime]::Now -lt $until) {
        $p.Refresh()
        $t = $p.MainWindowTitle
        if ($t -and ($titles.Count -eq 0 -or $titles[-1] -ne $t)) { $titles.Add($t) }
        Start-Sleep -Milliseconds 40
    }
    if (-not $p.HasExited) { $p.Kill(); "FAILED  $name did not end"; $script:failed++ }
    $script:titles = $titles
    $script:log = $log.Result
    $script:code = $p.ExitCode
}
function Notes { @(Get-ChildItem "$work\config\sessions" -Filter *.json -ErrorAction SilentlyContinue) }

Run @('--wait', '300', '--key', 'Ctrl+Shift+N', '--wait', '3500', "$work\Misure") 'the first run'
Check 'it ends well' ($code -eq 0)
$session = Get-Content "$work\data\session.txt"
$id = if ("$session" -match 'chat (\S{36})') { $Matches[1] } else { '' }
Check 'the repository and the chat are kept' ("$session" -match 'repo .*Misure' -and $id)
Check 'with the name the chat gave itself' ("$session" -match "chat $id Prova del titolo")
Check 'the conversation has the number it was given' (Test-Path "$work\config\projects\*\$id.jsonl")
$process = (Notes)[0].BaseName
Check 'its program ended with the window' (-not (Get-Process -Id $process -ErrorAction SilentlyContinue))

Run @('--wait', '3000') 'the second run'
Check 'it ends well again' ($code -eq 0)
$last = Notes | Sort-Object LastWriteTime | Select-Object -Last 1
Check 'another program, the same conversation' ($last.BaseName -ne $process -and (Get-Content $last -Raw | ConvertFrom-Json).sessionId -eq $id)

# Another chat in a second repository, and back to the first at once: its turn ends where nobody looks, and the title says it.
Run @('--wait', '200', '--key', 'Ctrl+Shift+N', '--wait', '200', '--key', 'Ctrl+Tab', '--wait', '3500', "$work\Altro") 'the third run'
Check 'one that ends its turn while nobody looks is waiting' ([bool]($titles -match 'ti aspett'))
Check 'and what works is not' ($titles[0] -notmatch 'aspett')
"titles: $($titles -join ' | ')"
if ($log.Trim()) { "log:`n$log" }
if ($failed) { "$failed failed"; exit 1 }
'all passed'
