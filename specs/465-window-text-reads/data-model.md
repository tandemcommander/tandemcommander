# Data model - 465-window-text-reads

- **Window-text read site**: file:line, API, buffer size, field limit (UTF-16 units), class (U / C / N /
  L / F / S, plan.md), encoding in the program (UTF-8 / code page), consumer, change. Recorded per site
  in `fix-log.md` *Sites*.
- **Master Password bytes**: `WideCharToMultiByte(CP_ACP, 0)` of the typed text; at most 127 bytes; a
  new password must be whole within them; an entered one is its longest whole-character prefix within
  them. Wiped after use.
No stored format changes.
