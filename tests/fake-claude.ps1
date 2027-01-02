# In place of Claude Code, for the tests: it writes the file a running chat has, with the states it goes through,
# a title, a conversation with one request that ends with a question, and two files in the folder it is started in, one of them as a command does (src/nuovo.h, src/comando.cpp; only if there is a src).
# If there is a src/agente.md it also sends an agent to work, that writes src/aiuto.h and has its own conversation, as those of Claude Code; and
# then it waits for a command. If there is a src/prove.txt it tries what it has done, and the tests write that; with a src/poi.txt it writes again after.
# With a src/a-meta.txt its turn has no end: whoever ends it cuts it there. Taken up again it waits to be told, and then ends, as Claude Code does; late, if there is a src/tardi.txt.
# No model, no network, nothing spent.
#
#     orbit2 --claude "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File tests/fake-claude.ps1" --data <folder>
#
# with CLAUDE_CONFIG_DIR on a folder made for the test: it writes nowhere else.
param([string]$SessionId = '', [string]$Resume = '')
for ($i = 0; $i -lt $args.Count - 1; $i++) {
    if ($args[$i] -eq '--session-id') { $SessionId = $args[$i + 1] }
    if ($args[$i] -eq '--resume') { $Resume = $args[$i + 1] }
}
$config = $env:CLAUDE_CONFIG_DIR
if (-not $config -or (Resolve-Path $config).Path -eq (Join-Path $HOME '.claude')) { 'fake-claude: a CLAUDE_CONFIG_DIR of its own is needed'; exit 2 }
$id = if ($Resume) { $Resume } else { $SessionId }
New-Item -ItemType Directory -Force "$config/sessions" | Out-Null
$file = "$config/sessions/$PID.json"
$began = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
function Say([string]$status) {
    @{ pid = $PID; sessionId = $id; cwd = "$PWD"; startedAt = $began; status = $status } | ConvertTo-Json -Compress | Set-Content -NoNewline $file
}
$folder = "$config/projects/" + ("$PWD" -replace '[^A-Za-z0-9]', '-')
New-Item -ItemType Directory -Force $folder | Out-Null
$talk = "$folder/$id.jsonl"
function Keep([char]$key) { # who looks at the file has it open now and then: the letter is not lost for that
    while ($true) { try { [IO.File]::AppendAllText("$config/typed.txt", [string]$key); return } catch { Start-Sleep -Milliseconds 5 } }
}
function Tell($line) { $line.timestamp = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ'); [IO.File]::AppendAllText($talk, (ConvertTo-Json -Compress -Depth 9 $line) + "`n") }
if (-not (Test-Path $talk)) { Tell @{ type = 'summary' } }
$inherited = @(Get-ChildItem env: | Where-Object Name -match '^CLAUDECODE$|^CLAUDE_CODE_SESSION_ID$|^CLAUDE_CODE_MESSAGING').Count
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
$e = [char]27
[Console]::Write("$e]0;$([char]0x2733) Claude Code$([char]7)")
"finto claude: $(if ($Resume) { 'ripresa' } else { 'nuova' }) $id"
"nomi ereditati: $inherited"
Say 'idle'
if ($Resume -and (Test-Path "$PWD/src/a-meta.txt")) {
    [Console]::Write("$e]0;$([char]0x2733) Prova del titolo$([char]7)")
    if (Test-Path "$PWD/src/chiede.txt") { # first it asks whether to take it up whole, as of a long conversation: what comes meanwhile would answer that
        Start-Sleep -Milliseconds 400
        Say 'waiting'
        Start-Sleep -Milliseconds 2500
        while ([Console]::KeyAvailable) { Keep ([char]'!'); $null = [Console]::ReadKey($true) }
        Say 'idle'
    }
    $words = ''
    if (Test-Path "$PWD/src/tardi.txt") { # it is busy, and takes what it is given all together: an Enter that is there already is a part of it
        while (-not [Console]::KeyAvailable) { Start-Sleep -Milliseconds 20 }
        Start-Sleep -Milliseconds 1200
        while ([Console]::KeyAvailable) { $key = [Console]::ReadKey($true).KeyChar; if ([int]$key -eq 13) { $key = [char]'!' }; Keep $key; $words += $key }
        [Console]::Write($words)
    }
    while ($true) {
        $key = [Console]::ReadKey($true).KeyChar
        Keep $key
        if ([int]$key -ne 13) { $words += $key; [Console]::Write($key); continue } # in its box: who pastes waits to see it, before the Enter
        Say 'busy'
        Tell @{ type = 'assistant'; message = @{ model = '<synthetic>'; content = @(@{ type = 'text'; text = 'No response requested.' }); stop_reason = 'stop_sequence' } }
        Tell @{ type = 'user'; origin = @{ kind = 'human' }; message = @{ role = 'user'; content = $words } }
        Start-Sleep -Milliseconds 700
        Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = 'Le prove passano, tutte.' }); stop_reason = 'end_turn' } }
        Say 'idle'
        $words = ''
    }
}
Start-Sleep -Milliseconds 400
[Console]::Write("$e]0;$([char]0x2802) Prova del titolo$([char]7)")
Say 'busy'
Tell @{ type = 'user'; origin = @{ kind = 'human' }; message = @{ role = 'user'; content = 'Aggiungi il file nuovo.' } }
if (Test-Path "$PWD/src/a-meta.txt") {
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = 'Provo tutto.' }, @{ type = 'tool_use'; id = 'meta'; name = 'Bash'; input = @{ command = 'ninja'; description = 'Tutte le prove' } }) } }
    while ($true) { Start-Sleep -Seconds 1 }
}
if (Test-Path "$PWD/sito.txt") { Get-Content "$PWD/sito.txt" } # as a server that has started says where it is
if (Test-Path "$PWD/src") {
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'uno'; name = 'Write'; input = @{ file_path = "$PWD\src\nuovo.h" } }) } }
    Start-Sleep -Milliseconds 300
    [IO.File]::WriteAllText("$PWD/src/nuovo.h", "uno`ndue`ntre`n")
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'uno'; content = 'fatto' }) }; toolUseResult = @{ type = 'create'; filePath = "$PWD\src\nuovo.h"; structuredPatch = @() } }
    'scritto src/nuovo.h:2'
    [IO.File]::WriteAllText("$PWD/src/comando.cpp", "uno`ndue`n")
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'due'; content = 'fatto' }) }; toolUseResult = @{ bashEditDiff = @{ changedFiles = @("$PWD\src\comando.cpp"); createdFiles = @("$PWD\src\comando.cpp") } } }
}
if (Test-Path "$PWD/src/prove.txt") { # it tries what it has done, and that is what the tests write
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'prove'; name = 'Bash'; input = @{ command = 'npm test 2>&1 | tail -3' } }) } }
    Start-Sleep -Milliseconds 300
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'prove'; content = [IO.File]::ReadAllText("$PWD/src/prove.txt") }) } }
    if (Test-Path "$PWD/src/poi.txt") {
        Start-Sleep -Milliseconds 3500
        Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'poi'; name = 'Edit'; input = @{ file_path = "$PWD\src\nuovo.h" } }) } }
        Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'poi'; content = 'fatto' }) } }
    }
}
if (Test-Path "$PWD/src/agente.md") {
    $theirs = "$folder/$id/subagents/agent-a1.jsonl"
    $null = New-Item -ItemType Directory -Force (Split-Path $theirs)
    function Theirs($line, $when) { $line.isSidechain = $true; $line.timestamp = $when.ToString('yyyy-MM-ddTHH:mm:ss.fffZ'); [IO.File]::AppendAllText($theirs, (ConvertTo-Json -Compress -Depth 9 $line) + "`n") }
    Theirs @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'prima'; name = 'Write'; input = @{ file_path = "$PWD\src\di-prima.h" } }) } } ([DateTime]::UtcNow.AddHours(-1))
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'manda'; name = 'Agent'; input = @{ description = 'Scrive un aiuto' } }) } }
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'manda'; content = 'va' }) }; toolUseResult = @{ isAsync = $true; agentId = 'a1' } }
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'compila'; name = 'Bash'; input = @{ command = 'ninja'; description = 'Compila tutto' } }) } }
    Start-Sleep -Milliseconds 500 # what follows is told by itself, with nothing new in the conversation of the chat
    Theirs @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = 'Va bene?' }, @{ type = 'tool_use'; id = 'aiuto'; name = 'Write'; input = @{ file_path = "$PWD\src\aiuto.h" } }) } } ([DateTime]::UtcNow)
    [IO.File]::WriteAllText("$PWD/src/aiuto.h", "uno`ndue`ntre`nquattro`n")
    Theirs @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'aiuto'; content = 'fatto' }) } } ([DateTime]::UtcNow)
    for ($i = 0; $i -lt 600; $i++) { # it works for a minute, or until it is stopped
        if ([Console]::KeyAvailable) {
            $key = [Console]::ReadKey($true).KeyChar
            Keep $key
            if ([int]$key -eq 27) { Tell @{ type = 'user'; message = @{ role = 'user'; content = @(@{ type = 'text'; text = '[Request interrupted by user]' }) } }; Say 'idle'; break }
        }
        Start-Sleep -Milliseconds 100
    }
}
Start-Sleep -Milliseconds 900
Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = "Il file nuovo funziona.`n`nLo aggiungo anche alle **prove**?" }); stop_reason = 'end_turn' } }
Say 'idle'
'fine del turno'
# What is typed or pasted is kept, letter by letter: a test looks at whether an Enter has come with it.
# Ctrl+D ends it. If there is a src/risponde.txt it answers: a little later, as when the network is slow, the words are in the conversation.
$words = ''
while ($true) {
    $key = [Console]::ReadKey($true).KeyChar
    if ([int]$key -eq 4) { exit 0 }
    Keep $key
    if ([int]$key -ne 13) { $words += $key; [Console]::Write($key); continue }
    if (Test-Path "$PWD/src/risponde.txt") {
        Start-Sleep -Milliseconds 1500
        Say 'busy'
        Tell @{ type = 'user'; origin = @{ kind = 'human' }; message = @{ role = 'user'; content = $words } }
        Start-Sleep -Milliseconds 300
        Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = 'Fatto anche questo.' }); stop_reason = 'end_turn' } }
        Say 'idle'
    }
    $words = ''
}
