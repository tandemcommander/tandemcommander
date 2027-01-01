@echo off
setlocal enabledelayedexpansion

:: Feature 535: started from PowerShell 7 this process inherits its module path, with which Windows
:: PowerShell 5.1 cannot load Get-AuthenticodeSignature or Cert: - signing failed after the whole build.
set "PSModulePath="

:: Open Salamander Build Script
:: Usage: build.cmd [rebuild] [release] [full] [sign] [setup]
::   (no args)       Incremental Debug x64 build
::   rebuild         Full clean + rebuild
::   release         Release x64 build
::   rebuild release Full clean + rebuild Release x64
::   full            Complete build: app + all plugins + language modules,
::                   plus runtime data files (conversion tables, toolbars,
::                   sample scripts) and plugins\plugins.ver so that all
::                   built plugins auto-register in Plugin Manager
::   sign            Release only: after the build, code-sign every shipped
::                   binary in the output tree (certificate + timestamp
::                   authority from tools\codesign\codesign.cfg) and verify
::                   them; without this argument nothing is ever signed
::   setup           Release only: after the build (and signing, if
::                   requested), compile the Inno Setup installer via
::                   setup\build_setup.cmd (signed iff 'sign' was given)
::   portable        Build the portable edition (feature 428) into
::                   <Config>_x64_portable next to the normal tree; with
::                   'full release' also the ZIP in setup\output\
::   dist            The whole release in one command (feature 428): the
::                   signed normal edition + installer, then the signed
::                   portable edition + ZIP; takes no other argument
::   help            Show this help message

if /i "%~1"=="help" goto :show_help
if /i "%~1"=="/?" goto :show_help
if /i "%~1"=="-h" goto :show_help

:: ============================================================
:: Parse arguments
:: ============================================================

set "BUILD_TARGET=build"
set "BUILD_CONFIG=Debug"
set "BUILD_PLATFORM=x64"
set "BUILD_FULL=0"
set "BUILD_SIGN=0"
set "BUILD_SETUP=0"
set "BUILD_PORTABLE=0"
set "BUILD_DIST=0"
set "BUILD_ARGC=0"

:: Parse all arguments (order-independent)
for %%a in (%*) do (
    set /a BUILD_ARGC+=1
    if /i "%%~a"=="rebuild" set "BUILD_TARGET=rebuild"
    if /i "%%~a"=="release" set "BUILD_CONFIG=Release"
    if /i "%%~a"=="full" set "BUILD_FULL=1"
    if /i "%%~a"=="sign" set "BUILD_SIGN=1"
    if /i "%%~a"=="setup" set "BUILD_SETUP=1"
    if /i "%%~a"=="portable" set "BUILD_PORTABLE=1"
    if /i "%%~a"=="dist" set "BUILD_DIST=1"
)

:: Feature 428: 'dist' is the whole release in one command and takes nothing else.
:: (Measured: an "exit /b 1" in a parenthesized block that also holds a "goto" returns 0 to the
:: caller - the error and the jump are therefore two separate statements.)
if "%BUILD_DIST%"=="1" if not "%BUILD_ARGC%"=="1" (
    echo ERROR: 'dist' takes no other arguments - it builds the complete signed release.
    echo   Example: build.cmd dist
    exit /b 1
)
if "%BUILD_DIST%"=="1" goto :dist

:: Feature 428: the portable edition. An installer packages the normal edition only, and a
:: Release portable build exists to make the ZIP, which needs the complete tree ('full').
if "%BUILD_PORTABLE%"=="1" if "%BUILD_SETUP%"=="1" (
    echo ERROR: an installer packages the normal edition; 'portable' and 'setup' cannot be combined.
    echo   Examples: build.cmd full release sign setup     ^(installer^)
    echo             build.cmd full release sign portable  ^(portable ZIP^)
    exit /b 1
)
if "%BUILD_PORTABLE%"=="1" if /i "%BUILD_CONFIG%"=="Release" if not "%BUILD_FULL%"=="1" (
    echo ERROR: the portable ZIP needs 'full' ^(plugins, languages, runtime data^).
    echo   Example: build.cmd full release portable
    exit /b 1
)
set "OUT_SUFFIX="
set "MSBUILD_EDITION="
set "LANGS_EDITION="
if "%BUILD_PORTABLE%"=="1" (
    set "OUT_SUFFIX=_portable"
    set "MSBUILD_EDITION=/p:TcEdition=portable"
    set "LANGS_EDITION=portable"
)

:: Code signing and the installer package the Release output; Debug builds
:: are never signed or shipped (feature 050). Reject early, before any work.
if "%BUILD_SIGN%"=="1" if /i not "%BUILD_CONFIG%"=="Release" (
    echo ERROR: 'sign' requires 'release' - Debug builds are never signed.
    echo   Example: build.cmd full release sign
    exit /b 1
)
if "%BUILD_SETUP%"=="1" if /i not "%BUILD_CONFIG%"=="Release" (
    echo ERROR: 'setup' requires 'release' - the installer packages the Release output.
    echo   Example: build.cmd full release sign setup
    exit /b 1
)

:: ============================================================
:: Prerequisite checks
:: ============================================================

set "PREREQ_FAIL=0"

:: Check OPENSAL_BUILD_DIR — default to .\build\ relative to this script
if not defined OPENSAL_BUILD_DIR (
    set "OPENSAL_BUILD_DIR=%~dp0build\"
    echo NOTE: OPENSAL_BUILD_DIR not set, defaulting to !OPENSAL_BUILD_DIR!
)

:: Locate Visual Studio 2022 via vswhere
set "MSBUILD_PATH="
set "VSWHERE="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

if not defined VSWHERE goto :no_vswhere

:: Use vswhere to find VS2022 with C++ workload
set "VS_INSTALL="
set "VS_TMP=%TEMP%\opensal_vs_install.txt"
"!VSWHERE!" -latest -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "!VS_TMP!" 2>nul
if exist "!VS_TMP!" (
    set /p VS_INSTALL=<"!VS_TMP!"
    del "!VS_TMP!" >nul 2>&1
)

