# Data model - 444-plugin-fkey-hotkeys

## Plug-in hot key (unchanged)

`WORD`: LOBYTE = virtual-key code, HIBYTE = `HOTKEYF_SHIFT` (0x01) | `HOTKEYF_CONTROL` (0x02) |
`HOTKEYF_ALT` (0x04) | `HOTKEYF_EXT` (0x08). Stored in `CPluginMenuItem::HotKey` (DWORD with
`HOTKEY_DIRTY` 0x10000 / `HOTKEY_HINT` 0x20000 flags above, `HOTKEY_GET` masks them) and in the
registry value `Plugins\<n>\Menu\<m>\HotKey`. 0 = no binding.

## Looked-up hot key (changed)

Built from a key-down: LOBYTE = the key-down's `wParam` **as it is** (before 444: through the
character case table), HIBYTE = the pressed modifiers plus `HOTKEYF_EXT` from bit 24 of `lParam`.
`wParam` 0 or above 0xFF -> 0 (no lookup). Compared with `HOTKEY_GET(item->HotKey)` by
`CPlugins::FindHotKey`.
