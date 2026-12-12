# Data model - 469

- **Ignore item** (`CFindIgnoreItem`): `Path` (heap UTF-8/WTF-8 string, any length), `Enabled`.
  Stored as `Find Ignore\<n>\Path` (REG_SZ, UTF-16 in the registry) and `Enabled` (DWORD, only when 0).
  Unchanged by this feature, except that a `Path` of any length now loads whole.
- **Display copy**: at most MAX_PATH - 1 bytes, cut at a whole letter; never stored.
