param([Parameter(Mandatory)][string]$File)
$ErrorActionPreference = 'Stop'
$tool = (Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\signtool.exe" | Sort-Object FullName | Select-Object -Last 1).FullName
$a = @('sign', '/fd', 'SHA256', '/tr', 'http://timestamp.digicert.com', '/td', 'SHA256')
if ($env:SIGN_THUMBPRINT) { $a += '/sha1', $env:SIGN_THUMBPRINT }
else { $a += '/f', $env:SIGN_PFX, '/p', $env:SIGN_PASSWORD }
& $tool @a $File
if ($LASTEXITCODE) { throw "Signing failed: $File" }
