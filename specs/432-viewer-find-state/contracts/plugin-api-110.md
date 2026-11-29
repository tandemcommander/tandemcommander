# Contract: plug-in interface 110 - the viewer find state (feature 432)

`LAST_VERSION_OF_SALAMANDER` 109 → **110**. Append-only: two methods appended at the **end** of
`CSalamanderGeneralAbstract` (`src/plugins/shared/spl_gen.h`), constants after the class, history
entry in `src/plugins/shared/spl_vers.h`. Plug-ins built for 104-109 keep loading and running
unchanged (they never call the methods). A plug-in built against 110 that may run on an older program
checks the version passed at entry (>= 110) before calling; the plug-ins of the tree require the
current version at load.

The program keeps **one** viewer find state, shared by its built-in viewer and plug-in viewers: the
term (at most 200 UTF-8 bytes in the program), Case sensitive, Whole words, Hex, Regular expression,
and the built-in viewer's search direction. The *Find Files* window copies its *Containing* text into
it before it opens a viewer (when *Copy find text* is on, the default), a new built-in viewer window
starts from it and writes a term confirmed in its Find dialog back at once (feature 432, review 2 -
before, a closed window wrote its whole copy back, also a term it had only read), and the configuration saves it
(`Viewer` / `Find Text`).

```cpp
// flags of GetViewerFindStateW / SetViewerFindStateW (feature 432, interface version 110)
#define SALVIEWERFIND_CASESENSITIVE 0x0001
#define SALVIEWERFIND_WHOLEWORDS 0x0002
#define SALVIEWERFIND_HEXMODE 0x0004 // the text is hex digits ("41 42") - reported by Get, ignored by Set
#define SALVIEWERFIND_REGULAR 0x0008 // the text is a regular expression - reported by Get, ignored by Set
// a buffer of this many WCHARs always holds the text of the state with its terminator
#define SALVIEWERFIND_TEXTSIZE 201

// reads the viewer find state: the term into 'text' (UTF-16, 'textSize' WCHARs with the
// terminator) and SALVIEWERFIND_xxx into 'flags'; FALSE (and text[0] = 0 when textSize > 0) when
// 'text' or 'flags' is NULL or the term does not fit 'textSize' - a term is never cut. An empty term
// is TRUE with text[0] = 0.
// can be called from any thread
virtual BOOL WINAPI GetViewerFindStateW(WCHAR* text, int textSize, DWORD* flags) = 0;

// writes the viewer find state: the term 'text' (UTF-16, terminated, not empty) searched as plain
// text with SALVIEWERFIND_CASESENSITIVE / SALVIEWERFIND_WHOLEWORDS from 'flags' (other bits ignored);
// Hex and Regular expression are switched off, the direction is kept, and the term becomes the first
// entry of the built-in viewer's find history. FALSE (nothing changed) when 'text' is NULL or empty,
// or the term does not fit the program's state (more than 200 UTF-8 bytes) - a term is never cut.
// can be called from any thread
virtual BOOL WINAPI SetViewerFindStateW(const WCHAR* text, DWORD flags) = 0;
```

A lone surrogate in the term survives a write and a read unchanged (WTF-8 inside the program).

## Program side

- One critical section guards the state and the find history; every access of the program takes it
  (the Find window's copy, a new built-in viewer window and its Find dialog's OK, configuration save and load,
  clearing and importing the history, the two methods). It is never held across a message box or a
  message sent to another thread's window.
- Pure rules: `src/common/salviewerfind.h` (header-only), checked by `saltests`
  (`TestViewerFind432`); `zip.cpp` asserts at compile time that its flag values equal
  `SALVIEWERFIND_*`.

## Users in the tree

| Plug-in | Use |
|---|---|
| codeview | `ViewFile` (main thread) reads the state for the new window and takes it when it is neither Hex nor Regular and not empty; each search with a non-empty term (Find dialog, F3, Shift+F3) writes the term and its Case / Whole words; a refused write leaves the shared state and the window still searches its whole term |

## Documentation

`architecture/06-plugin-architecture.md` lists the two methods.
