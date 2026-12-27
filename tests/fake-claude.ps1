# In place of Claude Code, for the tests: it writes the file a running chat has, with the states it goes through,
# a title, a conversation with one request that ends with a question, and two files in the folder it is started in, one of them as a command does (src/nuovo.h, src/comando.cpp; only if there is a src).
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
function Say([string]$status) {
    @{ pid = $PID; sessionId = $id; cwd = "$PWD"; status = $status } | ConvertTo-Json -Compress | Set-Content -NoNewline $file
}
$folder = "$config/projects/" + ("$PWD" -replace '[^A-Za-z0-9]', '-')
New-Item -ItemType Directory -Force $folder | Out-Null
$talk = "$folder/$id.jsonl"
function Tell($line) { $line.timestamp = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ'); [IO.File]::AppendAllText($talk, (ConvertTo-Json -Compress -Depth 9 $line) + "`n") }
if (-not (Test-Path $talk)) { Tell @{ type = 'summary' } }
$inherited = @(Get-ChildItem env: | Where-Object Name -match '^CLAUDECODE$|^CLAUDE_CODE_SESSION_ID$|^CLAUDE_CODE_MESSAGING').Count
[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
$e = [char]27
[Console]::Write("$e]0;$([char]0x2733) Claude Code$([char]7)")
"finto claude: $(if ($Resume) { 'ripresa' } else { 'nuova' }) $id"
"nomi ereditati: $inherited"
Say 'idle'
Start-Sleep -Milliseconds 400
[Console]::Write("$e]0;$([char]0x2802) Prova del titolo$([char]7)")
Say 'busy'
Tell @{ type = 'user'; origin = @{ kind = 'human' }; message = @{ role = 'user'; content = 'Aggiungi il file nuovo.' } }
if (Test-Path "$PWD/src") {
    Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'tool_use'; id = 'uno'; name = 'Write'; input = @{ file_path = "$PWD\src\nuovo.h" } }) } }
    Start-Sleep -Milliseconds 300
    [IO.File]::WriteAllText("$PWD/src/nuovo.h", "uno`ndue`ntre`n")
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'uno'; content = 'fatto' }) } }
    'scritto src/nuovo.h:2'
    [IO.File]::WriteAllText("$PWD/src/comando.cpp", "uno`ndue`n")
    Tell @{ type = 'user'; message = @{ content = @(@{ type = 'tool_result'; tool_use_id = 'due'; content = 'fatto' }) }; toolUseResult = @{ bashEditDiff = @{ changedFiles = @("$PWD\src\comando.cpp"); createdFiles = @("$PWD\src\comando.cpp") } } }
}
Start-Sleep -Milliseconds 900
Tell @{ type = 'assistant'; message = @{ content = @(@{ type = 'text'; text = "Il file nuovo funziona.`n`nLo aggiungo anche alle **prove**?" }); stop_reason = 'end_turn' } }
Say 'idle'
'fine del turno'
# What is typed or pasted is kept, letter by letter: a test looks at whether an Enter has come with it.
while ($true) { [IO.File]::AppendAllText("$config/typed.txt", [string][Console]::ReadKey($true).KeyChar) }
