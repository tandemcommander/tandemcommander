# Research - 521 plugin code-page calls

## R1 - How the guard reaches a plug-in

- Decision: the plug-in's own `precomp.h` includes `src/common/salnocpcalls.h` last.
- Rationale: `#pragma deprecated` must follow every declaration of a listed name (a later declaration
  is itself a use); a forced include (`/FI`) is processed before the source's first line, so the
  Windows headers would be read before the plug-in's own macros (`WIN32_LEAN_AND_MEAN`,
  `_WIN32_WINNT`) and before `winsock2.h` in FTP / SFTP (winsock redefinitions).
- Alternatives: `/FI` from `plugin_base.props` (rejected above; also changes the SDK sheet used by
  other authors); a per-plug-in property sheet with `/FI` (same ordering problem).

## R2 - What is built and shipped

- `src/vcxproj/salamand.sln`, x64 configurations: the on plug-ins, `fcremote` (filecomp),
  `tcgitaskpass` (gitclient, `UNICODE`), the vendored `7za`, `exif`, `sqlite`; off plug-ins are
  removed from the build by `salamand.gen.slnf` (`gen_plugins_filter.ps1`). Not in x64: `salextx64`,
  `salextx86`, `salopen`, `zip2sfx`, `sfx7zip`, `setup`, `remove`, `translator`, `tserver`.
- Only `salamand.vcxproj` differs between the installed and the portable edition
  (`src/Directory.Build.props`, `TC_PORTABLE`); plug-ins ask at run time.

## R3 - First compile with the guard (Debug x64, `build.cmd`, 2026-12-21)

183 distinct C4995 sites (list: `evidence/c4995_debug_before.txt`): shared plug-in code 34 (30 of them
the Debug handle tracker `mhandles.cpp`), ftp 30, undelete 20 (10 in `library/os.h`), dbviewer 18,
pictview 16, renamer 13, regedt 9, zip 9, checksum 6, codeview 5, diskmap 5, mdview 4, portables 4,
filecomp 3, folders 2, 7zip / gitclient / peviewer / sftp / uniso 1 each, tar and uncab 0. No other
error. A failed precompiled header (undelete `os.h`, diskmap headers) hides the sites of the rest of
that plug-in: the count is a lower bound until those headers are fixed.

## R4 - Exceptions of 520 that a plug-in reuses

- The Debug handle tracker's twins are marked as in `src/common/handles.cpp`.
- The code-page services of the core for older plug-ins stay in the core (520, marked).
