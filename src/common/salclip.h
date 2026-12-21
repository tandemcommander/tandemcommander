// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Clipboard CF_HDROP helpers for long (>MAX_PATH) UTF-8 paths (feature 027).
// Pure functions over DROPFILES memory blocks; unit-tested in saltests.

#pragma once

// Builds a CF_HDROP block (GMEM_MOVEABLE | GMEM_DDESHARE): DROPFILES header
// with fWide=TRUE followed by a NUL-separated, double-NUL-terminated list of
// UTF-16 paths converted from the UTF-8 inputs. The DROPFILES format itself
// has no path-length limit, unlike the shell "copy" verb route. Returns NULL
// on invalid UTF-8, empty input, or allocation failure. On success the caller
// owns the handle (SetClipboardData takes ownership when it succeeds).
HGLOBAL SalBuildWideDropFiles(const char* const* utf8Paths, int count);

// Scans a DROPFILES block (wide or ANSI) of 'blockSize' bytes. Returns the
// number of paths and sets *longestLen (may be NULL) to the length of the
// longest path in characters. Returns -1 for a malformed/truncated block
// (never reads past blockSize).
int SalScanDropFiles(const DROPFILES* df, SIZE_T blockSize, int* longestLen);

// Feature 516: the first path of a DROPFILES block, whole. The result of
// SalDropFilesFirstPathU8 (contract specs/516-drop-long-names/contracts/drop-path-reader.md):
#define SAL_DROPPATH_OK 0      // *pathU8 holds the whole first path (UTF-8 / WTF-8, malloc)
#define SAL_DROPPATH_NONE 1    // malformed block (an offset or a name outside it) or an empty list
#define SAL_DROPPATH_TOOLONG 2 // the first path has 32,767 UTF-16 units or more (Windows' limit)
#define SAL_DROPPATH_BADTEXT 3 // a narrow list whose bytes are not valid text of the code page
#define SAL_DROPPATH_NOMEM 4   // low memory

// Reads the first path of a DROPFILES block of 'blockSize' bytes, never outside the block. A wide
// list is taken as it is; a narrow list is code-page text by its format and is decoded from 'acp'
// (CP_ACP in the program) - Unicode is never converted into the code page and code-page bytes are
// never taken as UTF-8. The length is counted in UTF-16 units. '*pathU8' (free() it) is set only for
// SAL_DROPPATH_OK, else NULL; '*count' (may be NULL) is the number of paths for OK, else 0.
int SalDropFilesFirstPathU8(const DROPFILES* df, SIZE_T blockSize, UINT acp, char** pathU8, int* count);

// Feature 516: does a text of 'insertUnits' UTF-16 units, replacing a selection of 'selUnits'
// units, fit an edit holding 'textUnits' units whose text limit is 'limitUnits'? (An edit inserts
// only what fits its limit - a dropped path is refused instead of being cut.) FALSE for a negative
// argument or a selection longer than the text.
BOOL SalEditInsertFits(int textUnits, int selUnits, int insertUnits, int limitUnits);

// Feature 516: code-page text (a narrow file list or file-name map) -> UTF-8, strictly: bytes that are
// not valid text of 'acp' give NULL (refused - a substitute character would name another file), as
// does low memory. 'len' -1 = up to the terminator; an empty text gives "". free() the result.
char* SalAcpToU8AllocStrict(const char* s, int len, UINT acp);

// Feature 516: checks a list of NUL-terminated strings ending with an empty one (a file-name map of
// CF_HDROP, narrow or wide) inside a block of 'blockSize' bytes: the number of strings, or -1 when
// the list does not end inside the block. Never reads outside it.
int SalScanStringList(const void* list, SIZE_T blockSize, BOOL wide);

// Feature 516: TRUE when a user menu item's name or command (UTF-8 / WTF-8) is one the user menu
// keeps: fewer than SAL_MAX_PATH_W UTF-16 units, as Windows counts a path (it then also fits
// SAL_MAX_PATH_UTF8 bytes with its terminator - the buffer it is loaded into). NULL is the empty text.
BOOL SalUMItemTextFits(const char* text);

// Feature 516: the texts of the user menu item that a file dropped onto the user menu bar becomes:
// '*command' (malloc, free() it) is 'path' with every '$' doubled, '*name' points at the name part of
// 'path'. Both must pass SalUMItemTextFits; otherwise FALSE with '*tooLong' TRUE (refused, never
// cut). FALSE with '*tooLong' FALSE on low memory. '*command' is NULL unless TRUE.
BOOL SalUMDropItemTexts(const char* path, char** command, const char** name, BOOL* tooLong);
