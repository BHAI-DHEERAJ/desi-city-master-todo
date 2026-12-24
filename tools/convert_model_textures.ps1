# Convert extracted GLB color images to padded, vertically flipped GLES PPMs.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Join-Path (Split-Path $PSScriptRoot -Parent) 'models/imported'
Get-ChildItem -LiteralPath $root -Directory | ForEach-Object {
    $folder = $_.FullName
    $image = Get-ChildItem -LiteralPath $folder -File | Where-Object { $_.Name -in @('color.png','color.jpg') } | Select-Object -First 1
    if (-not $image) { return }
    $original = [System.Drawing.Image]::FromFile($image.FullName)
    try {
        $scale = [Math]::Min(1.0, [Math]::Min(1022.0 / $original.Width, 1022.0 / $original.Height))
        $w = [Math]::Max(1, [int][Math]::Round($original.Width * $scale))
        $h = [Math]::Max(1, [int][Math]::Round($original.Height * $scale))
        $bitmap = [System.Drawing.Bitmap]::new(($w+2), ($h+2), [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
            try { $graphics.Clear([System.Drawing.Color]::White); $graphics.DrawImage($original, 1, 1, $w, $h) }
            finally { $graphics.Dispose() }
            $bitmap.RotateFlip([System.Drawing.RotateFlipType]::RotateNoneFlipY)
            $rect = [System.Drawing.Rectangle]::new(0,0,($w+2),($h+2))
            $bits = $bitmap.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
            try {
                $stride = $bits.Stride
                $row = [byte[]]::new(($w+2)*3)
                $stream = [System.IO.File]::Create((Join-Path $folder 'color.ppm'))
                try {
                    $header = [System.Text.Encoding]::ASCII.GetBytes("P6`n$($w+2) $($h+2)`n255`n")
                    $stream.Write($header,0,$header.Length)
                    for ($y=0; $y -lt $h+2; $y++) {
                        [System.Runtime.InteropServices.Marshal]::Copy([IntPtr]::Add($bits.Scan0, $y*$stride),$row,0,$row.Length)
                        for ($x=0; $x -lt $row.Length; $x+=3) { $tmp=$row[$x]; $row[$x]=$row[$x+2]; $row[$x+2]=$tmp }
                        $stream.Write($row,0,$row.Length)
                    }
                } finally { $stream.Dispose() }
            } finally { $bitmap.UnlockBits($bits) }
            "[$($w+2),$($h+2)]" | Set-Content -LiteralPath (Join-Path $folder 'texture_size.json') -Encoding utf8
        } finally { $bitmap.Dispose() }
    } finally { $original.Dispose() }
    Write-Output "Converted $($image.Directory.Name)"
}
