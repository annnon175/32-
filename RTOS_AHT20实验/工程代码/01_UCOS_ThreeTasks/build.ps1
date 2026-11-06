$ErrorActionPreference = 'Stop'
$labRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
py -3 (Join-Path $labRoot 'scripts\build.py') --project '01_UCOS_ThreeTasks'
if ($LASTEXITCODE -ne 0) { throw "Build failed" }
