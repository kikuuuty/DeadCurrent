param([string]$Build='build/Release',[string]$Output='evidence')
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory $Output -Force | Out-Null
foreach($f in Get-ChildItem "$Build/captures/*.bmp"){
    $img=[Drawing.Bitmap]::FromFile($f.FullName)
    try{$img.Save((Join-Path (Resolve-Path $Output) ($f.BaseName+'.png')),[Drawing.Imaging.ImageFormat]::Png)}
    finally{$img.Dispose()}
}
