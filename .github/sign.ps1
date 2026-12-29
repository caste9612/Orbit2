# Signs what says which version of Orbit has been published (orbit2.update: celere/app/updates_file.h reads it), after looking at it.
#
#     ./.github/sign.ps1 -Folder files -Version 0.34.0 -Public <APP_UPDATE_KEY>               looks, and says what it has seen
#     ./.github/sign.ps1 -Folder files -Version 0.34.0 -Public <...> -Sum <that> -Sign        signs, with the key in SIGNING_KEY
#
# In the folder there are the installer and orbit2.update.unsigned, both made by ./celere.ps1 publish -Unsigned on the machine it was built
# on. It runs on GitHub (workflows/release.yml), where the framework is not: it needs nothing of it. tests/sign.ps1 tries it.
param(
    [Parameter(Mandatory)][string]$Folder,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][AllowEmptyString()][string]$Public, # x and y, 128 hexadecimal digits
    [string]$Sum,                                              # the checksum of the text that was looked at: what is signed is that, and nothing put there since
    [switch]$Sign
)
$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "sign: $Version is not a version" }
if ($Public -notmatch '^[0-9a-f]{128}$') { throw 'sign: there is no public key in app.cmake (APP_UPDATE_KEY)' }
$setup = Join-Path $Folder "orbit2-$Version-setup.exe"
$unsigned = Join-Path $Folder 'orbit2.update.unsigned'
foreach ($file in $setup, $unsigned) { if (-not (Test-Path -LiteralPath $file)) { throw "sign: $(Split-Path $file -Leaf) is not in the release" } }
$bytes = [IO.File]::ReadAllBytes($unsigned)
if ($bytes.Length -lt 2 -or $bytes.Length -gt 250KB -or $bytes[0] -ne 0x7B -or $bytes[-1] -ne 0x0A) { throw 'sign: that is not what publish -Unsigned writes' }
$said = [Text.Encoding]::UTF8.GetString($bytes) | ConvertFrom-Json
$seen = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes)).ToLowerInvariant()
$wrong = @(
    if ($said.name -cne 'orbit2') { "it is of $($said.name)" }
    if ($said.version -cne $Version) { "it is of version $($said.version)" }
    if ($said.file -cne (Split-Path $setup -Leaf)) { "its installer is $($said.file)" }
    if ($said.size -ne (Get-Item -LiteralPath $setup).Length) { 'the installer is not as large as it says' }
    if ($said.sha256 -cne (Get-FileHash -LiteralPath $setup -Algorithm SHA256).Hash.ToLowerInvariant()) { 'the installer is not the one it says' }
    if (-not "$($said.notes)".Trim()) { 'it does not say what is new' }
    if ($Sign -and $Sum -cne $seen) { 'it has changed since it was looked at' }
)
if ($wrong) { throw "sign: $($wrong -join '; ')" }
if (-not $Sign) {
    return [pscustomobject]@{ Sum = $seen; Size = $said.size; Sha256 = $said.sha256; Notes = $said.notes }
}
if (-not $env:SIGNING_KEY) { throw 'sign: the secret CELERE_SIGNING_KEY is not in the environment "release"' }
$key = [Security.Cryptography.ECDsa]::Create()
try {
    try { $key.ImportFromPem($env:SIGNING_KEY.Trim()) } catch { throw 'sign: the secret CELERE_SIGNING_KEY is not a key' } # (and nothing of it is said)
    $point = $key.ExportParameters($false).Q
    if ([Convert]::ToHexString([byte[]]($point.X + $point.Y)).ToLowerInvariant() -cne $Public) { throw 'sign: that key is not the one in app.cmake: the installed programs would refuse this version' }
    $signature = $key.SignData($bytes, [Security.Cryptography.HashAlgorithmName]::SHA256) # r and s, 64 bytes
}
finally { $key.Dispose() }
# As the program will ask itself: with nothing but the public part that is in app.cmake.
$known = [Security.Cryptography.ECParameters]::new()
$known.Curve = [Security.Cryptography.ECCurve+NamedCurves]::nistP256
$xy = [Convert]::FromHexString($Public)
$known.Q = [Security.Cryptography.ECPoint]@{ X = $xy[0..31]; Y = $xy[32..63] }
$believes = [Security.Cryptography.ECDsa]::Create($known)
try { if (-not $believes.VerifyData($bytes, $signature, [Security.Cryptography.HashAlgorithmName]::SHA256)) { throw 'sign: the signature is not good' } }
finally { $believes.Dispose() }
$head = [Text.Encoding]::ASCII.GetBytes("celere-update $([Convert]::ToHexString($signature).ToLowerInvariant())`n")
[IO.File]::WriteAllBytes((Join-Path $Folder 'orbit2.update'), [byte[]]($head + $bytes))
"sign: orbit2 $Version is signed"
