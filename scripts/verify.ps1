# Run with PowerShell 7 from a Visual Studio 2022 installation.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Push-Location "$PSScriptRoot/.."
try {
    cmake -S . -B build -G 'Visual Studio 17 2022' -A x64 -DBUILD_TESTING=ON
    if ($LASTEXITCODE) { throw 'Configure failed' }
    cmake --build build --config Release
    if ($LASTEXITCODE) { throw 'Build failed' }
    ctest --test-dir build -C Release -V --no-tests=error --timeout 90
    if ($LASTEXITCODE) { throw 'Regression failed' }
    $v = (Get-Content VERSION -Raw).Trim()
    $exe = Get-Item build/Release/MouseSide.exe
    if ($exe.VersionInfo.FileVersion -ne "$v.0" -or $exe.VersionInfo.ProductVersion -ne "$v.0") { throw 'Version mismatch' }
    $out = 'out/package'
    New-Item -ItemType Directory -Force $out | Out-Null
    $zip = "$out/MouseSide-v$v-windows-x64.zip"
    Copy-Item $exe.FullName "$out/MouseSide.exe" -Force
    Compress-Archive -Path $exe.FullName,LICENSE,README.md,CHANGELOG.md -DestinationPath $zip -Force
    $check = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid())
    try {
        Expand-Archive $zip $check
        if ((Get-FileHash "$check/MouseSide.exe").Hash -ne (Get-FileHash $exe.FullName).Hash) { throw 'Archive mismatch' }
    } finally { if (Test-Path $check) { Remove-Item $check -Recurse -Force } }
    Get-FileHash -Path "$out/MouseSide.exe",$zip | ForEach-Object {
        '{0}  {1}' -f $_.Hash.ToLowerInvariant(),(Split-Path $_.Path -Leaf)
    } | Set-Content "$out/SHA256SUMS.txt" -Encoding ascii
} finally { Pop-Location }
