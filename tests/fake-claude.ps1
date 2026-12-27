# In place of Claude Code, for the tests: it writes the file a running chat has, with the states it goes through,
# and a title. No conversation, no network, nothing spent.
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
'{}' | Set-Content "$folder/$id.jsonl"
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
Start-Sleep -Milliseconds 900
Say 'idle'
'fine del turno'
while ($true) { Start-Sleep -Seconds 60 }
