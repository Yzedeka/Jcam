; Inno Setup script for the JCam Windows installer.
; Build through packaging\windows\build-packages.ps1 (passes the /D defines).

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#ifndef MySourceDir
  #define MySourceDir "..\..\dist"
#endif
#ifndef MyOutputDir
  #define MyOutputDir "..\..\packages"
#endif
#ifndef MyOutputBaseFilename
  #define MyOutputBaseFilename "JCam-" + MyAppVersion + "-win64-setup"
#endif
#ifndef MyLicenseFile
  #define MyLicenseFile "..\..\LICENSE"
#endif
#ifndef MyIconFile
  #define MyIconFile "..\..\resources\icons\jcam.ico"
#endif

[Setup]
AppId={{B6F1C0D4-3A1E-4C7B-9E59-2F0B8E2D6A77}
AppName=JCam
AppVersion={#MyAppVersion}
AppVerName=JCam {#MyAppVersion}
AppPublisher=JetArndt
AppPublisherURL=https://github.com/Yzedeka/Jcam
AppSupportURL=https://github.com/Yzedeka/Jcam/issues
AppUpdatesURL=https://github.com/Yzedeka/Jcam/releases
DefaultDirName={localappdata}\Programs\JCam
DefaultGroupName=JCam
DisableProgramGroupPage=yes
DisableWelcomePage=no
PrivilegesRequired=lowest
OutputDir={#MyOutputDir}
OutputBaseFilename={#MyOutputBaseFilename}
SetupIconFile={#MyIconFile}
UninstallDisplayIcon={app}\JCam.exe
UninstallDisplayName=JCam
LicenseFile={#MyLicenseFile}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "{#MySourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\JCam"; Filename: "{app}\JCam.exe"
Name: "{group}\Uninstall JCam"; Filename: "{uninstallexe}"
Name: "{autodesktop}\JCam"; Filename: "{app}\JCam.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\JCam.exe"; Description: "Launch JCam"; Flags: nowait postinstall skipifsilent