if not defined VS_INSTALL (
    echo ERROR: Visual Studio 2022 with C++ Desktop workload not found.
    echo   Install Visual Studio 2022 from https://visualstudio.microsoft.com/downloads/
    echo   Ensure the "Desktop development with C++" workload is selected.
    set "PREREQ_FAIL=1"
    goto :prereq_done
)

set "MSBUILD_PATH=!VS_INSTALL!\Msbuild\Current\Bin\MSBuild.exe"
if not exist "!MSBUILD_PATH!" (
    echo ERROR: MSBuild.exe not found at expected path:
    echo   !MSBUILD_PATH!
    set "PREREQ_FAIL=1"
    set "MSBUILD_PATH="
)
goto :prereq_done

:no_vswhere
:: vswhere not found - try PATH fallback
where msbuild >nul 2>&1
if !errorlevel! equ 0 (
    set "MSBUILD_PATH=msbuild"
    echo NOTE: vswhere.exe not found. Using MSBuild from PATH.
    goto :prereq_done
)

:: Last resort: hardcoded Community path
set "MSBUILD_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community\Msbuild\Current\Bin\MSBuild.exe"
if exist "!MSBUILD_PATH!" (
    echo NOTE: Using hardcoded MSBuild path for Community edition.
    goto :prereq_done
)

echo ERROR: Cannot locate MSBuild. Neither vswhere.exe nor MSBuild in PATH found.
echo   Install Visual Studio 2022 from https://visualstudio.microsoft.com/downloads/
set "PREREQ_FAIL=1"
set "MSBUILD_PATH="

:prereq_done

if "%PREREQ_FAIL%"=="1" (
    echo.
    echo Prerequisites check FAILED. Fix the issues above and try again.
    exit /b 1
)

:: ============================================================
:: Plugin build policy (plugins.cfg)
:: ============================================================
:: Validate plugins.cfg (repo root), generate the solution filter
:: src\vcxproj\salamand.gen.slnf that excludes disabled plugins from
:: the MSBuild solution build, and reconcile the output plugins
:: directory with the policy: stale outputs of disabled or removed
:: plugins are deleted and plugins.ver is filtered down to the enabled
:: set. Any validation error (missing file, syntax error, unknown or
:: duplicate entry, unlisted plugin) stops the build before MSBuild
:: runs. See specs\007-plugin-build-policy\ for the contract.

set "OUT_DIR=%OPENSAL_BUILD_DIR%tandemcommander\%BUILD_CONFIG%_%BUILD_PLATFORM%%OUT_SUFFIX%"
set "PLUGINS_STAGE_LOG=%TEMP%\opensal_plugins_stage.txt"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0src\vcxproj\gen_plugins_filter.ps1" -Config "%~dp0plugins.cfg" -Solution "%~dp0src\vcxproj\salamand.sln" -OutSlnf "%~dp0src\vcxproj\salamand.gen.slnf" -PluginsRoot "%~dp0src\plugins" -OutputPluginsDir "%OUT_DIR%\plugins" > "%PLUGINS_STAGE_LOG%" 2>&1
set "PLUGINS_STAGE_EXIT=%errorlevel%"
type "%PLUGINS_STAGE_LOG%"
set "ENABLED_COUNT="
for /f "tokens=2" %%n in ('findstr /b /c:"Plugins:" "%PLUGINS_STAGE_LOG%"') do set "ENABLED_COUNT=%%n"
del "%PLUGINS_STAGE_LOG%" >nul 2>&1
if not "%PLUGINS_STAGE_EXIT%"=="0" (
    echo.
    echo Plugin policy check FAILED. Fix plugins.cfg and try again.
    exit /b 1
)

:: ============================================================
:: Language build policy (translations\languages.cfg)
:: ============================================================
:: Validate the shipped-language registry and reconcile the build
:: output with it: every .slg that does not belong to a language
:: marked "enabled = on" is deleted, so switching a language off
:: takes effect on the next build instead of requiring a clean one.
::
:: This runs on EVERY build, not only full builds. Language modules
:: are produced by build_langs (called from :populate_runtime, i.e.
:: full builds only), but stale ones must be removed regardless --
:: the product enumerates lang\*.slg from disk, so a leftover file
:: means a disabled language is still offered to the user.
:: See specs\039-language-build-policy\ for the contract.

set "LANGS_STAGE_LOG=%TEMP%\opensal_langs_stage.txt"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0src\vcxproj\lang_policy.ps1" -Config "%~dp0translations\languages.cfg" -TranslationsRoot "%~dp0translations" -OutputRoot "%OUT_DIR%" > "%LANGS_STAGE_LOG%" 2>&1
set "LANGS_STAGE_EXIT=%errorlevel%"
type "%LANGS_STAGE_LOG%"
set "ENABLED_LANGS=0"
set "DISABLED_LANGS=0"
for /f "tokens=2,4" %%n in ('findstr /b /c:"Languages:" "%LANGS_STAGE_LOG%"') do (
    set "ENABLED_LANGS=%%n"
    set "DISABLED_LANGS=%%o"
)
del "%LANGS_STAGE_LOG%" >nul 2>&1
if not "%LANGS_STAGE_EXIT%"=="0" (
    echo.
    echo Language policy check FAILED. Fix translations\languages.cfg and try again.
    exit /b 1
)
set /a REGISTERED_LANGS=ENABLED_LANGS+DISABLED_LANGS

