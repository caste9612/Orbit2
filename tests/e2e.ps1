# The whole round, with a stand-in for Claude (tests/fake-claude.ps1): a chat is opened, works, ends its turn; the
# program closes and opens again, and the same conversation is resumed. In a window in the background: nothing appears.
#
# Rounds that do not need each other, at the same time, each in a folder of its own (build/e2e/<round>).
#
# In debug, where the assertions are: a text given a number it does not use shows only there.
#
#     ./tests/e2e.ps1 [-Config release] [-Round again|arranges|commits|cuts|elsewhere|falls|falters|files|first|git|gives|held|helpers|html|indents|late|leaves|names|notices|pictures|places|reads|remembers|returns|runs|shelf|shells|sites|tells|terminal|touches|tries|waits|writes]
param([string]$Config = 'debug', [ValidateSet('', 'again', 'arranges', 'colours', 'commits', 'cuts', 'elsewhere', 'falls', 'falters', 'files', 'first', 'git', 'gives', 'held', 'helpers', 'html', 'indents', 'keys', 'late', 'leaves', 'names', 'notices', 'pages', 'pictures', 'places', 'reads', 'remembers', 'returns', 'runs', 'shelf', 'shells', 'sites', 'tells', 'terminal', 'touches', 'tries', 'waits', 'writes')][string]$Round = '')
$ErrorActionPreference = 'Stop'
if (-not $Round) {
    $me = $PSCommandPath
    $rounds = 'again', 'arranges', 'colours', 'commits', 'cuts', 'elsewhere', 'falls', 'falters', 'files', 'first', 'git', 'gives', 'held', 'helpers', 'html', 'indents', 'keys', 'late', 'leaves', 'names', 'notices', 'pages', 'pictures', 'places', 'reads', 'remembers', 'returns', 'runs', 'shelf', 'shells', 'sites', 'tells', 'terminal', 'touches', 'tries', 'waits', 'writes'
    $results = $rounds | ForEach-Object -ThrottleLimit 10 -Parallel {
        $said = & (Get-Process -Id $PID).Path -NoProfile -File $using:me -Config $using:Config -Round $_ 2>&1 | Out-String
        [pscustomobject]@{ Round = $_; Said = $said; Code = $LASTEXITCODE }
    }
    foreach ($r in $results | Sort-Object Round) { "---- $($r.Round)"; $r.Said.TrimEnd() }
    if (@($results).Count -ne $rounds.Count -or ($results | Where-Object Code -ne 0)) { 'failed'; exit 1 }
    'all passed'
    exit 0
}
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$exe = Join-Path $root "build\$Config\orbit2.exe"
$work = Join-Path $root "build\e2e\$Config-$Round"
for ($i = 0; $i -lt 50 -and (Test-Path $work); ++$i) { # the programs of the round before may be still leaving
    try { Remove-Item -Recurse -Force $work -ErrorAction Stop } catch { if ($i -eq 49) { throw }; Start-Sleep -Milliseconds 100 }
}
$null = New-Item -ItemType Directory -Force "$work\config", "$work\data", "$work\Misure", "$work\Altro"
$fake = "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\fake-claude.ps1" # without quotation marks: the framework does not read \" in an argument
$git = @('-c', 'user.name=prova', '-c', 'user.email=prova@example.invalid', '-c', 'core.autocrlf=false', '-c', 'commit.gpgsign=false')
$null = New-Item -ItemType Directory -Force "$work\Misure\src", "$work\Misure\build"
[IO.File]::WriteAllText("$work\Misure\src\misure.cpp", "a`nb`nc`n")
[IO.File]::WriteAllText("$work\Misure\.gitignore", "build/`n")
[IO.File]::WriteAllText("$work\Misure\build\out.txt", "x")
Push-Location "$work\Misure"
git init -q -b main
git @git add -A; git @git commit -q -m 'La prima'
Pop-Location
[IO.File]::WriteAllText("$work\Misure\src\misure.cpp", "a`nB`nc`nd`n") # two more lines, one less
$failed = 0
function Whole([string]$file) { # what is in a file that the window may be replacing just now
    for ($i = 0; $i -lt 40; ++$i) { try { return [IO.File]::ReadAllText($file) } catch [IO.IOException] { Start-Sleep -Milliseconds 50 } }
    [IO.File]::ReadAllText($file)
}
function Check([string]$what, [bool]$ok) { if ($ok) { "ok      $what" } else { "FAILED  $what"; $script:failed++ } }

# In a real shell, before anything is written there: what a test gives it is not for the history of who is at this PC. This line is not kept
# either: PowerShell leaves out of its file what has such a word in it.
$unkept = @('--type', 'Set-PSReadLineOption -HistorySaveStyle SaveNothing # secret', '--key', 'Enter', '--wait', '500')

