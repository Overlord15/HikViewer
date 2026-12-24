& "$PSScriptRoot\Scripts\Activate.ps1"
$env:CMAKE_PREFIX_PATH = "$PSScriptRoot\.qt\6.8.3\msvc2022_64"
$env:Path = "$env:CMAKE_PREFIX_PATH\bin;$PSScriptRoot\.tools;$env:Path"
