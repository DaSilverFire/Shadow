# Everything about Shadow that can be tried without showing anything: no window opens and the
# mouse is left alone. quiet.ps1 <folder with the tools> <folder for the results>
param([string]$tools, [string]$out)
$ErrorActionPreference = 'Continue'
New-Item -ItemType Directory -Force $out, "$out\groups", "$out\scenes", "$out\pages" | Out-Null
$say = { param($t) $t | Tee-Object -Append "$out\summary.txt" }
function Launch($exe, $words, $log) {
    $words = @($words | ForEach-Object { if ($_ -match ' ') { '"' + $_ + '"' } else { $_ } })
    $arguments = @{}
    if ($words.Count -gt 0) { $arguments.ArgumentList = $words }
    $p = Start-Process -FilePath $exe @arguments -WorkingDirectory $tools -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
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
$failures = 0

# 1. The engine, every group, eight at a time
$env:TMPDIR = (Resolve-Path -LiteralPath $out).Path
$env:SHADOW_CAT = "$tools\Shadow.cat"
if (Test-Path "$tools\packed\windows\Shadow.cat") { $env:SHADOW_PACKED = "$tools\packed" }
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
if ($bad -gt 0 -or $groups.Count -eq 0) { $failures++ }
& $say ("engine: $total assertions, $bad groups failed, " + [int]((Get-Date) - $t).TotalSeconds + " s")

# 2. What the graphics chip makes of him
$p = Launch "$tools\Draw.exe" @("$tools\Shadow.cat", "$out\draw.png", "8", "200", "walk:0-1", "run:0-1", "sit:0-1", "meow:0-1") "$out\draw.txt"
Finish @($p) 60
if ($p.ExitCode -ne 0 -or !(Test-Path "$out\draw.png")) { $failures++; & $say "FAILED Draw" }
$p = Launch "$tools\Features.exe" @($out) "$out\features.txt"
Finish @($p) 120
Get-Content "$out\features.txt" | ForEach-Object { & $say ("feature: " + $_) }
if ($p.ExitCode -ne 0 -or !(Test-Path "$out\dreams.png") -or !(Test-Path "$out\Looks.png")) { $failures++; & $say "FAILED Features" }
$p = Launch "$tools\Creator.exe" @() "$out\creator.txt"
Finish @($p) 180
Get-Content "$out\creator.txt" | ForEach-Object { & $say ("creator: " + $_) }
if ($p.ExitCode -ne 0) { $failures++; & $say "FAILED Creator" }
$p = Launch "$tools\Mouths.exe" @("$out\mouths.png", "$out\poses.png") "$out\mouths.txt"
Finish @($p) 180
Get-Content "$out\mouths.txt" | Where-Object { $_ -match '^PASS ' } | ForEach-Object { & $say ("mouths: " + $_) }
if ($p.ExitCode -ne 0 -or !(Test-Path "$out\mouths.png") -or !(Test-Path "$out\poses.png")) { $failures++; & $say "FAILED Mouths" }
$p = Launch "$tools\Reactions.exe" @("$out\outfits.png", "$out\splashes.png") "$out\reactions.txt"
Finish @($p) 180
Get-Content "$out\reactions.txt" | ForEach-Object { & $say ("reactions: " + $_) }
if ($p.ExitCode -ne 0 -or !(Test-Path "$out\outfits.png") -or !(Test-Path "$out\splashes.png")) { $failures++; & $say "FAILED Reactions" }
if (Test-Path "$tools\Shadow.log") { Copy-Item "$tools\Shadow.log" "$out\draw.log" -Force }

# 3. to 6. side by side: the desktop with a pretend hand, the pages, and music
$pages = 'window:cats:Shadow:dark', 'window:play:Mochi:dark', 'window:settings:Mango:dark', 'panel:cats:Shadow:dark', 'window:cats:Mango:light',
    'window:settings:Shadow:light:text=0', 'panel:settings:Koda:dark:text=3', 'window:settings:Shadow:dark:sight=0:marked',
    'panel:settings:Bruno:light:sight=1:right', 'panel:settings:Shadow:dark:edges=0', 'window:settings:Biscuit:light:edges=1',
    'window:cats:Shadow:dark:create', 'window:cats:Sunny:light:made=River:design=merle:tail=2',
    'window:cats:Domino:light:made=Fig:design=tortie:details', 'window:cats:Koda:dark:create:design=shiba',
    'window:cats:Shadow:dark:memes:meme=gnarp', 'window:cats:Koda:light:made=Juno:design=shiba:memes:meme=geeble:own=1',
    'window:cats:Sunny:light:details:meme=snoop:regular=1',
    'window:cats:Shadow:dark:details:glint=2:tip=3', 'window:cats:Biscuit:dark:click=432,476:click=544,107:ctrl=65:write=Juno:click=480,239:click=626,160:click=783,210:click=693,278:click=495,409:click=664,30'
$scenes = 'follow click shake nap jump', 'meow typing roll pinch', 'game trouble hopeless cats drag'
$all = @(); $n = 0
foreach ($s in $scenes) { $n++; $all += Launch "$tools\Rehearse.exe" (@("$out\scenes") + $s.Split(' ')) "$out\scenes$n.txt" }
$all += Launch "$tools\Pages.exe" (@("$out\pages", "1") + $pages) "$out\pages.txt"
$all += Launch "$tools\Hum.exe" @("both") "$out\hum.txt"
Finish $all 150
for ($i = 1; $i -le $n; $i++) { Get-Content "$out\scenes$i.txt" | ForEach-Object { & $say ("scene: " + $_) } }
Get-Content "$out\pages.txt" | Where-Object { $_ -match 'pictures' } | ForEach-Object { & $say ("page: " + $_) }
Get-Content "$out\hum.txt" | ForEach-Object { & $say ("music: " + $_) }
& $say ("exit codes: " + (($all | ForEach-Object { $_.ExitCode }) -join ' '))
if (Test-Path "$tools\Shadow.log") { Copy-Item "$tools\Shadow.log" "$out\scenes.log" -Force }
if (@($all | Where-Object { $_.ExitCode -ne 0 }).Count -gt 0) { $failures++ }
if (-not (Select-String -Quiet -LiteralPath "$out\pages.txt" -SimpleMatch "Juno")) { $failures++; & $say "FAILED dog creation" }
& $say ("ended " + (Get-Date -Format s) + " failures " + $failures)
exit $failures
