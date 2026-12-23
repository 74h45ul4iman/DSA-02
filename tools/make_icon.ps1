# make_icon.ps1 - draws the program icon (gui/app.ico): an island in a blue sea under a golden sun, the
# "god's view" of the world the program simulates. Drawn here with System.Drawing (GDI+), no image files.
# Writes one .ico holding 16, 24, 32, 48, 64 and 256 px images (256 as PNG, the rest as 32-bit bitmaps).
# Complexity: O(pixels). Who uses it: run once by hand; gui/TheGodExperiment.rc embeds the result.
# Usage (repo root):  powershell -ExecutionPolicy Bypass -File tools\make_icon.ps1
param([string]$Out = 'gui\app.ico', [string]$Preview = '')
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function Draw-Icon([int]$n) {
    $b = New-Object Drawing.Bitmap $n, $n
    $g = [Drawing.Graphics]::FromImage($b)
    $g.SmoothingMode = 'AntiAlias'
    $g.Clear([Drawing.Color]::Transparent)
    $s = $n / 256.0
    function Get-IconRect([double]$x, [double]$y, [double]$w, [double]$h) { New-Object Drawing.RectangleF ([float]($x * $s)), ([float]($y * $s)), ([float]($w * $s)), ([float]($h * $s)) }

    # the sea: a round disc with a darker rim
    $sea = New-Object Drawing.Drawing2D.LinearGradientBrush (Get-IconRect 0 0 256 256), ([Drawing.Color]::FromArgb(255, 74, 144, 200)), ([Drawing.Color]::FromArgb(255, 31, 78, 121)), 90
    $g.FillEllipse($sea, (Get-IconRect 8 8 240 240))
    $rim = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(255, 20, 44, 70)), ([float](10 * $s))
    $g.DrawEllipse($rim, (Get-IconRect 8 8 240 240))

    # the sun above the island
    $gold = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 242, 192, 55))
    $g.FillEllipse($gold, (Get-IconRect 98 36 60 60))
    if ($n -ge 32) {
        $ray = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(255, 242, 192, 55)), ([float](9 * $s))
        $ray.StartCap = 'Round'; $ray.EndCap = 'Round'
        foreach ($a in -150, -120, -90, -60, -30) {
            $r = $a * [Math]::PI / 180
            $g.DrawLine($ray, [float]((128 + 42 * [Math]::Cos($r)) * $s), [float]((66 + 42 * [Math]::Sin($r)) * $s),
                              [float]((128 + 58 * [Math]::Cos($r)) * $s), [float]((66 + 58 * [Math]::Sin($r)) * $s))
        }
    }

    # the island: sand edge, then grass
    $sand = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 232, 196, 120))
    $grass = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 86, 160, 70))
    $g.FillEllipse($sand, (Get-IconRect 36 118 184 92))
    $g.FillEllipse($grass, (Get-IconRect 48 122 160 76))

    # a red-roofed house and a tree, so it reads as a village
    if ($n -ge 24) {
        $wall = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 245, 238, 222))
        $roof = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 196, 64, 52))
        $g.FillRectangle($wall, (Get-IconRect 84 142 40 32))
        $pts = [Drawing.PointF[]]@((New-Object Drawing.PointF ([float](76 * $s)), ([float](146 * $s))),
                                  (New-Object Drawing.PointF ([float](104 * $s)), ([float](118 * $s))),
                                  (New-Object Drawing.PointF ([float](132 * $s)), ([float](146 * $s))))
        $g.FillPolygon($roof, $pts)
        $trunk = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 110, 76, 44))
        $leaf = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(255, 40, 110, 52))
        $g.FillRectangle($trunk, (Get-IconRect 160 150 10 24))
        $g.FillEllipse($leaf, (Get-IconRect 144 122 42 42))
    }
    $g.Dispose()
    return $b
}

$sizes = 16, 24, 32, 48, 64, 256
$pngs = @()
foreach ($n in $sizes) {
    $bmp = Draw-Icon $n
    $ms = New-Object IO.MemoryStream
    if ($n -ge 256) { $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png) }
    else {                                   # small sizes as a classic 32-bit DIB: every Windows tool reads it
        $bw = New-Object IO.BinaryWriter $ms
        $bw.Write([UInt32]40); $bw.Write([Int32]$n); $bw.Write([Int32](2 * $n)); $bw.Write([UInt16]1); $bw.Write([UInt16]32)
        $bw.Write([UInt32]0); $bw.Write([UInt32]0); $bw.Write([Int32]0); $bw.Write([Int32]0); $bw.Write([UInt32]0); $bw.Write([UInt32]0)
        for ($y = $n - 1; $y -ge 0; $y--) {  # bottom-up rows, B G R A
            for ($x = 0; $x -lt $n; $x++) { $c = $bmp.GetPixel($x, $y); $bw.Write([byte]$c.B); $bw.Write([byte]$c.G); $bw.Write([byte]$c.R); $bw.Write([byte]$c.A) }
        }
        $maskRow = [int]([Math]::Ceiling($n / 32.0) * 4)
        $bw.Write((New-Object byte[] ($maskRow * $n)))   # AND mask: all zero, the alpha channel decides
        $bw.Flush()
    }
    if ($Preview -and $n -eq 256) { $bmp.Save($Preview, [Drawing.Imaging.ImageFormat]::Png) }
    $bmp.Dispose()
    $pngs += , $ms.ToArray()
}

# ICO file: 6-byte header, one 16-byte entry per image, then the PNG data.
$fs = [IO.File]::Create((Join-Path (Get-Location) $Out))
$w = New-Object IO.BinaryWriter $fs
$w.Write([UInt16]0); $w.Write([UInt16]1); $w.Write([UInt16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $n = $sizes[$i]
    $w.Write([byte]($(if ($n -ge 256) { 0 } else { $n }))); $w.Write([byte]($(if ($n -ge 256) { 0 } else { $n })))
    $w.Write([byte]0); $w.Write([byte]0); $w.Write([UInt16]1); $w.Write([UInt16]32)
    $w.Write([UInt32]$pngs[$i].Length); $w.Write([UInt32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($p in $pngs) { $w.Write($p) }
$w.Close()
Write-Output "wrote $Out ($($sizes -join ', ') px)"
