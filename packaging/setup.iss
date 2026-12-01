#define Product "Desktop Vine"
#define Version "0.1.2"
#define Repo "https://github.com/shenruilin/DesktopVine"
[Setup]
AppId={{30649BE5-F47C-480A-AB3B-9AA51E752165}
AppName={#Product}
AppVersion={#Version}
AppPublisher=shenruilin
AppPublisherURL={#Repo}
AppSupportURL={#Repo}/issues
AppUpdatesURL={#Repo}/releases
DefaultDirName={localappdata}\Programs\DesktopVine
DefaultGroupName=Desktop Vine
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.15063
DisableProgramGroupPage=yes
AppMutex=Local\DesktopVine.1
WizardStyle=modern
ShowLanguageDialog=yes
LanguageDetectionMethod=none
UsePreviousLanguage=no
SetupIconFile=..\src\assets\DesktopVine.ico
UninstallDisplayIcon={app}\DesktopVine.exe
VersionInfoVersion=0.1.2.0
VersionInfoProductName={#Product}
OutputDir=..\dist
OutputBaseFilename=DesktopVine-Setup-x64
Compression=lzma2/max
SolidCompression=yes
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "chinesesimp"; MessagesFile: "{#ChineseMessages}"
[Files]
Source: "..\dist\DesktopVine.exe"; DestDir: "{app}"; Flags: ignoreversion
[Registry]
Root: HKCU; Subkey: "Software\DesktopVine"; ValueType: string; ValueName: "Language"; ValueData: "{language}"
[Icons]
Name: "{autoprograms}\Desktop Vine"; Filename: "{app}\DesktopVine.exe"
[Run]
Filename: "{app}\DesktopVine.exe"; Description: "{cm:LaunchProgram,Desktop Vine}"; Flags: nowait postinstall skipifsilent
[Code]
const RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and RegValueExists(HKCU, RunKey, 'DesktopVine') then
    RegWriteStringValue(HKCU, RunKey, 'DesktopVine', '"' + ExpandConstant('{app}\DesktopVine.exe') + '"');
end;
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var Cmd: String;
begin
  if (CurUninstallStep = usUninstall) and RegQueryStringValue(HKCU, RunKey, 'DesktopVine', Cmd) then
    if CompareText(RemoveQuotes(Cmd), ExpandConstant('{app}\DesktopVine.exe')) = 0 then
      RegDeleteValue(HKCU, RunKey, 'DesktopVine');
end;
