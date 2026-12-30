# Regenerate the checked-in Windows and macOS icons on Windows.
param([string]$OutputDirectory = (Join-Path $PSScriptRoot "../resources"))
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
[System.IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null

function New-LogoPng([int]$Size) {
    $bitmap = [System.Drawing.Bitmap]::new($Size, $Size)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.ScaleTransform($Size / 256.0, $Size / 256.0)
    $path = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $path.AddArc(8, 8, 108, 108, 180, 90)
    $path.AddArc(140, 8, 108, 108, 270, 90)
    $path.AddArc(140, 140, 108, 108, 0, 90)
    $path.AddArc(8, 140, 108, 108, 90, 90)
    $path.CloseFigure()
    $brush = [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml("#171c2e"))
    $graphics.FillPath($brush, $path)
    $brush.Dispose()
    $path.Dispose()
    function Draw-LogoFace([string]$Color, [int[]]$Coordinates) {
        $points = [System.Collections.Generic.List[System.Drawing.PointF]]::new()
        for ($i = 0; $i -lt $Coordinates.Length; $i += 2) {
            $points.Add([System.Drawing.PointF]::new($Coordinates[$i], $Coordinates[$i + 1]))
        }
        $faceBrush = [System.Drawing.SolidBrush]::new([System.Drawing.ColorTranslator]::FromHtml($Color))
        $graphics.FillPolygon($faceBrush, $points.ToArray())
        $faceBrush.Dispose()
    }
    Draw-LogoFace "#a99bff" @(128,42,204,84,128,126,52,84)
    Draw-LogoFace "#6955d9" @(52,84,128,126,128,211,52,168)
    Draw-LogoFace "#4334a6" @(204,84,128,126,128,211,204,168)
    Draw-LogoFace "#d5cdff" @(128,62,176,88,128,114,80,88)
    Draw-LogoFace "#8070ea" @(128,79,145,88,128,97,111,88)
    $stream = [System.IO.MemoryStream]::new()
    $bitmap.Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
    $bytes = $stream.ToArray()
    $stream.Dispose()
    $graphics.Dispose()
    $bitmap.Dispose()
    return ,$bytes
}
function Write-BigEndian32([System.IO.BinaryWriter]$Writer, [int]$Value) {
    $Writer.Write([byte](($Value -shr 24) -band 255))
    $Writer.Write([byte](($Value -shr 16) -band 255))
    $Writer.Write([byte](($Value -shr 8) -band 255))
    $Writer.Write([byte]($Value -band 255))
}
$pngs = @{}
foreach ($size in @(16, 32, 48, 64, 128, 256, 512, 1024)) { $pngs[$size] = New-LogoPng $size }
[System.IO.File]::WriteAllBytes((Join-Path $OutputDirectory "logo.png"), $pngs[256])
$sizes = @(16, 32, 48, 256)
$stream = [System.IO.MemoryStream]::new()
$writer = [System.IO.BinaryWriter]::new($stream)
$writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
foreach ($size in $sizes) {
    $dimension = if ($size -eq 256) { 0 } else { $size }
    $writer.Write([byte]$dimension); $writer.Write([byte]$dimension)
    $writer.Write([byte]0); $writer.Write([byte]0)
    $writer.Write([uint16]1); $writer.Write([uint16]32)
    $writer.Write([uint32]$pngs[$size].Length); $writer.Write([uint32]$offset)
    $offset += $pngs[$size].Length
}
foreach ($size in $sizes) { $writer.Write([byte[]]$pngs[$size]) }
[System.IO.File]::WriteAllBytes((Join-Path $OutputDirectory "ai-launcher.ico"), $stream.ToArray())
$writer.Dispose(); $stream.Dispose()

$types = @(@("icp4",16), @("icp5",32), @("icp6",64), @("ic07",128), @("ic08",256), @("ic09",512), @("ic10",1024))
$stream = [System.IO.MemoryStream]::new()
$writer = [System.IO.BinaryWriter]::new($stream)
$writer.Write([System.Text.Encoding]::ASCII.GetBytes("icns"))
Write-BigEndian32 $writer (8 + (($types | ForEach-Object { 8 + $pngs[[int]$_[1]].Length } | Measure-Object -Sum).Sum))
foreach ($entry in $types) {
    $bytes = $pngs[[int]$entry[1]]
    $writer.Write([System.Text.Encoding]::ASCII.GetBytes([string]$entry[0]))
    Write-BigEndian32 $writer (8 + $bytes.Length)
    $writer.Write([byte[]]$bytes)
}
[System.IO.File]::WriteAllBytes((Join-Path $OutputDirectory "ai-launcher.icns"), $stream.ToArray())
$writer.Dispose(); $stream.Dispose()
