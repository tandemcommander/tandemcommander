# Data model: Tree view mode (454)

## 1. Tree row (an item of the panel)

An ordinary `CFileData` in `Dirs` (folders, `..` at index 0) or `Files`.

| Field | In Tree |
|---|---|
| `Name` | path relative to the root, separator `\`, no leading/trailing separator (`src\app\main.cpp`); unique in the panel |
| `NameLen` | length of the whole relative name |
| `Ext` | points into the **last component** (dirs: as the panel rule `SortDirsByExt`) |
| `DosName` | the 8.3 name of a top-level item; `NULL` for nested items |
| other fields | as in Detailed (size, attributes, time, link, hidden, icon overlay, selection) |

Derived (never stored, `saltreeview.h`):
- depth = number of `\` in `Name`;
- parent = `Name` up to the last `\` (empty = the root);
- last component = after the last `\`.

## 2. Tree state of a panel (`CFilesWindow`)

| Member | Meaning |
|---|---|
| `TreeWanted` | the user chose Tree; survives archives and plug-in FS (D2) |
| `TreeExpanded` | set of expanded relative paths, keyed by the exact spelling of the listing (review 7: twins `D` and `d` of a case-sensitive folder are two folders); a remembered or typed spelling is matched by the file-system rule only when no exact one exists |
| `TreeUnreadable` | set of relative paths whose listing failed (row mark) |
| `TreeRowToItem`, `TreeItemToRow` | the display permutation of the current `Dirs`/`Files` (or the quick-search views) |
| `TreeRootMemory` | LRU of up to 10 `(root, expanded set, focused relative path)` of the active tab |

Transitions:
- **expand F**: the listing of F is appended, F joins `TreeExpanded`, and the rows are rebuilt.
- **collapse F**: every item under `F\` is removed (its selection is cleared first), F and its
  descendants leave `TreeExpanded`, and the rows are rebuilt.
- **re-root R**:
  1. the current root's state goes into the LRU;
  2. the panel changes its path to R (a history entry);
  3. R's state is taken from the LRU if present (an up re-root also expands the old root and
     focuses it);
  4. the new state is read.
- **refresh**: the root and the expanded folders are read again. Expanded entries that vanished
  are dropped. Focus, scroll and selection are kept by relative path.

Validation:
- a relative path is never cut;
- an entry that does not fit the 32 KiB state cap is dropped whole;
- a path with a `..` or `.` component, or one that is absolute, is rejected at load.

## 3. Display order

```
row 0: ..
then DFS(root):  for each child folder C (panel sort, by last component):  C, DFS(C) if expanded
                 for each child file (panel sort)
```

An item whose parent is not shown (not possible after a consistent rebuild) goes at the end.

## 4. Configuration values (registry, `SALAMANDER_ROOT_REG`)

| Value (key `Configuration`) | Type | Default | Range |
|---|---|---|---|
| `Tree Indent Chars` | DWORD | 4 | 1-12 (clamped) |
| `Tree Indent Guides` | DWORD | 1 | 0/1 |
| `Tree Remember Expansion` | DWORD | 1 | 0/1 |
| `Tree Expand Limit` | DWORD | 5000 | 100-100000 (clamped) |
| `Tree Exclude Masks` | string | "" | mask group syntax (`*.obj;node_modules`) |
| `Tree Show Excluded` | DWORD | 0 | 0/1 |

Panel keys (`Left Panel` / `Right Panel`) and each tab key (`…\Tabs\<n>`):

| Value | Type | Meaning |
|---|---|---|
| `View` | DWORD | unchanged meaning; 2 (Detailed) while Tree is chosen, so 0.4.0 shows Detailed |
| `Tree` | DWORD | 1 = Tree chosen; absent/0 = no |
| `Tree State` | string | serialised LRU (§5); written only while *Save history* is on; deleted by *Clear History* |

## 5. `Tree State` serialisation

The value is a UTF-8 string of records separated by `|` (newest first). Each record has fields
separated by `\x1F`. The format version is the first field of the value: `1`.

```
1|<root>\x1F<focus rel>\x1F<expanded rel 1>\x1F<expanded rel 2>...|<root 2>...
```

- `|` and `\x1F` cannot occur in Windows file names.
- At most 10 roots are kept.
- The total is at most 32,768 bytes. Expanded entries that would exceed it are dropped whole,
  longest-depth first; the root record itself is dropped whole if it cannot fit.
- When parsing, records with an empty or relative root are skipped, as are entries with an
  absolute path, a `.` or `..` component, or empty components.

## 6. Page index remap

`SalCfgPageIndexFrom453(i)` = `i < 14 ? i : i + 1`.

It is applied once, when `LastFocusedPage` is read from a configuration that has no
`Tree Indent Chars` value.
