# Local test server for the ET: Legacy web build (no install needed).
# Serves this folder on http://localhost:8080/ and opens the browser.
param([int]$Port = 8080)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

# Use the game files from the installed ET: Legacy if they aren't here yet.
$etmain = Join-Path $root 'etmain'
if (-not (Test-Path (Join-Path $etmain 'pak0.pk3'))) {
    $installed = @("${env:ProgramFiles(x86)}\ETLegacy\etmain", "$env:ProgramFiles\ETLegacy\etmain") | Where-Object { Test-Path (Join-Path $_ 'pak0.pk3') } | Select-Object -First 1
    if (-not $installed) { Write-Host 'pak0.pk3 not found. Copy pak0.pk3, pak1.pk3 and pak2.pk3 into the etmain folder here.'; Read-Host 'Press Enter to exit'; exit 1 }
    New-Item -ItemType Directory -Force $etmain | Out-Null
    Copy-Item (Join-Path $installed 'pak*.pk3') $etmain
}

$types = @{ '.html'='text/html; charset=utf-8'; '.js'='text/javascript'; '.wasm'='application/wasm'; '.json'='application/json'; '.png'='image/png' }
$listener = New-Object System.Net.HttpListener
$listener.Prefixes.Add("http://localhost:$Port/")
$listener.Start()
Write-Host "ET: Legacy web build running at http://localhost:$Port/  (close this window to stop)"
Start-Process "http://localhost:$Port/"

while ($listener.IsListening) {
    $ctx = $listener.GetContext()
    $res = $ctx.Response
    try {
        $rel = [Uri]::UnescapeDataString($ctx.Request.Url.AbsolutePath.TrimStart('/'))
        if ($rel -eq '') { $rel = 'index.html' }
        $path = [IO.Path]::GetFullPath((Join-Path $root $rel))
        if (-not $path.StartsWith($root) -or -not (Test-Path $path -PathType Leaf)) {
            $res.StatusCode = 404
        } else {
            $ext = [IO.Path]::GetExtension($path).ToLower()
            $res.ContentType = if ($types.ContainsKey($ext)) { $types[$ext] } else { 'application/octet-stream' }
            $res.AddHeader('Cache-Control', 'no-cache')
            $fs = [IO.File]::OpenRead($path)
            $res.ContentLength64 = $fs.Length
            $fs.CopyTo($res.OutputStream)
            $fs.Close()
        }
    } catch { } finally { try { $res.Close() } catch { } }
}
