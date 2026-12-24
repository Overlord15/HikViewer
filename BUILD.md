# Build HikViewer (Windows only)

## Install
- Visual Studio 2022, workload "Desktop development with C++" (includes CMake and the Windows SDK)
- Qt 6.8.3, component MSVC 2022 64-bit, plus Qt Multimedia
- Inno Setup 6, .NET SDK, Python 3
- `dotnet tool install --global wix --version 5.0.2`
- `wix extension add -g WixToolset.Firewall.wixext/5.0.2`
- `pip install pillow`

## Open and run
1. Set the variable `CMAKE_PREFIX_PATH` to `C:\Qt\6.8.3\msvc2022_64` and add its `bin` folder to PATH. Restart Visual Studio.
2. File > Open > Folder, choose the project folder.
3. Pick HikViewer.exe as the startup item and press F5.

## Package
    .\build.ps1 -Version 1.2.0
Results are in `out\`.

## Sign
- Certificate on a USB token or in the Windows store: `$env:SIGN_THUMBPRINT="..."`
- PFX file: `$env:SIGN_PFX="C:\path\cert.pfx"; $env:SIGN_PASSWORD="..."`

A self-signed certificate is only for testing; the Store rejects it for EXE/MSI.
Publicly trusted certificates usually keep the key on a token or cloud HSM, so no PFX
exists. Then either build locally with the thumbprint, or replace `packaging\sign.ps1`
with your provider's signing command.

## CI/CD
1. Optional secrets: `PFX_BASE64`, `SIGN_PASSWORD`.
2. For MSIX, variables: `MSIX_NAME`, `MSIX_PUBLISHER`, `MSIX_PUBLISHER_DISPLAY`.
3. Run Actions > Windows release, or push a `v*` tag.
4. Files land on the `store` branch.

Silent install parameters: EXE `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`, MSI `/qn`.
