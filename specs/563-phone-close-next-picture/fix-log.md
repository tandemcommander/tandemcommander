# Fix log - 563

## Before (f095282a2, portable Debug, simulated device)

`rows563.ps1` through `wpd562_probe.ps1 -RowsFile`:

- `CLOSE-ONCE-plain`: PASS (free after 0.4 s) - the press alone works.
- `CLOSE-ONCE-click-*` (the same press with the change of activation Windows sends): 4 of 5 FAIL - still reading after 6 s, the whole folder read.
- `NEXT-PICTURE`: FAIL - Space and Backspace stay on `p02.png`; one file read from the device.

How the row was found: sending the activation *and waiting for the answer* passed, because the main thread read the press between two messages; Windows does not
wait, and then the whole change is handled in one step.
