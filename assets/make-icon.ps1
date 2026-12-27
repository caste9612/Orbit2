<#
.SYNOPSIS
    Draws the icon of Orbit 2 (dark tile, amber sign) and writes assets/orbit2.ico and assets/orbit2.png.

.DESCRIPTION
    The sign is the one chosen on board 37 of Celere (2, the satellite): a ring open in a corner, and
    a piece on its own there, which goes around it. On a tile of 256 the ring is 160 by 156 and 42
    thick, the piece 48, the gaps 13, everything cut at 15 degrees. At every size those measures are
    whole pixels, so that the horizontal edges stay sharp. The sign at the head of the window is the
    same one (orbit_sign, src/signs.cpp): who changes one changes the other.

    Run it again only when the sign changes; the .ico is checked in.

.EXAMPLE
    ./assets/make-icon.ps1
#>
param(
    [string]$Out = (Join-Path $PSScriptRoot 'orbit2.ico'),
    [int[]]$Sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$amber = [System.Drawing.ColorTranslator]::FromHtml('#E5A13A')
$ground = [System.Drawing.ColorTranslator]::FromHtml('#1F1F22') # the tone of the bars of a window, as Stilo's
$slant = [Math]::Tan(15 * [Math]::PI / 180)

function New-IconImage([int]$px) {
    $bmp = [System.Drawing.Bitmap]::new($px, $px, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
    $g.Clear([System.Drawing.Color]::Transparent)

    # Tile with barely rounded corners.
    $r = [Math]::Max(1, [Math]::Round($px / 16))
    $d = 2 * $r
    $tile = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $tile.AddArc(0, 0, $d, $d, 180, 90)
    $tile.AddArc($px - $d, 0, $d, $d, 270, 90)
    $tile.AddArc($px - $d, $px - $d, $d, $d, 0, 90)
    $tile.AddArc(0, $px - $d, $d, $d, 90, 90)
    $tile.CloseFigure()
    $brush = [System.Drawing.SolidBrush]::new($ground)
    $g.FillPath($brush, $tile)
    $brush.Dispose()

    $bar = [Math]::Max(2, [Math]::Floor($px * 42 / 256 + 0.5))
    $gap = [Math]::Max(1, [Math]::Floor($px * 13 / 256 + 0.5))
    $wide = [Math]::Floor($px * 160 / 256 + 0.5)
    $tall = [Math]::Floor($px * 156 / 256 + 0.5)
    $moon = $bar + [Math]::Floor($px * 6 / 256 + 0.5)
    $left = [Math]::Floor(($px - $wide - $tall * $slant) / 2 + 0.5)
    $top = [Math]::Floor(($px - $tall) / 2 + 0.5)
    $pieces = @(
        @(0, 0, ($wide - $moon - $gap), $bar),
        @(0, $bar, $bar, ($tall - 2 * $bar)),
        @(0, ($tall - $bar), $wide, $bar),
        @(($wide - $bar), ($moon + $gap), $bar, ($tall - $bar - $moon - $gap)),
        @(($wide - $moon), 0, $moon, $moon))

    $brush = [System.Drawing.SolidBrush]::new($amber)
    foreach ($piece in $pieces) {
        $x, $y, $w, $h = $piece
        $above = $left + $x + ($tall - $y) * $slant # the top edge leans to the right, as the strokes of Celere do
        $below = $left + $x + ($tall - $y - $h) * $slant
        $points = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new($above, $top + $y),
            [System.Drawing.PointF]::new($above + $w, $top + $y),
            [System.Drawing.PointF]::new($below + $w, $top + $y + $h),
            [System.Drawing.PointF]::new($below, $top + $y + $h))
        $g.FillPolygon($brush, $points)
    }
    $brush.Dispose()
    $g.Dispose()
    return $bmp
}

$dir = Split-Path -Parent $Out
if (-not (Test-Path $dir)) { New-Item -ItemType Directory -Force $dir | Out-Null }

$images = foreach ($px in $Sizes) {
    $bmp = New-IconImage $px
    $stream = [System.IO.MemoryStream]::new()
    $bmp.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    if ($px -eq 256) { $bmp.Save(([System.IO.Path]::ChangeExtension($Out, '.png')), [System.Drawing.Imaging.ImageFormat]::Png) }
    $bmp.Dispose()
    [pscustomobject]@{ Size = $px; Bytes = $stream.ToArray() }
}

# .ico: a directory followed by the images, each stored as a PNG.
$file = [System.IO.File]::Create($Out)
$w = [System.IO.BinaryWriter]::new($file)
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$images.Count)
$offset = 6 + 16 * $images.Count
foreach ($image in $images) {
    $w.Write([byte]($image.Size % 256)) # 0 means 256
    $w.Write([byte]($image.Size % 256))
    $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$image.Bytes.Length)
    $w.Write([uint32]$offset)
    $offset += $image.Bytes.Length
}
foreach ($image in $images) { $w.Write($image.Bytes) }
$w.Dispose()
$file.Dispose()

"{0}: {1} sizes, {2:N0} bytes" -f (Resolve-Path $Out), $images.Count, (Get-Item $Out).Length