:: ============================================================
:: Removed helper cleanup (feature 079)
:: ============================================================
:: The crash reporter utils\salmon.exe was removed from the solution.
:: MSBuild "rebuild" only cleans projects that are still in the
:: solution, so an older output tree would keep the stale binary --
:: and the installer packages the tree recursively, i.e. it would
:: ship it. Delete it here on every build, like stale plugin outputs.
if exist "%OUT_DIR%\utils\salmon.exe" (
    del /f /q "%OUT_DIR%\utils\salmon.exe" >nul 2>&1
    echo Reconcile: removed stale utils\salmon.exe ^(crash reporter removed in feature 079^)
)
if exist "%OUT_DIR%\utils\salmon.pdb" del /f /q "%OUT_DIR%\utils\salmon.pdb" >nul 2>&1
if exist "%OUT_DIR%\plugins\Intermediate\salmon" rmdir /s /q "%OUT_DIR%\plugins\Intermediate\salmon" >nul 2>&1
if exist "%OUT_DIR%\Intermediate\salmoncl.obj" del /f /q "%OUT_DIR%\Intermediate\salmoncl.obj" >nul 2>&1
:: Feature 087: the 7zwrapper.dll helper (no caller) left the solution with the
:: 7-Zip 26.03 engine - same reason as above.
if exist "%OUT_DIR%\plugins\7zip\7zwrapper.dll" (
    del /f /q "%OUT_DIR%\plugins\7zip\7zwrapper.dll" >nul 2>&1
    echo Reconcile: removed stale plugins\7zip\7zwrapper.dll ^(helper removed in feature 087^)
)
for %%x in (exp lib pdb) do if exist "%OUT_DIR%\plugins\7zip\7zwrapper.%%x" del /f /q "%OUT_DIR%\plugins\7zip\7zwrapper.%%x" >nul 2>&1
if exist "%OUT_DIR%\plugins\7zip\Intermediate\7zwrapper" rmdir /s /q "%OUT_DIR%\plugins\7zip\Intermediate\7zwrapper" >nul 2>&1

:: ============================================================
:: File-name display-encoding guard (feature 042)
:: ============================================================
:: Fails the build when a file name would be destroyed on its way
:: to the screen. Three patterns, each one a defect users reported:
::   * a name converted through the legacy code page (lossy: one '?'
::     per UTF-16 unit, so an emoji costs two)
::   * a name composed into a LoadStr() template (mixed encoding, so
::     CMessageBox drops the whole message to its legacy path and the
::     name becomes mojibake)
::   * an LVN_GETDISPINFOW handler in a dialog that never sends
::     NF_REQUERY, i.e. a handler that can never run
::
:: This class was reported twice on different surfaces, so it is
:: checked mechanically rather than left to review. A site that is
:: genuinely fine is annotated in place:
::     // encoding-check: allow <rule-id> - <reason>
:: See specs\042-fix-find-results-encoding\ for the contract.

where python >nul 2>&1
if errorlevel 1 (
    echo.
    echo Encoding guard FAILED - python is not on PATH.
    echo Python 3.x is a build prerequisite: the display-encoding guard
    echo ^(tools\check_encoding.py^) must run on every build. A guard that can
    echo silently not run is not a guard - feature 052 shipped a defect while
    echo the guard reported "SKIPPED". Install Python and re-run the build.
    exit /b 1
)
python "%~dp0tools\check_encoding.py" --strict > "%TEMP%\opensal_encguard.txt" 2>&1
if errorlevel 1 (
    type "%TEMP%\opensal_encguard.txt"
    del "%TEMP%\opensal_encguard.txt" >nul 2>&1
    echo.
    echo Encoding guard FAILED - a file name would be destroyed before it is drawn.
    exit /b 1
)
del "%TEMP%\opensal_encguard.txt" >nul 2>&1

:: Feature 522: the same guard for the shipped plug-ins - a finding in a source that a project of a
:: plug-in that is on in plugins.cfg compiles fails the build; the off plug-ins stay a report
:: (python tools\check_encoding.py --plugins).
python "%~dp0tools\check_encoding.py" --plugins --strict > "%TEMP%\opensal_encguard_pl.txt" 2>&1
if errorlevel 1 (
    type "%TEMP%\opensal_encguard_pl.txt"
    del "%TEMP%\opensal_encguard_pl.txt" >nul 2>&1
    echo.
    echo Plug-in encoding guard FAILED - a shipped plug-in would show or store a name in the wrong encoding ^(feature 522^).
    exit /b 1
)
del "%TEMP%\opensal_encguard_pl.txt" >nul 2>&1

:: Feature 520: the core never calls a code-page Windows file function - the compiler refuses
:: them (src\common\salnocpcalls.h); this check refuses what it cannot see: an exception without
:: its reason, another way to switch C4995 off, SHCNF_PATH and the like. 'full' also proves the
:: compiler refuses an added call (the negative control after the build).
python "%~dp0tools\check_cp_calls.py"
if errorlevel 1 (
    echo.
    echo Code-page call check FAILED - see the lines above ^(feature 520^).
    exit /b 1
)

:: Feature 527: the services of the plug-in interface that give or take code-page text stay for plug-ins
:: built earlier; no plug-in of the tree (shipped, switched off or sample) calls one that has a UTF-8 or
:: UTF-16 replacement.
python "%~dp0tools\check_plugin_services.py"
if errorlevel 1 (
    echo.
    echo Plug-in services check FAILED - see the lines above ^(feature 527^).
    exit /b 1
)

:: Feature 545: Windows and the shell read a name ending with a dot or a space as another name, so a shipped
:: plug-in gives them the exact form of a path (\\?\) or refuses the name; a place that may take a plain path is
:: marked "// plain path: <reason>".
python "%~dp0tools\check_plain_paths.py"
if errorlevel 1 (
    echo.
    echo Plain path check FAILED - see the lines above ^(feature 545^).
    exit /b 1
)

:: Feature 546: the texts of the program travel as UTF-8 and are shown with the wide functions. The compiler
:: refuses the code-page functions (src\common\salnocptexts.h); this check refuses what it cannot see: SendMessage
:: with WM_SETTEXT, CB_ADDSTRING, ..., LoadStr, a code-page read without its reason "// code-page text: <reason>".
python "%~dp0tools\check_cp_texts.py"
if errorlevel 1 (
    echo.
    echo Code-page text check FAILED - see the lines above ^(feature 546^).
    exit /b 1
)

:: Feature 548: the product ships no manual, so no dialog, menu, key or call leads to one. A place that has to
:: stay for plug-ins built earlier is marked "// help way: <reason>".
python "%~dp0tools\check_help_ways.py"
if errorlevel 1 (
    echo.
    echo Help ways check FAILED - see the lines above ^(feature 548^).
    exit /b 1
)

