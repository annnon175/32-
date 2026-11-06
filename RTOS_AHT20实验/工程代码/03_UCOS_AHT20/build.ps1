$ErrorActionPreference = 'Stop'
$labRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
py -3 (Join-Path $labRoot 'scripts\build.py') --project '03_UCOS_AHT20'
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
