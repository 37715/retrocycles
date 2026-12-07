# Rebuild the Windows icon resources from the supplied 512px RCL animation.
param([Parameter(Mandatory=$true)][string]$Gif)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$icons=$PSScriptRoot
if (-not ('TaskbarIcon' -as [type])) {
  $drawing=[Drawing.Bitmap].Assembly
  $refs=@($drawing.Location)
  if ($PSVersionTable.PSEdition -eq 'Core') {
    $refs+=$drawing.GetReferencedAssemblies().Name | Where-Object { $_ -match '^(System.Private.Windows.|System.Drawing.|System.ComponentModel.Primitives)' }
  }
  Add-Type -Path (Join-Path $icons 'TaskbarIcon.cs') -ReferencedAssemblies $refs
}
$source=[Drawing.Image]::FromFile((Resolve-Path -LiteralPath $Gif).Path)
$time=[Drawing.Imaging.FrameDimension]::Time
$delays=$source.GetPropertyItem(20736).Value
$count=$source.GetFrameCount($time)
if($source.Width -ne 512 -or $source.Height -ne 512 -or $count -ne 640) {throw 'Expected the 512px, 640-frame RCL GIF'}
for($i=0;$i -lt $count;$i++) {
  if([BitConverter]::ToUInt32($delays,4*$i) -ne 2){throw 'Expected a 50 fps source'}
}

# The outer disc is the Windows icon mask. Keep the black inside the crest.
function Get-Disc([int]$index) {
  $null=$source.SelectActiveFrame($time,$index)
  $bitmap=[Drawing.Bitmap]::new(512,512,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $ctx=[Drawing.Graphics]::FromImage($bitmap)
  $ctx.SmoothingMode='AntiAlias'
  $current=[Drawing.Bitmap]::new($source)
  $brush=[Drawing.TextureBrush]::new($current)
  $ctx.FillEllipse($brush,11,11,490,490)
  $brush.Dispose()
  $current.Dispose()
  $ctx.Dispose()
  return $bitmap
}

$opening=Get-Disc 0
$opening.Save((Join-Path $icons 'retrocycles.png'),[Drawing.Imaging.ImageFormat]::Png)
$opening.Dispose()
$master=[System.Drawing.Bitmap]::new((Join-Path $icons 'retrocycles.png'))
if ($master.Width -ne $master.Height) { throw 'Expected square artwork' }
$taskbar=[TaskbarIcon]::Render(0)
$frames=@(16,20,24,28,32,40,48,56,64,80,96,128,256)
$stream=[IO.MemoryStream]::new()
$writer=[IO.BinaryWriter]::new($stream)
$writer.Write([UInt16]0)
$writer.Write([UInt16]1)
$writer.Write([UInt16]$frames.Count)
$offset=6+16*$frames.Count
$payload=[IO.MemoryStream]::new()
$wrap=[Drawing.Imaging.ImageAttributes]::new()
$wrap.SetWrapMode([Drawing.Drawing2D.WrapMode]::TileFlipXY)
foreach($size in $frames) {
  $bitmap=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $graphics=[Drawing.Graphics]::FromImage($bitmap)
  $graphics.CompositingMode='SourceCopy'
  $graphics.InterpolationMode='HighQualityBicubic'
  $graphics.PixelOffsetMode='HighQuality'
  $art=if ($size -le 64) {$taskbar} else {$master}
  $graphics.DrawImage($art,[Drawing.Rectangle]::new(0,0,$size,$size),0,0,$art.Width,$art.Height,[Drawing.GraphicsUnit]::Pixel,$wrap)
  $graphics.Dispose()
  $frame=[IO.MemoryStream]::new()
  $bitmap.Save($frame,[Drawing.Imaging.ImageFormat]::Png)
  $writer.Write([byte]($size%256))
  $writer.Write([byte]($size%256))
  $writer.Write([UInt16]0)
  $writer.Write([UInt16]1)
  $writer.Write([UInt16]32)
  $writer.Write([int]$frame.Length)
  $writer.Write([int]$offset)
  $frame.WriteTo($payload)
  $offset+=$frame.Length
  $frame.Dispose()
  $bitmap.Dispose()
}
$payload.WriteTo($stream)
[IO.File]::WriteAllBytes((Join-Path $icons 'retrocycles.ico'),$stream.ToArray())
$writer.Dispose()
$stream.Dispose()
$payload.Dispose()
$master.Dispose()
$taskbar.Dispose()
$wrap.Dispose()

# The first 6.4 seconds hold the opening image. The moving half samples
# one frame per 100 ms. Store DWORD-aligned PNGs for CreateIconFromResourceEx.
$animation=[IO.MemoryStream]::new()
$writer=[IO.BinaryWriter]::new($animation)
$writer.Write([uint32]6400)
$writer.Write([uint32]100)
for($index=320;$index -lt $count;$index+=5) {
  $disc=[TaskbarIcon]::Render($index)
  $small=[Drawing.Bitmap]::new(64,64,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $ctx=[Drawing.Graphics]::FromImage($small)
  $ctx.InterpolationMode='HighQualityBicubic'
  $ctx.PixelOffsetMode='HighQuality'
  $ctx.DrawImage($disc,0,0,64,64)
  $ctx.Dispose()
  $disc.Dispose()
  $frame=[IO.MemoryStream]::new()
  $small.Save($frame,[Drawing.Imaging.ImageFormat]::Png)
  $writer.Write([uint32]$frame.Length)
  $frame.WriteTo($animation)
  while($animation.Position%4){$writer.Write([byte]0)}
  $small.Dispose()
  $frame.Dispose()
}
[IO.File]::WriteAllBytes((Join-Path $icons 'rcl-animation.bin'),$animation.ToArray())
$source.Dispose()
$writer.Dispose()
$animation.Dispose()
