# Quickstart: how the feature is checked

1. `build.cmd full`; `saltests.exe` (part `mark558_tests.inc`; also `saltests.exe --zone558`, only this part, with `%TEMP%` on ReFS or a mounted volume).
2. Probe `specs/558-mark-target-only/probe/mark558_probe.ps1` on the hidden desktop: *Cancel* in every phase, locally and on
   `\\localhost`, held files, renamed and replaced target, several unpacks, closing after *Cancel*, other places without the mark.
3. Probes of 554 / 555 and 557 with the rows of other places changed to "no mark"; older ones: 524, 204, 176, 153, 113, 093, 479, 492.
4. Windows Sandbox: ReFS, exFAT, the policy that forbids the mark.
5. `translator.vcxproj` Release|Win32 from scratch; Release build in a folder of its own.
6. Every sentence of `PRIVACY.md` and `CHANGELOG.md` about the mark against the code.
