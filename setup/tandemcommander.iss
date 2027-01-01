#define MyAppName "Tandem Commander"
#define MyAppVersion "0.8.0"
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
; Feature 447: no licence page and no Ready to Install page. The licence texts
; are installed into the installation folder instead ([Files], feature 441) -
; the GPL asks for a copy of the licence with the program, not for an accepted
; wizard page. Without the Ready page Inno Setup does not relabel the last page
; before the installation, so CurPageChanged ([Code]) sets the Install caption.
DisableReadyPage=yes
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
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl"
; Feature 549: only Inno Setup 7 brings the Chinese texts; with version 6 the
; installer is made without them (the program has its Chinese either way).
#define ChineseIsl AddBackslash(CompilerPath) + "Languages\ChineseSimplified.isl"
#if FileExists(ChineseIsl)
#define HAVE_CHINESE
Name: "chinesesimplified"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"
#endif

[CustomMessages]
; Feature 534: %1 = the installed version, %2 = the version of this installer
english.NewerVersionInstalled=A newer version of {#MyAppName} (%1) is already installed.%n%nVersion %2 cannot be installed over it. To go back to the older version, uninstall {#MyAppName} first and then run this installer again.
czech.NewerVersionInstalled=Je již nainstalována novější verze programu {#MyAppName} (%1).%n%nVerzi %2 přes ni nelze nainstalovat. Chcete-li se vrátit ke starší verzi, program {#MyAppName} nejprve odinstalujte a potom tento instalátor spusťte znovu.
dutch.NewerVersionInstalled=Er is al een nieuwere versie van {#MyAppName} (%1) geïnstalleerd.%n%nVersie %2 kan niet over deze versie worden geïnstalleerd. Als u wilt terugkeren naar de oudere versie, verwijdert u eerst {#MyAppName} en start u daarna dit installatieprogramma opnieuw.
french.NewerVersionInstalled=Une version plus récente de {#MyAppName} (%1) est déjà installée.%n%nLa version %2 ne peut pas être installée par-dessus. Pour revenir à l'ancienne version, désinstallez d'abord {#MyAppName}, puis relancez ce programme d'installation.
german.NewerVersionInstalled=Eine neuere Version von {#MyAppName} (%1) ist bereits installiert.%n%nVersion %2 kann nicht darüber installiert werden. Wenn Sie zur älteren Version zurückkehren möchten, deinstallieren Sie zuerst {#MyAppName} und starten Sie dann dieses Installationsprogramm erneut.
hungarian.NewerVersionInstalled=A(z) {#MyAppName} újabb verziója (%1) már telepítve van.%n%nA(z) %2 verzió nem telepíthető fölé. Ha vissza szeretne térni a régebbi verzióhoz, először távolítsa el a(z) {#MyAppName} programot, majd futtassa újra ezt a telepítőt.
slovak.NewerVersionInstalled=Už je nainštalovaná novšia verzia programu {#MyAppName} (%1).%n%nVerziu %2 cez ňu nemožno nainštalovať. Ak sa chcete vrátiť k staršej verzii, program {#MyAppName} najprv odinštalujte a potom tento inštalátor spustite znova.
spanish.NewerVersionInstalled=Ya está instalada una versión más reciente de {#MyAppName} (%1).%n%nLa versión %2 no se puede instalar encima. Si desea volver a la versión anterior, desinstale primero {#MyAppName} y, a continuación, ejecute de nuevo este instalador.
russian.NewerVersionInstalled=Уже установлена более новая версия программы {#MyAppName} (%1).%n%nВерсию %2 нельзя установить поверх нее. Чтобы вернуться к старой версии, сначала удалите программу {#MyAppName}, а затем снова запустите этот установщик.
ukrainian.NewerVersionInstalled=Уже встановлено новішу версію програми {#MyAppName} (%1).%n%nВерсію %2 не можна встановити поверх неї. Щоб повернутися до старішої версії, спочатку видаліть програму {#MyAppName}, а потім знову запустіть цей інсталятор.
#ifdef HAVE_CHINESE
chinesesimplified.NewerVersionInstalled=已安装更新版本的 {#MyAppName} (%1)。%n%n无法用版本 %2 覆盖安装。若要恢复到旧版本，请先卸载 {#MyAppName}，然后重新运行此安装程序。
#endif

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\build\tandemcommander\Release_x64\{#MyAppExeName}"; DestDir: "{app}"; Flags: ignoreversion
; Feature 050 (FR-014): never package linker byproducts, even if a stale
; build tree still contains them (the release build keeps the tree clean
; on its own - this Excludes is an independent safety net).
Source: "..\build\tandemcommander\Release_x64\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "*.pdb,*.lib,*.exp"
; Feature 441: the licence texts, the same set as the portable ZIP
; (tools\portable\make_portable_zip.py licence_files()): the GPL text (version 3,
; feature 571 - the repository's LICENSE is the one of our source files), the
; third-party notice and every licence it refers to - among them the GNU LGPL 2.1
; and 7-Zip's own licence for plugins\7zip\7za.dll. A missing source fails the
; compile. The uninstaller removes them like every other installed file.
Source: "..\doc\license\license_gpl3.txt"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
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
{ Feature 447: the Ready to Install page is disabled ([Setup] DisableReadyPage),
  and Inno Setup then leaves the Next caption on the page before the
  installation - so it is set here. That page is Select Additional Tasks on a
  fresh install and on an update alike (the program group page is disabled, and
  an update skips the folder page). Only that page is touched: before this
  procedure runs, Inno Setup has already set every other page's caption itself
  (Install on wpReady - shown when no page came before it -, Finish on
  wpFinished and on a Preparing page that needs a restart, Next elsewhere), and
  the Inno Setup help's example for DisableReadyPage, which sets Next on every
  other page, would turn that restart page's Finish into Next. The caption is
  the active language's own (SetupMessage), so all [Languages] get it.

  Never add a page that disables the Next button without a "not WizardSilent"
  guard: a silent install still walks the pages, and a disabled Next aborts it
  with exit code 1 - every unattended install and the winget validation failed
  that way until 0.1.7 (feature 072, the AI disclaimer page that 447 removed). }
procedure CurPageChanged(CurPageID: Integer);
begin
  if CurPageID = wpSelectTasks then
    WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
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

{ Feature 534: an older version never replaces a newer one - the user (or a
  deployment) uninstalls first. Checked before anything is changed; False ends
  Setup with exit code 1. The entry read is the one of this run's install mode
  (HKA): an installation for all users and a per-user one are separate copies.
  An entry whose program is gone is no downgrade - its uninstaller may be gone
  too, so refusing would leave no way out - and neither is a version that is not
  a number. A silent run shows nothing, also without /SUPPRESSMSGBOXES: nobody
  would close the message of an unattended deployment. The reason is in the log. }
function InitializeSetup: Boolean;
var
  Key, Installed, Folder: String;
  InstalledVersion, ThisVersion: Int64;
begin
  Result := True;
  Key := ExpandConstant('Software\Microsoft\Windows\CurrentVersion\Uninstall\{#emit SetupSetting("AppId")}_is1');
  if not RegQueryStringValue(HKA, Key, 'DisplayVersion', Installed) then
    exit;
  if not StrToVersion(Installed, InstalledVersion) or
     not StrToVersion('{#MyAppVersion}', ThisVersion) then
  begin
    Log('Feature 534: the installed version cannot be compared: ' + Installed);
    exit;
  end;
  if ComparePackedVersion(InstalledVersion, ThisVersion) <= 0 then
    exit;
  if RegQueryStringValue(HKA, Key, 'InstallLocation', Folder) and (Folder <> '') and
     not FileExists(AddBackslash(Folder) + '{#MyAppExeName}') then
  begin
    Log('Feature 534: version ' + Installed + ' is registered, but its program is gone: ' + Folder);
    exit;
  end;
  Log('Feature 534: refused - version ' + Installed + ' is installed, this is the older {#MyAppVersion}');
  if not WizardSilent then
    MsgBox(FmtMessage(CustomMessage('NewerVersionInstalled'), [Installed, '{#MyAppVersion}']), mbCriticalError, MB_OK);
  Result := False;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then
  begin
    RemoveStaleCrashReporter;
    RemoveStale7zWrapper;
  end;
end;

