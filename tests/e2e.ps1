# The whole round, with a stand-in for Claude (tests/fake-claude.ps1): a chat is opened, works, ends its turn; the
# program closes and opens again, and the same conversation is resumed. In a window in the background: nothing appears.
#
# Two rounds that do not need each other, at the same time, each in a folder of its own (build/e2e/<round>).
#
# In debug, where the assertions are: a text given a number it does not use shows only there.
#
#     ./tests/e2e.ps1 [-Config release] [-Round again|waits]
param([string]$Config = 'debug', [ValidateSet('', 'again', 'waits')][string]$Round = '')
$ErrorActionPreference = 'Stop'
if (-not $Round) {
    $me = $PSCommandPath
    $results = 'again', 'waits' | ForEach-Object -Parallel {
        $said = & (Get-Process -Id $PID).Path -NoProfile -File $using:me -Config $using:Config -Round $_ 2>&1 | Out-String
        [pscustomobject]@{ Round = $_; Said = $said; Code = $LASTEXITCODE }
    }
    foreach ($r in $results | Sort-Object Round) { "---- $($r.Round)"; $r.Said.TrimEnd() }
    if (@($results).Count -ne 2 -or ($results | Where-Object Code -ne 0)) { 'failed'; exit 1 }
    'all passed'
    exit 0
}
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$exe = Join-Path $root "build\$Config\orbit2.exe"
$work = Join-Path $root "build\e2e\$Config-$Round"
if (Test-Path $work) { Remove-Item -Recurse -Force $work }
$null = New-Item -ItemType Directory -Force "$work\config", "$work\data", "$work\Misure", "$work\Altro"
$fake = "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\fake-claude.ps1" # without quotation marks: the framework does not read \" in an argument
$git = @('-c', 'user.name=prova', '-c', 'user.email=prova@example.invalid', '-c', 'core.autocrlf=false', '-c', 'commit.gpgsign=false')
$null = New-Item -ItemType Directory -Force "$work\Misure\src", "$work\Misure\build"
[IO.File]::WriteAllText("$work\Misure\src\misure.cpp", "a`nb`nc`n")
[IO.File]::WriteAllText("$work\Misure\.gitignore", "build/`n")
[IO.File]::WriteAllText("$work\Misure\build\out.txt", "x")
Push-Location "$work\Misure"
git init -q -b main; git @git add -A; git @git commit -q -m 'La prima'
Pop-Location
[IO.File]::WriteAllText("$work\Misure\src\misure.cpp", "a`nB`nc`nd`n") # two more lines, one less
$failed = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok      $what" } else { "FAILED  $what"; $script:failed++ } }

# Runs it with those actions; answers with the titles its window has had, in order.
function Run([string[]]$actions, [string]$name, [double]$lookAt = 0) {
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in @('--background', '--play', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data") + $actions) { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.RedirectStandardError = $true
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $start.Environment['CLAUDECODE'] = '1' # as if a chat had started it
    $p = [Diagnostics.Process]::Start($start)
    $log = $p.StandardError.ReadToEndAsync()
    $titles = [Collections.Generic.List[string]]::new()
    $script:tree = ''
    $shown = $null
    $until = [DateTime]::Now.AddSeconds(40)
    while (-not $p.HasExited -and [DateTime]::Now -lt $until) {
        $p.Refresh()
        $t = $p.MainWindowTitle
        if ($t -and ($titles.Count -eq 0 -or $titles[-1] -ne $t)) { $titles.Add($t) }
        if ($t -and -not $shown) { $shown = [DateTime]::Now } # the waits of the actions begin here too, and not with the process
        if ($lookAt -and $shown -and ([DateTime]::Now - $shown).TotalSeconds -gt $lookAt) { # what a person would read in the window, at that moment
            $lookAt = 0
            $script:tree = (& "$root\celere.ps1" access tree -ProcessId $p.Id 6>$null | Out-String) -replace '\x1b\[[0-9;]*m', ''
        }
        Start-Sleep -Milliseconds 40
    }
    if (-not $p.HasExited) { $p.Kill(); "FAILED  $name did not end"; $script:failed++ }
    $script:titles = $titles
    $script:log = $log.Result
    $script:code = $p.ExitCode
}
function Notes { @(Get-ChildItem "$work\config\sessions" -Filter *.json -ErrorAction SilentlyContinue) }

if ($Round -eq 'again') {
    # The third line in the terminal names the file: a click there shows it in the explorer.
    Run @('--wait', '300', '--key', 'Ctrl+Shift+N', '--wait', '3600', '--click', '360,175', '--wait', '2000', "$work\Misure") 'the first run' 4.8
    Check 'the explorer has the files' ($tree -match '"src"' -and $tree -match '"\.gitignore"')
    Check 'and those that a chat has written' ($tree -match 'Toccati adesso' -and $tree -match '"nuovo\.h"')
    Check 'with their lines: one more of the new one, and what was changed by hand' ($tree -match '2 file cambiati' -and $tree -match '\+5')
    Check 'a file named in the terminal is found in the explorer with a click' ($tree -match 'listitem "nuovo\.h" \[[^\]]*selected')
    Check 'what was asked stays in sight' ($tree -match 'Aggiungi il file nuovo')
    if ($failed) { $tree }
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
} else {
    # One is already there, and is resumed.
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    # Another chat in a second repository, and back to the first at once: its turn ends where nobody looks, and the title says it.
    Run @('--wait', '200', '--key', 'Ctrl+Shift+N', '--wait', '200', '--key', 'Ctrl+Tab', '--wait', '3500', "$work\Altro") 'the run'
    Check 'one that ends its turn while nobody looks is waiting' ([bool]($titles -match 'ti aspett'))
    Check 'and what works is not' ($titles[0] -notmatch 'aspett')
}
"titles: $($titles -join ' | ')"
if ($log.Trim()) { "log:`n$log" }
if ($failed) { "$failed failed"; exit 1 }
'all passed'
