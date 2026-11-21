$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$out = Join-Path $root 'dist'
$stage = Join-Path $out 'DeadCurrent-win64'
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item (Join-Path $root 'build/Release/DeadCurrent.exe') $stage -Force
foreach ($folder in 'data','docs','evidence','assets') {
    New-Item -ItemType Directory -Force (Join-Path $stage $folder) | Out-Null
}
Copy-Item (Join-Path $root 'build/Release/data/*') (Join-Path $stage 'data') -Force
Copy-Item (Join-Path $root 'docs/*') (Join-Path $stage 'docs') -Force
Copy-Item (Join-Path $root 'evidence/*') (Join-Path $stage 'evidence') -Recurse -Force
Copy-Item (Join-Path $root 'assets/LICENSES.md') (Join-Path $stage 'assets') -Force
Copy-Item (Join-Path $root 'assets/*sources.json') (Join-Path $stage 'assets') -Force
Copy-Item (Join-Path $root 'README.md') $stage -Force
Compress-Archive -Path "$stage/*" -DestinationPath (Join-Path $out 'DeadCurrent-win64.zip') -Force
$files = 'src','shaders','tests','assets','tools','docs','evidence','CMakeLists.txt','README.md','.clang-format' |
    ForEach-Object { Join-Path $root $_ }
Compress-Archive -Path $files -DestinationPath (Join-Path $out 'DeadCurrent-source.zip') -Force
Get-ChildItem "$out/*.zip" | Get-FileHash -Algorithm SHA256 | Select-Object Hash,@{n='File';e={Split-Path -Leaf $_.Path}} |
    Format-Table -AutoSize | Out-String | Set-Content (Join-Path $out 'SHA256.txt')
