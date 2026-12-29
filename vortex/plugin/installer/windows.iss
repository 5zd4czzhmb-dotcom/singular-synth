; Puts VORTEX.vst3 where every VST3 host looks for it.
; Build: ISCC /DAppVersion=0.11.1 /DBundle=<folder that holds the .vst3> /DOut=<output folder> windows.iss
[Setup]
AppId={{3E9A4C71-8D25-4B6F-A1C3-72F05B9E4D18}
AppName=VORTEX
AppVersion={#AppVersion}
AppPublisher=VORTEX
DefaultDirName={commonpf64}\VORTEX
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; the host may stay open: its copy is moved aside below, and nothing has to be closed or restarted by Windows
CloseApplications=no
RestartIfNeededByRun=no
OutputDir={#Out}
OutputBaseFilename=VORTEX-Setup
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
ShowLanguageDialog=no

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[CustomMessages]
en.First=VORTEX is installed.%n%nIn FL Studio: Options > Manage plugins > Find installed plugins. It is an instrument: look in Generators.
fr.First=VORTEX est installé.%n%nDans FL Studio : Options > Manage plugins > Find installed plugins. C'est un instrument : cherche dans les générateurs (Generators). VORTEX is an instrument: look in Generators.
en.Again=VORTEX is up to date.%n%nIf FL Studio is open, save your project, close it and open it again: the new version is loaded then. There is nothing to scan.
fr.Again=VORTEX est à jour.%n%nSi FL Studio est ouvert, enregistre ton projet, ferme-le et rouvre-le : la nouvelle version se charge à ce moment. Aucune recherche de plugins à refaire.
en.Blocked=The previous version could not be moved. Close FL Studio, then run this installer again.
fr.Blocked=La version précédente n'a pas pu être déplacée. Ferme FL Studio, puis relance cet installeur.

[InstallDelete]
; a copy of the inner file placed there by hand would stand in the way of the folder
Type: files; Name: "{commoncf64}\VST3\VORTEX.vst3"

[Files]
Source: "{#Bundle}\VORTEX.vst3\*"; DestDir: "{commoncf64}\VST3\VORTEX.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[UninstallDelete]
Type: files; Name: "{commoncf64}\VST3\VORTEX.vst3\Contents\x86_64-win\*.old"

[Code]
var Updating: Boolean;
{ Windows locks the plugin while a host uses it, but lets it be renamed: the host keeps the old copy until it closes, the new one takes its place. Old copies left by earlier updates go away here. }
function PrepareToInstall(var NeedsRestart: Boolean): String;
var Folder, Dll: String; Found: TFindRec; I: Integer;
begin
  Result := ''; Folder := ExpandConstant('{commoncf64}\VST3\VORTEX.vst3\Contents\x86_64-win\'); Dll := Folder + 'VORTEX.vst3'; Updating := FileExists(Dll);
  if FindFirst(Folder + '*.old', Found) then begin repeat DeleteFile(Folder + Found.Name); until not FindNext(Found); FindClose(Found); end;
  if Updating and not DeleteFile(Dll) then
  begin
    I := 1; while FileExists(Folder + 'replaced-' + IntToStr(I) + '.old') do I := I + 1;
    if not RenameFile(Dll, Folder + 'replaced-' + IntToStr(I) + '.old') then Result := CustomMessage('Blocked');
  end;
end;
{ There is nothing to choose, so the only page before the copy presses its own Install button (Windows has already asked for permission). }
procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = wpReady) and not WizardSilent then PostMessage(WizardForm.NextButton.Handle, $00F5, 0, 0);
  if CurPageID = wpFinished then if Updating then WizardForm.FinishedLabel.Caption := CustomMessage('Again') else WizardForm.FinishedLabel.Caption := CustomMessage('First');
end;
