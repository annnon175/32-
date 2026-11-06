$ErrorActionPreference = 'Stop'
$labRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
py -3 (Join-Path $labRoot 'scripts\build.py') --project '02_AHT20_Polling'
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
