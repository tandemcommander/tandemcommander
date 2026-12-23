# Implementation Plan: Probe captures never show the maintainer's screen

**Branch**: `543-probe-capture-privacy` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

One capture helper (`tools/probe_capture.ps1` + `tools/probe_capture.cs`) that makes unpainted pixels grey; a build guard
that refuses captures outside it; the leaking old probes moved to it; the private areas of committed captures masked; a
decision item about the published history.
Decisions of the item followed: one feature, never split; ten attempts / ten review rounds.

## Technical Context

**Language/Version**: C# 5 (Windows PowerShell 5.1 `Add-Type`), Python 3 (guard: standard library; picture tools: Pillow)
**Primary Dependencies**: none new
**Storage**: N/A
**Testing**: `probe/capture543_probe.ps1` on the hidden desktop (numbers only), `tools/test_check_probe_captures.py`
**Target Platform**: Windows 11
**Project Type**: development tools of a desktop application; the program is not changed
**Performance Goals**: the guard under 5 s in a build
**Constraints**: no picture of the real screen is ever written to disk by the tests
**Scale/Scope**: 9,761 tracked images, about 55 scripts with capture calls

## Constitution Check

- I Build reproducibility: the guard uses Python, already required. PASS
- II Backward compatibility: program unchanged. PASS
- III Incremental modernization: old probes with safe pictures stay listed, not rewritten. PASS
- IV Windows commitment, V plug-in architecture, VI UI consistency: not touched. PASS

## Project Structure

```text
tools/
├── probe_capture.cs              # TcProbeCapture: Neutralize, Window, Surface, Client, MaskFrame
├── probe_capture.ps1             # loads it; Save-ProbeCapture; command line for other languages
├── check_probe_captures.py       # guard for scripts; --images for pictures
├── probe_captures.tsv            # old scripts and their call counts
├── test_check_probe_captures.py
└── regression/native.cs          # uses the helper
build.cmd                         # runs the guard
specs/{071,081,120,376,511,512,514}/…  # probes moved to the helper
specs/{032,033,034,039,071,512}/…      # captures masked
specs/543-probe-capture-privacy/probe/ # capture543_probe.ps1, mask543.py, results
CLAUDE.md, .claude/skills/tandem-backlog-implement/stop-rules.md, tools/README.md
```

**Structure Decision**: tools beside the existing guards; contracts in `contracts/probe-capture.md`.

## Complexity Tracking

None.
