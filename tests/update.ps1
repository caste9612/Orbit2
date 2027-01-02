# Orbit brings itself up to date, from the beginning to the end: to be run before a release (a minute and a half the first time, then half of it).
#
#     ./tests/update.ps1
#
# The framework tries the way itself (scripts/updates.ps1); here it is Orbit that does it, with a chat open: a version is installed in a
# folder that stands for the places of the user, a newer one is published on a site of this machine, signed with a key made here that ends here.
# The chat works (tests/fake-claude.ps1) and Orbit waits for it; then it goes, and it is the new one that opens, with the same chat resumed.
#
# It is built in a copy of the sources (build/update/src), because an address, a key and a folder of trial are not to be things the real
# program can be given.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$work = Join-Path $root 'build\update'
$copy = Join-Path $work 'src'
$sandbox = Join-Path $work 'user'
$site = Join-Path $work 'site'
$folder = Join-Path $sandbox 'programs\Orbit 2'
$program = Join-Path $folder 'orbit2.exe'
. (Join-Path $root 'celere\scripts\setup-file.ps1')
. (Join-Path $root 'celere\scripts\signing.ps1')
$user = [Microsoft.Win32.Registry]::CurrentUser
$failed = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok      $what" } else { "FAILED  $what"; $script:failed++ } }
function Get-Ours { @(Get-Process -Name 'orbit2*' -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($sandbox, [StringComparison]::OrdinalIgnoreCase) }) }
function Remove-Trial {
    Get-Ours | ForEach-Object { $_.Kill(); $_.WaitForExit(5000) | Out-Null }
    foreach ($place in $sandbox, $site) {
        # What ran in the chats goes a moment after the Orbit that was killed, and until then its folder is in use.
        for ($until = [DateTime]::Now.AddSeconds(15); Test-Path $place) {
            try { Remove-Item $place -Recurse -Force -ErrorAction Stop } catch { if ([DateTime]::Now -gt $until) { throw }; Start-Sleep -Milliseconds 200 }
        }
    }
    $user.DeleteSubKeyTree('Software\Celere\Sandbox\user', $false)
    foreach ($parent in 'Software\Celere\Sandbox', 'Software\Celere') {
        $k = $user.OpenSubKey($parent)
        if ($k) { $empty = $k.SubKeyCount -eq 0 -and $k.ValueCount -eq 0; $k.Close(); if ($empty) { $user.DeleteSubKey($parent, $false) } }
    }
}
function Get-Tree([int]$id) { (& "$root\celere.ps1" access tree -ProcessId $id 6>$null | Out-String) -replace '\x1b\[[0-9;]*m', '' }

Remove-Trial
$null = New-Item -ItemType Directory -Force $copy, $site, "$sandbox\config", "$sandbox\orbit", "$sandbox\Misure\src"
robocopy $root $copy /MIR /XD build .git /XF celere.local .git /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw 'update: the sources were not copied' }
$listener = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
$listener.Start()
$port = $listener.LocalEndpoint.Port
$key = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)

