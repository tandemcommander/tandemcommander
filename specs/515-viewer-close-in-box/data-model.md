# Data model - 515

No stored data. Run-time state of one viewer thread (thread-local, one viewer per thread):

| Field | Meaning |
|---|---|
| `Depth` | how many frames of the viewer's own code are on the thread's stack (window-procedure calls + the thread body's `OpenFile`) |
| `Pending` | a close request arrived at `Depth` > 1 and has not been carried out |

Transitions (pure rule, `src/common/salloopclose.h`, contract `contracts/viewer-close-in-loop.md`):

- enter: `Depth++`; leave: `Depth--` (never below 0)
- close request at `Depth` <= 1 -> close now; at `Depth` > 1 -> `Pending` = TRUE, defer
- the main loop at `Depth` 0 with `Pending` -> `Pending` = FALSE, carry the close out (once)
