# The map of Orbit 2: every function of the program with its pictures, what is done, what waits for the user, what is to come.
# What is on it is in mappa.json; the pictures are taken from the program itself, off screen, every time: they are never old.
#
#     ./mappa/mappa.ps1              # build/mappa/index.html. An open page shows the new one by itself
#     ./mappa/mappa.ps1 -Show        # and opens it in the browser
#     ./mappa/mappa.ps1 -Check       # only whether something is missing: a command, a scene, a test, a file of the sources
#
# It fails when the program has something the map does not say, or the map says something the program does not have.
param([switch]$Show, [switch]$Check, [string]$Config = 'debug')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$map = Get-Content "$PSScriptRoot/mappa.json" -Raw | ConvertFrom-Json -AsHashtable
$functions = @($map.parti | ForEach-Object { $_.funzioni })
$states = 'approvata', 'da-provare', 'in-corso', 'da-fare', 'idea'

# ---- nothing is left out ------------------------------------------------------------------------------------
$wrong = [Collections.Generic.List[string]]::new()
function Compare-Names([string]$what, [string[]]$there, [string[]]$told) {
    foreach ($n in $there | Where-Object { $_ -notin $told }) { $wrong.Add("$what '$n' is in no function of the map") }
    foreach ($n in $told | Where-Object { $_ -and $_ -notin $there } | Select-Object -Unique) { $wrong.Add("$what '$n' is on the map, and is not there") }
}
$source = Get-ChildItem "$root/src" -Filter *.cpp | ForEach-Object { Get-Content $_ -Raw }
Compare-Names 'command' @([regex]::Matches("$source", '(?m)^ui::Command (k_\w+) = ') | ForEach-Object { $_.Groups[1].Value }) @($functions | ForEach-Object { $_.comandi })
Compare-Names 'scene' @((Import-PowerShellDataFile "$root/tests/golden/scenes.psd1").Scenes.Name) @($functions | ForEach-Object { $_.schermate })
$rounds = [regex]::Match((Get-Content "$root/tests/e2e.ps1" -Raw), "ValidateSet\(([^)]*)\)").Groups[1].Value -split ',' | ForEach-Object { $_.Trim(" '") } | Where-Object { $_ } | ForEach-Object { "e2e $_" }
Compare-Names 'test' (@($rounds) + @('update') + @(Get-ChildItem "$root/tests" -Filter test_*.cpp | ForEach-Object BaseName)) @($functions | ForEach-Object { $_.prove })
$patterns = @($functions | ForEach-Object { $_.codice } | Where-Object { $_ })
foreach ($f in Get-ChildItem "$root/src" -Filter *.cpp | Where-Object Name -ne 'scene.cpp') {
    if (-not ($patterns | Where-Object { "src/$($f.Name)" -like $_ })) { $wrong.Add("source 'src/$($f.Name)' belongs to no function of the map") }
}
$version = [regex]::Match((Get-Content "$root/app.cmake" -Raw), '"(\d+\.\d+\.\d+)"').Groups[1].Value
$known = @($map.versioni | ForEach-Object { $_.numero })
if (($version -replace '\.\d+$') -notin ($known -replace '\.\d+$')) { $wrong.Add("version $version is not among those of the map") }
foreach ($f in $functions) {
    if ($f.stato -notin $states) { $wrong.Add("$($f.id): the state '$($f.stato)' is none of: $($states -join ', ')") }
    $done = $f.stato -in 'approvata', 'da-provare'
    if ($done -and ($f.da -notin $known)) { $wrong.Add("$($f.id): since which version?") }
    if ($done -and -not $f.filo) { $wrong.Add("$($f.id): it is done, and has no pictures") }
}
$functions.id | Group-Object | Where-Object Count -gt 1 | ForEach-Object { $wrong.Add("two functions are called '$($_.Name)'") }
if ($wrong.Count) { $wrong | ForEach-Object { "mappa: $_" }; "mappa: $($wrong.Count) thing(s) to put right in mappa/mappa.json"; exit 1 }
if ($Check) { "mappa: nothing is missing: $($map.parti.Count) parts, $($functions.Count) functions"; exit 0 }

