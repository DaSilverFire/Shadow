# Starts Trial.exe with the Shadow.exe of the user's own folder, waits for it, and prints what it wrote.
#   trial.ps1 <tools> <folder for the results> <Shadow.exe> <words for Trial.exe, in one string>
param([string]$tools, [string]$out, [string]$shadow, [string]$words = '')
New-Item -ItemType Directory -Force $out | Out-Null
$list = @($shadow, $out) + @($words.Split(' ') | Where-Object { $_ })
& "$tools\Trial.exe" @list | Out-Null
"exit code: $LASTEXITCODE"
Get-Content -Encoding UTF8 "$out\trial.txt"
$log = Join-Path (Split-Path $shadow) 'Shadow.log'
if (Test-Path $log) { Move-Item -Force $log "$out\Shadow.log" }
"processes left: " + @(Get-Process -Name Shadow, Trial -ErrorAction SilentlyContinue).Count
"settings left: " + (Test-Path 'HKCU:\Software\ShadowCat')
