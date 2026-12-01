#define MyAppName "Tandem Commander"
#define MyAppVersion "0.4.0"
#define MyAppPublisher "Pavel Stupka"
#define MyAppURL "https://tandemcommander.org/"
#define MyAppExeName "tandemcommander.exe"

[Setup]
; NOTE: The value of AppId uniquely identifies this application. Do not use the same AppId value in installers for other applications.
; (To generate a new GUID, click Tools | Generate GUID inside the IDE.)
AppId={{35C0B0DC-DB73-429C-AAA8-FBC41C937F66}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
;AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
AppUpdatesURL={#MyAppURL}
DefaultDirName={autopf}\{#MyAppName}
UninstallDisplayIcon={app}\{#MyAppExeName}
; "ArchitecturesAllowed=x64compatible" specifies that Setup cannot run
; on anything but x64 and Windows 11 on Arm.
ArchitecturesAllowed=x64compatible
; "ArchitecturesInstallIn64BitMode=x64compatible" requests that the
; install be done in "64-bit mode" on x64 or Windows 11 on Arm,
; meaning it should use the native 64-bit Program Files directory and
; the 64-bit view of the registry.
ArchitecturesInstallIn64BitMode=x64compatible
; Uncomment the following line to use a 64-bit installer.
;SetupArchitecture=x64
DisableProgramGroupPage=yes
LicenseFile=license.txt
; Uncomment the following line to run in non administrative install mode (install for current user only).
;PrivilegesRequired=lowest
; Feature 072: permitting the install-mode dialog also enables the /ALLUSERS
; and /CURRENTUSER command line parameters - Inno Setup documents "dialog" as
; implying "commandline". Verified against this exact configuration:
; /VERYSILENT /CURRENTUSER installs into %LOCALAPPDATA%\Programs with no
; elevation. The winget manifests do NOT use that today - a per-user entry
; failed the catalogue's Installation Validation - so nothing outside Setup
; depends on this line at the moment.
PrivilegesRequiredOverridesAllowed=dialog
OutputDir=output
OutputBaseFilename=tandemcommander-{#MyAppVersion}-x64-setup
SetupIconFile=setup.ico
SolidCompression=yes
WizardStyle=modern
; Feature 050: signing is strictly opt-in. build_setup.cmd sign compiles with
; /DSIGN=1 and defines the "tcsign" tool on the ISCC command line (/Stcsign=...),
; so an unsigned compile has no dependency on any certificate or sign tool.
#ifdef SIGN
SignTool=tcsign
SignedUninstaller=yes
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "czech"; MessagesFile: "compiler:Languages\Czech.isl"
Name: "dutch"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "hungarian"; MessagesFile: "compiler:Languages\Hungarian.isl"
Name: "slovak"; MessagesFile: "compiler:Languages\Slovak.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[CustomMessages]
; Disclaimer page chrome, localized per installer language; the disclaimer
; BODY itself intentionally stays English (single wording everywhere).
; Unprefixed entries are the English defaults / fallback.
DisclaimerCaption=Disclaimer
DisclaimerDescription=Please read the following important information before continuing
DisclaimerSubCaption=By continuing, you acknowledge the disclaimer below:
DisclaimerAccept=I understand and accept this disclaimer
czech.DisclaimerCaption=Prohlášení o vyloučení odpovědnosti
czech.DisclaimerDescription=Než budete pokračovat, přečtěte si prosím následující důležité informace
czech.DisclaimerSubCaption=Pokračováním berete na vědomí níže uvedené prohlášení:
czech.DisclaimerAccept=Rozumím a souhlasím s tímto prohlášením
dutch.DisclaimerCaption=Disclaimer
dutch.DisclaimerDescription=Lees de volgende belangrijke informatie voordat u verdergaat
dutch.DisclaimerSubCaption=Door verder te gaan, erkent u de onderstaande disclaimer:
dutch.DisclaimerAccept=Ik begrijp en aanvaard deze disclaimer
french.DisclaimerCaption=Avertissement
french.DisclaimerDescription=Veuillez lire les informations importantes suivantes avant de continuer
french.DisclaimerSubCaption=En continuant, vous reconnaissez l'avertissement ci-dessous :
french.DisclaimerAccept=Je comprends et j'accepte cet avertissement
german.DisclaimerCaption=Haftungsausschluss
german.DisclaimerDescription=Bitte lesen Sie die folgenden wichtigen Informationen, bevor Sie fortfahren
german.DisclaimerSubCaption=Indem Sie fortfahren, erkennen Sie den nachstehenden Haftungsausschluss an:
german.DisclaimerAccept=Ich habe den Haftungsausschluss verstanden und akzeptiere ihn
hungarian.DisclaimerCaption=Felelősségkizáró nyilatkozat
hungarian.DisclaimerDescription=Kérjük, olvassa el az alábbi fontos információkat, mielőtt folytatná
hungarian.DisclaimerSubCaption=A folytatással tudomásul veszi az alábbi nyilatkozatot:
hungarian.DisclaimerAccept=Megértettem és elfogadom ezt a nyilatkozatot
slovak.DisclaimerCaption=Vyhlásenie o vylúčení zodpovednosti
slovak.DisclaimerDescription=Skôr než budete pokračovať, prečítajte si nasledujúce dôležité informácie
slovak.DisclaimerSubCaption=Pokračovaním beriete na vedomie nižšie uvedené vyhlásenie:
slovak.DisclaimerAccept=Rozumiem a súhlasím s týmto vyhlásením
spanish.DisclaimerCaption=Descargo de responsabilidad
spanish.DisclaimerDescription=Lea la siguiente información importante antes de continuar
spanish.DisclaimerSubCaption=Al continuar, usted acepta el siguiente descargo de responsabilidad:
spanish.DisclaimerAccept=Entiendo y acepto este descargo de responsabilidad

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\build\tandemcommander\Release_x64\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
; Feature 050 (FR-014): never package linker byproducts, even if a stale
; build tree still contains them (the release build keeps the tree clean
; on its own - this Excludes is an independent safety net).
Source: "..\build\tandemcommander\Release_x64\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "*.pdb,*.lib,*.exp"
; Feature 441: the licence texts, the same set as the portable ZIP
; (tools\portable\make_portable_zip.py licence_files()): the GPL text, the
; third-party notice and every licence it refers to - among them the GNU LGPL 2.1
; and 7-Zip's own licence for plugins\7zip\7za.dll. A missing source fails the
; compile. The uninstaller removes them like every other installed file.
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\doc\third_party.txt"; DestDir: "{app}\doc"; Flags: ignoreversion
Source: "..\doc\license\*.txt"; DestDir: "{app}\doc\license"; Flags: ignoreversion
Source: "..\src\plugins\7zip\7za\DOC\copying.txt"; DestDir: "{app}\doc\license"; DestName: "license_lgpl21.txt"; Flags: ignoreversion
Source: "..\src\plugins\7zip\7za\DOC\License.txt"; DestDir: "{app}\doc\license"; DestName: "7zip_license.txt"; Flags: ignoreversion
; NOTE: Don't use "Flags: ignoreversion" on any shared system files

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent

[Code]
{ AI disclaimer page: shown right after the GPL license page and gated by a
  checkbox - Next stays disabled until the user explicitly accepts. The page
  chrome (title, subtitle, checkbox) is localized via [CustomMessages]; the
  disclaimer body itself intentionally stays English.

  Feature 072: the WizardSilent guard in CurPageChanged is load-bearing, not a
  nicety. A silent install still traverses the wizard pages, so disabling the
  Next button there aborted Setup outright - "Failed to proceed to next wizard
  page", exit code 1. /VERYSILENT and /SILENT installs had therefore been
  impossible since this page was introduced in feature 050, which is what made
  winget's Installation Validation reject the package. With the guard, a silent
  install skips the page exactly as it skips the license page. }
var
  DisclaimerPage: TOutputMsgMemoWizardPage;
  DisclaimerAcceptedCheck: TNewCheckBox;

procedure DisclaimerCheckClick(Sender: TObject);
begin
  WizardForm.NextButton.Enabled := DisclaimerAcceptedCheck.Checked;
end;

procedure InitializeWizard;
begin
  DisclaimerPage := CreateOutputMsgMemoPage(wpLicense,
    CustomMessage('DisclaimerCaption'),
    CustomMessage('DisclaimerDescription'),
    CustomMessage('DisclaimerSubCaption'),
    'DISCLAIMER' + #13#10 + #13#10 +
    'Tandem Commander was created using AI-assisted, agentic software ' +
    'development. Large portions of its source code, documentation, and ' +
    'release tooling were produced by AI agents following a spec-driven ' +
    'process, under human direction and review.' + #13#10 + #13#10 +
    'This software is provided "AS IS", without warranty of any kind, ' +
    'express or implied. The author assumes NO responsibility or liability ' +
    'for the use of this software, or for any damage or data loss that may ' +
    'result from it. You install and use this software entirely AT YOUR ' +
    'OWN RISK.' + #13#10 + #13#10 +
    'If you do not agree with these terms, please cancel the installation.');

  { make room for the acceptance checkbox below the memo }
  DisclaimerPage.RichEditViewer.Height :=
    DisclaimerPage.RichEditViewer.Height - ScaleY(28);

  DisclaimerAcceptedCheck := TNewCheckBox.Create(DisclaimerPage);
  DisclaimerAcceptedCheck.Parent := DisclaimerPage.Surface;
  DisclaimerAcceptedCheck.Left := DisclaimerPage.RichEditViewer.Left;
  DisclaimerAcceptedCheck.Top := DisclaimerPage.RichEditViewer.Top +
    DisclaimerPage.RichEditViewer.Height + ScaleY(8);
  DisclaimerAcceptedCheck.Width := DisclaimerPage.RichEditViewer.Width;
  DisclaimerAcceptedCheck.Height := ScaleY(17);
  DisclaimerAcceptedCheck.Caption := CustomMessage('DisclaimerAccept');
  DisclaimerAcceptedCheck.Checked := False;
  DisclaimerAcceptedCheck.OnClick := @DisclaimerCheckClick;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  if (CurPageID = DisclaimerPage.ID) and not WizardSilent then
    WizardForm.NextButton.Enabled := DisclaimerAcceptedCheck.Checked;
end;

{ Feature 080: remove the crash-reporting helper that releases up to 0.1.7
  shipped in the utils folder and feature 079 dropped from the product. (No
  curly braces inside this comment - one would end it.) Setup never
  deletes a file merely because it stopped shipping it, so every installation
  upgraded from 0.1.7 kept salmon.exe - the file antivirus engines flag.

  DO NOT move this into [InstallDelete]. Entries of that section are registered
  with the Restart Manager exactly like [Files], and a 0.1.7 that is still
  running has its helper running too: a process WITHOUT A WINDOW, which the
  Restart Manager cannot close - and when its list contains such a process it
  fails the whole list at once, without asking the main program at all. Setup
  then hits "file in use", /SUPPRESSMSGBOXES answers Abort, exit code 5, rollback.
  That is precisely why every update over a running 0.1.7 failed (the package
  contained salmon.exe), and an [InstallDelete] entry brings it back - measured:
  specs/080-restart-manager-upgrade/research.md R8.

  Here, after the files are installed, the old program has been closed and its
  helper - which watches its parent - has ended with it. A short retry covers a
  helper that is slow to die. Whatever happens, the installation never fails
  over this and nothing is shown; the uninstaller removes the file in any case,
  because the uninstall log is cumulative. }
procedure RemoveStaleCrashReporter;
var
  FileName: String;
  Attempt: Integer;
begin
  FileName := ExpandConstant('{app}\utils\salmon.exe');
  if not FileExists(FileName) then
    exit;
  for Attempt := 1 to 10 do
  begin
    if DeleteFile(FileName) then
    begin
      Log('Feature 080: removed the obsolete crash-reporting helper: ' + FileName);
      exit;
    end;
    Sleep(500);
  end;
  Log('Feature 080: the obsolete crash-reporting helper could not be deleted and was left behind: ' + FileName);
end;

{ Feature 087: 7zwrapper.dll, a helper of the 7zip plug-in that nothing ever
  loaded, left the product with the 7-Zip 26.03 engine; releases up to 0.1.8
  shipped it. Removed here for the same reason and in the same way as the crash
  reporter above - not in [InstallDelete], so that the Restart Manager list stays
  exactly what [Files] needs. Nothing loads the file, so one attempt is enough;
  a failure is only logged. }
procedure RemoveStale7zWrapper;
var
  FileName: String;
begin
  FileName := ExpandConstant('{app}\plugins\7zip\7zwrapper.dll');
  if not FileExists(FileName) then
    exit;
  if DeleteFile(FileName) then
    Log('Feature 087: removed the obsolete 7zip plug-in helper: ' + FileName)
  else
    Log('Feature 087: the obsolete 7zip plug-in helper could not be deleted and was left behind: ' + FileName);
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    RemoveStaleCrashReporter;
    RemoveStale7zWrapper;
  end;
end;

