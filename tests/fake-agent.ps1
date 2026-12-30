# A stand-in for an agent that is not Claude Code: it says to its terminal how it is (Program Status Protocol, OSC 7501), and writes nothing on
# the disk. It goes on when the test makes the next file in $Steps: works, asks, works again, is done, works, and falls while it works.
# No agent is started, no network.
param([string]$Steps)
function Say([string]$pairs, [string]$words = '') {
    if ($words) { $pairs += ':msg=' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($words)) }
    [Console]::Write("$([char]27)]7501;$pairs$([char]27)\")
}
function Wait-Step([string]$name) {
    $until = [DateTime]::Now.AddSeconds(60)
    while (-not (Test-Path "$Steps\$name")) { if ([DateTime]::Now -gt $until) { exit 9 }; Start-Sleep -Milliseconds 50 }
}
Say 'state=working:app=prova:progress=20' 'Conta le misure'
'conta'
Wait-Step 'asks'
Say 'state=blocked:kind=permission:app=prova' 'git push'
'permesso?'
Wait-Step 'goes'
Say 'state=working:app=prova'
'riprende'
Wait-Step 'done'
Say 'state=done:app=prova' '48 misure contate'
'fatto'
Wait-Step 'again'
Say 'state=working:app=prova'
'ancora'
Wait-Step 'falls'
exit 3