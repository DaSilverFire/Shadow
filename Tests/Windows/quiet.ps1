# Everything about Shadow that can be tried without showing anything: no window opens and the
# mouse is left alone. quiet.ps1 <folder with the tools> <folder for the results>
param([string]$tools, [string]$out)
$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force $out, "$out\groups", "$out\scenes", "$out\pages" | Out-Null
$say = { param($t) $t | Tee-Object -Append "$out\summary.txt" }
function Launch($exe, $words, $log) {
    $words = @($words | ForEach-Object { if ($_ -match ' ') { '"' + $_ + '"' } else { $_ } })
    $p = Start-Process -FilePath $exe -ArgumentList $words -WorkingDirectory $tools -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $null = $p.Handle   # or its exit code is lost
    try { $p.PriorityClass = 'BelowNormal' } catch {}
    $p
}
function Finish($all, $seconds) {
    $end = (Get-Date).AddSeconds($seconds)
    foreach ($p in $all) {
        $left = [int][Math]::Max(1, ($end - (Get-Date)).TotalMilliseconds)
        if (-not $p.WaitForExit($left)) { $p.Kill(); "one had to be stopped" | Out-File -Append "$out\summary.txt" }
    }
}
& $say ("begun " + (Get-Date -Format s))
try { & $say ("Smart App Control: " + (Get-MpComputerStatus).SmartAppControlState) } catch { & $say "Smart App Control: can't be read" }

# 1. The engine, every group, eight at a time
$env:SHADOW_CAT = "$tools\Shadow.cat"
$groups = & "$tools\Behavior.exe" --list | ForEach-Object { $_.Trim() } | Where-Object { $_ }
& $say ("groups of engine tests: " + $groups.Count)
$t = Get-Date; $running = @(); $done = @{}
foreach ($g in $groups) {
    while (@($running | Where-Object { -not $_.HasExited }).Count -ge 8) { Start-Sleep -Milliseconds 100 }
    $p = Launch "$tools\Behavior.exe" $g "$out\groups\$g.txt"
    $done[$g] = $p; $running += $p
}
Finish $running 240
$total = 0; $bad = 0
foreach ($g in $groups) {
    $last = Get-Content "$out\groups\$g.txt" -ErrorAction SilentlyContinue | Select-Object -Last 1
    if ("$last" -match '^(\d+) assertions') { $total += [int64]$Matches[1] }
    if ($done[$g].ExitCode -ne 0) { $bad++; & $say ("FAILED $g, code " + $done[$g].ExitCode + ": $last") }
}
& $say ("engine: $total assertions, $bad groups failed, " + [int]((Get-Date) - $t).TotalSeconds + " s")

# 2. What the graphics chip makes of him
$p = Launch "$tools\Draw.exe" @("$tools\Shadow.cat", "$out\draw.png", "8", "200", "walk:0-1", "run:0-1", "sit:0-1", "meow:0-1") "$out\draw.txt"
Finish @($p) 60
if (Test-Path "$tools\Shadow.log") { Copy-Item "$tools\Shadow.log" "$out\draw.log" -Force }

# 3. to 6. side by side: the desktop with a pretend hand, the pages, and music
$pages = 'window:cats:Shadow:dark', 'window:play:Mochi:dark', 'window:settings:Mango:dark', 'panel:sprites:Shadow:dark', 'window:cats:Mango:light'
$scenes = 'follow click shake nap jump', 'meow typing roll pinch', 'game trouble hopeless cats drag'
$all = @(); $n = 0
foreach ($s in $scenes) { $n++; $all += Launch "$tools\Rehearse.exe" (@("$out\scenes") + $s.Split(' ')) "$out\scenes$n.txt" }
$all += Launch "$tools\Pages.exe" (@("$out\pages", "1") + $pages) "$out\pages.txt"
$all += Launch "$tools\Hum.exe" @("both") "$out\hum.txt"
Finish $all 90
for ($i = 1; $i -le $n; $i++) { Get-Content "$out\scenes$i.txt" | ForEach-Object { & $say ("scene: " + $_) } }
Get-Content "$out\pages.txt" | Where-Object { $_ -match 'pictures' } | ForEach-Object { & $say ("page: " + $_) }
Get-Content "$out\hum.txt" | ForEach-Object { & $say ("music: " + $_) }
& $say ("exit codes: " + (($all | ForEach-Object { $_.ExitCode }) -join ' '))
if (Test-Path "$tools\Shadow.log") { Copy-Item "$tools\Shadow.log" "$out\scenes.log" -Force }
& $say ("ended " + (Get-Date -Format s))
