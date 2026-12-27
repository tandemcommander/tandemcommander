# Fix log: 558-mark-target-only

## Before (build of `1f19a3b04`, Debug x64, 2026-12-27)

`v_life.ps1` of the verification of 557, 8,000 files, target on `\\localhost\D$`; "gap" = the longest time the main window did not answer:

| Row | Result |
|---|---|
| C-tp-N-part (Cancel, a third unpacked) | FAIL, gap 3,766 ms |
| C-tp-N-late (nearly all unpacked) | FAIL, gap 10,479 ms |
| C-7z-N-late (the predefined 7-Zip) | FAIL, gap 11,902 ms |
| HELD-tp-N (a file held on the server) | PASS twice today (gap 36 and 42 ms); 241 and 244 s in the verification |
| LIFE | PASS |

`hang.exe` (stand-alone, one file held through an oplock over the loopback server): one `CancelSynchronousIo` returned after 238,062 ms with
error 121. The cause is there; whether the program meets it depends on the state of the connection.

`probe/facts558.cpp`: a folder is found by its number after a rename (locally; error 87 after its removal; error 123 over the network); 0 of 300
files made after a folder have an older change time than the folder.
