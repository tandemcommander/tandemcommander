# Quickstart - validating feature 453

## Build and unit rules

```powershell
.\build.cmd full            # BUILD SUCCEEDED (language modules with the refreshed .slt)
& "build\tandemcommander\Debug_x64\saltests\saltests.exe"   # saltests: <n> checks, 0 failed (TestFolderPick453)
python tools/check_encoding.py --strict                      # TOTAL: 0 finding(s)
```

## Probe (hidden desktop)

```powershell
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\453-modern-folder-picker\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\453-modern-folder-picker\probe\mfp453_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -FixtureBase D:\Projects\tandemcommander\build -Label after"
```

Expected: 7 rows PASS (`cd-title-cs`, `cd-hint`, `cd-child`, `cd-missing`, `cd-cancel`,
`cd-long`, `drv-browse`), registry restored identical. Before (at `c9571a26`): 7 FAIL.

## By hand (a person, real mouse)

1. Czech UI, Shift+F7, the folder button > *Procházet*: the standard Windows folder picker,
   titled "Změnit adresář", in the folder of the field; click a folder in the navigation pane,
   *Vybrat složku*: the field holds it.
2. Windows apps in Dark mode: the picker is dark.
3. PictView / Undelete / UnCAB *Browse*: the same picker.
4. The Change Directory dialog shows no "nápověda k..." link.