# ---- the pictures ---------------------------------------------------------------------------------------------
$exe = "$root/build/$Config/orbit2.exe"
if (-not (Test-Path $exe)) { throw "mappa: build it first: ./celere.ps1 build $Config" }
$out = "$root/build/mappa"
$shots = "$out/scatti"
$cuts = "$out/ritagli"
foreach ($d in $shots, $cuts) { if (Test-Path $d) { Remove-Item -Recurse -Force $d }; $null = New-Item -ItemType Directory -Force $d }
$k = 2 # pixels for each logical one: sharp also when it is looked at from near

function Read-Boxes([string]$dump) { # name -> its places in the window, in the order in which they are declared
    $boxes = @{}
    foreach ($m in [regex]::Matches((Get-Content $dump -Raw), '(?m)^ *([a-z_]+) \[(-?\d+),(-?\d+) (\d+)x(\d+)\]')) {
        $name = $m.Groups[1].Value
        if (-not $boxes[$name]) { $boxes[$name] = [Collections.Generic.List[int[]]]::new() }
        $boxes[$name].Add([int[]]($m.Groups[2..5].Value))
    }
    $boxes
}
function Find-Box($boxes, [string]$which, [string]$who) { # "chat_header#1": the second one
    $name, $number = $which -split '#'
    $found = $boxes[$name]
    if (-not $found -or $found.Count -le [int]$number) { throw "mappa: $who`: there is no '$which' in that picture" }
    , $found[[int]$number]
}
# "@chat_header#0:40": 40 pixels from the left side of it, half way down; "@terminal#0:40:20": and 20 from its top; without numbers, its middle.
function Resolve-Actions([string]$actions, $boxes, [string]$who) {
    $mouse = $false
    $words = foreach ($w in [regex]::Matches($actions, "'[^']*'|\S+").Value -replace "'") {
        if ($w -match '^(\d+),(\d+),(\d+)$') { "$($Matches[1]),$([int]$Matches[2] * $k),$([int]$Matches[3] * $k)"; continue } # --hold-window: which one, and where
        if (-not $mouse) { $w; $mouse = $w -in '--click', '--right-click', '--drag', '--hold', '--mouse'; continue }
        $mouse = $false
        $all = foreach ($p in $w -split ',') {
            if ($p[0] -ne '@') { [int]$p * $k; continue }
            $which, $along, $down = $p.Substring(1) -split ':'
            $b = Find-Box $boxes $which $who
            $(if ($along) { $b[0] + [int]$along * $k } else { $b[0] + [int]($b[2] / 2) })
            $(if ($down) { $b[1] + [int]$down * $k } else { $b[1] + [int]($b[3] / 2) })
        }
        $all -join ','
    }
    , @($words | Where-Object { $_ }) # (an empty one would be a folder to open)
}
$wanted = [ordered]@{} # one picture for all those that need the same
function Add-Shot([string]$scene, [string]$size, [string]$actions) {
    $key = "$scene|$size|$actions"
    if (-not $wanted.Contains($key)) { $wanted[$key] = @{ Scene = $scene; Size = $size; Actions = $actions; File = '{0}/{1:d3}' -f $shots, $wanted.Count } }
    $wanted[$key]
}
$window = Add-Shot 'aspetta' '1560x880' "--key Ctrl+Shift+E --type 'Aggiungi un tema chiaro alla barra, con i colori presi da Windows.'" # all the parts of the program at once
foreach ($f in $functions) {
    foreach ($step in $f.filo) {
        $size = if ($step.misura) { $step.misura } else { '1200x700' }
        if ("$($step.azioni)" -match '@') { $null = Add-Shot $step.scena $size '' }
        $step.Shot = Add-Shot $step.scena $size "$($step.azioni)"
        $step.Who = $f.id
    }
}
function Invoke-Shots($list) {
    $failed = $list | ForEach-Object -ThrottleLimit 8 -Parallel {
        $w, $h = $_.Size -split 'x' | ForEach-Object { [int]$_ * $using:k }
        $arguments = @('--scene', $_.Scene, '--size', "${w}x$h", '--scale', "$using:k", '--frames', '10', '--screenshot', "$($_.File).png", '--dump-ui', "$($_.File).txt") + $_.Words
        & $using:exe @arguments 2>$null | Out-Null
        if ($LASTEXITCODE -or -not (Test-Path "$($_.File).png")) { "$($_.Scene) $($_.Actions)" }
    }
    if ($failed) { throw "mappa: no picture of: $($failed -join '; ')" }
}
$plain = @($wanted.Values | Where-Object { $_.Actions -notmatch '@' })
foreach ($s in $plain) { $s.Words = Resolve-Actions $s.Actions $null '' }
Invoke-Shots $plain
$rest = @($wanted.Values | Where-Object { $_.Actions -match '@' })
foreach ($s in $rest) { $s.Words = Resolve-Actions $s.Actions (Read-Boxes "$($wanted["$($s.Scene)|$($s.Size)|"].File).txt") "$($s.Scene) $($s.Actions)" }
if ($rest) { Invoke-Shots $rest }

