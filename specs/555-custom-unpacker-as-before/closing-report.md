# Closing report - 555-custom-unpacker-as-before

Backlog item: custom-unpacker-with-a-bare-archive-name-unpacks-nothing - A custom unpacker that names the archive by $(ArchiveFileName) unpacks nothing
Outcome: closed

## For the maintainer to judge

*Expected* of the item also asked that existing files are asked about. For a custom unpacker whose command does not name `$(TargetPath)` this is **not** so: the program the user added
decides about existing files by its own switches, as in 0.7.0 and every version before. The question came with 554 (not released), together with the temporary folder that caused this
regression; a command cannot run exactly as before and have it. The decision of the item ("must not cost anything that worked before it") goes before *Expected*. Who wants to be
asked adds `$(TargetPath)` to the command; `CHANGELOG.md` says so. All other unpackers ask as before.

## What changed

- `src/packers.cpp`, `src/pack1.cpp`, `src/pack3.cpp`, `src/pack.h`: such a command runs as before 554, in the target folder.
- `src/common/salzonewatch.h` (new), `src/arcmark.*`: what the program wrote into the target folder gets the archive's mark when it has ended, also after an error code or Cancel.
- `src/salamdr1.cpp`: see *Findings fixed on the way*.
- `CHANGELOG.md` (the untrue limits of 554 removed), `PRIVACY.md`, `specs/554-mark-of-the-web/probe/motw554_probe.ps1` (130 new rows).

## Measurements (before / after, commands)

`fix-log.md`, *Measured before the fix* and *After*. 554 probe on the final code: PASS 163, FAIL 0; the build before 554 unpacks the same files without a mark.

## Checks

Encoding guard TOTAL: 0; `build.cmd` BUILD SUCCEEDED; `saltests` 779,194 checks, 0 failed; `translator.vcxproj` (Release, Win32) from scratch. Older probes 204, 176, 153, 113, 093, 524: no FAIL.
No text of the program changed.

## Reviews (findings and what was done)

Five independent reviews. MUST findings, all in what gets the mark and all corrected: (1) a stricter own mark was overwritten, a backup the unpacker renamed was marked; (2) a damaged own mark was kept;
(3) a rename of letter case only dropped the mark, a control character made a damaged mark pass. Reviews 4 and 5: no MUST, their other findings corrected or in *Limits*. None found a difference from the build before 554 in how the
unpacker is run, nor a loss of user data.

## Owed to a person

Nothing beyond the judgement above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Debug build, Dark theme: a second start that hands its folder to the running program stopped at "monitored handles remained opened"; older than 554 (524 probe, rows HAND: FAIL -> PASS).

## New Inbox items (slug - title)

None.

## Left on the disk

`D:\tc555rev5_z`: a random test of review 5 left a folder there with an entry of a damaged name, which Windows refuses to delete (error 123); `chkdsk D: /f` can repair it.
