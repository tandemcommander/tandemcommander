# Research - 546

- **Decision**: remove the code-page loader instead of converting place by place. **Rationale**: a text that no longer passes the code page
  cannot lose a letter; the compiler lists every place (measured: a compile of the core with the guard names 340 places in 5 s, macros of
  message names included). **Alternatives**: a list kept by hand (new places appear unseen); `activeCodePage` UTF-8 (rejected in 526).
- **Decision**: a place that shows a text takes UTF-8 first, else the code page. **Rationale**: older plug-ins give code-page text; a
  non-ASCII code-page text that is valid UTF-8 does not occur in practice (rule since 464). **Alternative**: UTF-8 only - breaks older plug-ins.
- **Decision**: the program's text control (`CStaticText`) reads the template's text wide, and takes a wide text by a registered window message.
  **Rationale**: it is a code-page subclass, so `SetWindowTextW` reaches it through the code page and `WM_GETTEXT` of the template text too;
  older plug-ins send UTF-8 bytes to it with the A call and must keep that. **Alternative**: a Unicode subclass for all - would break them.
- **Decision**: old services that return texts keep a code-page loader of their own name. **Rationale**: FR-006.
- **Decision**: letters outside both code pages come from patched language modules (strings, menus and dialogs), as in 527.
- Buffers: Czech grows by about 10 %, Cyrillic to twice, Japanese to three times the bytes. Every fixed buffer a text is put in is checked by
  hand; sizes at least three times the UTF-16 length, or the text goes to the heap.
