; The Windows installer: a wizard that asks for the install folder and the player's ISO, installs the program
; (built without the game's code, with the compiler beside it) and, when the player ticks it, the Battle BGM Maker,
; and sets the game up from the ISO:
;
;   D012Native --install <iso> [--in-place]   decrypts the executable into data\ (PortableKit's installer)
;   D012Native --compile-game                 makes the game's code into game-code\ (host/d012_compile_game.cpp)
;   D012Native --prepare-disc-mod <file>      a disc mod, when the player chose one (host/d012_disc_mod.cpp)
;
; Built by tools/port/package_installer.py, which stages the folder and passes AppVersion, Stage and OutputDir:
;   ISCC /DAppVersion=0.3.0 /DStage=<staged folder> /DOutputDir=<dir> dissidia012.iss
; Silent install for tests: setup.exe /VERYSILENT /CURRENTUSER /ISO="<path>" [/DIR="<folder>"] [/COPYISO] [/DISCMOD="<file>"]
;
; The game starts it to install an update from its menu (port/host/d012_update_install.cpp):
;   setup.exe /UPDATE=1 /WAITPID=<the game> /DIR="<its folder>" /SILENT /SUPPRESSMSGBOXES ...
; It waits for the game to end, uses the disc image the copy already has, and starts the game when all is done.
;
; MIT licence; see README.md at the repository root.

#ifndef AppVersion
  #error Pass /DAppVersion=<version>
#endif
#ifndef Stage
  #error Pass /DStage=<the staged folder>
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

#define AppName "Recomp Project"
; The shortcuts and the entry in Windows' apps list, which players and the guides look for: as in every release, so
; an update replaces them (port/host/d012_linux_setup.cpp keeps the same name).
#define ShortcutName "Dissidia 012 (PC port)"
#define AppExe "D012Native.exe"

[Setup]
AppId={{E3C5076B-EFF5-41BF-97A4-BC9738C4C436}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=VCKing101
AppPublisherURL=https://github.com/VCKing101/Dissidia012-pc
AppSupportURL=https://github.com/VCKing101/Dissidia012-pc/issues
DefaultDirName={localappdata}\Programs\Dissidia012
DefaultGroupName={#ShortcutName}
DisableProgramGroupPage=yes
; Everything goes in the player's own folders: no administrator prompt.
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
; Not Dissidia012-PC-Setup-<version>.exe, the name 0.8.0 and 0.8.1 look for: their Download and install would
; install it, and Defender flags a program installed that way (docs/port/releasing.md).
OutputBaseFilename=Dissidia012-PC-{#AppVersion}-Windows-x64-Setup
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
InfoBeforeFile={#Stage}\README.txt
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#ShortcutName}
; The game's code (~200 MB after compiling) and the disc image when copied are made after the files.
ExtraDiskSpaceRequired=1500000000

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "bgmmaker"; Description: "Battle BGM Maker: a tool for making your own battle music mods, with loop points (about 4 MB). Playing mods made by others does not need it."; GroupDescription: "Tools:"; Flags: unchecked

[Files]
; The Battle BGM Maker (port/bgm_maker) and the encoder its "Make a PSP / PPSSPP ISO" runs, with the encoder's
; licences and source, only when the player chose it.
#define BgmMakerFiles "\BgmMaker.exe,\atracdenc.exe,\licenses\atracdenc-*,\licenses\libgha-LICENSE.txt,\licenses\KISS-FFT-LICENSE.txt"
Source: "{#Stage}\*"; Excludes: "{#BgmMakerFiles}"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#Stage}\BgmMaker.exe"; DestDir: "{app}"; Tasks: bgmmaker; Flags: ignoreversion
Source: "{#Stage}\atracdenc.exe"; DestDir: "{app}"; Tasks: bgmmaker; Flags: ignoreversion
Source: "{#Stage}\licenses\atracdenc-*"; DestDir: "{app}\licenses"; Tasks: bgmmaker; Flags: ignoreversion
Source: "{#Stage}\licenses\libgha-LICENSE.txt"; DestDir: "{app}\licenses"; Tasks: bgmmaker; Flags: ignoreversion
Source: "{#Stage}\licenses\KISS-FFT-LICENSE.txt"; DestDir: "{app}\licenses"; Tasks: bgmmaker; Flags: ignoreversion

[InstallDelete]
; The Python Battle BGM Maker of 0.3.0 and the FFmpeg programs it ran: BgmMaker.exe replaces them.
Type: filesandordirs; Name: "{app}\bgm-maker"
Type: files; Name: "{app}\ffmpeg.exe"
Type: files; Name: "{app}\ffprobe.exe"
Type: files; Name: "{app}\avdevice-61.dll"
Type: files; Name: "{app}\avfilter-10.dll"
Type: files; Name: "{app}\swscale-8.dll"
Type: files; Name: "{app}\licenses\Python-LICENSE.txt"
; The Battle BGM Maker of an earlier install, when the player unticked it this time.
Type: files; Name: "{app}\BgmMaker.exe"; Tasks: not bgmmaker
Type: files; Name: "{app}\atracdenc.exe"; Tasks: not bgmmaker
Type: files; Name: "{app}\licenses\atracdenc-*"; Tasks: not bgmmaker
Type: files; Name: "{app}\licenses\libgha-LICENSE.txt"; Tasks: not bgmmaker
Type: files; Name: "{app}\licenses\KISS-FFT-LICENSE.txt"; Tasks: not bgmmaker
Type: files; Name: "{group}\Battle BGM Maker.lnk"; Tasks: not bgmmaker

[Dirs]
Name: "{app}\data\mods"; Flags: uninsneveruninstall

[Icons]
Name: "{group}\{#ShortcutName}"; Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"
Name: "{group}\Battle BGM Maker"; Filename: "{app}\BgmMaker.exe"; WorkingDir: "{app}"; Comment: "Make your own battle music mods, with their loop points"; Tasks: bgmmaker
Name: "{group}\Mods folder"; Filename: "{app}\data\mods"
Name: "{group}\Uninstall {#ShortcutName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#ShortcutName}"; Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; WorkingDir: "{app}"; Description: "Play now"; Flags: postinstall nowait skipifsilent

[UninstallDelete]
; What setup made from the player's disc. data\ (saves, settings, mods) is removed only if the player says so.
Type: filesandordirs; Name: "{app}\game-code"
Type: filesandordirs; Name: "{app}\game-code.new"
Type: filesandordirs; Name: "{app}\game-code.old"
Type: filesandordirs; Name: "{app}\game-code-cache"
Type: files; Name: "{app}\game-code-status.txt"
Type: files; Name: "{app}\game-code-build.log"
Type: files; Name: "{app}\setup-install.log"
Type: files; Name: "{app}\setup-update.log"
Type: filesandordirs; Name: "{app}\update-download"
Type: files; Name: "{app}\data\EBOOT.ELF"
Type: files; Name: "{app}\data\disc.iso"
Type: dirifempty; Name: "{app}"

[Code]
const
  IsoPageText = 'Choose the .iso of your own Dissidia 012 Duodecim Final Fantasy disc (USA ULUS10566 or Europe ULES01505). '
    + 'Setup reads the game from it, decrypts its program and compiles the game''s code for your PC. '
    + 'Nothing is downloaded, and nothing made from your disc leaves your PC.';
  ModPageText = 'A disc mod changes the game''s disc, such as Emendatus. If you have one, choose its file: a patch (.xdelta) '
    + 'or a disc image already patched (.iso). Leave this empty to play the game as it is on your disc.'
    + #13#10#13#10 + 'You can add a mod, or turn it off, at any time on the game menu''s Disc mods page.';
  MinimumIsoBytes = 100000000;
  SynchronizeAccess = $00100000;
  GameExitWaitMs = 60000;

var
  IsoPage: TInputFileWizardPage;
  ModPage: TInputFileWizardPage;
  CopyIsoBox: TNewCheckBox;
  ProgressPage: TOutputProgressWizardPage;
  LastLine: String;
  GameIsReady: Boolean;

function OpenProcess(Access: DWORD; Inherit: BOOL; ProcessId: DWORD): THandle;
  external 'OpenProcess@kernel32.dll stdcall';
function WaitForSingleObject(Handle: THandle; Milliseconds: DWORD): DWORD;
  external 'WaitForSingleObject@kernel32.dll stdcall';
function CloseHandle(Handle: THandle): BOOL;
  external 'CloseHandle@kernel32.dll stdcall';

{ Started by the game's menu to install an update. }
function IsMenuUpdate(): Boolean;
begin
  Result := ExpandConstant('{param:UPDATE|0}') = '1';
end;

{ The game that started this closes first: its files are about to be replaced. }
function InitializeSetup(): Boolean;
var
  ProcessId: Integer;
  Game: THandle;
begin
  Result := True;
  ProcessId := StrToIntDef(ExpandConstant('{param:WAITPID|0}'), 0);
  if ProcessId = 0 then exit;
  Game := OpenProcess(SynchronizeAccess, False, ProcessId);
  if Game = 0 then exit;
  WaitForSingleObject(Game, GameExitWaitMs);
  CloseHandle(Game);
end;

function IsoPath(): String;
begin
  Result := ExpandConstant('{param:ISO|}');
  if (Result = '') and (IsoPage <> nil) then Result := IsoPage.Values[0];
end;

{ The disc mod to set up; empty for none. }
function ModPath(): String;
begin
  Result := '';
  if ModPage <> nil then Result := Trim(ModPage.Values[0]);
end;

function CopyIso(): Boolean;
begin
  Result := (Pos('/COPYISO', UpperCase(GetCmdTail)) > 0) or ((CopyIsoBox <> nil) and CopyIsoBox.Checked);
end;

procedure InitializeWizard;
begin
  IsoPage := CreateInputFilePage(wpSelectDir, 'Your copy of the game', 'Where is your disc image?', IsoPageText);
  IsoPage.Add('Disc image (.iso):', 'Disc images (*.iso)|*.iso|All files|*.*', '.iso');
  IsoPage.Values[0] := GetPreviousData('IsoPath', ExpandConstant('{param:ISO|}'));

  CopyIsoBox := TNewCheckBox.Create(IsoPage);
  CopyIsoBox.Parent := IsoPage.Surface;
  CopyIsoBox.Top := IsoPage.Edits[0].Top + IsoPage.Edits[0].Height + ScaleY(16);
  CopyIsoBox.Width := IsoPage.SurfaceWidth;
  CopyIsoBox.Height := ScaleY(34);
  CopyIsoBox.Caption := 'Copy the disc image into the install folder (1.7 GB more), so the original can be moved '
    + 'or deleted. Otherwise the game reads it where it is.';
  CopyIsoBox.Checked := GetPreviousData('CopyIso', '0') = '1';

  ModPage := CreateInputFilePage(IsoPage.ID, 'Disc mod (optional)', 'Do you want to play with a disc mod?', ModPageText);
  ModPage.Add('Disc mod (.xdelta or .iso):', 'Disc mods (*.xdelta, *.vcdiff, *.iso)|*.xdelta;*.vcdiff;*.iso|All files|*.*', '');
  ModPage.Values[0] := ExpandConstant('{param:DISCMOD|}');

  ProgressPage := CreateOutputProgressPage('Setting up the game',
    'Setup is making the game from your disc. This takes a few minutes; the PC may be busy meanwhile.');
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'IsoPath', IsoPath());
  if CopyIso() then
    SetPreviousData(PreviousDataKey, 'CopyIso', '1')
  else
    SetPreviousData(PreviousDataKey, 'CopyIso', '0');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Size: Int64;
begin
  Result := True;
  { An update keeps the disc image the copy plays from, which the original path may no longer name. }
  if (IsoPage <> nil) and (CurPageID = IsoPage.ID) and not IsMenuUpdate() then begin
    if not FileExists(IsoPage.Values[0]) then begin
      MsgBox('Choose your disc image: the file was not found.', mbError, MB_OK);
      Result := False;
    end else if CompareText(ExtractFileExt(IsoPage.Values[0]), '.iso') <> 0 then begin
      MsgBox('The disc image must be an .iso file (CSO and other compressed formats are not read).', mbError, MB_OK);
      Result := False;
    end else if FileSize64(IsoPage.Values[0], Size) and (Size < MinimumIsoBytes) then begin
      MsgBox('That file is too small to be the Dissidia 012 disc image.', mbError, MB_OK);
      Result := False;
    end;
  end;
  if (ModPage <> nil) and (CurPageID = ModPage.ID) and not IsMenuUpdate() and (ModPath() <> '')
    and not FileExists(ModPath()) then begin
    MsgBox('The disc mod was not found. Choose its file, or leave the box empty.', mbError, MB_OK);
    Result := False;
  end;
end;

{ Each line the program prints: "[compile-game] <percent>% <message>" moves the progress bar. }
procedure OnOutput(const S: String; const Error, FirstLine: Boolean);
var
  Line, Number: String;
  Space, Percent: Integer;
begin
  Log(S);
  Line := Trim(S);
  if Line = '' then exit;
  LastLine := Line;
  if Pos('[compile-game] ', Line) = 1 then begin
    Line := Copy(Line, Length('[compile-game] ') + 1, MaxInt);
    Space := Pos('% ', Line);
    if Space > 0 then begin
      Number := Copy(Line, 1, Space - 1);
      Percent := StrToIntDef(Number, -1);
      if Percent >= 0 then begin
        ProgressPage.SetText(Copy(Line, Space + 2, MaxInt), '');
        ProgressPage.SetProgress(Percent, 100);
      end;
    end;
  end;
end;

function RunQuietly(const Params: String): Boolean;
var
  Code: Integer;
begin
  LastLine := '';
  Log('Running ' + ExpandConstant('{app}\{#AppExe}') + ' ' + Params);
  Result := ExecAndLogOutput(ExpandConstant('{app}\{#AppExe}'), Params, ExpandConstant('{app}'), SW_HIDE,
    ewWaitUntilTerminated, Code, @OnOutput) and (Code = 0);
end;

function Run(const Params, What: String): Boolean;
begin
  Result := RunQuietly(Params);
  if not Result then
    MsgBox(What + ' did not succeed.' + #13#10#13#10 + LastLine + #13#10#13#10
      + 'The log is in ' + ExpandConstant('{app}') + ' (game-code-build.log) and in Setup''s log. '
      + 'Run Setup again to retry; your saves are kept.', mbError, MB_OK);
end;

function AlreadyInstalledFrom(const Iso: String): Boolean;
begin
  { The decrypted executable is there and was made from this disc image, kept where it was. }
  Result := FileExists(ExpandConstant('{app}\data\EBOOT.ELF'))
    and (IsMenuUpdate()
      or ((CompareText(GetPreviousData('IsoPath', ''), Iso) = 0)
        and (GetPreviousData('CopyIso', '0') = IntToStr(Ord(CopyIso())))));
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Iso, Params: String;
  Code: Integer;
begin
  { After the compile: [Run] entries would start the game before it. }
  if (CurStep = ssDone) and IsMenuUpdate() and GameIsReady then
    Exec(ExpandConstant('{app}\{#AppExe}'), '', ExpandConstant('{app}'), SW_SHOWNORMAL, ewNoWait, Code);
  if CurStep <> ssPostInstall then exit;
  Iso := IsoPath();
  ProgressPage.Show;
  try
    if not AlreadyInstalledFrom(Iso) then begin
      ProgressPage.SetText('Reading your disc and decrypting the game''s program', '');
      ProgressPage.SetProgress(0, 100);
      Params := '--install ' + AddQuotes(Iso);
      if not CopyIso() then Params := Params + ' --in-place';
      if not Run(Params, 'Setting the game up from your disc image') then exit;
    end;
    ProgressPage.SetText('Making the game''s code for your PC', '');
    GameIsReady := Run('--compile-game', 'Compiling the game''s code');
    { The game is ready either way: a mod that cannot be set up is left out. }
    if GameIsReady and not IsMenuUpdate() and (ModPath() <> '') then begin
      ProgressPage.SetText('Setting up the disc mod', '');
      ProgressPage.SetProgress(0, 100);
      if not RunQuietly('--prepare-disc-mod ' + AddQuotes(ModPath())) then
        SuppressibleMsgBox('The disc mod was not set up.' + #13#10#13#10 + LastLine + #13#10#13#10
          + 'The game is ready and starts without it. You can choose a mod again on the game menu''s Disc mods page.',
          mbError, MB_OK, IDOK);
    end;
    { The update from the game's menu is finished (port/host/d012_update_install.cpp). }
    if GameIsReady then DeleteFile(ExpandConstant('{app}\update-download\pending.txt'));
  finally
    ProgressPage.Hide;
  end;
end;

{ Uninstalling: the saves, settings and mods in data\ stay unless the player chooses otherwise. }
var
  DeleteData: Boolean;

function InitializeUninstall(): Boolean;
begin
  DeleteData := (not UninstallSilent) and (MsgBox('Also delete your saves, settings and mods?' + #13#10#13#10
    + 'Choose No to keep them in ' + ExpandConstant('{app}\data') + ' for a later install.',
    mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES);
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if (CurUninstallStep = usPostUninstall) and DeleteData then
    DelTree(ExpandConstant('{app}\data'), True, True, True);
end;
