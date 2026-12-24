# Fix log - 546-loadstr-ui-letters

## Measured before (2026-12-23, HEAD 9c86ff311)

- `build.cmd full portable` at HEAD succeeded (21 plug-ins, 198 language modules).
- The English language modules were patched by `specs/527-plugin-utf8-services/probe/patch_slg.py` (e -> U+0436,
  o -> U+4E2D), so every text loaded through the code page shows `?`. `gui527_probe.ps1` on that tree, rows DB, REN,
  FC, CV: `Charact?r`, `D?n't chang?`, `L?w?r cas?`, `Fil? C?mparat?r C?nfigurati?n`, `Visual Studi? Light`, ...
  The defect is there (`BL verify`).
- The core compiled with the draft guard (`salnocptexts.h`): 340 refused code-page calls; 1,370 `LoadStr` calls in
  the core, about 1,750 in the 21 plug-ins.

## What was done, in order