:: Feature 569: the Configuration window follows its width - no control of its pages may run into another one
:: in any language (table src\cfgstretch.h).
python "%~dp0tools\test_cfg_stretch.py"
if errorlevel 1 (
    echo.
    echo Configuration page layout check FAILED - see the lines above ^(feature 569^).
    exit /b 1
)

:: Feature 552: Windows draws a title bar light unless the window asks for the dark one. A new window with a title
:: bar calls ThemeApplyToTopLevel (a dialog: ThemeApplyToDialog), or is marked "// title theme: <reason>".
python "%~dp0tools\check_dark_titles.py"
if errorlevel 1 (
    echo.
    echo Dark title bar check FAILED - see the lines above ^(feature 552^).
    exit /b 1
)

:: Feature 560: a library is loaded from a named place (System32, or our own by its full path), never searched
:: for; src\manifest_release.xml names the runtime files shipped beside the program. Marked places:
:: "// dll load: <reason>".
python "%~dp0tools\check_dll_loads.py"
if errorlevel 1 (
    echo.
    echo Library load check FAILED - see the lines above ^(feature 560^).
    exit /b 1
)

:: Feature 570: every text of the interface is in Segoe UI and follows the text size of Windows up to 150 %; no old
:: face, no stock font, no dialog of a fixed text size. Marked places: "// ui font: <reason>".
python "%~dp0tools\check_ui_fonts.py"
if errorlevel 1 (
    echo.
    echo Interface font check FAILED - see the lines above ^(feature 570^).
    exit /b 1
)

:: Feature 560: the list of the third-party parts (tools\sbom\components.json) agrees with the sources and
:: doc\third_party.txt; the SBOM of a release is made from it.
python "%~dp0tools\sbom\sbom.py" check
if errorlevel 1 (
    echo.
    echo Third-party list check FAILED - see the lines above and tools\sbom\README.md ^(feature 560^).
    exit /b 1
)

:: Feature 525: a user's path lives on the heap - the number of fixed path-sized buffers of the core
:: (tools\path_buffers.tsv) can only fall, and none of the long-path size is on the stack.
python "%~dp0tools\check_path_buffers.py"
if errorlevel 1 (
    echo.
    echo Path buffer check FAILED - see the lines above ^(feature 525^).
    exit /b 1
)

:: Feature 543: a GUI probe takes a picture only through tools\probe_capture.ps1 - any other way can show
:: the real screen of the person at the computer in a committed picture; the scripts written before are
:: listed in tools\probe_captures.tsv and their number can only fall.
python "%~dp0tools\check_probe_captures.py"
if errorlevel 1 (
    echo.
    echo Probe capture check FAILED - see the lines above ^(feature 543^).
    exit /b 1
)

:: Feature 420: the program pins the signer of the installers it downloads; the pin must be the
:: certificate of tools\codesign\codesign.cfg, or every automatic update would be refused.
python "%~dp0tools\check_update_pin.py"
if errorlevel 1 (
    echo.
    echo Update signer pin FAILED - see the line above.
    exit /b 1
)

:: Feature 428: every project writes into the output tree of its edition - an output root
:: spelled without $(TcOutSuffix) would let the portable build overwrite the normal tree.
python "%~dp0tools\check_outdir_suffix.py"
if errorlevel 1 (
    echo.
    echo Output tree check FAILED - see the lines above.
    exit /b 1
)

:: Feature 428: the portable edition keeps its configuration in a private hive reached through
:: SalCfgBaseKey(); a configuration site that names HKEY_CURRENT_USER would write the user's
:: registry - every HKEY_CURRENT_USER of the core and (feature 443) of the plug-ins must be classified.
python "%~dp0tools\check_portable_regsites.py"
if errorlevel 1 (
    echo.
    echo Portable registry-site check FAILED - see the lines above.
    exit /b 1
)

