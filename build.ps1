# Usage: .\build.ps1   (version comes from the VERSION file)
param([string]$Version)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Set-Location $PSScriptRoot
if (-not $Version) { $Version = (Get-Content VERSION -Raw).Trim() }
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "VERSION must look like 1.2.0" }
python -c "from PIL import Image; Image.open('packaging/logo.png').save('packaging/app.ico', sizes=[(n,n) for n in (16,32,48,256)])"
$sign = $env:SIGN_THUMBPRINT -or $env:SIGN_PFX

Remove-Item dist, out -Recurse -Force -ErrorAction Ignore
New-Item -ItemType Directory dist, out | Out-Null
cmake -S . -B build -A x64
cmake --build build --config Release
Copy-Item build\Release\HikViewer.exe dist\
windeployqt --release --no-translations --no-compiler-runtime dist\HikViewer.exe
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
Copy-Item "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT\*.dll" dist\ -Force

if ($sign) {
    Get-ChildItem dist -Recurse -Include *.exe, *.dll |
        Where-Object { (Get-AuthenticodeSignature $_).Status -ne 'Valid' } |
        ForEach-Object { .\packaging\sign.ps1 $_.FullName }
}

# EXE (Inno Setup)
$iscc = Get-ChildItem "${env:ProgramFiles(x86)}\Inno Setup *\ISCC.exe", "$env:ProgramFiles\Inno Setup *\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup *\ISCC.exe" -ErrorAction Ignore | Select-Object -Last 1 -ExpandProperty FullName
if (-not $iscc) { throw "Inno Setup not found" }
$opts = @("/DVersion=$Version")
if ($sign) { $opts += "/DSIGN", "/Smysign=powershell -ExecutionPolicy Bypass -File `$q$PSScriptRoot\packaging\sign.ps1`$q `$f" }
& $iscc @opts packaging\installer.iss

# MSI (WiX 5)
wix build packaging\product.wxs -ext WixToolset.Firewall.wixext -arch x64 -d Version=$Version -d Dist=$PSScriptRoot\dist -o out\HikViewer-$Version.msi
if ($sign) { .\packaging\sign.ps1 "out\HikViewer-$Version.msi" }

# MSIX (unsigned: the Store signs it)
if ($env:MSIX_NAME) {
    $env:APP_DIR = "dist"; $env:MSIX_VERSION = "$Version.0"
    python packaging\build_msix.py
    Move-Item HikViewer.msix "out\HikViewer-$Version.msix"
}