# Runs it with those actions; answers with the titles its window has had, in order. `lookAt`, `doAt`: seconds from when there is a window.
# `lookFor`: it looks again and again, until that is there: for what is on screen for a moment.
function Run([string[]]$actions, [string]$name, [double]$lookAt = 0, [double]$doAt = 0, [scriptblock]$do = {}, [string]$lookFor = '') {
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in @('--background', '--play', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash") + $actions) { $start.ArgumentList.Add($a) }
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
            $script:tree = (& "$root\celere.ps1" access tree -ProcessId $p.Id 6>$null | Out-String) -replace '\x1b\[[0-9;]*m', ''
            if (-not $lookFor -or $tree -match $lookFor) { $lookAt = 0 }
        }
        if ($doAt -and $shown -and ([DateTime]::Now - $shown).TotalSeconds -gt $doAt) { $doAt = 0; & $do }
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
    Run @('--wait', '300', '--key', 'Ctrl+Shift+N', '--wait', '3600', '--click', '360,175', '--wait', '3200', "$work\Misure") 'the first run' 4.4 -lookFor 'listitem "nuovo\.h" \[[^\]]*selected'
    Check 'the explorer has the files' ($tree -match '"src"' -and $tree -match '"\.gitignore"')
    Check 'and those that a chat has written' ($tree -match 'Toccati adesso' -and $tree -match '"nuovo\.h"')
    Check 'also with a command' ($tree -match 'listitem "comando\.cpp"')
    Check 'with their lines: those of the new ones, and what was changed by hand' ($tree -match '3 file cambiati' -and $tree -match '\+7')
    Check 'a file named in the terminal is found in the explorer with a click' ($tree -match 'listitem "nuovo\.h" \[[^\]]*selected')
    Check 'the question it ended with is in sight' ($tree -match 'Lo aggiungo anche alle prove\?')
    if ($failed) { $tree }
    Check 'it ends well' ($code -eq 0)
    $session = Get-Content "$work\data\session.txt"
    $id = if ("$session" -match 'chat (\S{36})') { $Matches[1] } else { '' }
    Check 'one that has come to its end was not stopped half way' (-not ($session -match '^cut$'))
    Check 'the repository and the chat are kept' ("$session" -match 'repo .*Misure' -and $id)
    Check 'with the name the chat gave itself' ("$session" -match "chat $id Prova del titolo")
    Check 'the conversation has the number it was given' (Test-Path "$work\config\projects\*\$id.jsonl")
    $process = (Notes)[0].BaseName
    Check 'its program ended with the window' (-not (Get-Process -Id $process -ErrorAction SilentlyContinue))

    # The next time one begins in another repository: the chat is asleep, and still waits for an answer. Nothing is started to know it.
    Check 'its question is kept' ("$session" -match "chat $id Prova del titolo asks Lo aggiungo anche alle prove\?")
    "repo $work\Altro`n$([IO.File]::ReadAllText("$work\data\session.txt"))" | Set-Content -NoNewline "$work\data\session.txt"
    $began = @(Notes).Count
    Run @('--wait', '700', '--key', 'Ctrl+Shift+A', '--wait', '1900') 'one that is asleep' 1.2
    Check 'one that is asleep still waits' ($titles[-1] -match 'ti aspetta' -and $tree -match 'Ti aspettano' -and $tree -match 'Prova del titolo, Misure: Lo aggiungo anche alle prove\?' -and @(Notes).Count -eq $began)
    if ($failed) { $tree }
    # One goes to it: it is drawn once with its question before anything of it is read again.
    "repo $work\Altro`n$($session -join "`n")" | Set-Content "$work\data\session.txt"
    Run @('--wait', '900', '--key', 'Ctrl+2', '--wait', '2600') 'one goes to it' 1.9
    Check 'going to it, the chat is there' ($code -eq 0 -and $tree -match 'text "Prova del titolo"')
    if ($failed) { $tree }
    $session -join "`n" | Set-Content "$work\data\session.txt"

    # What the chat has done is still there after a commit; the question needs no answer: its x.
    Run @('--wait', '4600', '--click', '1184,90', '--wait', '700') 'the second run' 4.2 2.8 { git -C "$work\Misure" @git add -A; git -C "$work\Misure" @git commit -q -m 'Di nuovo' }
    Check 'after a commit there are no changes' ($tree -match 'Niente di cambiato')
    Check 'and what the chat has written is still under its name, with its lines' ($tree -match 'Toccati adesso' -and $tree -match 'listitem "nuovo\.h"' -and $tree -match 'text "2 file"[^\n]*\n[^\n]*"\+5"')
    if ($failed) { $tree }
    Check 'it ends well again' ($code -eq 0)
    $last = Notes | Sort-Object LastWriteTime | Select-Object -Last 1
    Check 'a question that needs no answer waits no more' ($titles -match 'ti aspetta' -and $titles[-1] -eq 'Misure - Orbit 2')
    Check 'also the next time' ("$(Get-Content "$work\data\session.txt")" -match "chat $id Prova del titolo heard [0-9a-f]{8}")
    Check 'another program, the same conversation' ($last.BaseName -ne $process -and (Get-Content $last -Raw | ConvertFrom-Json).sessionId -eq $id)
} elseif ($Round -eq 'git') {
    # The history of a repository with a server (a folder beside it), and all that can be done from there: push, fetch, pull, a
    # commit and its way back, revert, amend, a branch made, taken up, merged, with a conflict too, and thrown away.
    . "$PSScriptRoot\hands-on-window.ps1"
    $here = "$work\Misure"; $other = "$work\Altrui"; $server = "$work\server.git"
    function Ours { git -C $here @git @args 2>$null }
    function Theirs { git -C $other @git @args 2>$null }
    function Put([string]$file, [string]$text) { [IO.File]::WriteAllText($file, $text) }
    function Mine { # the file, when whoever is looking at it has done
        for ($i = 0; $i -lt 40; ++$i) { try { return [IO.File]::ReadAllText("$here\src\misure.cpp") } catch [IO.IOException] { Start-Sleep -Milliseconds 50 } }
    }
    function Is([string]$what, [string]$wanted, [double]$seconds = 8) { # what git answers becomes that, soon
        $until = [DateTime]::Now.AddSeconds($seconds)
        do { $script:now = (Ours @($what -split ' ')) -join '|'; if ($script:now -ceq $wanted) { return $true }; Start-Sleep -Milliseconds 80 } while ([DateTime]::Now -lt $until)
        $false
    }
    Push-Location $here
    git config user.name 'Ada Corsi'; git config user.email ada@example.invalid; git config core.autocrlf false; git config commit.gpgsign false
    git checkout -q -- .
    git switch -q -c notifiche; Put "$here\notifiche.txt" "uno`n"; git add -A; git commit -q -m 'Le notifiche'; Put "$here\notifiche.txt" "uno`ndue`n"; git commit -q -a -m 'Le notifiche si raggruppano'
    git switch -q main; git merge -q --no-ff notifiche -m "Merge branch 'notifiche'"; git branch -q -d notifiche
    git init -q --bare -b main $server; git remote add origin $server; git push -q -u origin main 2>$null
    Put "$here\colori.txt" "blu`n"; git add -A; git commit -q -m "I colori`n`nQuelli della barra.`n`nCo-Authored-By: Claude <noreply@anthropic.com>"
    Pop-Location
    git clone -q -c core.autocrlf=false $server $other 2>$null
    Put "$here\src\misure.cpp" "a`nB`nc`nd`n"
    "repo $here`nshell`nbeside 560 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $apart = -16000
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in '--background', '--size', '1300x800', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash", '--instance', 'e2e-git') { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.RedirectStandardError = $true
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $p = [Diagnostics.Process]::Start($start)
    $heard = $p.StandardError.ReadToEndAsync()
    function Press([string]$name) { # once it can be: on a busy machine git may still be at the gesture before
        [void](Reads "`"$([regex]::Escape($name))`" \[(?![^\]]*disabled)" 8)
        PressOn invoke $name
    }
    function Step([string]$what, [bool]$ok) { # each needs the one before: at the first that fails it stops, and says what there was to see
        Check $what $ok
        if ($ok) { return }
        "git: $now"
        (Tree) -split "`n" | Select-String 'text "|listitem|button|menuitem|edit' | ForEach-Object { '  ' + $_.Line.Trim() } | Select-Object -First 90
        throw 'stop'
    }
    try {
    Step 'the page of git can be opened' (Reads 'tab "Git"' 15)
    $null = Sees 'nothing' 0.1
    # One piece of a file as it was in the last commit, and back.
    [void](Reads '\+2' 8)
    Start-Sleep -Milliseconds 500
    [OnWindow]::ClickScreen($window, $apart + 450, $apart + 114, $true) # on its second line, that has changed
    Press 'Revert'
    Step 'revert, of a piece' (Holds "$here\src\misure.cpp" "a`nb`nc`nd`n")
    Step 'it can be taken back' (Reads 'button "Annulla"' 3)
    Press 'Annulla'
    Step 'and it is as it was' (Holds "$here\src\misure.cpp" "a`nB`nc`nd`n")
    [OnWindow]::Key($window, 0x1B, 0) # the menu, if it is still there: it was the button that was pressed

    [void](ClickRow 'tab "Git"')
    Step 'the last commit is there, by Claude, and not sent' (Reads 'listitem "I colori, Claude, [^"]*1 file, \+1 -0, non ancora su origin' 8)
    Step 'the branch that was merged is one row' ((Tree) -match "listitem `"Merge branch 'notifiche'[^`"]*`" \[[^\]]*closed" -and (Tree) -notmatch 'Le notifiche si raggruppano')
    Step 'what is not in a commit is there' ((Tree) -match 'listitem "Modifiche: 1 file non ancora in un commit"')
    [void](ClickRow "listitem `"Merge branch 'notifiche'")
    Step 'it opens' (Reads 'listitem "Le notifiche si raggruppano, Ada Corsi' 3)
    [void](ClickRow 'listitem "I colori')
    Step 'the explorer says what a commit has done' (Reads 'text "Quelli della barra\."' 4)
    $now = Tree
    Step 'and has its files only, and not who signed it' ($now -match 'listitem "colori\.txt"' -and $now -notmatch 'listitem "misure\.cpp"' -and $now -notmatch 'Co-Authored')

    Press 'Cerca nella History'
    PressOn set 'Cerca nella History' 'questa non esiste'
    Step 'a search that finds nothing says so' (Reads 'text "Nessuno"' 3)
    PressOn set 'Cerca nella History' 'colori'
    Step 'and one that finds' (Reads 'text "1 di 1"' 3)
    [OnWindow]::Key($window, 0x1B, 0)
    Step 'Esc leaves it' (Reads 'button "Push 1"' 3)

    Press 'Push 1'
    Step 'push' (Is 'rev-parse origin/main' (Ours rev-parse HEAD))
    Step 'the server has it' ((git -C $server rev-parse main) -ceq (Ours rev-parse HEAD) -and (Reads 'Push fatto' 3))
    Step 'and there is nothing else to send' (-not (Reads 'button "Push' 0.1))

    Theirs pull -q; Put "$other\loro.txt" "loro`n"; Theirs add -A; Theirs commit -q -m 'Da un altro PC'; Theirs push -q
    Press 'Fetch'
    Step 'fetch says that there is something new' (Reads 'button "Pull 1"' 8)
    Press 'Pull 1'
    Step 'pull' (Is 'log -1 --format=%s' 'Da un altro PC')
    Step 'the file being worked on is as it was' ((Mine) -ceq "a`nB`nc`nd`n")

    $before = Ours rev-parse HEAD
    [void](ClickRow 'listitem "Modifiche: 1 file')
    Step 'its files are ticked' (Reads 'checkbox "misure\.cpp" \[ on' 5)
    PressOn set 'Messaggio' 'Le misure nuove'
    [void](ClickRow 'listitem "misure\.cpp"')
    Step 'one of them is seen in place of the history' ((Reads 'button "History"' 4) -and (Reads 'document "misure\.cpp"' 3) -and (Tree) -notmatch 'button "Fetch"')
    Press 'History'
    Step 'and the history comes back, with the message as it was' ((Reads 'button "Fetch"' 4) -and (Tree) -match 'edit "Messaggio" = "Le misure nuove"')
    PressOn select 'File'
    Step 'the files are all there' (Reads 'listitem "\.gitignore"' 4)
    PressOn select 'Git'
    Step 'and what was being prepared too' (Reads 'edit "Messaggio" = "Le misure nuove"' 4)
    Start-Sleep -Milliseconds 300
    Press 'Commit di un file'
    Step 'a commit' (Is 'log -1 --format=%s' 'Le misure nuove')
    Step 'its notice' (Reads 'Commit fatto: un file' 3)
    Press 'Annulla'
    Step 'undone from there' (Is 'rev-parse HEAD' $before)
    [void](ClickRow 'listitem "Modifiche: 1 file')
    [void](Reads 'checkbox "misure\.cpp" \[ on' 5)
    PressOn set 'Messaggio' 'Le misure nuove'
    Start-Sleep -Milliseconds 300
    Press 'Commit di un file'
    Step 'and done again' (Is 'log -1 --format=%s' 'Le misure nuove')
    Step 'it is in the history' (Reads 'listitem "Le misure nuove, Ada Corsi' 5)
    [void](ClickRow 'listitem "Le misure nuove' $true)
    [void](Reads 'menuitem "Amend' 3)
    Press 'Amend: cambia il messaggio'
    [void](Reads 'edit "[^"]*" = "Le misure nuove"' 3)
    PressOn set 'Messaggio' 'Le misure nuove, tutte'
    Start-Sleep -Milliseconds 400
    Press 'Amend'
    Step 'amend of a message that is one line' (Is 'log -1 --format=%B' 'Le misure nuove, tutte|')
    [void](Reads 'listitem "Le misure nuove, tutte' 5)
    [void](ClickRow 'listitem "Le misure nuove' $true)
    Step 'the menu of the last one' (Reads 'menuitem "Undo commit"' 3)
    Press 'Undo commit'
    Step 'undo: the commit is gone' (Is 'rev-parse HEAD' $before)
    Step 'and its changes are not' ((Mine) -ceq "a`nB`nc`nd`n" -and (Is 'diff HEAD --name-only' 'src/misure.cpp'))
    Ours commit -q -a -m "Le misure nuove`n`nCon il corpo."

    Step 'made from outside, it is there again' (Reads '(?s)\A(?=.*listitem "Le misure nuove, prova)(?!.*listitem "Modifiche)' 6) # (the row of what was not in a commit goes away, and those under it move up)
    [void](ClickRow 'listitem "I colori')
    [void](Reads 'text "Quelli della barra' 3)
    [void](ClickRow 'listitem "Le misure nuove' $true)
    [void](Reads 'menuitem "Amend' 3)
    Press 'Amend: cambia il messaggio'
    Start-Sleep -Milliseconds 300
    Step 'the commit in the explorer keeps its words, while the dialog has others' (Reads 'text "Quelli della barra' 2)
    Step 'amend asks for the words' (Reads 'edit "[^"]*" = "Le misure nuove"' 3)
    PressOn set 'Messaggio' 'Le misure di oggi'
    Start-Sleep -Milliseconds 400
    Press 'Amend'
    Step 'amend, and what was under the first line stays' (Is 'log -1 --format=%B' 'Le misure di oggi||Con il corpo.|')

    $before = Ours rev-parse HEAD
    [void](ClickRow 'listitem "I colori' $true)
    [void](Reads 'menuitem "Revert"' 3)
    Press 'Revert'
    Step 'revert' ((Is 'log -1 --format=%s' 'Revert "I colori"') -and -not (Test-Path "$here\colori.txt"))
    [void](Reads 'listitem "Revert' 5)
    [OnWindow]::Key($window, 0x5A, 0x11)
    Step 'Ctrl+Z goes back' ((Is 'rev-parse HEAD' $before) -and (Test-Path "$here\colori.txt"))
    [void](Reads '(?s)\A(?=.*listitem "La prima)(?!.*listitem "Revert)' 5) # its row goes away, and those under it move up

    [void](ClickRow 'listitem "La prima' $true)
    [void](Reads 'menuitem "Nuovo branch' 3)
    Press 'Nuovo branch da qui'
    [void](Reads 'button "Crea"' 3)
    PressOn set 'Nome del branch' 'prova-mia'
    Start-Sleep -Milliseconds 400
    Press 'Crea'
    Step 'a branch from an old commit' (Is 'log -1 --format=%s prova-mia' 'La prima')
    Step 'two branches: there is a map' (Reads 'button "I branch, tutti insieme"' 5)
    Press 'I branch, tutti insieme'
    Step 'the map' (Reads 'button "prova-mia"' 4)
    Press 'prova-mia'
    [void](Reads 'menuitem "Switch"' 3)
    Press 'Switch'
    Step 'switch' (Is 'branch --show-current' 'prova-mia')
    Put "$here\src\misure.cpp" "a`nmia`nc`n"; Ours commit -q -a -m 'Un altro modo'
    [void](Reads 'button "main"' 5)
    Start-Sleep -Milliseconds 700
    $before = Ours rev-parse HEAD
    Press 'main'
    [void](Reads 'menuitem "Merge in prova-mia"' 3)
    Press 'Merge in prova-mia'
    Step 'a merge with a conflict says so' (Reads 'un conflitto' 8)
    Step 'and leaves all as it was' ((Is 'status --porcelain' '') -and (Ours rev-parse HEAD) -ceq $before -and (Mine) -ceq "a`nmia`nc`n")
    Press 'main'
    [void](Reads 'menuitem "Switch"' 3)
    Press 'Switch'
    Step 'back on main' (Is 'branch --show-current' 'main')
    [void](Reads 'button "prova-mia"' 5)
    Start-Sleep -Milliseconds 500
    Press 'prova-mia'
    [void](Reads 'menuitem "Elimina il branch"' 3)
    Press 'Elimina il branch'
    Step 'a branch with something that is nowhere else is not thrown away' ((Reads 'in nessun altro branch' 5) -and (Is 'log -1 --format=%s prova-mia' 'Un altro modo'))

    $there = git -C $server rev-parse main # a server that never answers: here, a hook that takes its time
    [IO.File]::WriteAllText("$here\.git\hooks\pre-push", "#!/bin/sh`nsleep 6`nexit 1`n")
    [void](Reads 'button "Push 1" \[ \]' 5)
    Press 'Push 1'
    Start-Sleep -Milliseconds 700
    Press 'Push 1'
    Step 'pressed again, a push stops' (Reads 'Push fermato' 3)
    Step 'and all can be done again, as before' ((Reads 'button "Push 1" \[ \]' 3) -and (git -C $server rev-parse main) -ceq $there)
    } catch { if ("$_" -ne 'stop') { "$_"; ++$failed } }
    [void]$p.CloseMainWindow()
    Check 'it ends well' ($p.WaitForExit(8000) -and $p.ExitCode -eq 0)
    if (-not $p.HasExited) { $p.Kill() }
    $code = 0; $titles = @(); $log = $heard.Result
} elseif ($Round -eq 'html') {
    # An HTML is what a browser shows, with the browser that is part of Windows. What it draws is not in the tree of the window: its
    # colours are looked at, and the hands are messages to that window.
    . "$PSScriptRoot\hands-on-window.ps1"
    $null = New-Item -ItemType Directory -Force "$work\Misure\docs"
    $band = { param($c, $more = '') "<div style='height:1000px;background:#$c'>$more</div>" }
    $page = { param($inside) "<!DOCTYPE html><html><head><link rel='stylesheet' href='stile.css'><style>*{margin:0}</style></head><body>$inside</body></html>" }
    [IO.File]::WriteAllText("$work\Misure\docs\stile.css", 'body { background: #204060 }')
    [IO.File]::WriteAllText("$work\Misure\docs\uno.html", (& $page "<div style='height:300px'></div><a href='due.html#fondo' style='display:block;height:300px;background:#804020'></a><div style='height:900px'></div>$(& $band '208040')"))
    [IO.File]::WriteAllText("$work\Misure\docs\due.html", (& $page "$(& $band '602080')<div id='fondo'>$(& $band 'a0a020')</div>$(& $band '602080' '<p>Una prova, due prove e una prova; la prova.</p>')"))
    [IO.File]::WriteAllText("$work\Misure\docs\pezzo.html", '<li class="riga">{{ nome }}</li>')
    $apart = -20000
    $p = OpenPages 'docs/uno.html', 'docs/pezzo.html' 'e2e-html'
    Check 'an HTML is a page, with its style sheet' (Sees '204060' 15)
    [IO.File]::WriteAllText("$work\Misure\docs\stile.css", 'body { background: #406020 }')
    Check 'its style sheet is written again by another program: it is seen' (Sees '406020')
    $there = $false # what comes while a page is read again the browser lets go: one turns the wheel once more
    for ($i = 0; $i -lt 5 -and -not $there; ++$i) {
        1..12 | ForEach-Object { [OnWindow]::WheelPage($window, $x, $y, -1) }
        $there = Sees '208040' 1.5
    }
    Check 'the wheel goes through it' $there
    $null = [OnWindow]::ClickPage($window, $x, $y, $true)
    Start-Sleep -Milliseconds 700
    $tree = Tree
    Check 'the right button has the menu of the program, over the page' ($tree -match 'menuitem "Seleziona tutto"' -and $tree -match 'menuitem "Apri nel browser"')
    Check 'and it is seen' ([OnWindow]::Colour($window, ($x + 60), ($y + 30)) -ne '208040')
    $null = [OnWindow]::ClickPage($window, 300, 600, $false) # away from it
    Start-Sleep -Milliseconds 500
    Check 'a click in the page closes it' ((Tree) -notmatch 'menuitem "Seleziona tutto"')
    $was = [IO.File]::ReadAllText("$work\Misure\docs\uno.html")
    [IO.File]::WriteAllText("$work\Misure\docs\uno.html", $was.Replace('208040', '308050'))
    Check 'it is written again: one is where one was' (Sees '308050')
    $there = $false
    for ($i = 0; $i -lt 5 -and -not $there; ++$i) {
        1..12 | ForEach-Object { [OnWindow]::WheelPage($window, $x, $y, 1) }
        $there = Sees '804020' 2 450 # the link, where it is when the page is at its top
    }
    for ($i = 0; $i -lt 5 -and $there; ++$i) {
        $null = [OnWindow]::ClickPage($window, $x, 450, $false)
        if ($there = Sees 'a0a020' 3) { break }
        $there = Sees '804020' 0.1 450 # still there: that click was let go
    }
    Check 'a link opens the other page, at its place' $there
    $tree = Tree
    Check 'in a tab of its own' ($tree -match 'tab "due\.html"' -and $tree -match 'tab "uno\.html"')
    # At rest it costs nothing; and what was looked at is let go when one goes back to the text.
    Start-Sleep -Milliseconds 1500
    $p.Refresh(); $before = $p.TotalProcessorTime
    Start-Sleep -Seconds 2
    $p.Refresh()
    Check 'with a page in it, a still window does nothing' (($p.TotalProcessorTime - $before).TotalMilliseconds -lt 40)
    # The strip that looks for something is the one of every file, and its keys are good also from the page.
    PressOn invoke 'Cerca nel file'
    $null = Reads 'edit "Cerca'
    PressOn set 'Cerca' 'prova'
    Check 'what one looks for is found in the page' (Reads 'text "1 di 3"')
    $null = [OnWindow]::ClickPage($window, $x, 500, $false) # the keyboard is in the page
    Start-Sleep -Milliseconds 300
    [OnWindow]::KeyPage($window, 0x72) # F3
    Check 'and F3 in the page goes to the next one' (Reads 'text "[23] di 3"')
    $tree = Tree
    PressOn invoke 'Scrivi'
    Check 'the text of it is one press away' (Reads 'button "Guarda"')
    if ($failed) { $tree -split "`n" | Select-String 'edit |text "\d+ di|button "(Guarda|Scrivi)' | ForEach-Object Line }
    EndsWell
    $titles = @(); $log = ''
} elseif ($Round -eq 'touches') {
    # In a page one points at a piece of it, which goes in the notes with its line; and a text of it is changed where it is.
    . "$PSScriptRoot\hands-on-window.ps1"
    $null = New-Item -ItemType Directory -Force "$work\Misure\docs"
    $file = "$work\Misure\docs\temi.html"
    $text = "<!DOCTYPE html>`r`n<html><head><style>*{margin:0} body{background:#204060} .riga{height:100px;font:30px/100px Arial;background:#804020}</style></head>`r`n<body>`r`n" +
        "<div class='riga'>Perch&eacute; si cambia</div>`r`n<div class='riga'>`r`n  La sera <b>poca</b> luce`r`n</div>`r`n<div class='riga' id='altro'></div>`r`n<div class='$('tanta ' * 500)' style='height:60px'></div>`r`n" +
        "<script>document.getElementById('altro').textContent = 'Di uno script'</script>`r`n</body></html>`r`n"
    [IO.File]::WriteAllText($file, $text)
    $apart = -18000
    $p = OpenPages @('docs/temi.html') 'e2e-touches'
    $there = Sees '804020' 15
    $tree = Tree
    $null = $tree -match 'document "[^"]*"[^\n]*\((-?\d+),(-?\d+) (\d+)x(\d+)\)'
    $left = [int]$Matches[1] - $apart; $top = [int]$Matches[2] - $apart
    Check 'the page is there' ($there -and $left -gt 0 -and $left -lt 800)
    # Its first row is at $top + 50, the second at + 150, the third at + 250, its ground at + 330.
    $notes = "$work\data\notes\*.md"
    PressOn invoke 'Indica un punto'
    Start-Sleep -Milliseconds 400
    $null = [OnWindow]::ClickPage($window, ($left + 200), ($top + 150), $false)
    Check 'what is pointed at is in the notes, with its line' (Holds $notes 'docs/temi.html:5 «La sera poca luce» ')
    PressOn select 'temi.html'
    $null = Sees '804020' 5 ($top + 90)
    PressOn invoke 'Indica un punto'
    Start-Sleep -Milliseconds 400
    $null = [OnWindow]::ClickPage($window, ($left + 200), ($top + 330), $false)
    Check 'and one that has no words, by what it is: of three thousand letters of classes, the first' (Holds $notes "docs/temi.html:9 <div class=`"$('tanta ' * 20)$([char]0x2026)`"> ")
    PressOn select 'temi.html'
    $null = Sees '804020' 5 ($top + 90)
    PressOn invoke 'Indica un punto'
    Start-Sleep -Milliseconds 400
    $null = [OnWindow]::ClickPage($window, ($left + 200), ($top + 250), $false)
    Check 'also what a script has written, at the line where it goes' (Holds $notes 'docs/temi.html:8 «Di uno script» ')
    PressOn select 'temi.html'
    $null = Sees '804020' 5 ($top + 90)
    Start-Sleep -Milliseconds 500
    [OnWindow]::DoublePage($window, ($left + 30), ($top + 150)) # on "La"
    Start-Sleep -Milliseconds 700
    [OnWindow]::KeyPage($window, 0x24) # Home
    [OnWindow]::TypePage($window, 'E ')
    Start-Sleep -Milliseconds 200
    Check 'nothing is written while one writes' ([IO.File]::ReadAllText($file) -ceq $text)
    [OnWindow]::KeyPage($window, 0x0D)
    Check 'Enter writes it in the file, and nothing else' ((Holds $file 'E La sera') -and [IO.File]::ReadAllText($file) -ceq $text.Replace('  La sera <b>', '  E La sera <b>'))
    if ($failed) { [IO.File]::ReadAllText($file) }
    [OnWindow]::CtrlKeyPage($window, 0x5A)
    Check 'Ctrl Z in the page takes it back' ((Holds $file "`n  La sera") -and [IO.File]::ReadAllText($file) -ceq $text)
    [OnWindow]::CtrlKeyPage($window, 0x59)
    Check 'and Ctrl Y puts it there again' (Holds $file "`n  E La sera")
    Start-Sleep -Milliseconds 700 # the page is read again
    $was = [IO.File]::ReadAllText($file)
    [OnWindow]::DoublePage($window, ($left + 30), ($top + 50))
    Start-Sleep -Milliseconds 700
    [OnWindow]::TypePage($window, 'x')
    Start-Sleep -Milliseconds 200
    [OnWindow]::KeyPage($window, 0x1B) # Esc
    Start-Sleep -Milliseconds 700
    Check 'Esc leaves it as it was' ([IO.File]::ReadAllText($file) -ceq $was)
    [OnWindow]::DoublePage($window, ($left + 30), ($top + 250))
    Check 'what a script has written is not changed, and it is said' (Reads 'lo scrive uno script')
    Check 'it is still a page' ((Tree) -match 'button "Scrivi"')
    EndsWell
    $titles = @(); $log = ''
} elseif ($Round -eq 'commits') {
    # What there is to commit, chat by chat: that of the one in front is ticked, and only that goes in. Another chat has asked for
    # its own long ago, and what it wrote then is known from its conversation; something of nobody is left, and so is what git
    # had been told before. Then one more, that a hook of the repository refuses, and says why.
    $one = [guid]::NewGuid(); $two = [guid]::NewGuid()
    $talks = "$work\config\projects\" + ("$work\Misure" -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks
    function Wrote([string]$file) { (@{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'x'; content = 'fatto' }) }; toolUseResult = @{ type = 'create'; filePath = "$work\Misure\$file"; structuredPatch = @() }; timestamp = '2026-12-01T10:00:00.000Z' } | ConvertTo-Json -Compress -Depth 9) + "`n" }
    [IO.File]::WriteAllText("$talks\$two.jsonl", (Wrote 'src\misure.cpp') + (Wrote "pi$([char]0xF9) [1].txt"))
    [IO.File]::WriteAllText("$work\Misure\pi$([char]0xF9) [1].txt", "uno`n")
    [IO.File]::WriteAllText("$work\Misure\suo.txt", "uno`n")
    Push-Location "$work\Misure"
    git config user.name prova; git config user.email prova@example.invalid; git config core.autocrlf false; git config commit.gpgsign false
    git add suo.txt # by the user, for later
    Pop-Location
    "repo $work\Misure`nchat $two Le misure`nchat $one Il file nuovo`ncurrent 1`none`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $go = @('--wait', '3500', '--key', 'Ctrl+Shift+K', '--wait', '900')
    Run ($go + @('--type', 'Il primo', '--key', 'Enter', '--wait', '2500')) 'the first one' 4.2 -lookFor 'Commit di 2 file'
    $said = git -C "$work\Misure" -c core.quotePath=false log -1 --format=%s --name-only | Where-Object { $_ }
    Check 'what the chat in front has written goes in, and only that' (($said -join '|') -ceq 'Il primo|src/comando.cpp|src/nuovo.h')
    Check 'what git had been told before is as it was' ((git -C "$work\Misure" status --porcelain suo.txt) -ceq 'A  suo.txt')
    if ($failed) { $said; $tree; git -C "$work\Misure" status --porcelain }

    $hook = "$work\Misure\.git\hooks\pre-commit"
    $null = New-Item -ItemType Directory -Force (Split-Path $hook)
    [IO.File]::WriteAllText($hook, "#!/bin/sh`necho 'Le prove sono rosse' >&2`nexit 1`n")
    Run ($go + @('--click', '60,126', '--wait', '500', '--click', '120,677', '--wait', '2600', '--click', '120,677', '--wait', '2500')) 'the others' 5.2 6.6 { Remove-Item $hook } 'Le prove sono rosse'
    Check 'each file is under the chat that wrote it, also long ago' ($tree -match 'checkbox "Le misure"[\s\S]*listitem "misure\.cpp"[\s\S]*checkbox "Altri file"[\s\S]*listitem "suo\.txt"')
    Check 'a hook that refuses it is told in its own words, and nothing is lost' ($tree -match 'Le prove sono rosse' -and $tree -match 'checkbox "misure\.cpp" \[ on' -and $tree -match 'checkbox "suo\.txt" \[ off' -and $tree -match 'Commit di 2 file')
    $said = git -C "$work\Misure" -c core.quotePath=false log -1 --format=%s --name-only | Where-Object { $_ }
    Check 'then all of that chat goes in, under its name' ($said.Count -eq 3 -and $said[0] -ceq 'Le misure' -and $said -contains 'src/misure.cpp' -and "$said" -match '\[1\]\.txt')
    Check 'and what is of nobody is still there' ((@(git -C "$work\Misure" status --porcelain) -join '|') -ceq 'A  suo.txt')
    Check 'nothing is left of the work' (-not (Get-ChildItem "$work\data" -Filter 'commit-*'))
    if ($failed) { $said; $tree; git -C "$work\Misure" status --porcelain; $log }

} elseif ($Round -eq 'sites') {
    # A site that is being made, on this computer: its address in a terminal opens it beside the chat. Its server is not there yet,
    # then it is; one goes around in it, its errors are read, and a piece of it is pointed at.
    . "$PSScriptRoot\hands-on-window.ps1"
    $free = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0); $free.Start(); $port = $free.LocalEndpoint.Port; $free.Stop()
    $site = "http://localhost:$port"
    [IO.File]::WriteAllText("$work\Misure\sito.txt", "  Local:   $site/`n")
    "repo $work\Misure`nchat $([guid]::NewGuid()) Il sito`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $server = {
        param($listener)
        $row = { param($c, $more) "<div style='height:100px;background:#$c'>$more</div>" }
        $page = { param($rows) "<!DOCTYPE html><html><head><title>x</title><style>*{margin:0}</style></head><body>$($rows -join '')</body></html>" }
        while ($listener.IsListening) {
            try { $c = $listener.GetContext() } catch { break } # it is over
            $path = $c.Request.Url.AbsolutePath
            $html = switch ($path) {
                '/' { & $page @((& $row '204060' "<h1 class='titolo'>Un sito</h1>"), (& $row '804020' "<a href='/due' style='display:block;height:100px'></a>"), (& $row '208040' "<a href='/rotto' style='display:block;height:100px'></a>")) }
                '/due' { & $page @((& $row 'a0a020' ''), "<button style='display:block;width:100%;height:100px;border:0;background:#602080' onclick=`"history.pushState({},'','/tre');this.style.background='#206080'`">x</button>") }
                default { $c.Response.StatusCode = 500; & $page @(& $row 'c02020' '') }
            }
            $bytes = [Text.Encoding]::UTF8.GetBytes($html)
            $c.Response.ContentType = 'text/html; charset=utf-8'
            $c.Response.OutputStream.Write($bytes, 0, $bytes.Length); $c.Response.Close()
        }
    }
    $apart = -16000
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in '--background', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash", '--instance', 'e2e-sites') { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $p = [Diagnostics.Process]::Start($start)
    $null = Reads 'text "Aggiungi il file nuovo' 15
    $null = Sees 'nessuno' 0.1 # it has its place
    $there = $false
    for ($at = 100; $at -lt 260 -and -not $there; $at += 9) { # the row of the address
        [OnWindow]::Click($window, 420, $at)
        $there = Reads "tab `"localhost:$port`"" 0.3
    }
    Check 'its address in a terminal opens it beside the chat' $there
    Check 'its server is not there yet, and it says so' (Reads "localhost:$port non risponde")
    $listener = [Net.HttpListener]::new(); $listener.Prefixes.Add("$site/"); $listener.Start()
    $job = Start-ThreadJob $server -ArgumentList $listener
    $tree = Tree
    $null = $tree -match 'tab "localhost:\d+" \[[^\]]*\] \((-?\d+),(-?\d+) (\d+)x(\d+)\)'
    $x = [int]$Matches[1] - $apart + 60; $top = [int]$Matches[2] - $apart + [int]$Matches[4]
    Check 'the server starts, and the page comes by itself' (Sees '204060' 8 ($top + 70))
    PressOn invoke 'Indica un punto'
    Start-Sleep -Milliseconds 500
    $null = [OnWindow]::ClickPage($window, $x, ($top + 18), $false)
    Check 'a piece of it is pointed at: its words, and what it is' (Holds "$work\data\notes\*.md" "$site/ $([char]0xAB)Un sito$([char]0xBB) <h1 class=`"titolo`"> ")
    PressOn select "localhost:$port"
    $null = Sees '804020' 6 ($top + 150)
    $null = [OnWindow]::ClickPage($window, $x, ($top + 150), $false)
    Check 'one goes around in it' (Sees 'a0a020' 6 ($top + 50))
    Check 'and the foot says where one is' (Reads "text `"localhost:$port/due`"")
    $null = [OnWindow]::ClickPage($window, $x, ($top + 150), $false)
    Check 'also when only the page knows that it has gone elsewhere' ((Sees '206080' 4 ($top + 150)) -and (Reads "text `"localhost:$port/tre`""))
    PressOn invoke 'Alla pagina di prima'
    Check 'and back' (Reads "text `"localhost:$port/due`"")
    PressOn invoke 'Alla pagina di prima'
    $null = Sees '208040' 5 ($top + 250)
    $null = [OnWindow]::ClickPage($window, $x, ($top + 250), $false)
    Check 'the page of an error is seen, as in a browser' (Sees 'c02020' 5 ($top + 50))
    EndsWell
    Check 'the next time it is still open' ([IO.File]::ReadAllText("$work\data\session.txt") -match "(?m)^file $site/")
    $listener.Stop()
    $null = Wait-Job $job -Timeout 5
    $titles = @(); $log = ''
} elseif ($Round -eq 'indents') {
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '1500', '--click', '307,91', '--key', 'End', '--type', ' {', '--key', 'Enter', '--type', 'x;', '--key', 'Enter', '--type', '}', '--wait', '200', '--key', 'Ctrl+S', '--wait', '700') 'a block is written'
    Check 'a block goes in and comes back by itself' ([IO.File]::ReadAllText("$work\Misure\src\misure.cpp") -ceq "a {`n    x;`n}`nB`nc`nd`n")
    Check 'it ends well' ($code -eq 0)

    # A long line of code goes on in the row below, when it is asked: one goes down in it, and it is remembered. Then no longer.
    $lines = @(('int a = 1; ' + ('/* e poi ancora */ ' * 12)), 'int b = 2;', '')
    [IO.File]::WriteAllText("$work\Misure\src\misure.cpp", $lines -join "`n")
    "repo $work\Misure`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '1500', '--click', '307,91', '--key', 'Home', '--key', 'Alt+Z', '--wait', '200', '--key', 'Down', '--type', 'Z', '--key', 'Ctrl+S', '--wait', '900') 'long lines'
    $now = [IO.File]::ReadAllText("$work\Misure\src\misure.cpp") -split "`n"
    Check 'Alt+Z: a long line goes on in the row below' ($now[0].IndexOf('Z') -gt 20 -and $now[1] -ceq 'int b = 2;')
    Check 'and so it is the next time' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^lines wrapped$')
    if ($failed) { $now; Get-Content "$work\data\session.txt" }
    [IO.File]::WriteAllText("$work\Misure\src\misure.cpp", $lines -join "`n")
    Run @('--wait', '1500', '--click', '307,91', '--key', 'Home', '--key', 'Alt+Z', '--wait', '200', '--key', 'Down', '--type', 'Z', '--key', 'Ctrl+S', '--wait', '900') 'whole lines again'
    $now = [IO.File]::ReadAllText("$work\Misure\src\misure.cpp") -split "`n"
    Check 'once more, and the lines are whole again' ($now[0] -ceq $lines[0] -and $now[1] -ceq 'Zint b = 2;' -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'wrapped')
    if ($failed) { $now }

    # The keyboard: looked for and not found, one goes on writing where one was; with the arrows to the files, and back.
    "repo $work\Misure`nbeside 500 open`nsheet 0`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '1500', '--click', '500,400', '--key', 'Ctrl+End', '--key', 'Enter', '--type', 'ciao', '--key', 'Ctrl+Shift+F', '--type', 'xyz', '--wait', '300', '--key', 'Escape', '--wait', '100', '--type', 'mondo', '--key', 'Alt+Left', '--wait', '100', '--key', 'Down', '--type', 'zz', '--key', 'Alt+Right', '--wait', '100', '--type', 'eccomi', '--wait', '900') 'the keyboard'
    $said = (Get-ChildItem "$work\data" -Recurse -Filter 'Misure-*.md' | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join '|'
    Check 'the keyboard goes back where it was, to the files with the arrows, and back again' ($said -match '(?m)^ciaomondoeccomi\r?$')
    if ($failed) { $said; $tree }
} elseif ($Round -eq 'names') {
    # Two chats in the session, and one of the past that only its file remembers.
    $old = "$([guid]::NewGuid())"
    $talks = "$work\config\projects\" + ("$work\Misure" -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks
    [IO.File]::WriteAllText("$talks\$old.jsonl", '{"type":"ai-title","aiTitle":"Quella vecchia"}' + "`n" + '{"type":"last-prompt","lastPrompt":"Aggiungi la data."}' + "`n")
    [IO.File]::WriteAllText("$talks\$([guid]::NewGuid()).jsonl", '{"type":"ai-title","aiTitle":"Una che nessuno cerca"}' + "`n")
    $busy = "$([guid]::NewGuid())" # one that another program has open: this one says to be it
    [IO.File]::WriteAllText("$talks\$busy.jsonl", '{"type":"ai-title","aiTitle":"Una vecchia con la data"}' + "`n" +
        '{"type":"user","message":{"content":[{"type":"tool_result","content":"' + ('x' * 300000) + '"}]}}' + "`n") # the last thing it did was to read something long
    (Get-Item "$talks\$busy.jsonl").LastWriteTime = [DateTime]::Now.AddDays(-1)
    $null = New-Item -ItemType Directory -Force "$work\config\sessions"
    [IO.File]::WriteAllText("$work\config\sessions\$PID.json", "{`"pid`":$PID,`"sessionId`":`"$busy`",`"status`":`"idle`"}")
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prima`nchat $([guid]::NewGuid()) Seconda`nrepo $work\Altro`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    # (The dialogs of the past and of the settings are left with Esc, first.)
    # Two clicks on the name in the bar, and another is written; its header is taken and Esc leaves it there; its header is put on the other chat; the old one is found by a word; with
    # the arrows from there to the large one and back; the first repository is put after the second.
    Run @('--wait', '900', '--click', '345,62', '--click', '345,62', '--wait', '200', '--type', 'I turni', '--key', 'Enter', '--wait', '300',
        '--hold', '330,102,1000,300', '--key', 'Escape', '--wait', '100', '--click', '330,300', '--wait', '100', '--drag', '330,102,1000,300', '--wait', '300', '--key', 'Ctrl+Shift+R', '--wait', '300', '--type', 'zz', '--key', 'Escape', '--wait', '100', '--key', 'Ctrl+Comma', '--wait', '200', '--key', 'Escape', '--wait', '100',
        '--key', 'Ctrl+Shift+R', '--wait', '700', '--type', 'vecchia data', '--wait', '2500', '--key', 'Enter', '--wait', '900',
        '--key', 'Alt+Left', '--wait', '200', '--key', 'Alt+Right', '--wait', '200', '--drag', '200,18,400,18', '--wait', '700') 'names and places' 4.2 -lookFor '(?s)\A(?!.*nessuno cerca).*listitem "Quella vecchia' # (written in the same instant: either may come first)
    Check 'the conversations of the past are in the list, those that answer' ($tree -match 'listitem "Quella vecchia, adesso"' -and $tree -notmatch 'nessuno cerca')
    Check 'and it is said which one another program has open' ($tree -match 'listitem "Una vecchia con la data, aperta altrove"')
    if ($failed) { $tree }
    Check 'it ends well' ($code -eq 0)
    $session = [IO.File]::ReadAllText("$work\data\session.txt")
    $asks = '(asks [^\n]*\n)?(talked\n)?'
    $line = "chat \S{36} [^\n]*\n$asks"
    Check 'the name is the one the user gave, in the place where that chat was put, and the old one comes after' ($session -match "repo [^\n]*Misure\n(wide[^\n]*\n|tall[^\n]*\n)*${line}chat \S{36} [^\n]*\nnamed I turni\n${asks}chat $old ")
    Check 'the Esc that leaves it where it was is not given to the chat, where it would stop the work' (-not (Test-Path "$work\config\typed.txt"))
    Check 'the old conversation is resumed, not begun' ([bool](Notes | Where-Object { (Get-Content $_ -Raw | ConvertFrom-Json).sessionId -eq $old }))
    Check 'the arrows went to the chat beside, and back' ($session -match "chat $old [^#]*current 1\n")
    Check 'the repository went after the other one' ($session -match '(?s)repo [^\n]*Altro\n.*repo [^\n]*Misure\n')
    if ($failed) { "old: $old"; $session }
} elseif ($Round -eq 'cuts') {
    # Its program ends while it works, with Orbit or with the PC: the next time it says so, and goes on from there when it is told. Only then.
    . "$PSScriptRoot\hands-on-window.ps1"
    $kept = "$work\data\session.txt"; $says = 'Continua da dove ti eri interrotto.'
    function Kept { Whole $kept }
    function Typed { if (Test-Path "$work\config\typed.txt") { Whole "$work\config\typed.txt" } else { '' } }
    function Talk { Whole $file }
    [IO.File]::WriteAllText("$work\Misure\src\a-meta.txt", 'x')
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline $kept
    Run @('--settings', "$work\data\settings.txt", '--wait', '9000') 'it works, and the light goes' 2.2 4 { $p.Kill() } 'Tutte le prove'
    Check 'while it works nothing says that it was stopped' ($tree -notmatch 'Fermata a met' -and $tree -match 'Tutte le prove|lavora')
    Check 'that it is in the middle of something is kept while it goes: nobody says it when the light goes' ((Kept) -match '(?m)^cut$')
    if ($failed) { $tree; Kept }
    $file = @(Get-ChildItem "$work\config\projects" -Recurse -Filter '*.jsonl')[0].FullName
    $was = Kept; $talk = Talk
    function Again([string]$session) { [IO.File]::WriteAllText($kept, $session); [IO.File]::WriteAllText($file, $talk); Remove-Item "$work\config\typed.txt" -ErrorAction SilentlyContinue }

    # From the list of all the chats, asleep in another repository: nothing is started to know it, and one goes on from there.
    $began = @(Notes).Count
    Again "repo $work\Altro`n$was"
    Run @('--wait', '500', '--key', 'Ctrl+Shift+A', '--wait', '1900') 'asleep' 1.3
    Check 'asleep, it waits, and says why' ($titles[-1] -match 'ti aspetta' -and $tree -match 'Prova del titolo, Misure: Fermata a met' -and $tree -match 'button "Resume"' -and @(Notes).Count -eq $began)
    if ($failed) { $tree }
    Check 'nothing is said to it by itself' ((Typed) -eq '' -and (Kept) -match '(?m)^cut$')
    Run @('--wait', '500', '--key', 'Ctrl+Shift+A', '--wait', '7500') 'from the list' 4 1.6 { PressOn invoke 'Resume' } 'Misure: Le prove passano, tutte'
    Check 'with a click there it is started, told to go on, and one stays in the list' ((Typed) -ceq "$says`r" -and $tree -match 'listitem "Prova del titolo, Misure: Le prove passano, tutte\.')
    Check 'and it is not stopped any more' ((Kept) -notmatch '(?m)^cut$' -and $titles[-1] -match 'ti aspetta|Altro')
    if ($failed) { "typed: $(Typed)"; "$titles"; $tree; Kept }

    # In front: over its terminal, pressed before Claude is ready to hear; then the x; then where it is read.
    Again $was
    Run @('--wait', '7000') 'in front' 0.2 0.6 { PressOn invoke 'Resume' } 'button "Resume"'
    Check 'over the chat there is what it was at, and the way on' ($tree -match 'text "Fermata a met' -and $tree -match 'text "Aggiungi il file nuovo\."' -and $tree -match 'button "Resume"')
    Check 'pressed at once it is said once, when it can be heard' ((Typed) -ceq "$says`r" -and (Talk) -match '"Le prove passano, tutte\."' -and (Kept) -notmatch '(?m)^cut$')
    if ($failed) { "typed: $(Typed)"; $tree; Kept }
    Again $was
    Run @('--wait', '4500') 'it need not' 3 2.2 { PressOn invoke 'Non serve riprendere' } 'tab "Prova del titolo"'
    Check 'with the x it stays as it is, and is not told again' ($tree -notmatch 'Fermata a met' -and (Typed) -eq '' -and (Kept) -notmatch '(?m)^cut$' -and $titles[-1] -eq 'Misure - Orbit 2')
    if ($failed) { "typed: $(Typed)"; "$titles"; $tree; Kept }
    Again ($was -replace '(?m)^cut$', "cut`nreads")
    Run @('--wait', '7500') 'where it is read' 4 2.4 { PressOn invoke 'Resume' } 'document "Risposta"'
    Check 'where it is read, too, and what Claude Code writes by itself is not there' ((Typed) -ceq "$says`r" -and $tree -match 'document "Risposta"' -and (Talk) -match '"Le prove passano, tutte\."' -and $tree -notmatch 'No response requested')
    if ($failed) { "typed: $(Typed)"; $tree; Kept }

    # Claude Code has something to ask first: the words wait for that.
    [IO.File]::WriteAllText("$work\Misure\src\chiede.txt", 'x')
    Again $was
    Run @('--wait', '9500') 'it asks first' 0.2 0.6 { PressOn invoke 'Resume' } 'button "Resume"'
    Check 'while it asks something of its own nothing is written to it, and then it is told' ((Typed) -ceq "$says`r")
    if ($failed) { "typed: $(Typed)"; $tree; Kept }
    Remove-Item "$work\Misure\src\chiede.txt"

    # It is busy when it is written to: the Enter comes once the words are there, and not with them.
    [IO.File]::WriteAllText("$work\Misure\src\tardi.txt", 'x')
    Again $was
    Run @('--wait', '9500') 'it is late' 0.2 0.6 { PressOn invoke 'Resume' } 'button "Resume"'
    Check 'one that is late takes the words first, and then the Enter' ((Typed) -ceq "$says`r" -and (Talk) -match '"Le prove passano, tutte\."')
    if ($failed) { "typed: $(Typed)"; $tree; Kept }
    Remove-Item "$work\Misure\src\tardi.txt"

    # It had come to its end, and only the session did not know yet.
    Again $was
    [IO.File]::AppendAllText($file, '{"type":"assistant","timestamp":"2027-01-02T09:00:00.000Z","message":{"content":[{"type":"text","text":"Fatto."}],"stop_reason":"end_turn"}}' + "`n")
    Run @('--wait', '4000') 'it had ended' 3
    Check 'one that had ended after all is as the others' ($tree -notmatch 'Fermata a met' -and (Kept) -notmatch '(?m)^cut$')
    if ($failed) { $tree; Kept }
} elseif ($Round -eq 'falls') {
    # It falls twice in a row (somebody ends it): the third time nothing starts by itself, what was open is still written, and it comes when it is asked for.
    $one = [guid]::NewGuid()
    "repo $work\Misure`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nchat $one Prima`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $keeps = @('--settings', "$work\data\settings.txt")
    Run ($keeps + @('--wait', '9000')) 'the first fall' 0 1.5 { $p.Kill() }
    Run ($keeps + @('--wait', '9000')) 'the second fall' 2.4 3.2 { $p.Kill() } 'tab "misure\.cpp"'
    Check 'after one fall all is opened as always' ($tree -match 'tab "misure\.cpp"' -and $tree -notmatch 'caduto')
    if ($failed) { $tree }
    $began = @(Notes).Count
    Run ($keeps + @('--wait', '1800', '--key', 'Ctrl+Shift+L', '--wait', '1500')) 'the third time' 1.2 3 { $p.Kill() }
    Check 'after two nothing starts by itself' ($tree -match 'caduto due volte di fila' -and $tree -match 'button "Resume"' -and $tree -notmatch 'tab "misure\.cpp"' -and @(Notes).Count -eq $began)
    $kept = [IO.File]::ReadAllText("$work\data\session.txt")
    Check 'and all of it is still kept, also if it falls again' ($kept -match 'beside 500 open' -and $kept -match 'file src/misure\.cpp' -and $kept -match 'chat \S{36} Prova del titolo')
    if ($failed) { $tree; $kept }
    $all = if ($tree -match 'button "Tutte" \[[^\]]*\] \((-?\d+),(-?\d+) (\d+)x(\d+)\)') { $x = [int]$Matches[1] + [int]$Matches[3] / 2; $y = [int]$Matches[2] + [int]$Matches[4] / 2
        if ($tree -match 'window "[^"]*" \[[^\]]*\] \((-?\d+),(-?\d+)') { "$([int]($x - [int]$Matches[1] - 8)),$([int]($y - [int]$Matches[2]))" } }
    Run ($keeps + @('--wait', '900', '--click', "$all", '--wait', '2600', '--type', 'eccomi', '--key', 'Enter', '--wait', '900')) 'all of them' 3 0 {} 'tab "misure\.cpp"'
    Check 'with a click the chats and the file are back' ($tree -match 'tab "misure\.cpp"' -and $tree -notmatch 'caduto' -and @(Notes).Count -gt $began)
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'and one writes in the chat' ($typed -match 'eccomi')
    if ($failed) { "at $all"; "typed: $typed"; $tree }
    Run ($keeps + @('--wait', '1800')) 'once it has ended well' 1.4 -lookFor 'tab "misure\.cpp"'
    Check 'an end that is an end begins the count again' ($tree -match 'tab "misure\.cpp"' -and $tree -notmatch 'caduto')
    if ($failed) { $tree }
} elseif ($Round -eq 'files') {
    # From the tree: without a chat, which would write files of its own. The folder is open from the first time on. The rows: src, and what is in it (build is on the shelf).
    "repo $work\Misure`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $src = '60,146'; $first = '307,91'
    Run @('--wait', '1500', '--right-click', $src, '--wait', '200', '--click', '100,183', '--wait', '500', '--type', 'nuovo.txt', '--key', 'Enter', '--wait', '900', '--type', 'ciao', '--wait', '300', '--click', '60,500', '--wait', '900') 'a new file' 3.4 -lookFor 'nuovo\.txt'
    Check 'a file is made in the folder, and one writes in it' ((Test-Path "$work\Misure\src\nuovo.txt") -and [IO.File]::ReadAllText("$work\Misure\src\nuovo.txt") -ceq 'ciao')
    Check 'it is in the tree, and open' ($tree -match 'listitem "nuovo\.txt" \[[^\]]*selected' -and $tree -match 'tab "nuovo\.txt"')
    if ($failed) { $tree }

    # The file that is open has another name, with something in it that was not saved yet.
    Run @('--wait', '2100', '--click', '450,57', '--wait', '300', '--click', $first, '--type', 'Z', '--key', 'Ctrl+Plus', '--key', 'Ctrl+Plus', '--key', 'Ctrl+Minus', '--click', '90,170', '--wait', '300', '--key', 'F2', '--type', 'altra', '--key', 'Enter', '--wait', '2400') 'another name' 3.6 -lookFor 'tab "altra\.cpp"'
    $names = (Get-ChildItem "$work\Misure\src" | ForEach-Object Name) -join ' '
    Check 'the file has another name, and what was being written' ($names -ceq 'altra.cpp nuovo.txt' -and [IO.File]::ReadAllText("$work\Misure\src\altra.cpp") -ceq "Za`nB`nc`nd`n")
    Check 'the sheet that was open has gone with it' ($tree -match 'tab "altra\.cpp"' -and $tree -notmatch 'tab "misure\.cpp"')
    Check 'also the next time' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^file src/altra\.cpp' -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'misure\.cpp')
    Check 'the size of the text of files is kept, and is theirs' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^editor 15$' -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch '(?m)^text ')
    if ($failed) { "in src: $names"; Get-Content "$work\data\session.txt"; $tree }

    # Looked for inside the files; what is chosen there is chosen in the file. Another program writes the same word meanwhile.
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+F', '--wait', '200', '--type', 'ciao', '--wait', '4000', '--key', 'Down', '--wait', '300', '--key', 'Down', '--key', 'Down', '--key', 'Enter', '--wait', '900', '--type', 'salve', '--wait', '300', '--click', '60,600', '--key', 'Escape', '--wait', '900') 'inside the files' 4.8 3 { [IO.File]::WriteAllText("$work\Misure\uno.txt", "uno`n    e ciao a te`n") } '2 in 2 file'
    Check 'a text is found in the files, also in one that is written meanwhile' ($tree -match '2 in 2 file' -and $tree -match 'listitem "e ciao a te"')
    Check 'and one goes there, on the very words' ([IO.File]::ReadAllText("$work\Misure\uno.txt") -ceq "uno`n    e salve a te`n" -and [IO.File]::ReadAllText("$work\Misure\src\nuovo.txt") -ceq 'ciao')
    if ($failed) { $tree; [IO.File]::ReadAllText("$work\Misure\uno.txt") }

    # By its name, from wherever one is: with Enter one writes in it, and the tree is back with that file in view.
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+P', '--wait', '200', '--type', 'uno', '--wait', '500', '--key', 'Enter', '--wait', '900', '--type', 'Q', '--key', 'Ctrl+S', '--wait', '900') 'a file by its name' 3.4
    Check 'a file is found by its name, and one writes in it, on the line where one was' ([IO.File]::ReadAllText("$work\Misure\uno.txt") -ceq "uno`nQ    e salve a te`n")
    Check 'the tree is back, on that file' ($tree -match 'listitem "uno\.txt" \[[^\]]*selected' -and $tree -match 'listitem "src"')
    if ($failed) { $tree; [IO.File]::ReadAllText("$work\Misure\uno.txt") }
    [IO.File]::WriteAllText("$work\Misure\uno.txt", "uno`n    e salve a te`n")

    # In the file: the words are found, and what is written afterwards takes their place.
    Run @('--wait', '1500', '--click', '307,91', '--wait', '200', '--key', 'Ctrl+F', '--type', 'salve', '--wait', '900', '--key', 'Escape', '--wait', '200', '--type', 'buongiorno', '--click', '60,600', '--wait', '900') 'in the file' 2.9
    Check 'a text is found in the file' ([IO.File]::ReadAllText("$work\Misure\uno.txt") -ceq "uno`n    e buongiorno a te`n")
    if ($failed) { $tree; [IO.File]::ReadAllText("$work\Misure\uno.txt") }

    # What is pressed with the mouse is pressed with Space too, as a button is. (Of a word that is not there: with nowhere to go, Tab leads to the switch.)
    Run @('--wait', '1500', '--click', '307,91', '--wait', '200', '--key', 'Ctrl+F', '--type', 'qqz', '--wait', '700', '--key', 'Tab', '--key', 'Space', '--wait', '2500') 'a switch and the keyboard' 2.9 -lookFor 'minuscole" \[[^\]]*\bon\b'
    Check 'Space turns a switch on' ($tree -match 'checkbox "Maiuscole e minuscole" \[[^\]]*\bon\b')
    if ($failed) { $tree }

    # Something else in place of a word. Then to a line by its number, and that line once more.
    [IO.File]::WriteAllText("$work\Misure\uno.txt", "uno e uno`ndue`nuno`n")
    Run @('--wait', '1500', '--click', '307,91', '--wait', '200', '--key', 'Ctrl+H', '--type', 'uno', '--key', 'Tab', '--type', 'tre', '--wait', '900', '--key', 'Enter', '--wait', '500', '--key', 'Escape', '--key', 'Ctrl+G', '--type', '2', '--key', 'Enter', '--key', 'Ctrl+D', '--type', 'Z', '--key', 'Ctrl+S', '--wait', '700') 'something in its place' 3.4
    Check 'one is changed, and one goes to a line by its number' ([IO.File]::ReadAllText("$work\Misure\uno.txt") -ceq "tre e uno`ndue`nZdue`nuno`n")
    if ($failed) { $tree; [IO.File]::ReadAllText("$work\Misure\uno.txt") }
    [IO.File]::WriteAllText("$work\Misure\uno.txt", "uno`n    e buongiorno a te`n")

    # Opened from the tree with an Enter: which is not written, neither in it nor in the one that was there before.
    Run @('--wait', '2100', '--click', '90,170', '--wait', '300', '--key', 'Down', '--key', 'Down', '--key', 'Enter', '--wait', '700', '--type', 'E', '--wait', '200', '--click', '60,600', '--wait', '900') 'an Enter in the tree'
    Check 'an Enter in the tree opens a file, and is not written in one' ([IO.File]::ReadAllText("$work\Misure\src\nuovo.txt") -ceq 'Eciao' -and [IO.File]::ReadAllText("$work\Misure\src\altra.cpp") -ceq "Za`nB`nc`nd`n" -and [IO.File]::ReadAllText("$work\Misure\uno.txt") -ceq "uno`n    e buongiorno a te`n")

    # Thrown away: the bin has it, and it is taken out of there again.
    Run @('--wait', '2100', '--click', '90,218', '--wait', '300', '--key', 'Delete', '--wait', '400', '--key', 'Enter', '--wait', '1500') 'a file is thrown away'
    Check 'a file goes, and the others stay' (-not (Test-Path "$work\Misure\src\nuovo.txt") -and (Test-Path "$work\Misure\src\altra.cpp"))
    $bin = (New-Object -ComObject Shell.Application).NameSpace(10)
    $ours = @($bin.Items() | Where-Object { $_.ExtendedProperty('System.Recycle.DeletedFrom') -eq "$work\Misure\src" })
    Check 'it is in the bin' ($ours.Count -eq 1 -and $ours[0].Name -match '^nuovo')
    foreach ($item in $ours) { # only what this round has put there: the file, and the note the bin keeps of it
        $note = Join-Path (Split-Path $item.Path) ((Split-Path $item.Path -Leaf) -replace '^\$R', '$I')
        Remove-Item -LiteralPath $item.Path, $note -Force
    }
    Check 'and its sheet has closed' ([IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'nuovo\.txt')
} elseif ($Round -eq 'pages') {
    # A Markdown is a page: one reads it, follows its links, and writes in it with one key, where one was.
    $null = New-Item -ItemType Directory -Force "$work\Misure\docs"
    [IO.File]::WriteAllText("$work\Misure\README.md", "[Come si usa](docs/uso.md#avvio)`n`n# Prove`n`nCon **cura**.`n")
    [IO.File]::WriteAllText("$work\Misure\docs\uso.md", ("# Uso`n`n" + ("Una riga di prova.`n`n" * 60) + "## Avvio`n`nSi parte da qui.`n`n" + ("Un'altra riga.`n`n" * 60)))
    "repo $work\Misure`nbeside 500 open`nfile README.md`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '2400') 'a page' 1.6
    Check 'a Markdown is read as a page' ($tree -match 'document "README\.md"' -and $tree -match 'button "Scrivi"')
    if ($failed) { $tree }

    Run @('--wait', '1500', '--click', '330,110', '--wait', '900', '--key', 'Ctrl+Shift+V', '--wait', '300', '--type', 'Z', '--key', 'Ctrl+S', '--wait', '900') 'a link' 3
    $uso = [IO.File]::ReadAllText("$work\Misure\docs\uso.md")
    Check 'a link opens the other file, at that heading, and one writes there' ($tree -match 'tab "uso\.md"' -and $uso -cmatch '(?m)^Z## Avvio$')
    Check 'the way it was wanted is kept' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^markdown text$')
    if ($failed) { $tree; ($uso -split "`n" | Select-String 'Z').Line }

    Run @('--wait', '1500', '--click', '500,300', '--key', 'Ctrl+Shift+V', '--wait', '700') 'back to the page' 1.9 -lookFor 'button "Scrivi"'
    Check 'and the other way round' ([IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'markdown')
    if ($failed) { $tree }

    # It is searched as it is read, and not turned into its text.
    "repo $work\Misure`nbeside 500 open`nfile docs/uso.md`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '1500', '--click', '500,300', '--key', 'Ctrl+F', '--type', 'si parte', '--key', 'Enter', '--wait', '900', '--look', "$work\seen.txt") 'a search in the page'
    $seen = [IO.File]::ReadAllText("$work\seen.txt")
    Check 'a page is searched, and stays a page' ($seen -match '1 di 1' -and $seen -match '"Scrivi"')
    if ($failed) { $seen }

    # The pictures of the repository, from where the file is; one from outside of it is not looked for.
    Add-Type -AssemblyName System.Drawing
    foreach ($one in @("$work\Misure\docs\verde.png", 'Lime'), @("$work\fuori.png", 'Red')) {
        $picture = [System.Drawing.Bitmap]::new(200, 100)
        $g = [System.Drawing.Graphics]::FromImage($picture); $g.Clear([System.Drawing.Color]::FromName($one[1])); $g.Dispose()
        $picture.Save($one[0]); $picture.Dispose()
    }
    [IO.File]::WriteAllText("$work\Misure\docs\uso.md", "# Uso`n`n![verde](verde.png)`n`n![fuori](../../fuori.png)`n")
    "repo $work\Misure`nbeside 500 open`nfile docs/uso.md`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $shot = Start-Process $exe -ArgumentList '--data', "$work\data", '--crash-dir', "$work\crash", '--size', '1200x700', '--scale', '1', '--frames', '40', '--screenshot', "$work\page.png" -PassThru -WindowStyle Hidden
    if (-not $shot.WaitForExit(20000)) { $shot.Kill() }
    $green = $red = 0
    $picture = [System.Drawing.Bitmap]::new("$work\page.png")
    for ($x = 0; $x -lt $picture.Width; $x += 10) { for ($y = 0; $y -lt $picture.Height; $y += 10) { $c = $picture.GetPixel($x, $y); $green += $c.G -gt 240 -and $c.R -lt 20; $red += $c.R -gt 240 -and $c.G -lt 20 } }
    $picture.Dispose()
    Check 'a page has the pictures of its repository, as large as they are, and no others' ($green -ge 190 -and $green -le 210 -and $red -eq 0)
    if ($failed) { "$green $red" }
} elseif ($Round -eq 'pictures') {
    # A picture is looked at, and is the one that is on the disk: another program draws it again meanwhile.
    Copy-Item "$root\assets\orbit2.png" "$work\Misure\segno.png"
    "repo $work\Misure`nbeside 500 open`nfile segno.png`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Add-Type -AssemblyName System.Drawing
    $size = { param($path) $i = [System.Drawing.Image]::FromFile($path); "$($i.Width) \u00D7 $($i.Height)"; $i.Dispose() }
    $other = "$root\tests\golden\file-cerca-stretto.png"
    $before = & $size "$work\Misure\segno.png"; $after = & $size $other
    Run @('--wait', '3000') 'a picture' 1 -lookFor $before
    Check "a picture is shown, and how large it is" ($tree -match $before)
    if ($failed) { $before; $tree }
    Run @('--wait', '5000') 'a picture drawn again' 2.2 1.5 { Copy-Item $other "$work\Misure\segno.png" -Force } $after
    Check 'drawn again by another program, it is shown as it is now' ($tree -match $after)
    Run @('--wait', '1500', '--middle-click', '460,57', '--wait', '600') 'the middle button'
    Check 'the middle button closes a file' ([IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'segno\.png')
    if ($failed) { $after; $tree; Get-Content "$work\data\session.txt" }

    # Those of a page follow their files too, while it is read.
    $solid = { param($path, [int]$wide, $color) $b = [System.Drawing.Bitmap]::new($wide, 100); $g = [System.Drawing.Graphics]::FromImage($b); $g.Clear($color); $g.Dispose(); $b.Save($path); $b.Dispose() }
    & $solid "$work\Misure\colore.png" 200 ([System.Drawing.Color]::FromArgb(0, 200, 0))
    "# Una pagina`n`n![](colore.png)`n" | Set-Content -NoNewline "$work\Misure\pagina.md"
    "repo $work\Misure`nbeside 500 open`nfile pagina.md`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '4000', '--look', "$work\page.png") 'a page whose picture changes' 0 1.8 { & $solid "$work\Misure\colore.png" 120 ([System.Drawing.Color]::FromArgb(200, 0, 200)) }
    $shot = [System.Drawing.Bitmap]::new("$work\page.png"); $old = 0; $new = 0
    for ($y = 0; $y -lt $shot.Height; $y += 10) { for ($x = 0; $x -lt $shot.Width; $x += 10) { $c = $shot.GetPixel($x, $y); if ($c.G -gt 190 -and $c.R -lt 10) { $old++ } elseif ($c.R -gt 190 -and $c.B -gt 190 -and $c.G -lt 10) { $new++ } } }
    $shot.Dispose()
    Check 'a picture of a page, drawn again by another program, is shown as it is now' ($old -eq 0 -and $new -ge 90 -and $new -le 150)
    if ($failed) { "old $old, new $new" }

    # A drawing is looked at too, and its text is one key away: written, it is saved and drawn again.
    $drawing = "$work\Misure\segno.svg"
    function Drawing([int]$wide) { [IO.File]::WriteAllText($drawing, "<svg xmlns=`"http://www.w3.org/2000/svg`" width=`"$wide`" height=`"12`"><rect width=`"9`" height=`"9`" fill=`"#0a0`"/></svg>`n") }
    Drawing 24
    "repo $work\Misure`nbeside 500 open`nfile segno.svg`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '4000') 'a drawing' 2 1.2 { Drawing 48 } '48 \u00D7 12'
    Check 'a drawing is looked at, as it is now' ($tree -match '48 \u00D7 12' -and $tree -match 'button "Scrivi"')
    if ($failed) { $tree }
    Run @('--wait', '1200', '--key', 'Ctrl+Shift+V', '--wait', '400', '--type', ' ', '--key', 'Ctrl+Shift+V', '--wait', '900', '--look', "$work\seen.txt") 'its text'
    $seen = [IO.File]::ReadAllText("$work\seen.txt")
    Check 'one writes in its text, and goes back to what is drawn' ([IO.File]::ReadAllText($drawing).StartsWith(' <svg') -and $seen -match '"Scrivi"' -and $seen -notmatch 'editor_text')
    Check 'which says nothing of how a Markdown is wanted' ([IO.File]::ReadAllText("$work\data\session.txt") -notmatch 'markdown')
    if ($failed) { [IO.File]::ReadAllText($drawing); $seen }
} elseif ($Round -eq 'reads') {
    # The chat is read instead of its terminal, and one writes to it from there: the words and then an Enter, as from the terminal.
    Run @('--wait', '300', '--key', 'Ctrl+Shift+N', '--wait', '300', '--key', 'Ctrl+Shift+D', '--wait', '3000', '--type', 'Va bene, aggiungilo.', '--key', 'Enter', '--wait', '1600', "$work\Misure") 'read' 3.1 -lookFor 'Risposta'
    Check 'what was asked is there, with what was done for it' ($tree -match 'Aggiungi il file nuovo\.' -and $tree -match 'button "nuovo\.h"' -and $tree -match 'button "comando\.cpp"')
    Check 'the answer, and the question it ends with' ($tree -match 'document "Risposta"' -and $tree -match 'Lo aggiungo anche alle prove\?')
    if ($failed) { $tree }
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'what is written goes to the chat, with its Enter' ($typed -ceq "Va bene, aggiungilo.`r")
    if ($typed -cne "Va bene, aggiungilo.`r") { "typed: '$typed'" }
    Check 'it is kept that one reads it' ("$(Get-Content "$work\data\session.txt")" -match 'chat \S{36} Prova del titolo reads')
    Check 'it ends well' ($code -eq 0)
    # What was asked goes in the notes, to say it again otherwise: the right button on it, and the letter of the command.
    Run @('--wait', '3400', '--right-click', '900,126', '--wait', '300', '--key', 'P', '--wait', '900', '--key', 'Ctrl+S', '--wait', '500') 'noted' 0
    $notes = Get-ChildItem "$work\data" -Recurse -File | Where-Object { [IO.File]::ReadAllText($_.FullName) -match 'Aggiungi il file nuovo\.' -and $_.Name -ne 'session.txt' }
    Check 'what was asked goes in the notes' ($notes.Count -ge 1)
    # A question of before is opened, and one writes from there, in two lines: they go to the chat together.
    Remove-Item "$work\config\typed.txt" -ErrorAction SilentlyContinue
    Run @('--wait', '3400', '--click', '900,90', '--wait', '300', '--type', 'Una', '--key', 'Shift+Enter', '--type', 'due', '--key', 'Enter', '--wait', '900') 'two lines' 0
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'one writes wherever one has clicked, on more lines' ($typed -match '^Una[\r\n]+due\r$')
    if ($typed -notmatch '^Una[\r\n]+due\r$') { "typed: '$($typed -replace "`r", '\r' -replace "`n", '\n')'" }
    # What one was writing is there at the next start.
    Run @('--wait', '3400', '--type', 'Domani', '--key', 'Shift+Enter', '--type', 'le prove', '--wait', '300') 'half' 0
    Check 'what was being written is kept' ([IO.File]::ReadAllText("$work\data\session.txt") -cmatch '(?m)^writes Domani\\nle prove$')
    Run @('--wait', '3400', '--key', 'Enter', '--wait', '900') 'whole' 0
    Check 'and goes, at the next start' ([IO.File]::ReadAllText("$work\config\typed.txt") -match 'Domani[\r\n]+le prove\r$' -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch '(?m)^writes')
    # Back to the terminal, that is as it was, and there one types again.
    Remove-Item "$work\config\typed.txt" -ErrorAction SilentlyContinue
    Run @('--wait', '3400', '--key', 'Ctrl+Shift+D', '--wait', '400', '--type', 'x', '--wait', '700') 'back' 0
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'and back to the terminal' ($typed -ceq 'x' -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch '(?m)^reads')
    if ($typed -cne 'x') { "typed: '$typed'" }
    Check 'it ends well again' ($code -eq 0)
    # It is slow to take what was sent: until then it is there as sent; then in its place, once.
    [IO.File]::WriteAllText("$work\Misure\src\risponde.txt", 'x')
    Run @('--wait', '3000', '--key', 'Ctrl+Shift+D', '--wait', '400', '--type', 'Allora vai.', '--key', 'Enter', '--wait', '3200', '--look', "$work\seen.txt") 'sent' 3.5 -lookFor 'text "mandato"'
    Check 'what was sent is there at once' ($tree -match 'text "Allora vai\."' -and $tree -match 'text "mandato"' -and $tree -notmatch 'Fatto anche questo')
    if ($failed) { $tree }
    $seen = [IO.File]::ReadAllText("$work\seen.txt")
    Check 'and then it is in the conversation, and only there' ($seen -match 'Allora vai\.' -and $seen -notmatch 'mandato')
    [IO.File]::Delete("$work\Misure\src\risponde.txt")
    Run @('--wait', '3000', '--type', 'Va avanti.', '--key', 'Enter', '--wait', '7500') 'nothing comes' 9 -lookFor 'Guarda nel terminal'
    Check 'if nothing comes of it, it says where to look' ($tree -match 'button "Guarda nel terminal"')
    if ($failed) { $tree }
    Check 'it ends well once more' ($code -eq 0)
} elseif ($Round -eq 'returns') {
    # One goes to another repository while git answers for this one, and a file comes meanwhile: git is slow here, it waits for a program that sleeps, twice.
    [IO.File]::WriteAllText("$work\slow.sh", "#!/bin/sh`nsleep 0.4`nexit 1`n")
    git -C "$work\Misure" config core.fsmonitor "$($work -replace '\\', '/')/slow.sh"
    "repo $work\Misure`nrepo $work\Altro`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '150', '--key', 'Ctrl+Tab', '--wait', '2200', '--key', 'Ctrl+Tab', '--wait', '3800', '--look', "$work\seen.txt") 'there and back' 0 1.8 { [IO.File]::WriteAllText("$work\Misure\src\mentre.h", "x`n") }
    Check 'what has changed while one was elsewhere is seen, though nothing moves' ([IO.File]::ReadAllText("$work\seen.txt") -match '"2 file cambiati"') # (it is not asked from outside: that would wake it)
    if ($failed) { Get-Content "$work\seen.txt" | Select-String 'cambiat' }
    Check 'it ends well' ($code -eq 0)
} elseif ($Round -eq 'arranges') {
    # The notes are open, and there is room for one column: two terminals stand one above the other, until one says how they are to be.
    $saved = "$work\data\session.txt"
    "repo $work\Misure`nshell`nshell`nbeside 500 open`nfront 0`n" | Set-Content -NoNewline $saved
    function Places { @([IO.File]::ReadAllLines("$work\seen.txt") | Where-Object { $_ -match '^\s*cell[ #].*\[(-?\d+),(-?\d+) (\d+)x(\d+)\]' } | ForEach-Object { , @([int]$Matches[1], [int]$Matches[2], [int]$Matches[3]) }) }
    Run @('--wait', '1500', '--look', "$work\seen.txt") 'as they come'
    $at = Places
    Check 'in little room they are one above the other' ($at.Count -eq 2 -and $at[0][0] -eq $at[1][0] -and $at[0][1] -lt $at[1][1])
    Run @('--wait', '900', '--key', 'Ctrl+Shift+L', '--wait', '900') 'beside'
    Check 'one beside the other: it is kept' ([IO.File]::ReadAllText($saved) -match '(?m)^columns 6')
    Run @('--wait', '1500', '--look', "$work\seen.txt") 'the next time'
    $at = Places
    Check 'and they are, the next time' ($at.Count -eq 2 -and $at[0][1] -eq $at[1][1] -and $at[0][0] -lt $at[1][0])
    if ($failed) { [IO.File]::ReadAllLines("$work\seen.txt") | Select-Object -First 90 }
    Run @('--wait', '900', '--key', 'Ctrl+Shift+L', '--wait', '300', '--key', 'Ctrl+Shift+L', '--wait', '900') 'as before'
    Check 'then above, then as they come' ([IO.File]::ReadAllText($saved) -notmatch '(?m)^columns')
    Check 'it ends well' ($code -eq 0)
} elseif ($Round -eq 'runs') {
    # The play button: a command that ends well, one that ends badly and is given to the chat, one that is stopped; and a new one is written.
    . "$PSScriptRoot\hands-on-window.ps1"
    $here = "$work\Misure"
    $null = New-Item -ItemType Directory -Force "$here\.orbit"
    $list = "$here\.orbit\run.json"
    [IO.File]::WriteAllText($list, (@'
{
  "di un altro": true,
  "configurations": [
    { "name": "Conta", "command": "1..3 | % { \"riga $_\"; Start-Sleep -Milliseconds 150 }", "icon": "a" },
    { "name": "Cade", "command": "Write-Host 'prima di cadere'; cmd /c exit 3" },
    { "name": "Lungo", "command": "\"in $(Split-Path -Leaf $PWD)\"; ping -n 60 127.0.0.1", "cwd": "src" },
    { "name": "Sordo", "command": "[Console]::TreatControlCAsInput = $true; 'non sente'; ping -n 60 127.0.0.2 > $null; Start-Sleep 60" }
  ]
}
'@))
    [IO.File]::WriteAllText("$here\package.json", '{ "scripts": { "dev": "vite" } }')
    "repo $here`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in '--background', '--size', '1200x800', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash", '--instance', 'e2e-runs') { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.RedirectStandardError = $true
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $p = [Diagnostics.Process]::Start($start)
    $heard = $p.StandardError.ReadToEndAsync()
    function Press([string]$name) { [void](Reads "`"$([regex]::Escape($name))`" \[(?![^\]]*disabled)" 8); PressOn invoke $name }
    function Step([string]$what, [bool]$ok) {
        Check $what $ok
        if ($ok) { return }
        "terminal: $said"
        (Tree) -split "`n" | Select-Object -First 140
        throw 'stop'
    }
    function Wrote([string]$what, [double]$seconds = 8) { # the terminal of the command has it, soon
        $until = [DateTime]::Now.AddSeconds($seconds)
        do {
            $script:said = & "$root\celere.ps1" access text "Ci$([char]0xF2) che scrive il comando" -ProcessId $p.Id 6>$null | Out-String
            if ($said -match $what) { return $true }
            Start-Sleep -Milliseconds 100
        } while ([DateTime]::Now -lt $until)
        $false
    }
    function Pings { @(Get-CimInstance Win32_Process -Filter "Name='PING.EXE'" | Where-Object { $_.CommandLine -match '-n 60 127' -and (Under $_.ParentProcessId) }) }
    function Gone([int[]]$ids) { # those very ones: a program left behind has nobody over it any more, and is not found among ours
        $until = [DateTime]::Now.AddSeconds(4)
        while (Get-Process -Id $ids -ErrorAction SilentlyContinue) { if ([DateTime]::Now -gt $until) { return $false }; Start-Sleep -Milliseconds 100 }
        $true
    }
    function Under([int]$id) { # one of ours, and not of another round
        for ($i = 0; $i -lt 6 -and $id; ++$i) { if ($id -eq $p.Id) { return $true }; $id = (Get-CimInstance Win32_Process -Filter "ProcessId=$id" -ErrorAction SilentlyContinue).ParentProcessId }
        $false
    }
    try {
        Step 'the button has the first of its commands' (Reads 'button "Conta"' 15)
        Press 'Conta'
        Step 'it starts, and what it writes is under the chats' (Wrote 'riga 3' 15)
        Step 'and it ends well' ((Reads 'button "Rerun"' 8) -and $last -notmatch 'Non riuscito')
        Press 'Che cosa lanciare'
        Step 'the list has the others, and what is found in the repository' (Reads 'menuitem "dev"' 8)
        Press 'Cade'
        Step 'one that ends badly says it, with its code' (Reads 'Non riuscito[\s\S]*codice 3' 20)
        Step 'it is what the button starts now' (Reads 'button "Cade"' 3) # (read again: a command may end while the window is being read, half before and half after)
        Press ("Passa a $([char]0xAB)Prova del titolo$([char]0xBB)")
        Step 'its last lines go to the chat, without an Enter' (Holds "$work\config\typed.txt" "prima di cadere`r") # (the command has those words too)
        $typed = [IO.File]::ReadAllText("$work\config\typed.txt")
        Step 'with what it was' ($typed.Contains('codice 3') -and $typed.Contains('cmd /c exit 3'))
        Press 'Che cosa lanciare'
        Press 'Lungo'
        Step 'one that goes on starts in its folder' (Wrote 'in src' 20)
        [void](Reads 'button "Stop"')
        $pings = @((Pings).ProcessId)
        Step 'it goes' ($last -match 'button "Stop"' -and $pings.Count -eq 1)
        [void]$p.CloseMainWindow()
        Step 'closing the window asks first' (Reads 'Lungo sta girando' 5)
        Press 'Annulla'
        Press 'Stop'
        Step 'it stops, and what it wrote can still be read' ((Reads 'text "fermato"' 8) -and (Wrote '127\.0\.0\.1[\s\S]*Control-C' 1))
        Step 'with all that it had started' (Gone $pings)
        Press 'Che cosa lanciare'
        Press 'Sordo'
        Step 'one that does not listen starts' (Wrote 'non sente' 20)
        $until = [DateTime]::Now.AddSeconds(5)
        do { $pings = @((Pings).ProcessId) } while (-not $pings.Count -and [DateTime]::Now -lt $until)
        Press 'Stop'
        [void](Reads 'text "si ferma"' 2)
        Step 'it is ended all the same, and what it wrote can still be read' ((Reads 'text "fermato"' 8) -and (Wrote 'non sente' 1))
        Step 'and what it had started with it' ($pings.Count -eq 1 -and (Gone $pings))
        Press 'Che cosa lanciare'
        Press 'Configura'
        [void](Reads 'button "dev"' 8)
        Press 'dev'
        Press 'Salva'
        Step 'a found one is written in the file' (Holds $list 'npm run dev')
        $after = $null
        for ($i = 0; $i -lt 40 -and -not $after; ++$i) { try { $after = [IO.File]::ReadAllText($list) | ConvertFrom-Json } catch { Start-Sleep -Milliseconds 50 } } # while it is replaced, for an instant it is not there
        Step 'and nothing else in it has changed' ($after.'di un altro' -and $after.configurations.Count -eq 5 -and $after.configurations[0].icon -eq 'a' -and $after.configurations[2].cwd -eq 'src')
    } catch { if ("$_" -ne 'stop') { "$_"; ++$failed } }
    [void]$p.CloseMainWindow()
    Check 'it ends well' ($p.WaitForExit(8000) -and $p.ExitCode -eq 0)
    if (-not $p.HasExited) { $p.Kill() }
    Check 'which was the last is kept' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^run Sordo\nrun-does ')
    $log = $heard.Result
} elseif ($Round -eq 'shelf') {
    # What is not worked at is at the foot of the files by itself. A folder is put there by hand, all the "bin" are taken back; it is so also the
    # next time, and the repository knows nothing of it. Then with the shelf that the Orbit of before has left in it.
    $here = "$work\Misure"
    $null = New-Item -ItemType Directory -Force "$here\.claude", "$here\docs", "$here\src\uno\bin", "$here\src\due\bin"
    [IO.File]::WriteAllText("$here\.gitignore", "build/`nbin/`n*.log`n")
    [IO.File]::WriteAllText("$here\.claude\settings.json", "{`n}`n")
    [IO.File]::WriteAllText("$here\docs\uso.md", "Uso`n")
    foreach ($one in 'uno', 'due') { [IO.File]::WriteAllText("$here\src\$one\bin\a.dll", 'x'); [IO.File]::WriteAllText("$here\src\$one\$one.cpp", "x`n") }
    [IO.File]::WriteAllText("$here\prova.log", 'x')
    Push-Location $here; git @git add -A; git @git commit -q -m 'Tutto'; Pop-Location
    "repo $here`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    function Mine { @(Get-ChildItem "$work\data\shelf" -Filter 'Misure-*.json' -ErrorAction SilentlyContinue | ForEach-Object { [IO.File]::ReadAllText($_.FullName) }) -join '' }
    # (A row is 24 high; the first of the files is at 146, the last of the shelf ends at 672, and the row of the shelf is over them.)
    Run @('--wait', '2500') 'closed' 1.2 0.9 { [IO.File]::WriteAllText("$here\.claude\settings.json", "{`n  `"a`": 1`n}`n") } 'button "Shelf, 4, \+1'
    Check 'what git ignores and the folders with a dot are not among the files, and are counted' ($tree -match 'button "Shelf, 4, \+1 [^"]*" \[ closed' -and $tree -match 'listitem "docs"' -and $tree -notmatch 'listitem "(\.claude|build|prova\.log)"')
    if ($failed) { $tree }

    # docs is dragged on the group of the first; all the "bin", that are one row, are taken off with the menu.
    Run @('--wait', '900', '--click', '90,657', '--wait', '300', '--drag', '60,146,60,540', '--wait', '400', '--right-click', '60,612', '--wait', '200', '--key', 'S', '--wait', '500', '--click', '60,146', '--wait', '1500') 'by hand' 3.4 -lookFor 'listitem "docs"'
    Check 'a folder goes in the group it is dropped on, and those that are alike come back all together' ($tree -match '(?s)listitem "src" \[ open.*button "Shelf, 4" \[ open.*listitem "\.claude".*listitem "docs".*listitem "build"' -and $tree -notmatch 'listitem "bin"')
    $kept = Mine
    Check 'it is written among the things of the program' ($kept -match '"docs": \["Config"\]' -and $kept -match '"inTree": \["\*/bin"\]')
    Check 'and the repository knows nothing of it' ((@(git -C $here status --porcelain) -join '|') -ceq ' M .claude/settings.json')
    if ($failed) { $tree; $kept; $log }

    Run @('--wait', '2000') 'the next time' 1.0 -lookFor 'listitem "docs"'
    Check 'the next time it is as it was left' ($tree -match '(?s)button "Shelf, 4" \[ open.*listitem "docs".*listitem "build"')
    if ($failed) { $tree }

    # That of the Orbit of before: what it has is there, and what is done from here is written in it, with the rest as it was.
    [IO.File]::WriteAllText("$here\.gitignore", "build/`nbin/`n*.log`n.orbit/`n")
    $null = New-Item -ItemType Directory -Force "$here\.orbit"
    [IO.File]::WriteAllText("$here\.orbit\shelf.json", "{`n  `"shelved`": { `"docs`": [`"Letture`"], `"src/uno`": [`"Build`", `"Web`"] },`n  `"byName`": {},`n  `"suo`": { `"a`": [1] }`n}`n")
    Run @('--wait', '900', '--right-click', '60,420', '--wait', '200', '--key', 'N', '--wait', '200', '--type', 'Strumenti', '--key', 'Enter', '--wait', '400', '--right-click', '60,660', '--wait', '200', '--key', 'S', '--wait', '1500') 'that of before' 0.9 -lookFor 'listitem "uno"'
    Check 'what was put on the shelf of the Orbit of before is there, in its groups' ($tree -match '(?s)button "Shelf, 7" \[ open.*text "CONFIG".*listitem "\.claude".*listitem "\.orbit".*text "GENERATED".*listitem "bin".*text "BUILD".*listitem "uno".*text "LETTURE".*listitem "docs"')
    $said = [IO.File]::ReadAllText("$here\.orbit\shelf.json")
    Check 'a group takes another name, one is taken off, and the rest of its file is as it was' ($said -match '"Config": "Strumenti"' -and $said -match '"src/uno": \["Build", "Web"\]' -and $said -notmatch 'docs' -and $said -match '"suo": \{ "a": \[1\] \}')
    Check 'the other one has not been touched' ((Mine) -ceq $kept)
    if ($failed) { $tree; $said; $log }
} elseif ($Round -eq 'shells') {
    # A shell is known by what it runs, and is not closed on it without a question; Ctrl+C stops that, and then there is none.
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $close = '1184,56'
    $runs = @('--wait', '600', '--key', 'Ctrl+Shift+T', '--wait', '4500') + $unkept + @('--type', 'ping -n 60 127.0.0.1', '--key', 'Enter', '--wait', '2000')
    Run ($runs + @('--click', $close, '--wait', '1500')) 'a shell runs something' 7 -lookFor 'sta girando: si ferma'
    Check 'closing it asks, and says what would stop' ($tree -match 'Chiudere il terminal\?' -and $tree -match '(?i)ping -n 60 127\.0\.0\.1 sta girando: si ferma')
    Check 'and it has the name of that' ($tree -match '(?i)tab "ping"')
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run ($runs + @('--click', $close, '--wait', '400', '--key', 'Escape', '--wait', '300', '--key', 'Ctrl+C', '--wait', '2500')) 'what it runs is stopped' 9.5 -lookFor 'tab "Terminal"'
    Check 'stopped with Ctrl+C it is a terminal again' ($tree -match 'tab "Terminal"')
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '600', '--key', 'Ctrl+Shift+T', '--wait', '5000', '--click', $close, '--wait', '900') 'one that runs nothing closes'
    Check 'and at its prompt it closes at once' ([IO.File]::ReadAllText("$work\data\session.txt") -notmatch '(?m)^shell')
} elseif ($Round -eq 'elsewhere') {
    # Another Claude Code is in that conversation: here it does not start, until that one has ended. Two would write over each other.
    . "$PSScriptRoot\hands-on-window.ps1"
    $kept = "$work\data\session.txt"; $id = "$([guid]::NewGuid())"; $note = "$work\config\sessions\$PID.json"
    $talks = "$work\config\projects\" + ("$work\Misure" -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks, "$work\config\sessions"
    [IO.File]::WriteAllText("$talks\$id.jsonl", '{"type":"summary"}' + "`n")
    function Held([DateTimeOffset]$since) { [IO.File]::WriteAllText($note, "{`"pid`":$PID,`"sessionId`":`"$id`",`"startedAt`":$($since.ToUnixTimeMilliseconds()),`"status`":`"idle`"}") } # this program says to be in it
    function Resumed { @(Notes | Where-Object { $_.BaseName -ne "$PID" -and (Get-Content $_ -Raw | ConvertFrom-Json).sessionId -eq $id }).Count }
    $session = "repo $work\Misure`nchat $id Le misure`ntalked`nrepo $work\Altro`nfront 0`n"
    $began = [DateTimeOffset](Get-Process -Id $PID).StartTime

    Held $began; $session | Set-Content -NoNewline $kept
    Run @('--wait', '4500') 'it is open elsewhere' 2.6 3.2 { PressOn invoke 'Resume'; $script:still = Reads 'ancora aperta altrove' 2 } 'gi. aperta altrove'
    Check 'it says so, with the process that has it' ($tree -match 'text "\S gi\S aperta altrove"' -and $tree -match "processo $PID" -and $tree -match 'button "Resume"')
    Check 'and does not start, not even if it is asked to' ((Resumed) -eq 0 -and $still)
    Check 'it is kept as it was' ((Whole $kept) -match "(?m)^chat $id Le misure\r?\ntalked")
    if ($failed) { $tree; Whole $kept }

    Held $began
    Run @('--wait', '7000') 'it is closed there' 0 2.8 { Remove-Item $note; PressOn invoke 'Resume' }
    Check 'closed there, it goes on here' ((Resumed) -eq 1)
    Remove-Item "$work\config\sessions\*.json"; Held $began; $session | Set-Content -NoNewline $kept
    Run @('--wait', '2600', '--key', 'Ctrl+Tab', '--wait', '600', '--key', 'Ctrl+Tab', '--wait', '3500') 'one comes back to it' 0 2.3 { Remove-Item $note }
    Check 'and also by itself, when one comes back to that repository' ((Resumed) -eq 1)

    # It runs here, and another goes in it: nobody can forbid it to that one, but here it is said, as long as it lasts.
    Remove-Item "$work\config\sessions\*.json"; $session | Set-Content -NoNewline $kept
    $back = '--key', 'Ctrl+Tab', '--wait', '500', '--key', 'Ctrl+Tab'
    Run (@('--wait', '3000') + $back + @('--wait', '2600') + $back + @('--wait', '1800')) 'another goes in it' 5.2 2 { $script:before = Tree; Held $began } 'Aperta anche altrove'
    Check 'nothing is said as long as there is only this one' ($before -match 'finto claude|Prova del titolo' -and $before -notmatch 'Aperta anche altrove')
    Check 'another that goes in it is told, when one comes back' ($tree -match 'text "Aperta anche altrove"' -and $tree -match "processo $PID")
    if ($failed) { $before; $tree }

    # What one that has ended badly leaves: its number is of another program now.
    Remove-Item "$work\config\sessions\*.json"; Held $began.AddHours(-30); $session | Set-Content -NoNewline $kept
    Run @('--wait', '3500') 'a note that is left' 2 -lookFor 'finto claude'
    Check 'the note of a program that is gone holds nobody' ((Resumed) -eq 1)
    if ($failed) { $tree }
} elseif ($Round -eq 'first') {
    # What is open in the first Orbit, taken here. There nothing is touched.
    . "$PSScriptRoot\hands-on-window.ps1"
    $kept = "$work\data\session.txt"; $there = "$work\orbit1"; $a = "$([guid]::NewGuid())"; $b = "$([guid]::NewGuid())"; $never = "$([guid]::NewGuid())"
    $talks = "$work\config\projects\" + ("$work\Misure" -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks, "$there\windows", "$there\sessions", "$work\Misure\.orbit"
    foreach ($one in $a, $b) { [IO.File]::WriteAllText("$talks\$one.jsonl", '{"type":"summary"}' + "`n") }
    [IO.File]::WriteAllText("$there\windows\1-1.json", (ConvertTo-Json @{ folder = "$work\Misure"; x = 1; key = 'k1' }))
    $tab = { param($id, $name) @{ kind = 'claude'; title = 'Claude'; customTitle = $null; autoTitle = $name; cwd = "$work\Misure"; chat = @{ id = $id; cwd = "$work\Misure" } } }
    $open = @{ v = 1; repos = @(@{ root = "$work\Misure"; tabs = @((& $tab $a 'La tabella'), (& $tab $b 'I turni'), (& $tab $never 'Mai usata'), @{ kind = 'shell'; title = 'pwsh'; chat = $null }) }, @{ root = "$work\Altro"; tabs = @() }, @{ root = "$work\Tolta"; tabs = @() }) }
    [IO.File]::WriteAllText("$there\sessions\0c19cf1ecbb36b48.json", (ConvertTo-Json -Depth 9 $open)) # the name its key "k1|#terminals" gives
    [IO.File]::WriteAllText("$work\Misure\.orbit\scratch.txt", "chiedi dei turni`r`n")
    $was = @(Get-ChildItem $there, "$work\Misure\.orbit" -Recurse -File | Get-FileHash | ForEach-Object Hash) -join ' '
    Run @('--orbit1', $there, '--wait', '6500') 'taken' 1.6 0.6 { PressOn invoke "Porta da Orbit 1$([char]0x2026)"; $script:list = if (Reads 'button "Porta qui"' 3) { $last } else { $last }; Start-Sleep -Milliseconds 300; PressOn invoke 'Porta qui' } 'riprendono quando le guardi'
    Check 'the repositories and the chats that are there are in the list' ($list -match 'checkbox "Misure"' -and $list -match 'checkbox "Altro"' -and $list -match '2 chat \S Scratchpad' -and $list -match 'La tabella \S I turni')
    Check 'not what is no longer there, nor a chat that was never used' ($list -notmatch 'Tolta' -and $list -notmatch 'Mai usata')
    if ($failed) { $list; $tree }
    $session = Whole $kept
    Check 'they are here, each with its chats' ($session -match "(?s)repo [^\n]*Misure\n.*chat $a .*chat $b .*repo [^\n]*Altro\n" -and $session -notmatch $never)
    Check 'and those in view go on where they were' ((@(Notes | ForEach-Object { (Get-Content $_ -Raw | ConvertFrom-Json).sessionId } | Sort-Object) -join ' ') -eq ((@($a, $b) | Sort-Object) -join ' '))
    Check 'what was in the scratchpad is in the notes' (@(Get-ChildItem "$work\data\notes" -Filter 'Misure-*.md' | Where-Object { [IO.File]::ReadAllText($_) -ceq "chiedi dei turni`n" }).Count -eq 1)
    if ($failed) { $session }
    Run @('--orbit1', $there, '--wait', '900', '--key', 'Alt+L', '--wait', '3600') 'asked again' 2.4 1.5 { PressOn invoke "Porta da Orbit 1$([char]0x2026)" } 'tutto qui'
    Check 'asked again, there is nothing more to take' ($tree -match 'gi\S tutto qui' -and $tree -notmatch 'Porta qui')
    if ($failed) { $tree }
    Check 'there nothing has changed' ($was -eq (@(Get-ChildItem $there, "$work\Misure\.orbit" -Recurse -File | Get-FileHash | ForEach-Object Hash) -join ' '))
} elseif ($Round -eq 'places') {
    # A terminal is opened again in the folder it had gone to, and a file is found from there.
    $kept = "$work\data\session.txt"; $opens = @('--wait', '5000') + $unkept
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline $kept
    Run (@('--wait', '600', '--key', 'Ctrl+Shift+T') + $opens + @('--type', 'cd src', '--key', 'Enter', '--wait', '900', '--type', "Clear-Host; 'misure.cpp'", '--key', 'Enter', '--wait', '900',
        '--click', '320,98', '--wait', '1500')) 'it goes somewhere' 7.5 -lookFor 'listitem "misure\.cpp" \[[^\]]*selected'
    Check 'where a terminal has gone is kept' ((Whole $kept) -match '(?m)^shell\r?\nin .*\\Misure\\src\r?$')
    Check 'what is written there is a file from that folder: a click shows it' ($tree -match 'listitem "misure\.cpp" \[[^\]]*selected')
    if ($failed) { $tree; Whole $kept }
    Run ($opens + @('--type', 'Set-Content qui.txt x', '--key', 'Enter', '--wait', '900')) 'opened again'
    Check 'the next time it is there' ((Test-Path "$work\Misure\src\qui.txt") -and (Whole $kept) -match '(?m)^in .*\\Misure\\src\r?$')
    "repo $work\Misure`nshell`nin $work\Misure\tolta`nfront 0`n" | Set-Content -NoNewline $kept
    Run ($opens + @('--type', 'Set-Content qui.txt x', '--key', 'Enter', '--wait', '900')) 'its folder is gone'
    Check 'if that folder is there no more, in that of the repository' ((Test-Path "$work\Misure\qui.txt") -and (Whole $kept) -match '(?m)^shell' -and (Whole $kept) -notmatch '(?m)^in ')
    Run ($opens + @('--type', 'cd src', '--key', 'Enter', '--wait', '700', '--type', 'cd ..', '--key', 'Enter', '--wait', '900')) 'it comes back'
    Check 'back in the repository there is nothing to keep' ((Whole $kept) -match '(?m)^shell' -and (Whole $kept) -notmatch '(?m)^in ')
    if ($failed) { Whole $kept }
} elseif ($Round -eq 'gives') {
    # The commands given to a shell, one by one, through the console of Windows and with the shell of this PC: the one that is being read stays on
    # top, and one goes from one to another, and to the one that failed.
    . "$PSScriptRoot\hands-on-window.ps1"
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    foreach ($a in @('--background', '--play', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$work\data", '--crash-dir', "$work\crash", '--wait', '600', '--key', 'Ctrl+Shift+T', '--wait', '4500') + $unkept + @(
        '--type', '1..70; cmd /c exit 3', '--key', 'Enter', '--wait', '1500', '--type', '1..90', '--key', 'Enter', '--wait', '1500', '--mouse', '700,400', '--wheel', '9', '--wait', '90000')) { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
    $p = [Diagnostics.Process]::Start($start)
    try {
        Check 'the one that is being read stays on top' (Reads 'button "1\.\.90"[\s\S]*button "In fondo' 25)
        Check 'gone up, there is the way from one to another' ($last -match 'button "Comando prima' -and $last -match 'button "Comando dopo' -and $last -match "button `"L'ultimo andato male")
        # What is written in the terminal, from the first line in view.
        function Begins([string]$what) {
            $until = [DateTime]::Now.AddSeconds(5)
            do {
                if ((Tree) -match 'document "[^"]*" .*(#[0-9a-f]{16})') { $script:view = (& "$root\celere.ps1" access text $Matches[1] -ProcessId $p.Id 6>$null | Out-String) }
                if ($script:view -match $what) { return $true }
                Start-Sleep -Milliseconds 100
            } while ([DateTime]::Now -lt $until)
            Write-Host $script:view # (what a function writes is part of what it answers)
            $false
        }
        PressOn invoke "L'ultimo andato male"
        Check 'the one that failed is where one reads' (Begins '\A(.*\n){0,3}.*1\.\.70; cmd /c exit 3.*\n1\r?\n2\r?\n')
        PressOn invoke "Comando dopo (Ctrl Maiusc $([char]0x2193))"
        Check 'then the one after' (Begins '\A(.*\n){0,3}.*1\.\.90.*\n1\r?\n2\r?\n')
        PressOn invoke "Comando prima (Ctrl Maiusc $([char]0x2191))"
        Check 'and back' (Begins '\A(.*\n){0,3}.*1\.\.70; cmd /c exit 3.*\n1\r?\n2\r?\n')
        PressOn invoke 'In fondo'
        Check 'at the end there is where one writes, and no way back' ((Begins '\n90\r?\n') -and -not (Tree).Contains('button "In fondo'))
    } catch { "$_"; ++$failed }
    [void]$p.CloseMainWindow()
    Check 'it ends well' ($p.WaitForExit(8000) -and $p.ExitCode -eq 0)
    if (-not $p.HasExited) { $p.Kill() }
    $titles = @(); $log = ''
} elseif ($Round -eq 'colours') {
    # The colours: a set that is ready, then one colour of the user's own; both are there the next time.
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    function Session { Whole "$work\data\session.txt" }
    $page = @('--wait', '2500', '--key', 'Ctrl+Comma', '--wait', '200', '--key', 'Ctrl+Tab', '--wait', '200')
    Run ($page + @('--click', '600,222', '--wait', '1500', '--key', 'Escape', '--wait', '300')) 'a set that is ready' 3.6 -lookFor '"Notte" \[[^\]]*selected'
    Check 'it is the one chosen' ($tree -match '"Notte" \[[^\]]*selected')
    Check 'and it is written' ((Session) -match '(?m)^theme night$' -and (Session) -notmatch '(?m)^colors ')
    Run ($page + @('--click', '300,305', '--wait', '100', '--click', '836,372', '--wait', '1500', '--key', 'Escape', '--wait', '300')) 'a colour of their own' 3.8 -lookFor '"Il mio" \[[^\]]*selected'
    Check 'there is one of their own' ($tree -match '"Il mio" \[[^\]]*selected')
    Check 'with one colour that is not of the other' ((Session) -match '(?m)^theme mine$' -and (Session) -match '(?m)^colors 0e1320 131929 (?!1a2135)[0-9a-f]{6} d5dceb 8a97b2 f0b45a$')
    # Back to the one it comes with: their own stays, for another time. And what is not a colour does nothing.
    Run ($page + @('--click', '320,222', '--wait', '300', '--key', 'Escape', '--wait', '300')) 'back to the first'
    Check 'the first again, and their own is kept' ((Session) -notmatch '(?m)^theme ' -and (Session) -match '(?m)^colors 0e1320 ')
    # The cursor of what one writes: one that is ready, then one thing of it.
    $page = $page + @('--key', 'Ctrl+Tab', '--wait', '200')
    Run ($page + @('--click', '310,273', '--wait', '300', '--key', 'Escape', '--key', 'Escape', '--wait', '300')) 'another cursor'
    Check 'it is written' ((Session) -match '(?m)^cursor line repo fade comet medium glides\r?$')
    Run ($page + @('--click', '580,440', '--wait', '300', '--key', 'Escape', '--key', 'Escape', '--wait', '300')) 'one of their own'
    Check 'and so is that' ((Session) -match '(?m)^cursor line repo fade comet medium glides warm\r?$' -and (Session) -match '(?m)^own-cursor fade comet medium glides warm\r?$')
} elseif ($Round -eq 'keys') {
    # The keys of the commands: others are given in the settings, they work from inside a chat, and they are there the next time.
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    function Typed { if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' } }
    function Session { Whole "$work\data\session.txt" }
    $chat = '700,400'
    $page = @('--wait', '3000', '--click', $chat, '--wait', '200', '--key', 'Ctrl+Comma', '--wait', '200', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--wait', '200')
    # Found by its keys; those of another command: the two are swapped. Then Escape leaves the next one as it is, and the dialog open.
    Run ($page + @('--key', 'Ctrl+Shift+A', '--wait', '100', '--key', 'Enter', '--wait', '100', '--key', 'Ctrl+Shift+G', '--wait', '1500', '--key', 'Enter', '--wait', '100', '--key', 'Escape', '--wait', '100', '--key', 'Escape', '--wait', '300')) 'two are swapped' 4.6 -lookFor 'era di'
    Check 'it says whose they were' ($tree -match 'Ctrl Maiusc G era di .Git., che ora ha Ctrl Maiusc A')
    Check 'both are written in the session' ((Session) -match '(?m)^keys all Ctrl\+Shift\+G$' -and (Session) -match '(?m)^keys git Ctrl\+Shift\+A$')
    Check 'the program of the chat has heard nothing' ((Typed) -eq '')
    # The next time, from inside the chat.
    Run @('--wait', '3000', '--click', $chat, '--wait', '200', '--key', 'Ctrl+Shift+G', '--wait', '1500') 'they work' 4 -lookFor 'Ti aspettano'
    Check 'the new keys ask for it, the next time' ($tree -match 'Ti aspettano')
    Check 'and the program of the chat still hears nothing' ((Typed) -eq '')
    # None at all: what was pressed is of the program again. And what cannot be is said, and changes nothing.
    Run ($page + @('--type', 'gita', '--key', 'Backspace', '--key', 'Enter', '--wait', '100', '--key', 'Ctrl+C', '--wait', '1500', '--key', 'Escape', '--key', 'Escape', '--wait', '300')) 'one that cannot be' 4.4 -lookFor 'restano di chi scrive'
    Check 'keys that are of who writes are refused, with the reason' ($tree -match 'restano di chi scrive')
    Check 'and nothing has changed' ((Session) -match '(?m)^keys git Ctrl\+Shift\+A$')
    Run ($page + @('--click', '875,563', '--wait', '300', '--key', 'Escape', '--wait', '300')) 'as they come'
    Check 'all of them as they come' ((Session) -notmatch '(?m)^keys ')
} elseif ($Round -eq 'leaves') {
    # A chat goes to a window of its own, becomes a row, and comes back: its program is the same all along. The next time it is where it was.
    function Session { Whole "$work\data\session.txt" }
    $id = [guid]::NewGuid()
    "repo $work\Misure`nchat $id Prova del titolo`nshell`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '3000', '--key', 'Ctrl+Shift+W', '--wait', '1800') 'it leaves' 4.2 -lookFor 'in una finestra sua'
    Check 'a chat goes to a window of its own, and its name stays' ($tree -match 'tab "Prova del titolo[^"]*, in una finestra sua"' -and $tree -match 'tab "[^"]*" \[ selected')
    Check 'with the program it had' (@(Notes).Count -eq 1 -and $code -eq 0)
    $id = if ((Session) -match '(?m)^chat (\S{36})') { $Matches[1] } # it had no conversation yet: it began one
    Check 'and it is kept there' ((Session) -match "(?m)^away -?\d+ -?\d+ \d+ \d+`$")
    # It is there again, and awake without anybody going to its repository; reduced to a row, and closed from there.
    (Session) -replace 'front 0', 'front 1' -replace '^repo', "repo $work\Altro`nrepo" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '3500', '--window', '1', '--click', '497,19', '--wait', '1200') 'a row' 3.2 -lookFor 'Misure'
    Check 'the next time it is there by itself, and goes on' (@(Notes).Count -eq 2)
    Check 'it is reduced to a row' ((Session) -match "(?m)^away -?\d+ -?\d+ \d+ \d+ row`$")
    $rested = @(Notes).Count
    Run @('--wait', '2000') 'a row that rests'
    Check 'a row starts nothing by itself' (@(Notes).Count -eq $rested)
    Run @('--wait', '1500', '--window', '1', '--click', '100,30', '--wait', '3000') 'opened again'
    Check 'a click opens it, and it goes on' ((Session) -match "(?m)^away -?\d+ -?\d+ \d+ \d+`$" -and @(Notes).Count -eq $rested + 1)
    Run @('--wait', '2500', '--window', '1', '--click', '606,19', '--wait', '1200') 'it comes back'
    Check 'closed, it is back in its place, and goes on' ((Session) -match '(?m)^was-away ' -and (Session) -match "chat $id" -and (Session) -notmatch '(?m)^away ')
    # Taken by its head and let go out of the window.
    Run @('--wait', '2500', '--drag', '420,92,700,-80', '--wait', '1500') 'it is dragged out' 3.2 -lookFor 'in una finestra sua'
    $out = Session
    Check 'dragged out of the window, it has one of its own' ($tree -match 'tab "Prova del titolo[^"]*, in una finestra sua"' -and (Session) -match '(?m)^away ')
    # Back again: with the button that says it, and with its name in the bar put among the chats.
    Run @('--wait', '2500', '--window', '1', '--click', '551,19', '--wait', '1200') 'dock'
    Check 'its button brings it back' ((Session) -notmatch '(?m)^away ' -and (Session) -match "chat $id")
    [IO.File]::WriteAllText("$work\data\session.txt", $out)
    Run @('--wait', '2500', '--drag', '360,56,700,400', '--wait', '1200') 'put back'
    Check 'and so does its name, put among the chats' ((Session) -notmatch '(?m)^away ' -and (Session) -match "chat $id")
    # And with its window, held by its bar and let go over that of the names; not if it is let go elsewhere. From another repository one goes there with it.
    [IO.File]::WriteAllText("$work\data\session.txt", $out)
    Run @('--wait', '2500', '--drop-window', '1,700,400', '--wait', '1000') 'let go over the chats'
    Check 'its window let go over the chats stays a window' ((Session) -match '(?m)^away ')
    Run @('--wait', '1500', '--drop-window', '1,600,62', '--wait', '1200') 'docked'
    Check 'over the bar of the names, it comes back' ((Session) -notmatch '(?m)^away ' -and (Session) -match "chat $id")
    [IO.File]::WriteAllText("$work\data\session.txt", ($out -replace '(?m)^front 1$', 'front 0'))
    Run @('--wait', '2500', '--drop-window', '1,600,62', '--wait', '1200') 'docked from elsewhere'
    Check 'and one goes to its repository' ((Session) -notmatch '(?m)^away ' -and (Session) -match '(?m)^front 1$')
    Check 'it ends well' ($code -eq 0)
} elseif ($Round -eq 'notices') {
    # A chat ends its turn, with a question, while the user is in another repository: it is told, and the notice goes there. Not if they want to be left in peace.
    function Session { Whole "$work\data\session.txt" }
    $was = "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nrepo $work\Altro`nfront 0`n"
    $was | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '300', '--key', 'Ctrl+Tab', '--wait', '6500', '--click', '1160,648', '--wait', '1200') 'it is told' 3 -lookFor 'group "Misure . Prova del titolo ti aspetta"'
    Check 'a chat elsewhere waits, and it is told' ($tree -match 'group "Misure . Prova del titolo ti aspetta"' -and $tree -match 'tab "Altro" \[ selected')
    Check 'the notice goes there' ((Session) -match '(?m)^front 0$')
    # It asked already when Orbit was opened: that is no news.
    Run @('--wait', '100', '--key', 'Ctrl+Tab', '--wait', '3000') 'the next time' 2.6
    "quiet -1`n$was" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '300', '--key', 'Ctrl+Tab', '--wait', '5500') 'in peace' 5
    Check 'in peace nothing is told' ($tree -notmatch 'group "Misure . Prova' -and $tree -match 'button "Non disturbare')
    Check 'and the title still says it' ($titles[-1] -match 'ti aspetta')
    # The page: a click takes one away, and it stays so.
    Run @('--wait', '900', '--key', 'Ctrl+Comma', '--wait', '200', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--key', 'Ctrl+Tab', '--wait', '1500', '--click', '711,240', '--click', '883,277', '--click', '895,549', '--wait', '600') 'the page' 2 -lookFor 'Una chat ti aspetta: In Orbit'
    Check 'the page has them all' ($tree -match 'checkbox "Una chat ti aspetta: In Orbit"' -and $tree -match 'checkbox "Un Run non . riuscito: Suono"')
    Check 'what is chosen is kept' ((Session) -match '(?m)^notice waits -ws$' -and (Session) -match '(?m)^notice done hws$' -and (Session) -notmatch '(?m)^quiet ')
} elseif ($Round -eq 'tells') {
    # An agent that is not Claude Code, in a terminal: how it is goes through the console of Windows, and is told as that of a chat.
    . "$PSScriptRoot\hands-on-window.ps1"
    $steps = "$work\steps"
    $null = New-Item -ItemType Directory -Force $steps
    $agent = "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\fake-agent.ps1 $steps"
    function Begin([string]$claude, [string[]]$actions) {
        $start = [Diagnostics.ProcessStartInfo]::new($exe)
        foreach ($a in @('--background', '--play', '--size', '1200x700', '--scale', '1', '--claude', $claude, '--data', "$work\data", '--crash-dir', "$work\crash", '--wait', '600') + $actions + @('--wait', '90000')) { $start.ArgumentList.Add($a) }
        $start.UseShellExecute = $false
        $start.RedirectStandardError = $true
        $start.Environment['CLAUDE_CONFIG_DIR'] = "$work\config"
        $script:p = [Diagnostics.Process]::Start($start)
        $script:heard = $p.StandardError.ReadToEndAsync()
    }
    function Ends {
        [void]$p.CloseMainWindow()
        Check 'it ends well' ($p.WaitForExit(8000) -and $p.ExitCode -eq 0)
        if (-not $p.HasExited) { $p.Kill() }
        $script:log = $heard.Result
    }
    function Step([string]$name) { $null = New-Item -ItemType File "$steps\$name" }
    function Says([string]$what, [bool]$ok) { Check $what $ok; if (-not $ok) { $last; throw 'stop' } }
    function Title { $p.Refresh(); $p.MainWindowTitle }
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Begin $fake (@('--key', 'Ctrl+Shift+T', '--wait', '4500') + $unkept + @('--type', $agent, '--key', 'Enter'))
    try {
        Says 'one that works says it to its terminal, and the name of that has it' (Reads 'tab "powershell, lavora"' 25)
        Says 'after a moment, also what it is at and how far' (Reads 'text "Conta le misure"[\s\S]{0,200}text "20%"' 10)
        Step 'asks'
        Says 'one that asks waits for the user' (Reads 'tab "powershell, ti aspetta"' 6)
        Says 'as a chat does, on the taskbar too' ((Title) -eq 'Una chat ti aspetta - Orbit 2')
        PressOn select 'Tutte le chat'
        Says 'it is among the chats, with what it wants' (Reads 'listitem "powershell, Misure: Chiede il permesso: git push"' 6)
        Step 'goes'
        Says 'it goes on' (Reads 'Lavorano[\s\S]*listitem "powershell, Misure' 6)
        Step 'done'
        Says 'that it is done waits to be seen, with what it has come to' (Reads 'Ti aspettano[\s\S]*listitem "powershell, Misure: 48 misure contate"' 6)
        Step 'again'
        Says 'and it works again' (Reads 'Lavorano[\s\S]*listitem "powershell, Misure' 6)
        Step 'falls'
        Says 'one that has fallen while it worked works no more' (Reads 'text "Nessuna chat"' 8)
        Says 'and nobody waits' ((Title) -notmatch 'aspetta')
    } catch { if ("$_" -ne 'stop') { "$_"; ++$failed } }
    Ends
    # A chat of which there is no file that says what it is doing: then what it says to its terminal counts.
    Remove-Item "$steps\*"
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Begin $agent @()
    try {
        Says 'a chat without its file works all the same' (Reads 'tab "Nuova chat, lavora"' 15)
        Step 'asks'
        Says 'and waits' (Reads 'tab "Nuova chat, ti aspetta"' 6)
        'goes', 'done', 'again', 'falls' | ForEach-Object { Step $_ }
        Says 'and ends' (Reads 'tab "Nuova chat, finita"' 8)
    } catch { if ("$_" -ne 'stop') { "$_"; ++$failed } }
    Ends
} elseif ($Round -eq 'terminal') {
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    function Typed { if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' } }
    $chat = '700,400'
    # Larger and smaller: keys of the application, that the program does not see.
    Run @('--wait', '3000', '--click', $chat, '--wait', '200', '--key', 'Ctrl+Plus', '--wheel', 'Ctrl+1', '--wait', '200', '--type', 'x', '--wait', '900') 'the text is enlarged'
    Check 'the program has only what is written' ((Typed) -ceq 'x')
    Run @('--wait', '3000', '--click', $chat, '--wait', '200', '--key', 'Ctrl+F', '--type', 'y', '--wait', '900') 'a key of the program'
    Check 'Ctrl+F in a terminal is of the program' ((Typed) -ceq "x$([char]6)y")
    [IO.File]::WriteAllText("$work\config\typed.txt", 'x')
    Check 'the size of the text is kept' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^text 16$')

    # One that has ended goes on with an Enter, that is not written in it.
    Remove-Item "$work\config\sessions\*.json"
    Run @('--wait', '3000', '--click', $chat, '--wait', '200', '--key', 'Ctrl+D', '--wait', '3000', '--key', 'Enter', '--wait', '3500') 'it ends, and goes on' 4 -lookFor 'tab "Prova del titolo, finita"'
    Check 'a chat whose program has ended says so, and offers to go on' ($tree -match 'tab "Prova del titolo, finita"' -and $tree -match 'button "Resume"')
    Check 'and an Enter is enough' (@(Get-ChildItem "$work\config\sessions\*.json").Count -eq 2 -and @(Get-ChildItem "$work\config\projects" -Recurse -Filter '*.jsonl').Count -eq 1 -and (Typed) -ceq 'x')

    # A file that falls on a chat is written there; a folder is opened.
    $null = New-Item -ItemType Directory -Force "$work\Con uno spazio"
    [IO.File]::WriteAllText("$work\Con uno spazio\nota.txt", 'x')
    Run @('--wait', '3000', '--click', $chat, '--drop', "$work\Con uno spazio\nota.txt", '--wait', '400', '--drop', "$work\Misure\src\misure.cpp", '--wait', '400', '--drop', "$work\Altro", '--wait', '900') 'files fall on a chat'
    $wanted = "x`"$work\Con uno spazio\nota.txt`" $work\Misure\src\misure.cpp "
    Check 'the files that fall on a chat are written there, without an Enter' ((Typed) -ceq $wanted)
    if ((Typed) -cne $wanted) { "typed: '$(Typed)'"; "wanted: '$wanted'" }
    Check 'and a folder is a repository' ([IO.File]::ReadAllText("$work\data\session.txt") -match '(?m)^repo .*Altro$')
} elseif ($Round -eq 'helpers') {
    # An agent that the chat has sent to work: what it writes is under the name of the chat.
    [IO.File]::WriteAllText("$work\Misure\src\agente.md", "x`n")
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    Run @('--wait', '9000') 'an agent writes' 7.6 -lookFor 'text "3 file"'
    Check 'the file of an agent is of the chat that has sent it' ($tree -match 'Toccati adesso' -and $tree -match 'listitem "aiuto\.h"' -and $tree -match 'text "3 file"[^\n]*\n[^\n]*"\+9"')
    Check 'and what it did before is not' ($tree -notmatch 'di-prima')
    Check 'the head of the chat says what it waits for, and for how long' ($tree -match 'text "Compila tutto"[^\n]*\n[^\n]*text "\d+ s"')
    Check 'nor are its words those of the chat' ($tree -notmatch 'Va bene\?')
    if ($failed) { $tree }
    # It is stopped from where it is read, with Esc as in its terminal, and what one was writing stays.
    Run @('--wait', '5000', '--key', 'Ctrl+Shift+D', '--wait', '500', '--type', 'Aspetta', '--key', 'Escape', '--wait', '2500') 'stopped' 6.6 -lookFor 'Aspetta'
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'Esc stops it, once' ($typed -ceq "$([char]27)")
    Check 'and what one was writing stays' ([IO.File]::ReadAllText("$work\data\session.txt") -cmatch '(?m)^writes Aspetta$')
    if ($failed) { "typed: '$($typed -replace [char]27, '<esc>')'"; $tree }
} elseif ($Round -eq 'tries') {
    # How what a chat has done went, when it tried it last: at the foot of the chat and in the page of all chats.
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    [IO.File]::WriteAllText("$work\Misure\src\prove.txt", "12 passed`n")
    [IO.File]::WriteAllText("$work\Misure\src\poi.txt", "x`n")
    Run @('--wait', '7500') 'the tests pass' 1.2 -lookFor 'text "Tests passed"'
    Check 'the tests that pass are told at the foot of the chat' ($tree -match 'text "Tests passed"')
    if ($failed) { $tree }
    Run @('--wait', '1800') 'opened again' 0.6 -lookFor 'text "Da riprovare"'
    Check 'it has written since: they are to be tried again, and so it is when one comes back' ($tree -match 'text "Da riprovare"')
    if ($failed) { $tree }
    Remove-Item "$work\Misure\src\poi.txt"
    [IO.File]::WriteAllText("$work\Misure\src\prove.txt", "2 failed, 10 passed`n")
    Run @('--wait', '3500', '--key', 'Ctrl+Shift+A', '--wait', '2500') 'the tests fail' 1.2 -lookFor 'listitem "[^"]*Tests failed'
    Check 'those that fail are told among all the chats too, and in the words of its row' ($tree -match 'listitem "Prova del titolo, Misure, Tests failed')
    if ($failed) { $tree }
} elseif ($Round -eq 'remembers') {
    # What was open the last time: the folders of the tree, the place in a file, a repository taken away and opened again, a conversation that
    # is gone, a session that cannot be read.
    $kept = "$work\data\session.txt"
    function Kept { Whole $kept }
    function Conversations { @(Get-ChildItem "$work\config\projects" -Recurse -Filter '*.jsonl' -ErrorAction SilentlyContinue | Where-Object FullName -notmatch 'subagents') }
    $null = New-Item -ItemType Directory -Force "$work\Misure\docs\dentro"
    [IO.File]::WriteAllText("$work\Misure\docs\dentro\nota.txt", 'x')
    [IO.File]::WriteAllText("$work\Misure\docs\lungo.txt", ((1..400 | ForEach-Object { "riga $_" }) -join "`n"))
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nnamed I turni`nbeside 500 open`nfile docs/lungo.txt`nat 200 210`nsheet 1`nfolder docs`nfolder docs/dentro`nfront 0`n" | Set-Content -NoNewline $kept
    Run @('--wait', '3600') 'it comes back' 1.6 -lookFor 'Riga 211'
    Check 'the folders of the tree are open as they were' ($tree -match 'listitem "nota\.txt"')
    Check 'and one is where one was in the file' ($tree -match 'Riga 211')
    Check 'what was in view, too, and it does not move by being kept' ((Kept) -match '(?m)^at 200 210$')
    Check 'the folders are kept' ((Kept) -match '(?m)^folder docs$' -and (Kept) -match '(?m)^folder docs/dentro$')
    Check 'that something was said in the chat, too' ((Kept) -match '(?m)^talked$')
    Check 'what was there is put aside, once a day' (@(Get-ChildItem "$work\data\copies" -Filter 'session-*.txt').Count -eq 1)
    if ($failed) { $tree; Kept }
    if ((Kept) -match '(?m)^chat (\S{36})') { $id = $Matches[1] } # (it had never been written in: it is another one)

    # Taken away, and opened again with its folder written another way.
    $away = @('--wait', '2600', '--right-click', '215,18', '--wait', '300', '--key', 'T', '--wait', '300', '--key', 'Enter', '--wait', '900')
    Run $away 'the repository is taken away'
    Check 'a repository that is taken away is not open the next time' ((Kept) -notmatch '(?m)^repo ')
    Run @('--wait', '3600', "$($work.ToLower())\misure\") 'and opened again' 1.8 -lookFor 'Riga 211'
    Check 'opened again it has its chat, with its name, and the conversation goes on' ((Kept) -match "(?m)^chat $id " -and (Kept) -match '(?m)^named I turni$' -and (Conversations).Count -eq 1)
    Check 'and its files and folders, as they were' ($tree -match 'Riga 211' -and $tree -match 'listitem "nota\.txt"')
    if ($failed) { $tree; Kept }

    # Claude started by hand in a terminal, and in a folder of its own: it is a chat while it runs, and the next time it is resumed.
    $before = Kept; $hand = [guid]::NewGuid()
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline $kept
    $start = @('--wait', '600', '--key', 'Ctrl+Shift+T', '--wait', '2500') + $unkept + @('--type', "cd docs; $fake --session-id $hand", '--key', 'Enter')
    Run ($start + @('--wait', '4500')) 'claude is started by hand' 5 -lookFor 'tab "Prova del titolo, ti aspetta'
    Check 'a claude started by hand in a terminal is a chat' ($tree -match 'tab "Prova del titolo, ti aspetta' -and $tree -match 'Lo aggiungo anche alle prove\?')
    Check 'and is kept as one, with its folder' ((Kept) -match "(?m)^chat $hand Prova del titolo$" -and (Kept) -match '(?m)^in .*\\Misure\\docs$')
    if ($failed) { $tree; Kept }
    Run @('--wait', '3600') 'and the next time' 1.5 -lookFor "ripresa $hand"
    Check 'the next time it goes on from there' ((Kept) -match "(?m)^chat $hand " -and @(Conversations | Where-Object BaseName -eq $hand).Count -eq 1 -and @(Notes | Where-Object { (Get-Content $_ -Raw | ConvertFrom-Json).sessionId -eq $hand }).Count -eq 2)
    "repo $work\Misure`nfront 0`n" | Set-Content -NoNewline $kept
    Run ($start + @('--wait', '4000', '--key', 'Ctrl+D', '--wait', '2500')) 'it ends' 9.5 -lookFor 'tab "Terminal"'
    Check 'when it ends the terminal is there again' ($tree -match 'tab "Terminal"' -and (Kept) -match '(?m)^shell$' -and (Kept) -notmatch '(?m)^chat ')
    if ($failed) { $tree; Kept }
    [IO.File]::WriteAllText($kept, $before)

    # The conversation is not on the disk any more.
    Remove-Item "$work\config\projects\*\$id.jsonl"
    Run @('--wait', '2200') 'its conversation is gone' 1.2
    Check 'a conversation that is gone says so' ($tree -match 'La conversazione non c' -and $tree -match 'button "Ricomincia"' -and $tree -match 'tab "I turni')
    Check 'and nothing else is put in its place' ((Kept) -match "(?m)^chat $id " -and -not (Conversations | Where-Object BaseName -ne $hand))
    if ($failed) { $tree; Kept }

    # It is ended while one writes, before the file is saved: as when it falls.
    $before = Kept; $file = "$work\Misure\docs\lungo.txt"
    function Drafts { @(Get-ChildItem "$work\data\notes" -Filter 'unsaved-*.txt') }
    "repo $work\Misure`nbeside 500 open`nfile docs/lungo.txt`nsheet 1`nfront 0`n" | Set-Content -NoNewline $kept
    Run @('--wait', '1500', '--click', '307,91', '--type', 'Kilo', '--wait', '9000') 'it is ended while one writes' 0 4.5 { $p.Kill() }
    Check 'what was being written is put aside, and the file is as it was' ((Drafts).Count -eq 1 -and [IO.File]::ReadAllText($file).StartsWith("riga 1`n"))
    Run @('--wait', '1800', '--click', '60,500', '--wait', '1200') 'and it is there again'
    Check 'it is there again, and is saved' ([IO.File]::ReadAllText($file).StartsWith("Kiloriga 1`nriga 2`n") -and (Drafts).Count -eq 0)
    if ($failed) { $tree; [IO.File]::ReadAllText($file).Substring(0, 30) }
    [IO.File]::WriteAllText($kept, $before)

    # What was kept is broken: as a disk leaves it when the power goes.
    $good = Kept
    [IO.File]::WriteAllText("$work\data\copies\session-20261201.txt", "repo $work\Altro`nfront 0`n")
    [IO.File]::WriteAllText("$work\data\copies\session-20261202.txt", $good)
    [IO.File]::WriteAllText("$work\data\copies\session-20261203.txt", "repo $work\Alt")
    Get-ChildItem "$work\data\copies" | Where-Object Name -notmatch '2026120[123]' | Remove-Item
    [IO.File]::WriteAllBytes($kept, [byte[]]::new(300))
    Run @('--wait', '2200') 'what was kept is broken' 0.8
    Check 'the last good copy is taken, and it is said' ($tree -match 'tab "I turni' -and $tree -match 'non si legge pi')
    Check 'and what could not be read is put aside' ((Get-Item "$work\data\session-unread.txt").Length -eq 300 -and (Kept) -match "(?m)^chat $id ")
    if ($failed) { $tree; Kept }
} elseif ($Round -eq 'held') {
    # A file that is there and cannot be read for a moment (an antivirus, a copy of the files) is not one that is not there: what it has is
    # waited for, and is not written over by what one begins with.
    . "$PSScriptRoot\hands-on-window.ps1"
    $kept = "$work\data\session.txt"; $id = "$([guid]::NewGuid())"; $here = "$work\Misure"; $file = "$here\src\misure.cpp"
    function Hold([string[]]$files) { $script:held = @($files | ForEach-Object { [IO.File]::Open($_, 'Open', 'ReadWrite', 'None') }) }
    $free = { $held | ForEach-Object { $_.Dispose() } }
    $talks = "$work\config\projects\" + ($here -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks, "$work\config\sessions", "$here\.orbit"
    [IO.File]::WriteAllText("$talks\$id.jsonl", '{"type":"summary"}' + "`n")
    $session = "repo $here`nchat $id Le misure`ntalked`nfront 0`n"
    $takeAway = '--right-click', '215,18', '--wait', '300', '--key', 'T', '--wait', '300', '--key', 'Enter', '--wait', '900'

    # A repository that was taken away.
    $session | Set-Content -NoNewline $kept
    Run (@('--wait', '2400') + $takeAway) 'it is taken away'
    $shut = @(Get-ChildItem "$work\data\closed" -Filter '*.txt')[0].FullName
    Check 'what was in it is kept' ((Whole $shut) -match "(?m)^chat $id ")
    Hold $shut
    Run (@('--wait', '2600') + $takeAway + @($here)) 'it is opened while its file is held' 0.9 1.7 $free 'non si legge adesso'
    Check 'a repository whose file is held is not opened as a new one' ($tree -match 'non si legge adesso')
    Check 'and what was in it is still there' ((Whole $shut) -match "(?m)^chat $id ")
    Run @('--wait', '1600', $here) 'and then it is free'
    Check 'then it is opened as it was' ((Whole $kept) -match "(?m)^chat $id ")
    if ($failed) { $tree; Whole $shut; Whole $kept }

    # Taken away while the file of the time before is held: what it has now is written as soon as that is free, and is not lost if one opens it meanwhile.
    [IO.File]::WriteAllText($shut, "repo $here`nfront 0`n"); $session | Set-Content -NoNewline $kept
    Hold $shut
    Run (@('--wait', '900') + $takeAway + @('--wait', '5600')) 'it is taken away while its file is held' 0 5.2 $free
    Check 'what was in one that is taken away is kept, also if its file is held' ((Whole $shut) -match "(?m)^chat $id ")
    if ($failed) { Whole $shut }
    [IO.File]::WriteAllText($shut, "repo $here`nfront 0`n"); $session | Set-Content -NoNewline $kept
    Hold $shut
    Run (@('--wait', '900') + $takeAway + @('--wait', '600', '--drop', $here, '--wait', '1900')) 'and it is opened again at once' 0 4.2 $free
    Check 'and it comes back as it was, if it is opened again meanwhile' ((Whole $kept) -match "(?m)^chat $id ")
    if ($failed) { Whole $kept }

    # What was open.
    Remove-Item "$work\data\copies\*", "$work\config\sessions\*"; $session | Set-Content -NoNewline $kept
    Hold $kept
    Run @('--wait', '3200', "$work\Altro") 'what was open is held' 0 1.4 $free
    Check 'what was open and could not be read is not lost' (@(Get-ChildItem "$work\data" -Filter 'session*.txt' | Where-Object { (Whole $_.FullName) -match "(?m)^chat $id " }).Count -ge 1)
    Check 'and what is open now is kept' ((Whole $kept) -match '(?m)^repo .*Altro')
    if ($failed) { Get-ChildItem "$work\data" -Filter 'session*.txt' | ForEach-Object { $_.Name; Whole $_.FullName } }

    # A text that is not saved yet.
    function Drafts { @(Get-ChildItem "$work\data\notes" -Filter 'unsaved-*.txt') }
    Remove-Item "$work\data\session*.txt"; "repo $here`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline $kept
    Run @('--wait', '1500', '--click', '307,91', '--type', 'Kilo', '--wait', '9000') 'it is ended while one writes' 0 4.5 { $p.Kill() }
    Check 'what was being written is put aside' ((Drafts).Count -eq 1)
    Hold (Drafts)[0].FullName
    Run @('--wait', '3000', '--click', '307,91', '--type', 'Zulu', '--wait', '300', '--click', '60,500', '--wait', '1200') 'it is opened while that is held' 0 1.4 $free
    Check 'what was written and not saved is still in it' ([IO.File]::ReadAllText($file) -match '\A[^\n]*Kilo' -and [IO.File]::ReadAllText($file) -match '\A[^\n]*Zulu')
    if ($failed) { [IO.File]::ReadAllText($file) }

    # What the repository says of itself: its commands, its shelf.
    "repo $here`nfront 0`n" | Set-Content -NoNewline $kept
    $null = New-Item -ItemType Directory -Force "$here\docs"; [IO.File]::WriteAllText("$here\docs\uso.md", 'x')
    [IO.File]::WriteAllText("$here\.orbit\run.json", '{ "configurations": [ { "name": "La mia", "command": "echo ciao" } ] }')
    [IO.File]::WriteAllText("$here\.orbit\shelf.json", '{ "shelved": { "docs": ["Letture"] } }')
    Hold "$here\.orbit\run.json", "$here\.orbit\shelf.json"
    Run @('--wait', '3600', '--key', 'Ctrl+F5', '--wait', '1800') 'its commands are held' 4.2 1.8 $free 'La mia'
    Check 'the commands of the repository are read as soon as they can be' ($tree -match '"La mia')
    Check 'and so is its shelf' ($tree -notmatch 'listitem "docs"' -and $tree -match 'Shelf, [1-9]')
    if ($failed) { $tree }

    # Who says to be in a conversation.
    $note = "$work\config\sessions\$PID.json"; Remove-Item "$work\config\sessions\*"
    [IO.File]::WriteAllText($note, "{`"pid`":$PID,`"sessionId`":`"$id`",`"startedAt`":$(([DateTimeOffset](Get-Process -Id $PID).StartTime).ToUnixTimeMilliseconds()),`"status`":`"idle`"}")
    $session | Set-Content -NoNewline $kept
    Hold $note
    Run @('--wait', '4200') 'a note is held' 2.6 0.9 $free 'gi. aperta altrove'
    Check 'another that is in it is known also if its note is held for a moment' ($tree -match 'text "\S gi\S aperta altrove"' -and (Notes).Count -eq 1)
    if ($failed) { $tree }

    # A disk that is not there today: the repository and the folder of its terminal are on it.
    "repo $work\Via`nshell`nin $work\Via\dentro`nrepo $work\Altro`nfront 0`n" | Set-Content -NoNewline $kept
    Run @('--wait', '2200') 'its disk is not there'
    Check 'a folder that is not there with all its disk is not forgotten' ((Whole $kept) -match '(?m)^in .*\\Via\\dentro')
    if ($failed) { Whole $kept }
} elseif ($Round -eq 'late') {
    # What was begun in a repository ends when one is in another: it is still of the one it was begun in, and how it ended is said.
    . "$PSScriptRoot\hands-on-window.ps1"
    $here = "$work\Misure"; $there = "$work\Altro"; $kept = "$work\data\session.txt"; $hook = "$here\.git\hooks\pre-commit"
    foreach ($folder in $here, $there) { if ($folder -eq $there) { git -C $folder init -q -b main }; git -C $folder config user.name prova; git -C $folder config user.email prova@example.invalid; git -C $folder config core.autocrlf false; git -C $folder config commit.gpgsign false }
    [IO.File]::WriteAllText("$there\nota.txt", "uno`n"); git -C $there add -A; git -C $there commit -q -m 'Di la'; [IO.File]::WriteAllText("$there\nota.txt", "due`n")
    function Both { "repo $here`nrepo $there`nfront 0`n" | Set-Content -NoNewline $kept }
    function Commands([string]$folder) { if (Test-Path "$folder\.orbit\run.json") { [IO.File]::ReadAllText("$folder\.orbit\run.json") } else { '' } }

    # The commands of a repository, while one is brought to the other; and the file that changes meanwhile.
    Both
    Run @('--wait', '1500', '--key', 'Ctrl+F5', '--wait', '500', '--type', 'echo da qui', '--wait', '200', '--drop', $there, '--wait', '3600') 'the commands of one' 0 3.6 { PressOn invoke 'Salva' }
    Check 'the commands of a repository are written in its own file' ((Commands $here) -match 'echo da qui' -and -not (Commands $there))
    if ($failed) { Commands $here; Commands $there }
    Remove-Item -Recurse -Force "$here\.orbit", "$there\.orbit" -ErrorAction SilentlyContinue; Both
    $null = New-Item -ItemType Directory -Force "$here\.orbit"
    Run @('--wait', '1500', '--key', 'Ctrl+F5', '--wait', '500', '--type', 'echo mio', '--wait', '5000') 'a chat writes one meanwhile' 0 2.9 { [IO.File]::WriteAllText("$here\.orbit\run.json", '{ "configurations": [ { "name": "Il suo", "command": "echo suo" } ] }'); Start-Sleep -Milliseconds 1200; PressOn invoke 'Salva' }
    Check 'one that was written meanwhile is not taken away' ((Commands $here) -match 'echo suo' -and (Commands $here) -match 'echo mio')
    if ($failed) { Commands $here }
    Both; [IO.File]::WriteAllText("$here\.orbit\run.json", '{ "configurations": [ ')
    Run @('--wait', '1500', '--key', 'Ctrl+F5', '--wait', '5000') 'what is wrong in it is put right' 0 2.9 { [IO.File]::WriteAllText("$here\.orbit\run.json", '{ "configurations": [ { "name": "Giusto", "command": "echo giusto" } ] }'); Start-Sleep -Milliseconds 1200; PressOn invoke 'Salva' }
    Check 'nor are those of a file that is put right while one looks' ((Commands $here) -match 'echo giusto')
    if ($failed) { Commands $here }
    Remove-Item -Recurse -Force "$here\.orbit"

    # A commit that is refused while one is elsewhere, where there is something to commit too.
    $null = New-Item -ItemType Directory -Force (Split-Path $hook)
    $away = @('--wait', '1500', '--key', 'Ctrl+2', '--wait', '1000', '--key', 'Ctrl+Shift+K', '--wait', '900', '--key', 'Ctrl+1', '--wait', '1000', '--key', 'Ctrl+Shift+K', '--wait', '1000', '--type', 'Il mio lavoro', '--key', 'Enter', '--wait', '500', '--key', 'Ctrl+2')
    Both; [IO.File]::WriteAllText($hook, "#!/bin/sh`nsleep 2`necho 'Le prove sono rosse' >&2`nexit 1`n")
    Run ($away + @('--wait', '5000')) 'a commit is refused' 8.2 -lookFor 'non \S riuscito'
    Check 'a commit that is refused is told to who is elsewhere' ($tree -match 'Misure: il commit non \S riuscito\. Le prove sono rosse')
    if ($failed) { $tree }
    Both
    Run ($away + @('--wait', '3800', '--key', 'Ctrl+1', '--wait', '3000')) 'and one goes back to it' 11.8 -lookFor 'Il mio lavoro'
    Check 'and what was written for it is still there, with the reason' ($tree -match '= "Il mio lavoro"' -and $tree -match 'Le prove sono rosse')
    if ($failed) { $tree }
    # One that is made while one is elsewhere leaves the way free there.
    Both; [IO.File]::WriteAllText($hook, "#!/bin/sh`nsleep 2`n")
    Run ($away + @('--wait', '3800', '--key', 'Ctrl+Shift+K', '--wait', '900', '--type', 'Anche qui', '--key', 'Enter', '--wait', '2000')) 'then another there'
    Check 'a commit that is made while one is elsewhere is made' ((git -C $here log -1 --format=%s) -ceq 'Il mio lavoro')
    Check 'and the other repository has its own after it' ((git -C $there log -1 --format=%s) -ceq 'Anche qui')
    if ($failed) { git -C $there log -2 --format=%s }

    # A chat of the past, chosen from the list of one while the other is in view.
    $old = "$([guid]::NewGuid())"; $talks = "$work\config\projects\" + ($here -replace '[^A-Za-z0-9]', '-')
    $null = New-Item -ItemType Directory -Force $talks
    [IO.File]::WriteAllText("$talks\$old.jsonl", '{"type":"ai-title","aiTitle":"Quella vecchia"}' + "`n" + '{"type":"last-prompt","lastPrompt":"Aggiungi la data."}' + "`n")
    Both
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+R', '--wait', '1200', '--drop', $there, '--wait', '900', '--key', 'Enter', '--wait', '1800') 'a chat of the past'
    Check 'a chat of the past comes back in its own repository' ((Whole $kept) -match "(?s)repo [^\n]*Misure\n((?!repo ).)*chat $old((?!repo ).)*repo [^\n]*Altro")
    if ($failed) { Whole $kept }
} elseif ($Round -eq 'falters') {
    # git that does not answer once, as when another one is writing its files; and a window that is closed while git is at work.
    . "$PSScriptRoot\hands-on-window.ps1"
    $here = "$work\Misure"; $other = "$work\Altrui"; $server = "$work\server.git"; $stub = "$work\stub"; $kept = "$work\data\session.txt"
    $null = New-Item -ItemType Directory -Force $stub
    [IO.File]::WriteAllText("$work\git.cs", @'
using System; using System.Diagnostics; using System.IO;
static class Stub {
    static int Main(string[] words) { // git.exe of these tests: it fails as many times as its file says, or is slow; else it is the real one
        string verb = ""; for (int i = 0; i < words.Length; ++i) { if (words[i] == "-c") { ++i; continue; } if (words[i].StartsWith("-")) continue; verb = words[i]; break; }
        string left = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, verb + ".fails"); int times = 0;
        if (File.Exists(left) && int.TryParse(File.ReadAllText(left), out times) && times > 0) { File.WriteAllText(left, (times - 1).ToString()); Console.Error.WriteLine("fatal: prova"); return 128; }
        if (File.Exists(Path.ChangeExtension(left, ".slow"))) System.Threading.Thread.Sleep(900);
        string line = Environment.CommandLine; int at = line[0] == '"' ? line.IndexOf('"', 1) + 1 : line.IndexOf(' '); if (at < 0) at = line.Length;
        var start = new ProcessStartInfo(Environment.GetEnvironmentVariable("REAL_GIT"), line.Substring(at).TrimStart()) { UseShellExecute = false };
        start.EnvironmentVariables["PATH"] = Environment.GetEnvironmentVariable("REAL_PATH");
        using (var p = Process.Start(start)) { p.WaitForExit(); return p.ExitCode; }
    }
}
'@)
    powershell.exe -NoProfile -Command "Add-Type -Path '$work\git.cs' -OutputType ConsoleApplication -OutputAssembly '$stub\git.exe'"
    $env:REAL_GIT = (Get-Command git.exe).Source; $env:REAL_PATH = $env:PATH; $before = $env:PATH
    function Fails([hashtable]$what) { foreach ($verb in $what.Keys) { [IO.File]::WriteAllText("$stub\$verb.fails", "$($what[$verb])") } }
    function Left([string]$verb) { [int][IO.File]::ReadAllText("$stub\$verb.fails") }
    Push-Location $here
    git config user.name prova; git config user.email prova@example.invalid; git config core.autocrlf false; git config commit.gpgsign false
    Pop-Location
    "repo $here`nfront 0`n" | Set-Content -NoNewline $kept

    $env:PATH = "$stub;$before"
    Fails @{ 'status' = 1 }
    Run @('--wait', '4200') 'status fails once' 2.6 -lookFor 'file cambiat'
    Check 'a git that does not answer once is asked again' ($tree -match '[Uu]n\S* file cambiat|1 file cambiat' -and (Left 'status') -eq 0)
    if ($failed) { $tree }
    Fails @{ 'log' = 1; 'for-each-ref' = 1 }
    Run @('--wait', '1200', '--key', 'Ctrl+Shift+G', '--wait', '4200') 'the history fails once' 2.6 -lookFor 'listitem "La prima'
    Check 'and so is its history' ($tree -match 'listitem "La prima' -and (Left 'log') -eq 0 -and (Left 'for-each-ref') -eq 0)
    if ($failed) { $tree }
    Fails @{ 'ls-files' = 1 }
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+P', '--wait', '400', '--type', 'misure', '--wait', '3000') 'the names fail once' 3 -lookFor 'listitem "misure\.cpp"'
    Check 'and so are the names of the files' ($tree -match 'listitem "misure\.cpp"' -and (Left 'ls-files') -eq 0)
    if ($failed) { $tree }
    Fails @{ 'grep' = 1 }
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+F', '--wait', '400', '--type', 'build', '--wait', '3200') 'the search fails once' 3 -lookFor 'listitem "build/'
    Check 'and so is a search in the files' ($tree -match 'listitem "build/' -and (Left 'grep') -eq 0)
    if ($failed) { $tree }
    Fails @{ 'status' = 1000 }
    Run @('--wait', '9000') 'it fails for good'
    Check 'one that fails for good is not asked for ever' ((Left 'status') -ge 990 -and (Left 'status') -lt 1000)
    if ($failed) { Left 'status' }
    Fails @{ 'status' = 0 }

    # A commit that was asked for, and the window closed at once: with a file that git does not know yet, it is two steps.
    [IO.File]::WriteAllText("$stub\add.slow", '')
    [IO.File]::WriteAllText("$here\nuovo.txt", "uno`n")
    Run @('--wait', '2500', '--key', 'Ctrl+Shift+K', '--wait', '1200', '--type', 'Chiudo subito', '--key', 'Enter') 'closed at once after a commit'
    $said = (git -C $here log -1 --format=%s), ((git -C $here status --porcelain) -join '|')
    Check 'a commit that was asked for is done, also if the window closes at once' ($said[0] -ceq 'Chiudo subito')
    $env:PATH = $before
    if ($failed) { $said }

    # A pull that ends in a conflict while the window is closing: it is left as it was. And what git says last is heard, however much it says before.
    Push-Location $here
    git add -A; git commit -q -m 'Il resto' 2>$null
    1..220 | ForEach-Object { [IO.File]::WriteAllText("$here\un_nome_lungo_per_riempire_$_.txt", "a`nb`nc`nd`ne`nf`ng`n") }
    git add -A; git commit -q -m 'Tanti'
    git init -q --bare -b main $server; git remote add origin $server; git push -q -u origin main 2>$null
    git clone -q -c core.autocrlf=false $server $other 2>$null
    1..220 | ForEach-Object { [IO.File]::WriteAllText("$here\un_nome_lungo_per_riempire_$_.txt", "A`nb`nc`nd`ne`nf`ng`n"); [IO.File]::WriteAllText("$other\un_nome_lungo_per_riempire_$_.txt", "a`nb`nc`nd`ne`nf`nG`n") }
    [IO.File]::WriteAllText("$here\zeta.txt", "noi`n"); [IO.File]::WriteAllText("$other\zeta.txt", "loro`n")
    git add -A; git commit -q -m 'Di qua'
    git -C $other @git add -A; git -C $other @git commit -q -m 'Di la'; git -C $other push -q 2>$null
    git fetch -q 2>$null
    [IO.File]::WriteAllText("$work\lento.sh", "#!/bin/sh`nsleep 3`nexec git-upload-pack `"`$@`"`n")
    git config remote.origin.uploadpack "sh $($work -replace '\\', '/')/lento.sh"
    $was = git rev-parse HEAD
    Pop-Location
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+G', '--wait', '10500') 'a conflict' 6 2.6 { PressOn invoke 'Pull' } 'conflitto'
    Check 'what git says last is heard, however much it says before' ($tree -match 'un conflitto')
    Check 'and a pull with a conflict is taken back' (-not (Test-Path "$here\.git\MERGE_HEAD") -and (git -C $here rev-parse HEAD) -ceq $was)
    if ($failed) { $tree }
    Run @('--wait', '1500', '--key', 'Ctrl+Shift+G', '--wait', '3000') 'closed in the middle of a pull' 3.4 2.4 { PressOn invoke 'Pull' } 'Pull[^\n]*disabled'
    Check 'the window is closed while it goes' ($tree -match 'Pull[^\n]*disabled')
    Check 'a pull that ends in a conflict while the window closes is taken back too' (-not (Test-Path "$here\.git\MERGE_HEAD") -and -not (git -C $here status --porcelain) -and (git -C $here rev-parse HEAD) -ceq $was)
    if ($failed) { $tree; git -C $here status --porcelain | Select-Object -First 3 }
} elseif ($Round -eq 'writes') {
    $file = "$work\Misure\src\misure.cpp"
    $chat = [guid]::NewGuid()
    "repo $work\Misure`nchat $chat Prova del titolo`nbeside 500 open`nfile src/misure.cpp`nsheet 1`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    $first = '307,91'; $terminal = '1000,300' # the first letter of the file; the chat
    Run @('--wait', '2600', '--click', $first, '--type', 'Z', '--wait', '300', '--click', $terminal, '--wait', '1000') 'a file is changed' 2.2
    Check 'the file of the last time is there again' ($tree -match 'tab "misure\.cpp"' -and $tree -match 'Riga 1"')
    Check 'it is saved when one goes to the chat' ([IO.File]::ReadAllText($file) -ceq "Za`nB`nc`nd`n")
    Check 'and it ends well' ($code -eq 0)

    # Another program writes it while there is something here that is not saved.
    Run @('--wait', '1500', '--click', $first, '--type', 'Y', '--wait', '1500', '--click', $terminal, '--wait', '2200') 'both change it' 4.4 2.4 { [IO.File]::WriteAllText($file, "altro`n") }
    Check 'what another program wrote is not covered' ([IO.File]::ReadAllText($file) -ceq "altro`n")
    Check 'and the user is asked' ($tree -match 'cambiato anche sul disco')
    if ($failed) { $tree }
    $kept = @(Get-ChildItem "$work\data\notes" -Filter 'unsaved-*.txt')
    Check 'what was not saved is kept' ($kept.Count -eq 1 -and [IO.File]::ReadAllText($kept[0]) -cmatch "YZa`nB")
    Run @('--wait', '2600') 'it is there again' 1.8
    Check 'and is there again, with the same question' ($tree -match 'cambiato anche sul disco' -and [IO.File]::ReadAllText($file) -ceq "altro`n")

    # One of the two is taken: the other's here, and then ours in another round. What was put aside goes with it.
    $strip = @{ Theirs = '675,90'; Ours = '581,90' } # the two buttons, in a panel half as wide as what the explorer leaves
    Run @('--wait', '1500', '--click', $strip.Theirs, '--wait', '700', '--click', $first, '--type', 'X', '--wait', '300', '--click', $terminal, '--wait', '700') 'theirs is taken'
    Check 'the one of the disk is taken, and one goes on from there' ([IO.File]::ReadAllText($file) -ceq "Xaltro`n" -and -not (Get-ChildItem "$work\data\notes" -Filter 'unsaved-*.txt'))
    Run @('--wait', '1500', '--click', $first, '--type', 'W', '--wait', '1200', '--click', $strip.Ours, '--wait', '900') 'ours is taken' 0 2 { [IO.File]::WriteAllText($file, "ancora altro`n") }
    Check 'ours is taken, when the user says so' ([IO.File]::ReadAllText($file) -ceq "WXaltro`n" -and -not (Get-ChildItem "$work\data\notes" -Filter 'unsaved-*.txt'))

    # Closed with the keys: what was written in it is saved, and the keyboard is in the one that is left.
    Run @('--wait', '1500', '--click', $first, '--type', 'V', '--key', 'Ctrl+W', '--wait', '700', '--type', 'nota', '--wait', '1800') 'closed with the keys'
    Check 'Ctrl+W closes the file, and saves it' ([IO.File]::ReadAllText($file) -ceq "VWXaltro`n" -and [IO.File]::ReadAllText("$work\data\session.txt") -notmatch '(?m)^file ')
    Check 'and one goes on writing in what is left' (@(Get-ChildItem "$work\data\notes" -Filter '*.md' | Where-Object { [IO.File]::ReadAllText($_) -ceq 'nota' }).Count -eq 1)
    Get-ChildItem "$work\data\notes" -Filter '*.md' | ForEach-Object { [IO.File]::WriteAllText($_, '') }

    # The notes: what is prepared goes to the chat, and the Enter does not.
    Run @('--wait', '2400', '--click', '300,57', '--wait', '200', '--type', 'scritto con calma', '--key', 'Enter', '--key', 'Enter', '--type', 'per dopo', '--key', 'Up', '--key', 'Up', '--wait', '200', '--key', 'Ctrl+Enter', '--wait', '1500') 'the notes'
    $typed = if (Test-Path "$work\config\typed.txt") { [IO.File]::ReadAllText("$work\config\typed.txt") } else { '' }
    Check 'a piece of the notes is written in the chat, without an Enter' ($typed -ceq 'scritto con calma')
    if ($typed -cne 'scritto con calma') { "typed: '$typed'" }
    $notes = @(Get-ChildItem "$work\data\notes" -Filter '*.md')
    Check 'the notes are kept outside of the repository' ($notes.Count -eq 1 -and [IO.File]::ReadAllText($notes[0]) -ceq "scritto con calma`n`nper dopo" -and -not (git -C "$work\Misure" status --porcelain | Select-String 'md'))
} else {
    # One is already there, and is resumed.
    "repo $work\Misure`nchat $([guid]::NewGuid()) Prova del titolo`nfront 0`n" | Set-Content -NoNewline "$work\data\session.txt"
    # Another chat in a second repository, and back to the first at once: its turn ends where nobody looks, and the title says it.
    Run @('--wait', '200', '--key', 'Ctrl+Shift+N', '--wait', '200', '--key', 'Ctrl+Tab', '--wait', '3500', '--key', 'Ctrl+Shift+A', '--wait', '1400', "$work\Altro") 'the run' 4.7
    Check 'one that ends its turn while nobody looks is waiting' ([bool]($titles -match 'ti aspett'))
    Check 'and what works is not' ($titles[0] -notmatch 'aspett')
    Check 'both are in the list of all of them, with what they ask' ($tree -match 'Ti aspettano' -and ([regex]::Matches($tree, 'listitem "Prova del titolo, (Misure|Altro): Lo aggiungo anche alle prove\?"').Count -eq 2))
    if ($failed) { $tree }
}
Check 'no program has crashed' (-not (Get-ChildItem "$work\crash" -File -Recurse -ErrorAction SilentlyContinue))
"titles: $($titles -join ' | ')"
if ($log.Trim()) { "log:`n$log" }
if ($failed) { "$failed failed"; exit 1 }
'all passed'
