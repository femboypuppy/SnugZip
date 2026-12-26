; Inno Setup 6.6 or later. Use tools\package.ps1 to build it.

#ifndef Arch
  #error Use tools\package.ps1
#endif
#define Bin "..\dist\" + Arch
#define Menu "-NoProfile -NonInteractive -ExecutionPolicy Bypass -File """"{app}\SnugZipMenu.ps1"""" -Action"
#define PowerShell "{sys}\WindowsPowerShell\v1.0\powershell.exe"

[Setup]
AppId={{B5C0E6F2-8B0B-4B57-9C64-0B1D7E3F2A90}
AppName=SnugZip
AppVersion={#AppVersion}
AppVerName=SnugZip {#AppVersion}
AppPublisher=SnugZip contributors
AppPublisherURL=https://github.com/femboypuppy/SnugZip
AppSupportURL=https://github.com/femboypuppy/SnugZip/issues
AppUpdatesURL=https://github.com/femboypuppy/SnugZip/releases
AppComments=Unofficial fork of 7-Zip
VersionInfoVersion={#AppVersion}
DefaultDirName={autopf}\SnugZip
DisableProgramGroupPage=yes
DisableWelcomePage=no
#if Arch == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
; not x64compatible: Explorer of ARM64 Windows can't load an x64 context menu
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
#endif
MinVersion=10.0
PrivilegesRequired=admin
ChangesAssociations=yes
WizardStyle=modern dynamic
SetupIconFile=..\CPP\7zip\UI\SnugZip\Icons\SnugZip.ico
UninstallDisplayIcon={app}\SnugZip.exe
Compression=lzma2/ultra64
SolidCompression=yes
OutputDir=..\dist\release
OutputBaseFilename=SnugZip-{#AppVersion}-{#Arch}-setup

[Messages]
WelcomeLabel2=This will install [name/ver] on your computer.%n%nSnugZip is an unofficial fork of 7-Zip. It has its own folder and settings, so an installed 7-Zip stays as it is.

[Tasks]
Name: modernmenu; Description: "Show SnugZip in the first level of the Windows 11 context menu. Windows requires a signed package for this, so Setup adds the SnugZip certificate to 'Trusted People' of this computer. Uninstall removes it."; GroupDescription: "Context menu:"; Check: IsWindows11
Name: desktopicon; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#Bin}\*"; DestDir: "{app}"; Excludes: "*.dll,SnugZipMenu.*"; Flags: ignoreversion recursesubdirs
Source: "{#Bin}\7z.dll"; DestDir: "{app}"; Flags: ignoreversion
; Explorer can use these files
Source: "{#Bin}\SnugZipShell.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#Bin}\SnugZipShell32.dll"; DestDir: "{app}"; Flags: ignoreversion restartreplace uninsrestartdelete
Source: "{#Bin}\SnugZipMenu.*"; DestDir: "{app}"; Flags: ignoreversion; Tasks: modernmenu

[Icons]
Name: "{autoprograms}\SnugZip"; Filename: "{app}\SnugZip.exe"
Name: "{autodesktop}\SnugZip"; Filename: "{app}\SnugZip.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\SnugZip.exe"; Parameters: "--register-app"; StatusMsg: "Registering SnugZip..."
Filename: "{#PowerShell}"; Parameters: "{#Menu} Trust"; StatusMsg: "Adding the context menu..."; Flags: runhidden; Tasks: modernmenu
Filename: "{#PowerShell}"; Parameters: "{#Menu} Register"; StatusMsg: "Adding the context menu..."; Flags: runhidden runasoriginaluser; Tasks: modernmenu
Filename: "{app}\SnugZip.exe"; Description: "{cm:LaunchProgram,SnugZip}"; Flags: nowait postinstall skipifsilent
Filename: "ms-settings:defaultapps?registeredAppMachine=SnugZip"; Description: "Choose the file types that SnugZip opens"; Flags: shellexec nowait postinstall skipifsilent unchecked

[UninstallRun]
Filename: "{#PowerShell}"; Parameters: "{#Menu} Untrust"; Flags: runhidden; RunOnceId: "menu"; Check: HasModernMenu
Filename: "{app}\SnugZip.exe"; Parameters: "--unregister-app"; RunOnceId: "app"

[Code]
function IsWindows11: Boolean;
var
  V: TWindowsVersion;
begin
  GetWindowsVersionEx(V);
  Result := V.Build >= 22000;
end;

function HasModernMenu: Boolean;
begin
  Result := FileExists(ExpandConstant('{app}\SnugZipMenu.ps1'));
end;
