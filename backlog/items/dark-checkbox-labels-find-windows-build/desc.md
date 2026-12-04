---
title: Find a Windows build where plug-in checkbox labels draw black in Dark
type: person-step
status: open
severity: 4
area: other-plugins
source: manual
who: person
created: 2026-12-01
updated: 2026-12-04
verified: -
effort: S
feature: -
related: [dark-checkbox-labels-other-windows-builds]
depends-on: []
reason: -
---

# Find a Windows build where plug-in checkbox labels draw black in Dark

## Problem

The bug `dark-checkbox-labels-other-windows-builds` (GitHub #25: in the Dark theme the checkbox
labels of PictView's settings and of Batch Rename are drawn black on the dark background, the core's
Configuration draws its labels light) cannot be worked on without a Windows build that shows it. On
the only machine an autonomous run has (Windows 10.0.26300, 26H2) every one of these labels is light,
and there is no virtual machine with another build: the run of 2026-12-01 stopped before specify for
that reason. A person has to find out the reporter's Windows version and build, or provide a machine
or VM that shows the black labels.

## Evidence

- The run of 2026-12-01 (`/tandem-backlog-implement dark-checkbox-labels-other-windows-builds`, at
  `cc59d62a`): the measurement of feature 427 (`specs/427-dark-plugin-toolbars/probe/dark_measure.ps1`,
  PrintWindow captures) repeated on the current Debug build - PictView settings 6/6 and Batch Rename
  8/8 checkbox labels `#FFFFFF` on `#2D2D2D` (contrast 13.77), the same as 427 recorded.
- Two traps found while measuring, for whoever measures next:
  - On the hidden desktop (`tools/run_on_hidden_desktop.ps1`) a BitBlt from the screen DC returns
    only black: the only capture there is `PrintWindow`. What the screen really shows cannot be
    measured in a run.
  - The 427 probes open the reporter's screenshot `issue25-pictview-settings-advanced.png` as the
    image PictView displays, so `captures_measure/pictview_viewer.png` shows a PictView settings
    dialog with black labels *as image content* - that is the reporter's picture, not a reproduction.
- What the reporter's screenshots (`specs/427-dark-plugin-toolbars/evidence/`) show beyond the labels:
  the title bars of PictView's window, PictView's settings and Batch Rename are light, while the core's
  *Configuration* has a dark title bar; the checkbox boxes are light everywhere (also in the core,
  where they are dark on 10.0.26300); push buttons and combo boxes of the plug-ins are dark. So on that
  build `SetWindowTheme` takes effect on the plug-ins' push buttons and combo boxes, the dark title bar
  (`DwmSetWindowAttribute` 20, `ThemeApplyToTopLevel` in `src/themes.cpp`) does not take effect on the
  plug-in windows, and the checkboxes draw as if they had the light theme.
- The draft answer to GitHub #25 that asks the reporter for `winver`:
  `specs/427-dark-plugin-toolbars/reply.md` (`state: not-sent` at `cc59d62a`).
- No VM here: `VBoxManage list vms` lists only an `<inaccessible>` entry; `Get-VM` is denied.

## Expected

The Windows version and build that shows the black labels is written into the *Log* of
`dark-checkbox-labels-other-windows-builds` (and, when a machine or VM with it is available, how an
agent reaches it), and that item is unblocked so a run can reproduce and fix it.

## Notes

- Leads for the run that gets the build (not verified - nothing here reproduces them): (1) on older
  builds the `DarkMode_Explorer` Button theme may have no dark checkbox part, so the label colour
  comes from somewhere that differs between the core's windows (main thread) and the plug-ins' windows
  (their own threads); the light plug-in title bars point the same way. (2) The core's dialogs re-apply
  their theming on `WM_THEMECHANGED` (`src/dialogs2.cpp`, feature 049 defect G2) - the plug-ins'
  winliblt dialogs and property pages (`src/plugins/shared/winliblt.cpp`, `ThemeApplyToDialog` only at
  `WM_INITDIALOG`) do not.
- Running the 427 probe there: `specs/427-dark-plugin-toolbars/probe/dark427_probe.ps1` rows
  PV-LABELS / RN-LABELS; but `PrintWindow` may render differently from the screen, so a person's
  screenshot of the real windows is the reference.

## Steps

- [ ] Send the answer to GitHub issue #25 (draft `specs/427-dark-plugin-toolbars/reply.md`, if it
      was not sent yet) - it asks the reporter for the `winver` version and build.
- [ ] When the reporter answers (or on any machine of yours that shows the black labels in PictView's
      settings, page *Advanced*, and in Batch Rename with the Dark theme): write the version and build
      (e.g. `Windows 10 22H2, build 19045.5131`) into the *Log* of
      `dark-checkbox-labels-other-windows-builds` - `bin/backlog.sh log dark-checkbox-labels-other-windows-builds '<text>'`.
- [ ] Provide a way for a run to reach that build (a VM of that build an agent can start, e.g. in
      VirtualBox with a shared folder for the build output), or accept that the fix will be checked
      by a person on that machine; say which in the same *Log*.
- [ ] Unblock the item (`bin/backlog.sh unblock dark-checkbox-labels-other-windows-builds`).

## Log

- 2026-12-01 — created (source manual)
- 2026-12-04 — moved to Person steps position 2
