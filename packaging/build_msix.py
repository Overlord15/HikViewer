"""Package an installed HikViewer folder as MSIX. Needs: pip install pillow, Windows SDK."""
import glob, os, shutil, subprocess
from xml.sax.saxutils import escape
from PIL import Image

# Values from Partner Center > your MSIX app > Product identity
NAME = os.environ.get("MSIX_NAME") or "PASTE_Package/Identity/Name"
PUBLISHER = os.environ.get("MSIX_PUBLISHER") or "PASTE_Package/Identity/Publisher"
PUBLISHER_DISPLAY = os.environ.get("MSIX_PUBLISHER_DISPLAY") or "AK Progressive"
VERSION = os.environ.get("MSIX_VERSION") or "1.1.3.0"  # last number must stay 0

SRC = os.environ.get("APP_DIR") or os.path.expandvars(r"%LOCALAPPDATA%\Programs\HikViewer")
OUT = "msix_root"

if "PASTE_" in NAME + PUBLISHER:
    raise SystemExit("Fill in NAME and PUBLISHER first.")
if not os.path.isfile(os.path.join(SRC, "HikViewer.exe")):
    raise SystemExit(f"HikViewer.exe not found in {SRC}")

shutil.rmtree(OUT, ignore_errors=True)
# leave out the self-updater and the uninstaller
shutil.copytree(SRC, OUT, ignore=shutil.ignore_patterns("launch.ps1", "version.txt", "unins*", "vc_redist*"))

os.makedirs(f"{OUT}/Assets", exist_ok=True)
for file, size in (("Square150.png", 150), ("Square44.png", 44), ("StoreLogo.png", 50)):
    im = Image.open(os.path.join(os.path.dirname(__file__), "logo.png")).convert("RGB")
    im.resize((size, size), Image.LANCZOS).save(f"{OUT}/Assets/{file}")

manifest = f"""<?xml version="1.0" encoding="utf-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
  xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
  xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
  xmlns:desktop2="http://schemas.microsoft.com/appx/manifest/desktop/windows10/2"
  IgnorableNamespaces="uap rescap desktop2">
  <Identity Name="{escape(NAME)}" Publisher="{escape(PUBLISHER)}" Version="{VERSION}" ProcessorArchitecture="x64"/>
  <Properties>
    <DisplayName>HikViewer</DisplayName>
    <PublisherDisplayName>{escape(PUBLISHER_DISPLAY)}</PublisherDisplayName>
    <Logo>Assets\\StoreLogo.png</Logo>
  </Properties>
  <Dependencies>
    <TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.17763.0" MaxVersionTested="10.0.26100.0"/>
  </Dependencies>
  <Resources><Resource Language="en-us"/></Resources>
  <Applications>
    <Application Id="HikViewer" Executable="HikViewer.exe" EntryPoint="Windows.FullTrustApplication">
      <uap:VisualElements DisplayName="HikViewer" Description="Live viewer for Hikvision DVR cameras"
        BackgroundColor="transparent" Square150x150Logo="Assets\\Square150.png" Square44x44Logo="Assets\\Square44.png"/>
    </Application>
  </Applications>
  <Extensions>
    <desktop2:Extension Category="windows.firewallRules">
      <desktop2:FirewallRules Executable="HikViewer.exe">
        <desktop2:Rule Direction="in" IPProtocol="UDP" Profile="domainAndPrivate"/>
      </desktop2:FirewallRules>
    </desktop2:Extension>
  </Extensions>
  <Capabilities><rescap:Capability Name="runFullTrust"/></Capabilities>
</Package>
"""
with open(f"{OUT}/AppxManifest.xml", "w", encoding="utf-8") as f:
    f.write(manifest)

tools = sorted(glob.glob(r"C:\Program Files (x86)\Windows Kits\10\bin\10.*\x64\makeappx.exe"))
if not tools:
    raise SystemExit("makeappx.exe not found. Install the Windows SDK.")
subprocess.run([tools[-1], "pack", "/o", "/d", OUT, "/p", "HikViewer.msix"], check=True)
print("Created HikViewer.msix")
