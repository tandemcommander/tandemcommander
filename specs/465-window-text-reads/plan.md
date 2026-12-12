# Implementation Plan: Window-text reads whole or refused under every code page

**Branch**: `465-window-text-reads` | **Date**: 2026-12-12 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/465-window-text-reads/spec.md`

## Summary

Every code-page (A) window-text read of the core and of the built plug-ins into a fixed buffer is
replaced by a read of the wide text converted into the buffer by one shared rule: whole and
terminated, or cut at a whole character and terminated with the caller told that it was not whole
(contract [contracts/window-text-read.md](contracts/window-text-read.md)). Where the caller keeps
user text, the "not whole" answer either cannot happen (the buffer is sized for the longest text the
field accepts) or is refused with a message. The Master Password keeps its code-page bytes (verifiers
stay valid): a new one over 127 bytes is refused with a new message, an entered one is read as
earlier versions read it. The no-memory fallbacks that read code-page text into the caller's buffer
are removed.

Maintainer decisions followed: none (the item has none).

## Technical Context

**Language/Version**: C++20 (`/std:c++latest`), MSVC v143, `/J` (unsigned `char`)
**Primary Dependencies**: Win32 only (`GetWindowTextLengthW`, `GetWindowTextW`, `WideCharToMultiByte`)
**Storage**: unchanged (registry values keep their encoding)
**Testing**: `saltests` (the shared rule for code pages 1250, 932, 65001, and against a real EDIT
window); GUI probe `probe/wt_probe.ps1` on the hidden desktop, plain exe and the UTF-8 manifest copy;
a `saltests` run in a UTF-8 manifest copy (as feature 464)
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + plug-ins (DLL)
**Performance Goals**: n/a (dialog reads; one heap copy per read)
**Constraints**: plug-in ABI unchanged (header-only helper, no new export); no new network, no stored
format change; new UI strings refreshed by the run (stop-rules §2.13)
**Scale/Scope**: about 60 core sites, 55 plug-in sites (inventory in `fix-log.md`)

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no new dependency; one header in `src/common/` |
| II Backward compatibility | registry formats unchanged; the Master Password's code-page bytes and its 127-byte reading unchanged for every text that worked before; plug-in ABI untouched |
| III Incremental modernization | site-by-site wide reads; legacy encodings of stored settings kept |
| IV Windows commitment | Win32 API only |
| V Plug-in architecture | plug-ins include the header (header-only rule of CLAUDE.md); no `spl_*.h` change |
| VI UI consistency | refusals use the existing "too long" messages; one new core string (Master Password), plug-in strings only where no message fits |

Gate: PASS (no violation).

## Design

### The shared rule (`src/common/salwintext.h`, header-only, `saltests`)

- `SalWToCpBuf(cp, w, wLen, buf, bufSize, &whole)`: the code-page form of UTF-16 text in `buf`:
  whole when it fits with its terminator, else the longest prefix of whole characters (a surrogate
  pair is one character) that fits; always terminated when `bufSize > 0`; flags 0 (the same bytes,
  best-fit included, as the A thunk gives for a text that fits).
- `SalGetWindowTextCp(hwnd, buf, bufSize, &whole)` / `SalGetDlgItemTextCp(...)`: the window's whole
  text read wide (heap, wiped before it is freed - passwords go through it) and converted with
  `SalWToCpBuf(CP_ACP, ...)`. Without memory: empty buffer, `whole = FALSE`.
- `SalWindowTextFitsCp(hwnd, bufSize)`: the check before a refusal.
- UTF-8 sites keep the core's `SalGetWindowTextU8` / `SalGetDlgItemTextU8` (cut at a whole character,
  terminated) with `SalWindowTextFitsU8` / `DlgItemTextFitsU8` for the refusal, and plug-ins their
  existing `GetDlgItemTextU8` / `SplWToU8` helpers.

### Site classes (each site recorded in `fix-log.md` *Sites*)

| Class | Rule |
|---|---|
| U - user text, UTF-8 in the program | wide read (`SalGetWindowTextU8`); whole by a buffer sized for the field's limit (3 bytes per unit + 1), or refused (`IDS_TOOLONGPATH` / the module's "too long" message) |
| C - user text kept in the code page (Master Password, packer commands, plug-in data, SFX settings, search texts of plug-ins working in the code page) | `SalGetWindowTextCp`; whole by a larger local buffer when the consumer copies it to the heap, else refused when not whole |
| N - number fields | read whole (buffer for the field's limit) - a non-digit is the usual "invalid number"; not whole → invalid |
| L - labels / captions / formats the program set | `SalGetWindowTextCp` or the U8 form (terminated, whole when it fits) |
| F - fallbacks without memory | no A read: empty and refused (EditLine marks the field) |
| S - already safe | recorded with the reason |

### Master Password (`pwdmngr.cpp`)

One reader for all ten sites: `SalGetDlgItemTextCp(dlg, id, buf, SAL_AES_MAX_PWD_LENGTH, &whole)`
(at most 127 bytes, a whole-character prefix, exactly what the A read gave whenever it terminated).
The new-password fields get the limit 127 units (`SAL_AES_MAX_PWD_LENGTH - 1`); `Validate` refuses a
new password that is not whole with `IDS_MASTERPASSWORD_TOOLONG` (new string). Entered passwords are
used as read (FR-005). Buffers wiped after use.

## Project Structure

### Documentation (this feature)

```text
specs/465-window-text-reads/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── contracts/window-text-read.md
├── fix-log.md, closing-report.md
├── evidence/
└── probe/wt_probe.ps1 (+ results)
```

### Source Code (repository root)

```text
src/common/salwintext.h            new: the shared rule (header-only)
src/common/winlib.cpp              EditLine numeric reads, fallbacks
src/pwdmngr.cpp, src/dialogs*.cpp, src/dialogsp.cpp, src/filter.cpp, src/fileswn5.cpp,
src/finddlg*.cpp, src/menu4.cpp, src/salamdr6.cpp, src/edtlbwnd.cpp, src/gui.cpp
src/lang/texts.rc2 (+ lang.rh)     IDS_MASTERPASSWORD_TOOLONG
src/plugins/shared/winliblt.cpp    EditLine numeric reads, fallback
src/plugins/{ftp,zip,pictview,dbviewer,sftp,regedt,undelete,codeview,filecomp}/...
src/saltests/...                   checks of the shared rule
translations/*/salamand.slt (+ plug-in modules with new strings)
```

**Structure Decision**: existing tree; one new header.

## Complexity Tracking

No constitution violation.
