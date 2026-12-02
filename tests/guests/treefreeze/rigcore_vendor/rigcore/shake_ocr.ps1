# OCR adapter from the relrig shakedown screen_ocr.ps1.
param([Parameter(Mandatory=$true)][string]$Image)
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = New-Object Text.UTF8Encoding($false)
Add-Type -AssemblyName System.Runtime.WindowsRuntime
Add-Type -AssemblyName System.Drawing
[void][Windows.Storage.Streams.InMemoryRandomAccessStream, Windows.Storage.Streams, ContentType=WindowsRuntime]
[void][Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics.Imaging, ContentType=WindowsRuntime]
[void][Windows.Graphics.Imaging.SoftwareBitmap, Windows.Graphics.Imaging, ContentType=WindowsRuntime]
[void][Windows.Media.Ocr.OcrEngine, Windows.Media.Ocr, ContentType=WindowsRuntime]
[void][Windows.Globalization.Language, Windows.Globalization, ContentType=WindowsRuntime]
$asTask = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.IsGenericMethodDefinition -and $_.GetParameters().Count -eq 1 -and
    $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
} | Select-Object -First 1
function Await($Operation, [Type]$Type) {
    $task = $asTask.MakeGenericMethod($Type).Invoke($null, @($Operation))
    $task.GetAwaiter().GetResult()
}
# Upscale the guest's VGA text and 9x UI before passing it to Windows OCR.
$src = [Drawing.Bitmap]::new($Image)
try {
    $big = [Drawing.Bitmap]::new($src.Width * 2, $src.Height * 2)
    try {
        $g = [Drawing.Graphics]::FromImage($big)
        try {
            $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
            $g.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::Half
            $g.DrawImage($src, 0, 0, $big.Width, $big.Height)
        } finally { $g.Dispose() }
        $bytes = [IO.MemoryStream]::new()
        try {
            $big.Save($bytes, [Drawing.Imaging.ImageFormat]::Png)
            $bytes.Position = 0
            $stream = [System.IO.WindowsRuntimeStreamExtensions]::AsRandomAccessStream($bytes)
            $decoder = Await ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
            $bitmap = Await ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
            $engine = $null
            foreach ($tag in 'en-US','en-GB') {
                $language = [Windows.Globalization.Language]::new($tag)
                if ([Windows.Media.Ocr.OcrEngine]::IsLanguageSupported($language)) {
                    $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($language)
                    if ($engine) { break }
                }
            }
            if (!$engine) { throw 'Windows OCR needs an en-US or en-GB recognizer' }
            $result = Await ($engine.RecognizeAsync($bitmap)) ([Windows.Media.Ocr.OcrResult, Windows.Media.Ocr, ContentType=WindowsRuntime])
            $rows = @(foreach ($line in $result.Lines) {
                @{ text = $line.Text; angle = $result.TextAngle; words = @(foreach ($word in $line.Words) {
                    $r = $word.BoundingRect
                    @{ text = $word.Text; rect = @(($r.X / 2), ($r.Y / 2), ($r.Width / 2), ($r.Height / 2)) }
                }) }
            })
            ConvertTo-Json -InputObject $rows -Depth 6 -Compress
        } finally { $bytes.Dispose() }
    } finally { $big.Dispose() }
} finally { $src.Dispose() }
