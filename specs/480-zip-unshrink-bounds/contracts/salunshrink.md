# Contract - `src/common/salunshrink.h` (feature 480)

Header-only; included by the ZIP plug-in (`src/plugins/zip/unshrink.cpp`) and saltests. Not part of the
plug-in ABI.

```cpp
struct SalUnshrinkTables { unsigned short parent[8192]; unsigned char value[8192]; unsigned char stack[8192]; };

enum SalUnshrinkResult { SAL_UNSHRINK_OK, SAL_UNSHRINK_INPUT_ERROR, SAL_UNSHRINK_OUTPUT_ERROR,
                         SAL_UNSHRINK_BAD_CODESIZE, SAL_UNSHRINK_BAD_CODE, SAL_UNSHRINK_BAD_CHAIN,
                         SAL_UNSHRINK_BAD_FREE_NODE, SAL_UNSHRINK_BAD_FULL };

bool SalUnshrinkIsBadData(SalUnshrinkResult r);

template <class ReadByte, class WriteByte>
SalUnshrinkResult SalUnshrink(SalUnshrinkTables* t, ReadByte readByte, WriteByte writeByte);
```

- `readByte()` returns 0..255, `SAL_UNSHRINK_EOF` (-1) at the end of the member's data, or
  `SAL_UNSHRINK_READ_ERROR` (-2) when reading failed (decoding stops with `INPUT_ERROR`).
- `writeByte(unsigned char)` returns `false` to stop (decoding returns `OUTPUT_ERROR`).
- The decoder touches only `*t`, its locals and what the callbacks do. It initialises the tables itself.
- Valid streams: the output is byte-identical to Info-ZIP 5.20 `unshrink.c` 1.21 (partial clear over
  257..8191, unknown escapes ignored, any free code is KwKwK, a trailing partial code decoded when a byte was
  read for it, an escape at the end ends decoding).
- Refusals (Info-ZIP 6.0): code size above 13 (`BAD_CODESIZE`), code >= 8192 (`BAD_CODE`), a chain longer
  than the stack (`BAD_CHAIN`), a chain through a free node (`BAD_FREE_NODE`), no free code for a new node
  (`BAD_FULL`). On a refusal, bytes already written stay written (the caller reports a data error).
- Cost: constant work per code plus the chain walk (at most 8192 steps per code, as before).
