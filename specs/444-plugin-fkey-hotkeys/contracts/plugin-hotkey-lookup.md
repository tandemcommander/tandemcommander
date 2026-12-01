# Contract - the plug-in hot-key lookup of a key-down (feature 444)

Internal to the core (no plug-in interface change).

```cpp
// src/common/salpluginhotkey.h
WORD SalPluginHotKeyFromKeyDown(WPARAM vk, BOOL ctrl, BOOL shift, BOOL alt, BOOL extended);
```

| Input | Result |
|---|---|
| `vk` 0 or `vk` > 0xFF | 0 - never looked up |
| otherwise | `MAKEWORD((BYTE)vk, mods)`; `mods` = `HOTKEYF_CONTROL` if ctrl, `HOTKEYF_SHIFT` if shift, `HOTKEYF_ALT` if alt, `HOTKEYF_EXT` if extended |

- The key code is never mapped: VK_F1 (0x70) stays 0x70, VK_NUMPAD1 (0x61) stays 0x61,
  'U' (0x55) stays 0x55.
- `CPlugins::QueryHotKey(wParam, lParam, ...)` = `FindHotKey(SalPluginHotKeyFromKeyDown(wParam,
  Ctrl down, Shift down, Alt down, lParam bit 24), FALSE, NULL, ...)`; 0 -> FALSE.
