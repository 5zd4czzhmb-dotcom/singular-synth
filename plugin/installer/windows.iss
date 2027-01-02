; Puts SINGULAR.vst3 where every VST3 host looks for it, creating the folder when it does not exist yet.
; Build: ISCC /DAppVersion=2.1.0 /DBundle=<folder that holds SINGULAR.vst3> /DOut=<output folder> windows.iss
[Setup]
AppId={{6F0B7C52-3C0E-4B1B-9C55-51A6D2F0E7A1}
AppName=SINGULAR
AppVersion={#AppVersion}
AppPublisher=SINGULAR
DefaultDirName={commonpf64}\SINGULAR
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#Out}
OutputBaseFilename=SINGULAR-Setup
SetupIconFile={#Bundle}\SINGULAR.vst3\Plugin.ico
UninstallDisplayIcon={commoncf64}\VST3\SINGULAR.vst3\Plugin.ico
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
ShowLanguageDialog=no
; the plugin may be in use: see PrepareToInstall
CloseApplications=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Messages]
en.FinishedLabelNoIcons=SINGULAR is installed.%n%nIn FL Studio: Options > Manage plugins > Find installed plugins.
fr.FinishedLabelNoIcons=SINGULAR est installé.%n%nDans FL Studio : Options > Manage plugins > Find installed plugins.

[InstallDelete]
; a copy of the inner file placed there by hand would stand in the way of the folder
Type: files; Name: "{commoncf64}\VST3\SINGULAR.vst3"

[Files]
Source: "{#Bundle}\SINGULAR.vst3\*"; DestDir: "{commoncf64}\VST3\SINGULAR.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: filesandordirs; Name: "{commonpf64}\SINGULAR\replaced"

[Code]
{ Windows refuses to overwrite a plugin that a music software has open, but lets it be moved. So the file in use goes aside, the new one takes its place,
  and the music software finds it the next time it is opened. What was moved is deleted by the next installation or the next start of Windows. }
var Aside: String;
function MoveFileEx(Existing: String; Target: Cardinal; Flags: Cardinal): Boolean; external 'MoveFileExW@kernel32.dll stdcall';
function InPlace: String;
begin
  Result := ExpandConstant('{commoncf64}\VST3\SINGULAR.vst3\Contents\x86_64-win\SINGULAR.vst3');
end;
function PrepareToInstall(var NeedsRestart: Boolean): String;
var Folder: String;
begin
  Result := '';
  Folder := ExpandConstant('{commonpf64}\SINGULAR\replaced');
  DelTree(Folder, True, True, True);
  if FileExists(InPlace) then
  begin
    ForceDirectories(Folder);
    Aside := Folder + '\' + GetDateTimeString('yyyymmddhhnnss', #0, #0) + '.old';
    if not RenameFile(InPlace, Aside) then
      Aside := '';
  end;
end;
procedure CurStepChanged(CurStep: TSetupStep);
begin
  if (CurStep = ssPostInstall) and (Aside <> '') then
  begin
    if not DeleteFile(Aside) then
      MoveFileEx(Aside, 0, 4);
    RemoveDir(ExtractFilePath(Aside));
  end;
end;
procedure DeinitializeSetup;
begin
  { the copy did not take place: the old version goes back }
  if (Aside <> '') and FileExists(Aside) and not FileExists(InPlace) then
    RenameFile(Aside, InPlace);
end;

{ There is nothing to choose, so the only page before the copy presses its own Install button (Windows has already asked for permission). }
procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpReady) and not WizardSilent then
    PostMessage(WizardForm.NextButton.Handle, $00F5, 0, 0);
end;
