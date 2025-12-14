; KiCad with LLM - Synthwave Edition
; Inno Setup Script
; Compatible with Windows 10/11 x64

#define MyAppName "KiCad with LLM - Synthwave Edition"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Custom Build"
#define MyAppURL "https://github.com/kicad"
#define MyAppExeName "eeschema.exe"

[Setup]
; NOTE: The value of AppId uniquely identifies this application.
AppId={{8E5F4A3B-7C9D-4E2F-A1B8-5D6C7E8F9A0B}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\KiCad_LLM_Synthwave
DefaultGroupName={#MyAppName}
AllowNoIcons=yes
LicenseFile=
InfoBeforeFile=
OutputDir=C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_output
OutputBaseFilename=KiCad_LLM_Synthwave_Setup_x64
SetupIconFile=
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
UninstallDisplayIcon={app}\bin\eeschema.exe
DisableProgramGroupPage=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "quicklaunchicon"; Description: "{cm:CreateQuickLaunchIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked; OnlyBelowVersion: 6.1; Check: not IsAdminInstallMode

[Files]
; Main binaries
Source: "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\bin\*"; DestDir: "{app}\bin"; Flags: ignoreversion recursesubdirs createallsubdirs

; Embedded Python runtime (for portable builds)
Source: "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\lib\*"; DestDir: "{app}\lib"; Flags: ignoreversion recursesubdirs createallsubdirs; Check: DirExists(ExpandConstant('C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\lib'))

; Runtime config (fontconfig, etc.)
Source: "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\etc\*"; DestDir: "{app}\etc"; Flags: ignoreversion recursesubdirs createallsubdirs; Check: DirExists(ExpandConstant('C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\etc'))

; SSL certificates
Source: "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\ssl\*"; DestDir: "{app}\ssl"; Flags: ignoreversion recursesubdirs createallsubdirs

; KiCad resources (if present)
Source: "C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\share\*"; DestDir: "{app}\share"; Flags: ignoreversion recursesubdirs createallsubdirs; Check: DirExists(ExpandConstant('C:\Users\juanf\Desktop\Claude\Kicad_Chatgpt\installer_package\share'))

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\bin\KiCad_LLM_Synthwave.bat"; IconFilename: "{app}\bin\eeschema.exe"
Name: "{group}\{cm:UninstallProgram,{#MyAppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\bin\KiCad_LLM_Synthwave.bat"; IconFilename: "{app}\bin\eeschema.exe"; Tasks: desktopicon
Name: "{userappdata}\Microsoft\Internet Explorer\Quick Launch\{#MyAppName}"; Filename: "{app}\bin\KiCad_LLM_Synthwave.bat"; IconFilename: "{app}\bin\eeschema.exe"; Tasks: quicklaunchicon

[Registry]
; Set environment variables for SSL certificates
Root: HKLM; Subkey: "SYSTEM\CurrentControlSet\Control\Session Manager\Environment"; ValueType: string; ValueName: "SSL_CERT_FILE"; ValueData: "{app}\ssl\certs\ca-bundle.crt"; Flags: preservestringtype uninsdeletevalue
Root: HKLM; Subkey: "SYSTEM\CurrentControlSet\Control\Session Manager\Environment"; ValueType: string; ValueName: "CURL_CA_BUNDLE"; ValueData: "{app}\ssl\certs\ca-bundle.crt"; Flags: preservestringtype uninsdeletevalue

[Run]
Filename: "{app}\bin\KiCad_LLM_Synthwave.bat"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent shellexec

[Code]
function DirExists(DirName: String): Boolean;
begin
  Result := DirExists(DirName);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    // Notify Windows about environment variable change
    // This helps ensure the new PATH is recognized
  end;
end;

[Messages]
WelcomeLabel2=This will install [name/ver] on your computer.%n%nKiCad with LLM - Synthwave Edition includes:%n%n- AI-Powered Schematic Assistant%n- Multi-LLM Support (Gemini, OpenAI, Claude, Ollama)%n- Synthwave Dark Theme UI%n- Design Analysis & Review Tools%n%nCompatible with Windows 10/11 (64-bit)
