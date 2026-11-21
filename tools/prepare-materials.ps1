# Optional offline asset preparation. Normal builds use the supplied, self-contained pack.
param([switch]$Compressor)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$dir = Join-Path $PSScriptRoot '../assets'
[IO.Directory]::CreateDirectory($dir) | Out-Null
$scratch = Join-Path ([IO.Path]::GetTempPath()) ('dead-current-' + [guid]::NewGuid())
[IO.Directory]::CreateDirectory($scratch) | Out-Null
$writer = New-Object IO.BinaryWriter([IO.File]::Create((Join-Path $scratch 'surface.dct')))
$sources = @()
try {
    $ids = if ($Compressor) { @('old_military_compressor') } else { @('concrete_floor_02','metal_plate_02') }
    $resolution = if ($Compressor) {1024} else {512}
    $writer.Write([Text.Encoding]::ASCII.GetBytes('DCT1'))
    $writer.Write([int]$resolution); $writer.Write([int]([math]::Log($resolution,2)+1)); $writer.Write([int]($ids.Count*3))
    foreach ($id in $ids) {
        $api = Invoke-RestMethod "https://api.polyhaven.com/files/$id" -Headers @{'User-Agent'='DeadCurrent offline material preparation'}
        $normal=if ($Compressor) {'nor_gl'} else {'nor_dx'}
        foreach ($map in 'Diffuse',$normal,'arm') {
            $entry = $api.$map.'1k'.jpg
            $file = Join-Path $scratch "$id-$map.jpg"
            Invoke-WebRequest -UseBasicParsing $entry.url -OutFile $file
            if ((Get-FileHash $file -Algorithm MD5).Hash -ne $entry.md5) { throw "Source checksum mismatch: $file" }
            $sources += [ordered]@{asset=$id; map=$map; license='CC0-1.0'; url=$entry.url; md5=$entry.md5}
            $src = [Drawing.Bitmap]::FromFile($file)
            try {
                for ($sz=$resolution; $sz -ge 1; $sz=[int]($sz/2)) {
                    $bmp = New-Object Drawing.Bitmap($sz,$sz,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
                    $g = [Drawing.Graphics]::FromImage($bmp)
                    $g.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                    $g.DrawImage($src,0,0,$sz,$sz); $g.Dispose()
                    $data = $bmp.LockBits([Drawing.Rectangle]::new(0,0,$sz,$sz),[Drawing.Imaging.ImageLockMode]::ReadOnly,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
                    $bytes = New-Object byte[] ($sz*$sz*4)
                    [Runtime.InteropServices.Marshal]::Copy($data.Scan0,$bytes,0,$bytes.Length)
                    $writer.Write($bytes); $bmp.UnlockBits($data); $bmp.Dispose()
                }
            } finally { $src.Dispose() }
        }
    }
    $writer.Close()
    if ($Compressor) {
        $model=$api.gltf.'1k'.gltf
        foreach($entry in $model,$model.include.'old_military_compressor.bin'){
            $file=Join-Path $scratch ($entry.url.Split('/')[-1]);Invoke-WebRequest -UseBasicParsing $entry.url -OutFile $file
            if ((Get-FileHash $file -Algorithm MD5).Hash -ne $entry.md5){throw 'Model checksum mismatch'}
            $sources += [ordered]@{asset=$id; license='CC0-1.0'; url=$entry.url; md5=$entry.md5}
        }
        python (Join-Path $PSScriptRoot 'pack-compressor.py') $scratch (Join-Path $dir 'compressor.mesh')
        if($LASTEXITCODE){throw 'Mesh conversion failed'}
        Copy-Item (Join-Path $scratch 'surface.dct') (Join-Path $dir 'compressor.dct') -Force
        $sources | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $dir 'compressor-sources.json')
    }else{
        Copy-Item (Join-Path $scratch 'surface.dct') $dir -Force
        $sources | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $dir 'sources.json')
    }
} finally {
    $writer.Dispose()
    Remove-Item $scratch -Recurse -Force
}
