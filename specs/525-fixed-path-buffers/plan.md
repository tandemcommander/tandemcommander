# Implementation Plan: Fixed path buffers in the core replaced by a path type on the heap

**Branch**: `525-fixed-path-buffers` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

The check comes first (`tools/check_path_buffers.py` + the list `tools/path_buffers.tsv`), so the number can only
fall. Then every fixed buffer of the core (940 found by the check's scanner, 128 of the long-path size) is read
and classed; the ones a user's path flows through move to the heap, the rest stay listed with a reason. No long-path
buffer stays on the stack. The rules for one conversion are the contract
[contracts/path-buffer-rules.md](contracts/path-buffer-rules.md).

**Maintainer decisions followed**: lengths in UTF-16 units and the limit Windows has at the place; use what Windows
allows beyond its own tools; one feature, not split.

## Technical Context

**Language/Version**: C++20, MSVC v143, pure WinAPI; Python 3 for the check. **Dependencies**: none new.
**Testing**: `saltests`, the check's self-test, `probe/frames.py` (stack frames read from the object files), a GUI
probe on the hidden desktop. **Constraints**: the plug-in interface and shared memory keep their layout; no new UI string.
**Scale**: 125 core sources, about 100 of them touched.

## Constitution Check

Build reproducibility: a Python check in `build.cmd`, no new tool. Backward compatibility: no stored data, no plug-in
structure changes. Incremental modernization: existing types reused (`CSalMaxPathBuffer`, `CSalPathBuf`,
`CSalHeapString`), one template added. Pass; re-checked after design: pass.

## Structure

```text
tools/check_path_buffers.py, tools/path_buffers.tsv   the check and the list (build.cmd runs it)
src/common/salpathbuf.h                               CSalHeapArray<T, N>
src/*.cpp, src/*.h, src/common/*                      conversions
src/saltests/pb525_tests.inc                          relative paths, the backslash copy, the types
specs/525-fixed-path-buffers/inventory/               the class of each of the 940 buffers
specs/525-fixed-path-buffers/probe/                   frames.py, compile_one.py, pb525_probe.ps1
```
