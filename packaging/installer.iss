[Setup]
AppId=HikViewer
AppName=HikViewer
AppVersion={#Version}
AppPublisher=AK Progressive
DefaultDirName={autopf}\HikViewer
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\out
OutputBaseFilename=HikViewer-{#Version}-Setup
Compression=lzma2
SetupIconFile=app.ico
UninstallDisplayIcon={app}\HikViewer.exe
SolidCompression=yes
#ifdef SIGN
SignTool=mysign
SignedUninstaller=yes
#endif

[Files]
Source: "..\dist\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{autoprograms}\HikViewer"; Filename: "{app}\HikViewer.exe"

[Run]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=HikViewer dir=in action=allow protocol=UDP profile=private,domain program=""{app}\HikViewer.exe"""; Flags: runhidden

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=HikViewer program=""{app}\HikViewer.exe"""; Flags: runhidden; RunOnceId: "fw"
