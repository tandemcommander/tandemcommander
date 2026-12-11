# Quickstart - validating 464-shell-menu-utf8-labels

## Build and unit rules

```powershell
.\build.cmd full                      # Debug x64 + language modules
& "build\tandemcommander\Debug_x64\saltests\saltests.exe"     # "saltests: <n> checks, 0 failed"
python tools/check_encoding.py --strict                       # TOTAL: 0 finding(s)
```

`saltests` once more as a copy with `<activeCodePage>UTF-8</activeCodePage>` merged into its manifest
(`mt.exe -updateresource`): the display-decoding checks that depend on the process code page run under 65001.

## Probe 1 - host, hidden desktop (`probe/probe464.ps1`)

- Builds manifest copies of `tandemcommander.exe` (`UTF-8`, `ja-JP`, `en-US`) next to the build output, runs the
  plain exe and each copy with the Czech language module on a probe test folder, captures (PrintWindow) the panel
  context menu on a file, on a folder and on the empty area, the folder menu (CM_DIRMENU), the *New* submenu,
  the drive menu, every main-menu popup, the panel header strip, the bottom key bar, a plug-in's About box and
  the program's About box.
- Oracles: (a) OCR (Windows.Media.Ocr) of each popup lists the expected whole labels ("Otevřít", "Otevřít v
  Terminálu", "Kopírovat jako cestu", ...); (b) the captures of the `UTF-8` copy equal those of the plain exe,
  pixel for pixel, surface by surface (menus, header, bar); (c) no "�" and "Copyright ©" in About boxes.
- Negative control: the same probe on the build of `d1350ae3` (`-Exe` of the unfixed tree) fails (a)-(c).
- The registry key of the product is backed up and restored (`Backup-Reg` / `Restore-Reg`).

## Probe 2 - Windows Sandbox (`probe/sbx464.ps1`, Release builds)

States, each captured with the same surfaces as probe 1, compared with the 1250 reference of the same build:

| State | How |
|---|---|
| R  - 1250 | fresh sandbox |
| M1 - switched on, not restarted, the program running | registry ACP / OEMCP / MACCP = 65001 while it runs, capture again |
| M2 - switched on, not restarted, the program started again | start it again |
| U  - 65001 system-wide | in-sandbox restart (`shutdown /r`), start it |
| M3 - switched back off, not restarted | registry back to 1250, start it |
| L  - 1252 system locale (optional) | registry ACP 1252 + restart |

Pass: M1, M2, U, M3 equal R on every surface (shell labels whole, no wrong letters, "©"); L equal to the
unfixed build's L except the shell labels (characters outside 1252 now shown).

## Person check

On a real machine with *Beta: Use Unicode UTF-8 for worldwide language support* on (Windows restarted): the
panel context menu, the folder menu, the main menu, a plug-in's About box - whole labels, right letters, "©".
