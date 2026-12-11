# Closing report - 464-shell-menu-utf8-labels
Backlog item: polozky-v-kontextove-nabidce-jsou-orezane - Položky v kontextové nabídce jsou ořezané (GitHub #40)
Outcome: closed

## What changed

- The copy of a Windows menu into the program's menus (`CMenuPopup::LoadFromHandle`: the panel's context menus,
  the folder menu, the empty-area menu, the plug-in API `SetTemplateMenu`; the system menu; the CodeView / MDView
  dark menus) reads every label with `GetMenuItemInfoW`, whole whatever its length, and keeps it as UTF-8
  (`src/common/salmenutext.h`). The A read returned as many bytes as the label has UTF-16 units: under the UTF-8
  code page every accented label lost one byte per accented letter.
- Every label of the program's own menus is UTF-8: the template loader and every `mii.String =` of the core take
  `LoadStrU8`, also Paste (Edit menu, panel background, archive panel) and the tab-key labels.
- Code-page text that is shown goes through one display decoding (`SalAcpToWDisplay*`, `src/common/salunicode.*`):
  `CP_ACP`, except under 65001, where valid UTF-8 is decoded as UTF-8 and the rest with the legacy code page of the
  system locale (contract `contracts/display-decoding.md`). It is drawn with the W GDI functions (`src/salacpdraw.h`
  wrappers): About ©, the plug-in About boxes, message boxes, panels' measured text, CTruncatedString,
  copy-dialog subjects.
- `LoadStr` reloads a string that `LoadStringA` stopped before a multi-byte character (`salloadstr.h`).

## Measurements (before / after, commands)

- Before (d1350ae3): a UTF-8-manifest copy (`activeCodePage` UTF-8) on the hidden desktop: context and folder menus
  274 px with `Otevřít v progr`, About and 20 of 21 plug-in Abouts with U+FFFD, the viewers' dark menus cut; the
  reviewer's empty-area menu: `Otev`, `Otevřít v Termin`, `Ctrl+`, `Nov` - exactly the reporter's words.
- After: every label whole and pixel-equal to the plain exe under 1250; About © and 21 of 21 plug-in Abouts right.
- Commands: `specs/464-shell-menu-utf8-labels/probe/probe464.ps1`, `bkgnd464.ps1`, `paint464.ps1` (hidden
  desktop, `tools/run_on_hidden_desktop.ps1`); `sbx464.ps1` + `sbx464_in.ps1` (Windows Sandbox); see `fix-log.md`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `build.cmd` Debug x64 and `build.cmd full release` -> `BUILD SUCCEEDED` (no new warnings).
- saltests -> `657762 checks, 0 failed`; a UTF-8-manifest copy -> `657736 checks, 0 failed` (d1350ae3 with the
  manifest: 5 failed - assumptions of a single-byte code page, fixed).
- Host probe: d1350ae3 45 pass / 15 fail (negative control); 464 58 / 2 (environmental: a shell icon, the old paint
  defect) and, after the last change, plain-cz / u8-cz 16 / 0. Registry restored identical in every run.
- Windows Sandbox (Release; fresh, 1250, switched to 65001 while running, program restarted, 65001 after restart,
  switched back, 1252): 63 pass / 11 expected differences; the fix pixel-equal across states; 0.5.0 cut / U+FFFD
  where expected; About and plug-in Abouts right in every state except "switched back without restart" (Windows
  keeps the boot font charset - plug-ins' own A drawing, Inbox).
- Independent sandbox test agent: CJK + emoji and `&Řezat` shell verbs, access keys, Dark, 1250 / 932 - no defect.
- Paint measurement of the old partial menu paint: 464 20 / 180 and 15 / 99, d1350ae3 15 / 180 and 13 / 99.

## Reviews (findings and what was done)

- Static audit (agent): no MUST; S1 measuring of code-page text, S2 registry-write tolerance, N2, N4, N5, N6 fixed;
  N1, N3, sheets.cpp accepted with reasons (fix-log).
- Review 1: MUST - partial paint of menu popups; measured older than the feature and equally frequent in 0.5.0
  (Inbox item, release-checklist line). SHOULD 1 probe determinism, SHOULD 2 saltests of the wide read, SHOULD 3
  remaining code-page labels, NOTEs - fixed.
- Review 2: no MUST; SHOULD 1 the reporter's empty-area menu driven by the reviewer and recorded (probe kept);
  NOTE 2 a label is never cut inside a character (the suffix is left out); the archive Paste label UTF-8; NOTE 3
  in the contract.

## Owed to a person (the lines added to the release checklist)

- 1 check appended to `manual-checks-owed-before-the-next-release` (feature 464): a real machine with the UTF-8
  setting on / off / switched - context menus with the real mouse, main menu, About, plug-in Abouts; whether a menu
  popup ever stays partly painted; optional 932.
- Answer and close GitHub issue #40 (draft in `specs/464-shell-menu-utf8-labels/reply.md`).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- System menu labels cut under 65001 (4); `LoadStr` taking a string cut before a multi-byte character (4); Icons /
  Thumbnails / Tiles measuring UTF-8 names as code-page characters (3); label rectangle and quick-rename width (2);
  mixed encodings in one string (3); saltests assuming a single-byte code page; 1252 with Czech showing `Zmenit` in
  the menus (3); measuring of code-page text vs its drawing (3); registry-write tolerance decoding (4); copy-dialog
  and plug-in subject cut inside a character (2); message-box hint / check box (1); Paste labels never cut inside a
  character (1).

## New Inbox items (slug - title)

- `under-the-utf-8-code-page-a-window-text-reads-into-small` - Under the UTF-8 code page, A window-text reads into
  small buffers are left unterminated (severity 7)
- `plug-ins-draw-their-own-code-page-text-with-gdi-a-functions` - Plug-ins draw their own code-page text with GDI A
  functions after the UTF-8 setting is switched (severity 2)
- `under-a-code-page-that-cannot-write-the-ui-language-loadstr` - Under a code page that cannot write the UI
  language, LoadStr texts lose their letters (severity 3)
- `a-main-menu-popup-opened-with-the-keyboard-is-sometimes` - A menu popup (main menu, context menu, Change Drive
  menu) is sometimes painted only partly (severity 3)
