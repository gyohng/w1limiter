; build_installer.sh supplies AppVersion and sets HAS_WIN32, HAS_AAX and SIGN
; to match the build

#define AppName "George Yohng's W1 Limiter"
#define Output "..\build\output\" + AppName

[Setup]
AppId={{5F2B5C0A-6C1D-4E0B-9D0E-57314C494D54}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=George Yohng
AppPublisherURL=https://www.yohng.com/software/w1limit.html
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
LicenseFile=..\..\LICENSE
OutputDir=..\build
OutputBaseFilename=w1limiter-{#AppVersion}-win
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=win64
#ifndef HAS_WIN32
ArchitecturesAllowed=win64
#endif
PrivilegesRequired=admin
WizardStyle=modern
#ifdef SIGN
SignTool=signtool
SignedUninstaller=yes
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "Install all components"
Name: "custom"; Description: "Select components"; Flags: iscustom

[Components]
Name: "VST3"; Description: "VST3 plug-in"; Types: full custom
#ifdef HAS_AAX
Name: "AAX"; Description: "AAX plug-in"; Types: full custom
#endif
Name: "VST2"; Description: "VST2 plug-in"; Types: full

[Files]
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

Source: "{#Output}.vst3\*"; DestDir: "{commoncf64}\VST3\{#AppName}.vst3"; Flags: ignoreversion recursesubdirs; Components: VST3; Check: Is64BitInstallMode
#ifdef HAS_WIN32
Source: "{#Output}.vst3\*"; DestDir: "{commoncf32}\VST3\{#AppName}.vst3"; Flags: ignoreversion recursesubdirs; Components: VST3
#endif

; x64 files are omitted on Arm64 Windows 10 because it cannot run them
#ifdef HAS_AAX
Source: "{#Output}.aaxplugin\*"; DestDir: "{commoncf64}\Avid\Audio\Plug-Ins\{#AppName}.aaxplugin"; Flags: ignoreversion recursesubdirs; Components: AAX; Check: IsX64Compatible
#endif

Source: "..\build\output\VST2\{#AppName} x64.dll"; DestDir: "{code:GetVST2Dir|64}"; Flags: ignoreversion; Components: VST2; Check: IsX64Compatible
Source: "..\build\output\VST2\{#AppName} ARM64.dll"; DestDir: "{code:GetVST2Dir|64}"; Flags: ignoreversion; Components: VST2; Check: IsArm64
#ifdef HAS_WIN32
Source: "..\build\output\VST2\{#AppName} x86.dll"; DestDir: "{code:GetVST2Dir|32}"; Flags: ignoreversion; Components: VST2
#endif

[Code]
var
  VST2DirPage: TInputDirWizardPage;
  Dir32: Integer;

// Use the first standard VST2 folder found, defaulting to the first entry
function DetectVST2Dir(CF, PF: String): String;
var
  Dirs: array[0..3] of String;
  N: Integer;
begin
  Dirs[0] := CF + '\VST2';
  Dirs[1] := CF + '\Steinberg\VSTPlugins';
  Dirs[2] := CF + '\VST Plugins';
  Dirs[3] := PF + '\VSTPlugins';

  Result := Dirs[0];
  for N := 0 to 3 do
    if DirExists(Dirs[N]) then
    begin
      Result := Dirs[N];
      Exit;
    end;
end;

function Has32BitVST2: Boolean;
begin
#ifdef HAS_WIN32
  Result := True;
#else
  Result := False;
#endif
end;

function GetVST2Dir(Bits: String): String;
begin
  if Bits <> '32' then
    Result := VST2DirPage.Values[0]
  else
    Result := VST2DirPage.Values[Dir32];
end;

procedure InitializeWizard;
begin
  VST2DirPage := CreateInputDirPage(wpSelectComponents,
    'VST2 plug-in folders', 'Choose a folder for the VST2 plug-in.', '', False, '');

  if Is64BitInstallMode then
  begin
    VST2DirPage.Add('64-bit VST2 folder');
    VST2DirPage.Values[0] := DetectVST2Dir(ExpandConstant('{commoncf64}'), ExpandConstant('{commonpf64}'));
  end;

  if Has32BitVST2 then
  begin
    Dir32 := VST2DirPage.Add('32-bit VST2 folder');
    VST2DirPage.Values[Dir32] := DetectVST2Dir(ExpandConstant('{commoncf32}'), ExpandConstant('{commonpf32}'));
  end;
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := not WizardIsComponentSelected('VST2') and (PageID = VST2DirPage.ID);
end;
