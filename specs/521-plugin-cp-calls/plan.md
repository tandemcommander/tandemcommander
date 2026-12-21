# Implementation Plan: The compiler refuses code-page Windows file calls in the plug-ins

**Branch**: `521-plugin-cp-calls` | **Date**: 2026-12-21 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/521-plugin-cp-calls/spec.md`

## Summary

Feature 520's list header `src/common/salnocpcalls.h` is included **last** by the precompiled header of
every shipped plug-in (on in `plugins.cfg`) and by the sources of the helpers `fcremote.exe` and
`tcgitaskpass.exe` and of the shell extension; C4995 then refuses every code-page ("A") Windows file
function there. The sites the compiler reports (measured: 183 distinct sites in the Debug build on the
first pass, plus whatever a failed precompiled header hid) are converted to the wide functions with the
plug-ins' existing WTF-8 helpers (`SplU8ToW*`, `salunicode`-style header-only rules), their code-page
fallbacks removed, or marked `#pragma warning(suppress : 4995) // code-page call: <reason>`.
`tools/check_cp_calls.py` extends its scan, its project checks (precompiled header includes the guard
last; no guarded source opts out without including it) and `--list` to the guarded projects, reports
the off plug-ins and the unbuilt projects without failing, and `--negative-control` also compiles a
scratch file through a shipped plug-in's recorded compile.

Maintainer decisions: both entries of the item are procedure decisions (never split; ten attempts /
ten reviews) - they govern the run, not the product; the run implements the item whole.

## Technical Context

**Language/Version**: C++ (`/std:c++latest`), C (shell extension), MSVC v143; Python 3 for the check
**Primary Dependencies**: Windows SDK; plug-in helpers `src/plugins/shared/splunicode.h`
(`SplU8ToW*`, `SplWToU8*`), the SDK services of the core (`SalGetFileAttributes`, ...); header-only
rules in `src/common/` the plug-ins already include
**Storage**: N/A
**Testing**: `tools/check_cp_calls.py` (+ `--self-test`, `--negative-control`), `saltests` for any new
pure rule, a hidden-desktop GUI probe for converted places with a visible effect
**Target Platform**: Windows 11 x64, Debug and Release (installed and portable build the same plug-in code)
**Project Type**: desktop application, plug-in DLLs (`.spl`) and helper programs
**Constraints**: plug-in ABI unchanged (`spl_*.h` interface not changed - maintainer-owned); shared
property sheets of the SDK unchanged; vendored code unchanged; behaviour of ASCII places unchanged;
never cut a path
**Scale/Scope**: ~190 sites in ~60 files of 20 plug-ins and the shared plug-in code

## Constitution Check

- I Build reproducibility: same header and script; no new dependency. PASS
- II Backward compatibility: no setting, file format or plug-in interface change; the code-page
  services an older plug-in may use stay (they live in the core, already marked by 520). PASS
- III Incremental modernization: site by site, plug-in by plug-in, existing helpers. PASS
- IV Windows commitment: wide Windows APIs. PASS
- V Plugin architecture: `spl_*.h` untouched; the header is not part of the SDK (lives in
  `src/common/`, included by our plug-ins' own `precomp.h`); a mark in a shared SDK header is a
  harmless `suppress` for other authors. PASS
- VI UI consistency: no UI change. PASS

## Design

### D1 - Where the guard is included

- Each shipped plug-in's own `precomp.h` (the header its `precomp.cpp` creates the PCH from) ends with
  `#include "<relative>/common/salnocpcalls.h"`. Shared plug-in sources compiled into a plug-in use that
  plug-in's PCH and are covered.
- A source of a guarded project compiled without the PCH (`mdview/remotefetch.cpp`, `fcremote`
  sources, `tcgitaskpass.cpp`) includes the guard after its own includes; vendored C sources (`md4c.c`,
  libssh2) are not ours and stay unguarded (the check knows them by their `common/dep/` path).
- The shell extension (`src/shellext/precomp.h`, C) includes it last; proved by a direct build of
  `salextx64.vcxproj` (not part of `build.cmd`).
- Not a forced include (`/FI` comes first - see spec Clarifications), not the SDK property sheets.

### D2 - Converting the sites (rules of 520)

1. A user's path or name (or one built from it): wide call with `SplU8ToWExtAlloc` / the core's UTF-8
   service; a failed conversion fails the operation like a name the file system cannot hold.
2. ASCII by construction (system DLL, resource, fixed name): the wide function with a `L"..."` literal
   or the same argument converted - an exact equivalent.
3. Fallback to the A call: removed; when a caller can reach it with code-page text (an older plug-in's
   interface), a marked exception naming `plugin-ansi-services-interface-decision`.
4. Debug handle tracker `shared/mhandles.*`: the tracker's twins of the A functions are marked as in
   `src/common/handles.cpp`; their callers are refused at their own line.
5. A member named like a Windows function (`OpenFile`, ...): renamed when private to a plug-in;
   marked when the name is part of an interface.
6. A place that cannot be converted inside the item's limits (interface change, vendored file):
   marked with its reason; severity >= 6 places get Inbox items (stop-rules rule 11).

### D3 - The check (`tools/check_cp_calls.py`)

- Guarded projects = the on plug-ins of `plugins.cfg` (their `<name>.vcxproj`) + the helper projects
  built with them (`fcremote`, `tcgitaskpass`) + the shell extension (its sources are scanned like
  the others; it is only *reported* as not built by `build.cmd`, never failed for that). Their sources (the
  `ClCompile` items of the projects, not under `common/dep/`) and every header under the plug-in's
  folder and `src/plugins/shared/` get the full scan (marks, other ways to switch C4995 off, code-page
  flags, `GetProcAddress` names, shlwapi path functions).
- Project checks: the precompiled header of each on plug-in includes `salnocpcalls.h` last; a source
  opting out of the PCH includes it (or is vendored); no project switches C4995 off.
- Report (exit 0): off plug-ins (name and text count of call-shaped uses), projects not built in the
  shipped configurations.
- `--list`: core and plug-in exceptions, grouped by item.
- `--negative-control`: in addition to the core, a shipped plug-in (Checksum: small, uses the PCH)
  from its recorded compile (`checksum.tlog`) - added call fails with C4995, marked compiles.
- `build.cmd` already runs the scan at every build and `--negative-control` at `full`.

### D4 - Proof

- Counts: the compiler's C4995 list before (fix-log) and 0 after, Debug and Release.
- `--self-test` gets fixtures for the plug-in rules (precompiled header without the guard, a source
  opting out).
- Negative control: core + Checksum, Debug and Release.
- GUI probe on the hidden desktop for converted places with a visible effect on names outside the code
  page (chosen once the sites are sorted; recorded in fix-log).

## Project Structure

```text
src/common/salnocpcalls.h                     (unchanged list; comment names the plug-ins)
src/plugins/<on plug-in>/.../precomp.h        include the guard last
src/plugins/shared/*.cpp, *.h, lukas/*        converted / marked sites
src/plugins/<plug-in>/*.cpp, *.h              converted / marked sites
src/plugins/filecomp/fcremote/*, gitclient/askpass/*, src/shellext/*   guard included
tools/check_cp_calls.py                       plug-in scope, report, negative control
CLAUDE.md, architecture/08-code-standards.md  the rule covers the plug-ins
specs/521-plugin-cp-calls/                    fix-log, probe, closing report
```

## Complexity Tracking

None - the design repeats feature 520 for more projects.
