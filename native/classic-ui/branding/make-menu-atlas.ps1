# Pack the original 50 fps RCL animation for a single menu texture upload.
param([Parameter(Mandatory=$true)][string]$Gif)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$path = (Resolve-Path -LiteralPath $Gif).Path
if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne
    '87E1B8BE06F34D204855C93C7590DA9FC9CAB427C1180AEF214DB7939BE29E38') {
    throw 'Expected the original 512px RCL icon.gif. The frame schedule is specific to this file.'
}

$source = [Drawing.Image]::FromFile($path)
try {
    $atlas = [Drawing.Bitmap]::new(1024, 1024, [Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $graphics = [Drawing.Graphics]::FromImage($atlas)
    try {
        $graphics.Clear([Drawing.Color]::Black)
        $graphics.InterpolationMode = 'HighQualityBicubic'
        $graphics.PixelOffsetMode = 'HighQuality'
        # The opening holds for 6.4 s. Cell zero also covers the first
        # sample of the moving half. Remaining cells advance at 10 fps.
        for ($cell = 0; $cell -lt 64; $cell++) {
            $index = if ($cell -eq 0) { 0 } else { 320 + 5 * $cell }
            $null = $source.SelectActiveFrame([Drawing.Imaging.FrameDimension]::Time, $index)
            $frame = [Drawing.Bitmap]::new($source)
            try {
                $x = 128 * ($cell % 8)
                $y = 128 * ($cell -shr 3)
                $graphics.DrawImage($frame, $x, $y, 128, 128)
            } finally {
                $frame.Dispose()
            }
        }
        $atlas.Save((Join-Path $PSScriptRoot 'rcl-menu.png'), [Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $graphics.Dispose()
        $atlas.Dispose()
    }
} finally {
    $source.Dispose()
}
