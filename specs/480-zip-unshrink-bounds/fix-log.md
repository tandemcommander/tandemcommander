# Fix log - 480-zip-unshrink-bounds

Backlog item `zip-a-crafted-shrink-member-writes-outside-decoder-buffers` (severity 8, source
analysis:2026_12_13, TC-SEC-004 / TC-SEC-046 Info-ZIP part). No maintainer decisions.

## Measurement before (main 03259f55)

Harness `probe/before/harness.cpp`: the HEAD `src/plugins/zip/unshrink.cpp` copied verbatim and compiled
with stub headers (`precomp.h`, `dbg.h`, ... in the same folder; `inflate.h` copied from the tree), the
64 KiB slide window between two 256 KiB guard zones (0xEE) of one `VirtualAlloc`, input in memory, output
collected by the flush callback; one process per stream, killed after 20 s.

```text
cl /nologo /EHa /O1 /std:c++latest harness.cpp unshrink.cpp /Fe:harness.exe   (vcvars64)
harness.exe <case>
```

Result (`probe/result_before_harness.txt`):

| Case | Stream | HEAD |
|---|---|---|
| valid | A B 257 | ret 0, "ABAB" |
| codesize | A, (256,1) x7 -> 16 bits, 0x8001, B | ret 0 (accepted); one output byte 0xEE read from the guard 32 KiB before the window |
| selfloop | A B 257, (256,2), B 257 (self-linked orphan 257 -> 257) | the chain walk wrote all 256 KiB of the guard below the window, then an access violation |
| orphan | A B C 258, (256,2), D 257 (parent 258 cleared) | ret 0, 9 bytes of garbage, in bounds |
| full | A + 7935 codes fill 257..8191, then 40,000 more | the free-code search never ends (the `short` index wraps over 128 KiB): a hang |
| fullplant | A + 7936 codes, one free-looking short 0x2000 planted 4 KiB before the window | `parent[freecode]` written there (bytes 41 00) |

Reachability: `zip=on`; `extract.cpp` `CM_SHRINKED` -> `CZipUnpack::UnShrinkFile` -> `Unshrink` on extract,
test and view (the one caller; `Unshrink` has no other consumer in `src/`).

## Decisions

See the spec's *Clarifications*: full dictionary refused (item), a chain reaching a cleared node refused
(Info-ZIP 6.0, 7-Zip), the existing data-error message, unknown escapes ignored, the old partial-clear range.