Add-Type -AssemblyName System.Drawing
$opened = @{}
function Save-Cut($shot, [string[]]$names, $step, [string]$file, [string]$who) { # answers with its size, in logical pixels
    if (-not $opened[$shot.File]) { $opened[$shot.File] = @{ Image = [Drawing.Bitmap]::new("$($shot.File).png"); Boxes = Read-Boxes "$($shot.File).txt" } }
    $image = $opened[$shot.File].Image
    $x0 = $y0 = [int]::MaxValue; $x1 = $y1 = 0
    foreach ($n in $names) {
        $b = Find-Box $opened[$shot.File].Boxes $n $who
        $x0 = [Math]::Min($x0, $b[0]); $y0 = [Math]::Min($y0, $b[1]); $x1 = [Math]::Max($x1, $b[0] + $b[2]); $y1 = [Math]::Max($y1, $b[1] + $b[3])
    }
    if ($step.taglio) {
        $w = $x1 - $x0; $h = $y1 - $y0; $t = $step.taglio
        $x1 = $x0 + [int]($w * $t[2]); $y1 = $y0 + [int]($h * $t[3]); $x0 += [int]($w * $t[0]); $y0 += [int]($h * $t[1])
    }
    $m = [int]$step.margine * $k
    $x0 = [Math]::Max($x0 - $m, 0); $y0 = [Math]::Max($y0 - $m, 0); $x1 = [Math]::Min($x1 + $m, $image.Width); $y1 = [Math]::Min($y1 + $m, $image.Height)
    if ($x1 - $x0 -lt 8 -or $y1 - $y0 -lt 8) { throw "mappa: $who`: nothing is left of the picture" }
    $cut = $image.Clone([Drawing.Rectangle]::FromLTRB($x0, $y0, $x1, $y1), $image.PixelFormat)
    $cut.Save($file, [Drawing.Imaging.ImageFormat]::Png)
    $cut.Dispose()
    , @([int](($x1 - $x0) / $k), [int](($y1 - $y0) / $k))
}
foreach ($f in $functions) {
    $n = 0
    foreach ($step in $f.filo) {
        $name = "$($f.id)-$((++$n)).png"
        try { $size = Save-Cut $step.Shot @($step.ritaglio) $step "$cuts/$name" $f.id } catch { $wrong.Add("$_"); $size = 0, 0 } # (all of them are told at once)
        $step.file = "ritagli/$name"; $step.w = $size[0]; $step.h = $size[1]
        foreach ($gone in 'Shot', 'Who', 'scena', 'misura', 'azioni', 'ritaglio', 'taglio', 'margine') { $step.Remove($gone) }
    }
}
if ($wrong.Count) { foreach ($o in $opened.Values) { $o.Image.Dispose() }; $wrong; "mappa: $($wrong.Count) picture(s) to put right in mappa/mappa.json"; exit 1 }
# The keys of the commands, as they are written on a keyboard here.
$said = @{ Mod_Ctrl = 'Ctrl'; Mod_Shift = 'Maiusc'; Mod_Alt = 'Alt'; Enter = 'Invio'; Left = [string][char]0x2190; Up = [string][char]0x2191; Right = [string][char]0x2192; Down = [string][char]0x2193 }
$keys = @{}
foreach ($m in [regex]::Matches("$source", '(?m)^ui::Command (k_\w+) = \{.*?\{Key::(\w+)(?:, ([^}]*))?\}\}')) {
    $all = @('Mod_Ctrl', 'Mod_Shift', 'Mod_Alt' | Where-Object { $m.Groups[3].Value -match $_ }) + $m.Groups[2].Value
    $keys[$m.Groups[1].Value] = ($all | ForEach-Object { if ($said[$_]) { $said[$_] } else { $_ } }) -join '+'
}
foreach ($f in $functions) { if ($f.comandi) { $f.tasti = @($f.comandi | ForEach-Object { $keys[$_] } | Where-Object { $_ }) } }
# The whole window, and where in it each part is.
Copy-Item "$($window.File).png" "$out/finestra.png"
$boxes = Read-Boxes "$($window.File).txt"
$map.finestra = @{ w = 1560; h = 880 }
foreach ($p in $map.parti) {
    if (-not $p.zona) { continue }
    $all = @($p.zona | ForEach-Object { , (Find-Box $boxes $_ $p.id) })
    $x = ($all | ForEach-Object { $_[0] } | Measure-Object -Minimum).Minimum; $y = ($all | ForEach-Object { $_[1] } | Measure-Object -Minimum).Minimum
    $p.zona = @($x, $y, (($all | ForEach-Object { $_[0] + $_[2] } | Measure-Object -Maximum).Maximum - $x), (($all | ForEach-Object { $_[1] + $_[3] } | Measure-Object -Maximum).Maximum - $y) | ForEach-Object { $_ / $k })
}
foreach ($o in $opened.Values) { $o.Image.Dispose() }
# How it was, version after version: the pictures approved then.
foreach ($v in $map.versioni) {
    $scene = if ($v.schermata) { $v.schermata } else { 'aspetta' }
    $file = "$cuts/versione-$($v.numero).png"
    $git = Start-Process git -ArgumentList '-C', "`"$root`"", 'show', "$($v.commit):tests/golden/$scene.png" -RedirectStandardOutput $file -NoNewWindow -Wait -PassThru
    if ($git.ExitCode) { throw "mappa: version $($v.numero): there is no picture '$scene' in $($v.commit)" }
    $v.file = "ritagli/versione-$($v.numero).png"
    $v.quando = (git -C $root show -s --format=%cI $v.commit)
}
Remove-Item -Recurse -Force $shots

# ---- the page -------------------------------------------------------------------------------------------------
$map.versione = $version
$map.quando = Get-Date -Format 'yyyy-MM-ddTHH:mm:ss'
$stamp = [DateTime]::Now.Ticks
[IO.File]::WriteAllText("$out/mappa.js", "window.MAPPA = $(ConvertTo-Json $map -Depth 12 -Compress);`nwindow.MAPPA.segno = '$stamp';`n")
Copy-Item "$PSScriptRoot/pagina.html" "$out/index.html"
[IO.File]::WriteAllText("$out/versione.js", "window.mappaNuova && window.mappaNuova('$stamp');`n") # the last: an open page looks at this one
$count = @{}; $functions | ForEach-Object { $count[$_.stato]++ }
"mappa: $($functions.Count) functions, $($wanted.Count) pictures taken: $(($states | Where-Object { $count[$_] } | ForEach-Object { "$($count[$_]) $_" }) -join ', ')"
"mappa: $out\index.html" -replace '/', '\'
if ($Show) { Start-Process "$out/index.html" }
