# What signs a release on GitHub (.github/sign.ps1), tried here with a key that is made here and ends here: what it signs the program believes,
# and what has been changed on the way it does not sign. A few seconds, nothing is sent anywhere.
#
#     ./tests/sign.ps1
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$folder = Join-Path $root 'build\sign'
$sign = Join-Path $root '.github\sign.ps1'
. (Join-Path $root 'celere\scripts\signing.ps1')
$failed = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok      $what" } else { "FAILED  $what"; $script:failed++ } }
function Get-Refusal([hashtable]$how) { try { $null = & $sign @how; '' } catch { "$_" } }
if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
$null = New-Item -ItemType Directory -Force $folder
$key = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
$other = [Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
try {
    $public = Get-PublicKeyText $key
    $setup = Join-Path $folder 'orbit2-9.8.7-setup.exe'
    $unsigned = Join-Path $folder 'orbit2.update.unsigned'
    $signed = Join-Path $folder 'orbit2.update'
    [IO.File]::WriteAllBytes($setup, [byte[]](1..200))
    # The text as publish makes it, without its signature.
    $text = (New-PublishedText 'orbit2' '9.8.7' $setup "- Una novità`n- Un'altra" $key).Split("`n", 2)[1]
    $plain = [Text.UTF8Encoding]::new($false)
    [IO.File]::WriteAllText($unsigned, $text, $plain)
    $look = @{ Folder = $folder; Version = '9.8.7'; Public = $public }
    $seen = & $sign @look
    Check 'it says what it has seen' ($seen.Size -eq 200 -and $seen.Notes -match 'novità' -and $seen.Sum.Length -eq 64)
    Check 'and signs nothing' (-not (Test-Path $signed))
    $go = $look + @{ Sum = $seen.Sum; Sign = $true }
    $env:SIGNING_KEY = $key.ExportPkcs8PrivateKeyPem() + "`n"
    $null = & $sign @go
    $made = [IO.File]::ReadAllText($signed)
    Check 'what it signs is believed' (Test-PublishedText $made $public)
    Check 'and it is the same text' ($made.Split("`n", 2)[1] -ceq $text)
    Remove-Item $signed

    $env:SIGNING_KEY = $other.ExportPkcs8PrivateKeyPem()
    Check 'not with another key' ((Get-Refusal $go) -match 'not the one in app.cmake')
    $env:SIGNING_KEY = 'segreto-di-prova'
    $refused = Get-Refusal $go
    Check 'not with what is not a key, and it is not repeated' ($refused -match 'is not a key' -and $refused -notmatch 'segreto-di-prova')
    $env:SIGNING_KEY = ''
    Check 'not without a key' ((Get-Refusal $go) -match 'CELERE_SIGNING_KEY')
    $env:SIGNING_KEY = $key.ExportPkcs8PrivateKeyPem()
    Check 'not without a public key' ((Get-Refusal ($look + @{} | ForEach-Object { $_.Public = ''; $_ })) -match 'APP_UPDATE_KEY')
    $look.Public = $public
    Check 'not another version' ((Get-Refusal @{ Folder = $folder; Version = '9.8.6'; Public = $public }) -match 'not in the release')
    [IO.File]::WriteAllText($unsigned, $text.Replace('novità', 'sorpresa'), $plain)
    Check 'not what has changed since it was looked at' ((Get-Refusal $go) -match 'has changed')
    [IO.File]::WriteAllText($unsigned, $text, $plain)
    [IO.File]::WriteAllBytes($setup, [byte[]](2..201))
    Check 'not another installer' ((Get-Refusal $go) -match 'not the one it says')
    Check 'and of all these nothing is left' (-not (Test-Path $signed))
}
finally {
    $env:SIGNING_KEY = $null
    $key.Dispose()
    $other.Dispose()
    Remove-Item $folder -Recurse -Force
}
if ($failed) { 'failed'; exit 1 }
'all passed'
