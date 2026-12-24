# Implementation Plan: Texts of the program and its plug-ins keep their letters under every code page

**Branch**: `546-loadstr-ui-letters` | **Date**: 2026-12-24 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/546-loadstr-ui-letters/spec.md`

## Summary

The code-page loader disappears from the core and from the 21 shipped plug-ins: every text is loaded as UTF-8 (or UTF-16) and every place
that shows a text is a wide one, which also takes the code-page text of an older plug-in. The compiler refuses the code-page text
functions and messages (the guard of features 520 / 521 extended), a check of the build refuses the rest. So no list of places has to be
trusted: a place that was overlooked does not compile.

Maintainer decisions followed: one feature, not split; all plug-ins that are `on`, none that is `off`; everything tested, the plug-ins
included (each plug-in has its rows in the probe, in both code pages).

## Technical Context

**Language/Version**: C++20, MSVC v143
**Primary Dependencies**: WinAPI; `src/plugins/shared` (SDK, interface 113 unchanged)
**Storage**: unchanged; stored texts keep the form older versions read
**Testing**: `saltests`; window probe with patched languages on the hidden desktop; Windows Sandbox with ACP 1250 and 1252; plug-in built before the change
**Target Platform**: Windows 11 x64
**Project Type**: desktop application with plug-ins
**Performance Goals**: no visible change; lists of 100,000 items load as fast as before
**Constraints**: no change of the plug-in ABI; no text cut inside a letter; no buffer overrun by the longer form
**Scale/Scope**: about 1,210 + 1,500 loading places, 340 + 900 showing places

## Constitution Check

- I Build reproducibility: the checks are Python and the compiler, already required - PASS
- II Backward compatibility: old services keep their answers, proved with a plug-in built before the change - PASS
- III Incremental modernization: the core first, then one plug-in after another, the guard switched on for each - PASS
- IV Windows: WinAPI only - PASS
- V Plug-in architecture: no method, structure or version changes; the comments of the SDK say what is taken - PASS
- VI UI consistency: no dialog or string changes - PASS

Re-check after the design: unchanged, PASS.

## Project Structure

```text
src/common/salnocptexts.h      the list of refused functions and messages (included by salnocpcalls.h)
src/common/saltextu8.h         showing a text: window, dialog, list, tree, menu, drawing, message box (core and plug-ins)
src/common/winlib.*, src/plugins/shared/winliblt.*   windows and dialogs of the core and of the plug-ins
src/plugins/<21 plug-ins>      their texts
tools/check_cp_texts.py        what the compiler cannot see
specs/546-loadstr-ui-letters/  contracts/text-contract.md, text-places.tsv, probe/
```

## Complexity Tracking

None.