:: Feature 441: the installer and the portable ZIP carry the same licence texts (the LGPL text
:: and 7-Zip's licence among them); a text added to only one of the two lists is reported here.
python "%~dp0tools\check_licence_files.py"
if errorlevel 1 (
    echo.
    echo Licence file check FAILED - see the lines above.
    exit /b 1
)

:: Feature 456: doc\third_party.txt names only files the packages carry (no source-tree licence
:: paths), and doc\license\codeview_third_party.txt holds a notice for every grammar and theme the
:: Code Viewer ships and matches its engine bundle (regenerate: tools\codeview\build_notices.py), and
:: doc\license\libssh_file_notices.txt matches the libssh sources (tools\build_vendored_notices.py).
python "%~dp0tools\check_third_party_notices.py"
if errorlevel 1 (
    echo.
    echo Third-party notice check FAILED - see the lines above.
    exit /b 1
)

:: Feature 532: the versions of the vendored zlib, SQLite, libssh and OpenSSL are the same in the sources, the
:: version resource, doc\third_party.txt, the architecture notes and PRIVACY.md.
python "%~dp0tools\check_vendored_versions.py"
if errorlevel 1 (
    echo.
    echo Vendored version check FAILED - see the lines above.
    exit /b 1
)

:: Feature 450 (GitHub #38): some WebView2 settings act on the whole engine data folder - a web
:: view that leaves reputation checking on makes every view wait on a name lookup and report its
:: address to SmartScreen. One function sets them and every creator of a web view must call it;
:: the engine's arguments and options have one definition each.
python "%~dp0tools\check_webview_settings.py"
if errorlevel 1 (
    echo.
    echo WebView2 settings check FAILED - see the lines above.
    exit /b 1
)

:: Feature 535: every outside action of the GitHub workflows is pinned to one commit - a tag or a
:: branch can be moved to other code.
python "%~dp0tools\check_workflow_pins.py"
if errorlevel 1 (
    echo.
    echo Workflow pin check FAILED - see the lines above.
    exit /b 1
)

:: ============================================================
:: Display build configuration
:: ============================================================

echo.
echo ============================================================
echo  Open Salamander Build
echo ============================================================
echo  Configuration : %BUILD_CONFIG% %BUILD_PLATFORM%
if "%BUILD_PORTABLE%"=="1" echo  Edition       : portable ^(TcEdition=portable, feature 428^)
echo  Mode          : %BUILD_TARGET%
echo  Plugin policy : %ENABLED_COUNT% plugins enabled ^(plugins.cfg^)
echo  Lang policy   : %ENABLED_LANGS% of %REGISTERED_LANGS% languages enabled ^(languages.cfg^)
if "%BUILD_FULL%"=="1" echo  Full build    : runtime data files + plugins.ver
if "%BUILD_SIGN%"=="1" echo  Code signing  : requested ^(tools\codesign\codesign.cfg^)
if "%BUILD_SETUP%"=="1" echo  Installer     : requested ^(setup\build_setup.cmd^)
echo  Output        : %OUT_DIR%\
echo  MSBuild       : %MSBUILD_PATH%
echo ============================================================
echo.

:: ============================================================
:: Run MSBuild
:: ============================================================

:: Record start time
set "START_TIME=%time%"

pushd "%~dp0src\vcxproj"

"%MSBUILD_PATH%" salamand.gen.slnf /t:%BUILD_TARGET% "/p:Configuration=%BUILD_CONFIG%" /p:Platform=%BUILD_PLATFORM% %MSBUILD_EDITION% /m:%NUMBER_OF_PROCESSORS%

set "BUILD_EXIT=%errorlevel%"

popd

:: Feature 457: the Git Client asks for passwords through its own program next to the plug-in
:: (built by tcgitaskpass.vcxproj into the plug-in's folder); a plug-in shipped without it would
:: fall back to Git's "terminal prompts disabled"
if %BUILD_EXIT% equ 0 if exist "%OUT_DIR%\plugins\gitclient\gitclient.spl" if not exist "%OUT_DIR%\plugins\gitclient\tcgitaskpass.exe" (
    echo ERROR: plugins\gitclient\tcgitaskpass.exe is missing - the Git Client cannot ask for passwords without it.
    set "BUILD_EXIT=1"
)

:: Feature 520: a full build proves with the core's own compile command and precompiled header
:: that one added code-page call fails with C4995 and a marked one compiles
if %BUILD_EXIT% equ 0 if "%BUILD_FULL%"=="1" (
    set "CP_NEG_ARGS=--config %BUILD_CONFIG%"
    if "%BUILD_PORTABLE%"=="1" set "CP_NEG_ARGS=!CP_NEG_ARGS! --portable"
    python "%~dp0tools\check_cp_calls.py" --negative-control !CP_NEG_ARGS!
    if errorlevel 1 (
        echo ERROR: the compiler does not refuse a code-page Windows file call in the core ^(feature 520^).
        set "BUILD_EXIT=1"
    )
)

:: Full build: copy runtime data files and generate plugins.ver
if %BUILD_EXIT% equ 0 if "%BUILD_FULL%"=="1" (
    call :populate_runtime
    if errorlevel 1 set "BUILD_EXIT=1"
)

:: Non-full builds: if an earlier full build created plugins.ver, keep it in
:: sync with the enabled set (a plugin re-enabled in plugins.cfg must be
:: registered again for auto-install; disabled entries were already removed
:: by the policy stage reconciliation)
if %BUILD_EXIT% equ 0 if not "%BUILD_FULL%"=="1" if exist "%OUT_DIR%\plugins\plugins.ver" (
    call :gen_plugins_ver
    if errorlevel 1 set "BUILD_EXIT=1"
)

:: Release only (feature 077): ship the Visual C++ runtime application-locally.
:: Every shipped module links the CRT dynamically; a machine without the
:: redistributable could install the product but not start it. The helper
:: copies vcruntime140/vcruntime140_1/msvcp140/concrt140 from the located
:: Visual Studio installation into the tree root, then the closure check
:: proves that every runtime import of every shipped PE resolves inside the
:: tree. Both full and incremental Release builds run it, so a Release tree is
:: never left without the runtime; Debug trees (debug CRT, never shipped)
:: are untouched. See specs\077-fix-antivirus-findings\contracts\runtime-deployment.md
set "RUNTIME_RESULT="
if %BUILD_EXIT% equ 0 if /i "%BUILD_CONFIG%"=="Release" (
    set "VCRT_VS=!VS_INSTALL!"
    if not defined VCRT_VS if defined VCToolsRedistDir set "VCRT_VS=%VCToolsRedistDir%\..\..\.."
    echo.
    call "%~dp0src\vcxproj\copy_vc_runtime.cmd" "!VCRT_VS!" "%OUT_DIR%"
    if errorlevel 1 (
        echo ERROR: Visual C++ runtime check failed - the release tree is incomplete.
        set "BUILD_EXIT=1"
    ) else (
        python "%~dp0tools\check_runtime_deps.py" "%OUT_DIR%"
        if errorlevel 1 (
            echo ERROR: Visual C++ runtime check failed - a shipped module imports a runtime library that is not in the tree.
            set "BUILD_EXIT=1"
        ) else (
            set "RUNTIME_RESULT=4 file(s) shipped, closure OK"
        )
    )
)

:: Release only: every shipped binary has the protections the linker and compiler are asked for (feature 560,
:: src\Directory.Build.targets) - ASLR, high-entropy ASLR, DEP, CFG, shadow stacks, stack cookies, imports from
:: System32.
if %BUILD_EXIT% equ 0 if /i "%BUILD_CONFIG%"=="Release" (
    python "%~dp0tools\check_binary_hardening.py" "%OUT_DIR%"
    if errorlevel 1 (
        echo ERROR: Binary hardening check failed - a shipped binary lacks a protection, see the lines above.
        set "BUILD_EXIT=1"
    )
)

:: Full Release only: the files the third-party list names are in the tree (feature 560)
if %BUILD_EXIT% equ 0 if "%BUILD_FULL%"=="1" if /i "%BUILD_CONFIG%"=="Release" (
    python "%~dp0tools\sbom\sbom.py" check --tree "%OUT_DIR%\."
    if errorlevel 1 (
        echo ERROR: Third-party list check failed for the output tree, see the lines above.
        set "BUILD_EXIT=1"
    )
)

:: Release only: keep the shipped output tree free of build scaffolding
:: (feature 023). Intermediates are relocated outside the tree by
:: src\Directory.Build.targets and saltests is not built in Release; this
:: removes any residual Intermediate\saltests directories a previous build
:: (e.g. an incremental build over a pre-existing tree) left behind.
if %BUILD_EXIT% equ 0 if /i "%BUILD_CONFIG%"=="Release" call :clean_release_tree

:: Code signing (feature 050): strictly on demand - only the 'sign' argument
:: triggers it. Signs every shipped PE artifact (*.exe, *.dll, *.spl, *.slg)
:: in the output tree with the certificate from tools\codesign\codesign.cfg,
:: timestamped, idempotently (already-signed files are skipped, files signed
:: by an old certificate are re-signed). Ends with a verification pass; any
:: failure fails the build.
set "SIGN_RESULT="
if %BUILD_EXIT% equ 0 if "%BUILD_SIGN%"=="1" (
    echo.
    echo Signing release output: %OUT_DIR%
    powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\codesign\sign_release.ps1" -Root "%OUT_DIR%"
    if errorlevel 1 (
        set "SIGN_RESULT=FAILED"
        set "BUILD_EXIT=1"
    ) else (
        set "SIGN_RESULT=OK"
    )
)

:: Portable package (feature 428): 'full release portable' ends with the ZIP, made after signing so
:: it carries the signed binaries (specs\428-portable-build\contracts\package-layout.md).
set "ZIP_RESULT="
if %BUILD_EXIT% equ 0 if "%BUILD_PORTABLE%"=="1" if /i "%BUILD_CONFIG%"=="Release" if "%BUILD_FULL%"=="1" (
    echo.
    python "%~dp0tools\portable\make_portable_zip.py" "%OUT_DIR%"
    if errorlevel 1 (
        set "ZIP_RESULT=FAILED"
        set "BUILD_EXIT=1"
    ) else (
        set "ZIP_RESULT=OK"
    )
)

:: Installer (feature 050, FR-015): 'setup' chains the Inno Setup compile
:: after a successful build - signed iff 'sign' was requested too.
set "SETUP_RESULT="
if %BUILD_EXIT% equ 0 if "%BUILD_SETUP%"=="1" (
    echo.
    if "%BUILD_SIGN%"=="1" (
        call "%~dp0setup\build_setup.cmd" sign
    ) else (
        call "%~dp0setup\build_setup.cmd"
    )
    if errorlevel 1 (
        set "SETUP_RESULT=FAILED"
        set "BUILD_EXIT=1"
    ) else (
        set "SETUP_RESULT=OK"
    )
)

:: Record end time
set "END_TIME=%time%"

:: ============================================================
:: Calculate duration
:: ============================================================

:: Parse start time (HH:MM:SS.CC). The "1%%a %% 100" form keeps set /a from
:: reading zero-padded tokens like "08"/"09" as (invalid) octal constants.
for /f "tokens=1-4 delims=:,." %%a in ("%START_TIME: =0%") do (
    set /a "START_S=(1%%a %% 100)*3600 + (1%%b %% 100)*60 + (1%%c %% 100)"
)

:: Parse end time
for /f "tokens=1-4 delims=:,." %%a in ("%END_TIME: =0%") do (
    set /a "END_S=(1%%a %% 100)*3600 + (1%%b %% 100)*60 + (1%%c %% 100)"
)

:: Handle midnight crossing
set /a "DURATION_S=END_S - START_S"
if %DURATION_S% lss 0 set /a "DURATION_S+=86400"

:: Format duration
set /a "DUR_M=DURATION_S / 60"
set /a "DUR_S=DURATION_S %% 60"

:: ============================================================
:: Build summary
:: ============================================================

echo.
echo ============================================================
if %BUILD_EXIT% equ 0 (
    echo  BUILD SUCCEEDED
) else (
    echo  BUILD FAILED  ^(exit code: %BUILD_EXIT%^)
)
echo  Configuration : %BUILD_CONFIG% %BUILD_PLATFORM%
echo  Duration      : %DUR_M% min %DUR_S% sec
echo  Output        : %OUT_DIR%\
if %BUILD_EXIT% equ 0 if "%BUILD_FULL%"=="1" (
    echo  Plugins       : %PLUG_COUNT% registered in plugins.ver ^(version %NEW_VER%^)
    echo  Languages     : %LANG_COUNT% language modules
)
if defined RUNTIME_RESULT echo  Runtime       : %RUNTIME_RESULT%
if defined SIGN_RESULT echo  Code signing  : %SIGN_RESULT%
if defined SETUP_RESULT echo  Installer     : %SETUP_RESULT% ^(setup\output\^)
if defined ZIP_RESULT echo  Portable ZIP  : %ZIP_RESULT% ^(where: the make_portable_zip line above^)
echo ============================================================
echo.

exit /b %BUILD_EXIT%

:: ============================================================
:: Full build: populate runtime layout
:: ============================================================
:: Copies runtime data files next to the built binaries and
:: generates plugins\plugins.ver (same format as the installer:
:: first line = version number, then "<version>:<relative .spl
:: path>" lines). On next start Salamander auto-installs every
:: entry newer than its registry counter and skips plugins it
:: already knows, so all built plugins appear in Plugin Manager.

:populate_runtime
set "OUT_DIR=%OPENSAL_BUILD_DIR%tandemcommander\%BUILD_CONFIG%_%BUILD_PLATFORM%%OUT_SUFFIX%"
echo.
echo Populating runtime layout: %OUT_DIR%

if not exist "%OUT_DIR%\plugins" if not "%ENABLED_COUNT%"=="0" (
    echo ERROR: Plugins output directory not found: !OUT_DIR!\plugins
    exit /b 1
)

:: Character conversion tables (viewer "Convert" feature)
for %%d in (centeuro cyrillic westeuro) do (
    robocopy "%~dp0convert\%%d" "%OUT_DIR%\convert\%%d" convert.cfg *.tab >nul
    if errorlevel 8 (
        echo ERROR: Failed to copy conversion tables: %%d
        exit /b 1
    )
)

:: Toolbar icons (/E: includes the dark\ override subdirectory, feature 029)
robocopy "%~dp0src\res\toolbars" "%OUT_DIR%\toolbars" /E >nul
if errorlevel 8 (
    echo ERROR: Failed to copy toolbar icons.
    exit /b 1
)
:: Fluent 2 icon set, the default (feature 416): iconsets\fluent\ with dark\ and LICENSE-fluent.txt
robocopy "%~dp0src\res\iconsets\fluent" "%OUT_DIR%\iconsets\fluent" /E >nul
if errorlevel 8 (
    echo ERROR: Failed to copy the Fluent 2 icon set.
    exit /b 1
)

:: Automation plugin: sample scripts (only when the plugin is built - see plugins.cfg)
if exist "%OUT_DIR%\plugins\automation\" (
    robocopy "%~dp0src\plugins\automation\sample-scripts" "%OUT_DIR%\plugins\automation\scripts" >nul
    if errorlevel 8 (
        echo ERROR: Failed to copy automation sample scripts.
        exit /b 1
    )
)

:: ZIP plugin: Zip2SFX configuration samples (only when the plugin is built - see plugins.cfg)
if exist "%OUT_DIR%\plugins\zip\" (
    robocopy "%~dp0src\plugins\zip\zip2sfx" "%OUT_DIR%\plugins\zip\zip2sfx" readme.txt sam_cz.set sample.set >nul
    if errorlevel 8 (
        echo ERROR: Failed to copy zip2sfx files.
        exit /b 1
    )
)

:: Generate plugins\plugins.ver (shared with the non-full sync path)
call :gen_plugins_ver
if errorlevel 1 exit /b 1

:: Build the translated language modules from the committed .slt files
:: (feature 038). The solution build above produces only english.slg per
:: module; this step turns each translation into its own .slg.
call "%~dp0src\vcxproj\build_langs.cmd" %BUILD_CONFIG% %LANGS_EDITION%
if errorlevel 1 (
    echo ERROR: language module build failed.
    exit /b 1
)

:: Count built language modules (.slg)
set "LANG_COUNT=0"
for /r "%OUT_DIR%" %%f in (*.slg) do (
    set "REL=%%f"
    if /i "!REL!"=="!REL:Intermediate=!" set /a LANG_COUNT+=1
)

echo   language modules built: %LANG_COUNT% ^(all shipped languages^)
echo.
echo   NOTE: unrar additionally needs unrar.dll at runtime ^(not in repo^);
echo         pictview runs on the built-in Windows imaging ^(WIC^)
echo         engine since feature 006.
exit /b 0

:: ============================================================
:: plugins.ver generation / sync
:: ============================================================
:: Writes plugins\plugins.ver from the .spl files actually present in
:: the output (which the policy stage has already reconciled with
:: plugins.cfg). The version number MUST increase monotonically across
:: ALL builds regardless of configuration: Salamander records the last
:: processed version in the registry (Configuration.LastPluginVer)
:: under a single key shared by Debug and Release of the same platform
:: (Software\Open Salamander\5.0). A version that is <= the recorded
:: one is silently skipped (plugins2.cpp) and the build's plugins never
:: auto-install into Plugin Manager - the symptom being "a freshly
:: built plugin is missing" after switching Debug<->Release. A
:: per-directory counter restarting at 1 caused exactly that. Use a
:: clock-based token (minutes since 2000-01-01, fits a 32-bit int until
:: ~4085) so every build strictly increases and escapes any value
:: already written to the registry by earlier builds.

:gen_plugins_ver
set "PLUG_DIR=%OUT_DIR%\plugins"
set "PLUG_VER=%PLUG_DIR%\plugins.ver"
set "PLUG_COUNT=0"
set "NEW_VER=0"
if "%ENABLED_COUNT%"=="0" (
    echo   plugin policy disables all plugins - skipping plugins.ver generation
    exit /b 0
)
set "NEW_VER="
for /f "usebackq delims=" %%v in (`powershell -NoProfile -Command "[int][math]::Floor(((Get-Date).ToUniversalTime() - [datetime]'2000-01-01').TotalMinutes)"`) do set "NEW_VER=%%v"
if not defined NEW_VER set "NEW_VER=1"
> "%PLUG_VER%" echo %NEW_VER%
for %%p in ("%PLUG_DIR%") do for /r "%PLUG_DIR%" %%f in (*.spl) do (
    set "REL=%%f"
    set "REL=!REL:%%~p\=!"
    if /i "!REL!"=="!REL:Intermediate=!" (
        >> "%PLUG_VER%" echo %NEW_VER%:!REL!
        set /a PLUG_COUNT+=1
    )
)

if %PLUG_COUNT% equ 0 (
    echo ERROR: No plugins ^(*.spl^) found in !PLUG_DIR! - plugins.cfg enables %ENABLED_COUNT%.
    exit /b 1
)
echo   plugins.ver version %NEW_VER%: %PLUG_COUNT% plugins registered for auto-install
exit /b 0

:: ============================================================
:: Release output tree cleanup (features 023 + 050)
:: ============================================================
:: Removes build scaffolding from the shipped Release output tree: any
:: directory named Intermediate (at any depth) and the saltests directory.
:: Safe for incremental builds - the live object/PCH cache is relocated to
:: %OPENSAL_BUILD_DIR%obj\ (outside %OUT_DIR%) by src\Directory.Build.targets,
:: so this sweep only ever deletes stale or empty scaffolding, never the live
:: cache. Release only; Debug intentionally keeps its Intermediate directories.
::
:: Feature 050 (FR-013): also deletes linker byproducts (*.pdb, *.lib, *.exp)
:: from the tree. New builds no longer put them there (Directory.Build.targets
:: redirects ImportLibrary/ProgramDatabaseFile into the relocated IntDir), so
:: this only cleans pre-existing trees and acts as a safety net - deleting
:: files the linker did not declare as outputs does not invalidate MSBuild's
:: up-to-date checks, unlike deleting live link outputs would.

:clean_release_tree
echo.
echo Cleaning release output tree ^(removing build scaffolding^): %OUT_DIR%
powershell -NoProfile -ExecutionPolicy Bypass -Command "$out='%OUT_DIR%'; if (Test-Path -LiteralPath $out) { Get-ChildItem -LiteralPath $out -Directory -Recurse -Force -Filter 'Intermediate' | Sort-Object { $_.FullName.Length } -Descending | ForEach-Object { if (Test-Path -LiteralPath $_.FullName) { Remove-Item -LiteralPath $_.FullName -Recurse -Force -ErrorAction SilentlyContinue } }; $st = Join-Path $out 'saltests'; if (Test-Path -LiteralPath $st) { Remove-Item -LiteralPath $st -Recurse -Force -ErrorAction SilentlyContinue }; Get-ChildItem -LiteralPath $out -Recurse -Force -File | Where-Object { '.pdb','.lib','.exp' -contains $_.Extension.ToLower() } | Remove-Item -Force -ErrorAction SilentlyContinue }"
exit /b 0

:: ============================================================
:: dist: the whole release in one command (feature 428)
:: ============================================================
:: 1. refuses without a signing certificate (a release is never unsigned);
:: 2. the normal edition, signed, with the signed installer
::    (= build.cmd full release rebuild sign setup);
:: 3. the portable edition, signed, with the signed ZIP
::    (= build.cmd full release rebuild sign portable);
:: 4. the SBOM, the list of the third-party parts (feature 560, tools\sbom);
:: stops at the first failure, removes a release file the failing step left behind, and at the
:: end lists the release files with size and SHA-256 (tools\portable\dist_summary.py).
:: See specs\428-portable-build\contracts\build-cli.md.

:dist
findstr /r /i /c:"^ *thumbprint *= *[0-9a-f][0-9a-f]*" "%~dp0tools\codesign\codesign.cfg" >nul 2>&1
if errorlevel 1 (
    echo ERROR: 'dist' builds a signed release - tools\codesign\codesign.cfg names no certificate.
    exit /b 1
)
where python >nul 2>&1
if errorlevel 1 (
    echo ERROR: Python 3.x is a build prerequisite ^(not on PATH^).
    exit /b 1
)
if not defined OPENSAL_BUILD_DIR set "OPENSAL_BUILD_DIR=%~dp0build\"
python "%~dp0tools\portable\dist_summary.py" --start
if errorlevel 1 exit /b 1
echo.
echo ============================================================
echo  DIST step 1 of 3: normal edition + installer ^(full release rebuild sign setup^)
echo ============================================================
call "%~f0" full release rebuild sign setup
set "DIST_EXIT=%errorlevel%"
if not "%DIST_EXIT%"=="0" (
    python "%~dp0tools\portable\dist_summary.py" --remove-partial setup
    echo.
    echo DIST FAILED at step 1: normal edition + installer ^(exit code %DIST_EXIT%^)
    exit /b %DIST_EXIT%
)
echo.
echo ============================================================
echo  DIST step 2 of 3: portable edition + ZIP ^(full release rebuild sign portable^)
echo ============================================================
call "%~f0" full release rebuild sign portable
set "DIST_EXIT=%errorlevel%"
if not "%DIST_EXIT%"=="0" (
    python "%~dp0tools\portable\dist_summary.py" --remove-partial portable
    echo.
    echo DIST FAILED at step 2: portable edition + ZIP ^(exit code %DIST_EXIT%^)
    python "%~dp0tools\portable\dist_summary.py" --built-before-failure
    exit /b %DIST_EXIT%
)
echo.
echo DIST step 3 of 3: SBOM ^(tools\sbom\sbom.py generate^)
python "%~dp0tools\portable\dist_summary.py" --sbom
if errorlevel 1 (
    python "%~dp0tools\portable\dist_summary.py" --remove-partial sbom
    echo.
    echo DIST FAILED at step 3: SBOM
    python "%~dp0tools\portable\dist_summary.py" --built-before-failure
    exit /b 1
)
python "%~dp0tools\portable\dist_summary.py"
exit /b %errorlevel%

:: ============================================================
:: Help
:: ============================================================

:show_help
echo.
echo Open Salamander Build Script
echo.
echo Usage: build.cmd [command]
echo.
echo Commands:
echo   (none)           Incremental Debug x64 build (default)
echo   rebuild          Full clean + rebuild
echo   release          Release x64 build
echo   full             Complete build: app + all plugins + language modules,
echo                    plus runtime data files (conversion tables, toolbars,
echo                    sample scripts) and plugins\plugins.ver so that all
echo                    built plugins appear in Plugin Manager on next start
echo   sign             Release only: code-sign every shipped binary in the
echo                    output tree with the certificate configured in
echo                    tools\codesign\codesign.cfg (timestamped, verified);
echo                    idempotent - already-signed files are skipped
echo   setup            Release only: compile the Inno Setup installer after
echo                    the build (signed when 'sign' is also given)
echo   portable         The portable edition (no installation, no registry):
echo                    builds into ^<Config^>_x64_portable next to the normal
echo                    tree; 'full release portable' also makes the ZIP
echo                    setup\output\tandemcommander-^<ver^>-x64-portable.zip
echo                    (signed contents with 'sign'); not with 'setup'
echo   dist             The complete release in one command: the signed
echo                    installer and the signed portable ZIP; needs the
echo                    certificate of tools\codesign\codesign.cfg; no other
echo                    arguments
echo   help             Show this help message
echo.
echo   Arguments can be combined in any order.
echo.
echo Prerequisites:
echo   - Visual Studio 2022 with "Desktop development with C++" workload
echo   - Windows 10/11 SDK
echo   - OPENSAL_BUILD_DIR env var (optional, defaults to .\build\)
echo.
echo Examples:
echo   build.cmd                  Debug incremental build
echo   build.cmd release          Release incremental build
echo   build.cmd rebuild          Debug clean rebuild
echo   build.cmd rebuild release  Release clean rebuild
echo   build.cmd full             Complete Debug build (plugins in Plugin Manager)
echo   build.cmd full release     Complete Release build
echo   build.cmd full release sign        Complete signed Release build
echo   build.cmd full release sign setup  Complete signed release + installer
echo   build.cmd portable                 Debug portable edition (development)
echo   build.cmd full release sign portable  Signed portable edition + ZIP
echo   build.cmd dist                     The whole release: installer + ZIP
echo.
exit /b 0
