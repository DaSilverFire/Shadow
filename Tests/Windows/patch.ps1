# Makes a new .exe out of the one that is there and what is different: patch.ps1 <old> <patch.gz> <new>
param([string]$old, [string]$patch, [string]$new)
$ErrorActionPreference = 'Stop'
$o = [IO.File]::ReadAllBytes($old)
$r = New-Object IO.BinaryReader((New-Object IO.Compression.GZipStream([IO.File]::OpenRead($patch), [IO.Compression.CompressionMode]::Decompress)))
$w = [IO.File]::Create("$new.part")
$n = $r.ReadInt64()
for ($i = 0; $i -lt $n; $i++) {
    $from = $r.ReadInt64(); $len = [int]$r.ReadInt64()
    if ($from -ge 0) { $w.Write($o, [int]$from, $len) } else { $b = $r.ReadBytes($len); $w.Write($b, 0, $b.Length) }
}
$w.Close(); $r.Close()
Move-Item -Force "$new.part" $new
"$new " + (Get-Item $new).Length + " " + (Get-FileHash -Algorithm SHA256 $new).Hash