# The sources of a version: that one, that looks at once in the site of trial, and that does not make who tries it wait.
$file = Join-Path $copy 'src\updating.cpp'
$real = [IO.File]::ReadAllText((Join-Path $root 'src\updating.cpp'))
function Build([string]$version) {
    $changes = [ordered]@{
        'const char* mine = CELERE_APP_VERSION;'     = "const char* mine = `"$version`";"
        'UpdateWhen when = UpdateWhen::Unsaid;'      = 'UpdateWhen when = UpdateWhen::Resting;'
        'constexpr f64 k_quiet = 30;'                = 'constexpr f64 k_quiet = 1;'
        'constexpr f32 k_notice = 15;'               = 'constexpr f32 k_notice = 2;'
        '.address = CELERE_APP_UPDATES, .key = CELERE_APP_UPDATE_KEY, .version = CELERE_APP_VERSION});' =
            ".address = `"http://127.0.0.1:$port`", .key = `"$(Get-PublicKeyText $key)`", .version = `"$version`", .sandbox = R`"($sandbox)`"}); app::updates_look();"
    }
    $text = $real
    foreach ($from in $changes.Keys) {
        if ($text.Split($from).Count -ne 2) { throw "update: src/updating.cpp does not have this any more, once: $from" }
        $text = $text.Replace($from, $changes[$from])
    }
    [IO.File]::WriteAllText($file, $text)
    $said = & "$copy\celere.ps1" build release 2>&1 | Out-String
    if ($LASTEXITCODE -ne 0) { $said; throw 'update: the build failed' }
    $bytes = [IO.File]::ReadAllBytes("$copy\build\release\orbit2.exe")
    $out = Join-Path $work "orbit2-$version-setup.exe"
    New-SetupFile "$copy\build\release\orbit2-setup.exe" @(@{ Name = 'orbit2.exe'; Bytes = $bytes }) $out
    return @{ File = $out; Sum = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)) }
}
$server = $null
try {
    $old = Build '1.0.0'
    $new = Build '1.1.0'
    $code = (Start-Process $old.File -ArgumentList '--quiet', 'install', '--dir', "`"$folder`"", '--sandbox', "`"$sandbox`"" -Wait -PassThru -NoNewWindow).ExitCode
    Check 'the first version is installed' ($code -eq 0 -and (Get-FileHash $program).Hash -eq $old.Sum)
    Copy-Item $new.File $site
    [IO.File]::WriteAllText("$site\orbit2.update", (New-PublishedText 'orbit2' '1.1.0' $new.File '- Si aggiorna' $key), [Text.UTF8Encoding]::new($false))
    $server = [PowerShell]::Create().AddScript({
        param($listener, $site)
        while ($true) {
            try { $client = $listener.AcceptTcpClient() } catch { return }
            try {
                $stream = $client.GetStream()
                $file = [IO.Path]::Combine($site, ([IO.StreamReader]::new($stream).ReadLine() -split ' ')[1].TrimStart('/'))
                $there = [IO.File]::Exists($file)
                $body = if ($there) { [IO.File]::ReadAllBytes($file) } else { [byte[]]::new(0) }
                $head = [Text.Encoding]::ASCII.GetBytes("HTTP/1.1 $(if ($there) { '200 OK' } else { '404 Not Found' })`r`nContent-Length: $($body.Length)`r`nConnection: close`r`n`r`n")
                $stream.Write($head, 0, $head.Length)
                $stream.Write($body, 0, $body.Length)
                $client.Client.Shutdown([Net.Sockets.SocketShutdown]::Send)
            } catch {} finally { $client.Dispose() }
        }
    }).AddArgument($listener).AddArgument($site)
    $null = $server.BeginInvoke()

    [IO.File]::WriteAllText("$sandbox\Misure\src\misure.cpp", "a`n")
    $chat = '7a05a1a1-7d7a-47ad-ac18-e1164b38d89e' # as it was left the last time: with something said in it
    $null = New-Item -ItemType Directory -Force "$sandbox\config\projects\$("$sandbox\Misure" -replace '[^A-Za-z0-9]', '-')"
    [IO.File]::WriteAllText("$sandbox\config\projects\$("$sandbox\Misure" -replace '[^A-Za-z0-9]', '-')\$chat.jsonl", "{`"type`":`"summary`"}`n")
    [IO.File]::WriteAllText("$sandbox\orbit\session.txt", "repo $sandbox\Misure`nchat $chat Prova del titolo`ntalked`nfront 0`n")
    $fake = "powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\fake-claude.ps1"
    $start = [Diagnostics.ProcessStartInfo]::new($program)
    foreach ($a in '--background', '--size', '1200x700', '--scale', '1', '--claude', $fake, '--data', "$sandbox\orbit", '--crash-dir', "$sandbox\crash") { $start.ArgumentList.Add($a) }
    $start.UseShellExecute = $false
    $start.Environment['CLAUDE_CONFIG_DIR'] = "$sandbox\config"
    $first = [Diagnostics.Process]::Start($start)
    Check 'the first version ends by itself' ($first.WaitForExit(40000))
    $until = [DateTime]::Now.AddSeconds(20)
    do { Start-Sleep -Milliseconds 100; $second = Get-Ours | Where-Object { $_.Id -ne $first.Id -and $_.Name -eq 'orbit2' -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1 } while (-not $second -and [DateTime]::Now -lt $until)
    Check 'another opens in its place' ($null -ne $second)
    Check 'and it is the new version' ((Get-FileHash $program).Hash -eq $new.Sum)
    if ($second) {
        $until = [DateTime]::Now.AddSeconds(20)
        $says = $has = $false # (the notice goes after a while)
        do {
            Start-Sleep -Milliseconds 300
            $tree = Get-Tree $second.Id
            $says = $says -or $tree -match 'alla 1\.1\.0'
            $has = $has -or $tree -match 'tab "Prova del titolo'
            $talks = @(Get-ChildItem "$sandbox\config\projects" -Recurse -Filter *.jsonl)
            $asked = [regex]::Matches([IO.File]::ReadAllText($talks[0].FullName), 'Aggiungi il file nuovo').Count # once every time it is resumed
        } while (-not ($says -and $has -and $asked -eq 2) -and [DateTime]::Now -lt $until)
        Check 'it says so' $says
        Check 'the chat is there' $has
        Check "and it is the same one, resumed by both ($asked)" ($talks.Count -eq 1 -and $asked -eq 2)
        if ($failed) { $tree }
    }
    Get-ChildItem $sandbox -Recurse -Filter '*.log' -ErrorAction SilentlyContinue | Where-Object { $failed } | ForEach-Object { $_.FullName; Get-Content $_.FullName -Tail 30 }
}
finally {
    $listener.Stop()
    if ($server) { $server.Dispose() }
    $key.Dispose()
    Remove-Trial
}
if ($failed) { 'failed'; exit 1 }
'all passed'
