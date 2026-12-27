# The framework's commands, for this application:
#
#     ./celere.ps1 build release -Test     ./celere.ps1 check     ./celere.ps1 preview
#
# Without a command it lists them. The framework is where the next line says (a path from this
# folder; one that names a disk stands by itself).
$celere = [IO.Path]::Combine($PSScriptRoot, 'celere')
$before = $env:CELERE_PROJECT, $env:CELERE_APP
$code = 1
try {
    $env:CELERE_PROJECT = $PSScriptRoot
    & (Join-Path $celere 'scripts\app.ps1') @args
    $code = $LASTEXITCODE
}
finally { $env:CELERE_PROJECT, $env:CELERE_APP = $before } # the shell that called is left as it was
exit $code