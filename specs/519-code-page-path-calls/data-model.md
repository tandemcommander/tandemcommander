# Data model - 519

No stored data changes. The one entity is a **path**: UTF-8 (WTF-8) text held by the core, converted
whole to UTF-16 at the Windows boundary (the `\\?\` form where Windows needs it for a long path);
never cut, never converted through the code page. The registry value of the Explorer-extension
registration (`CLSID\{A6D5A8E2-...}\InProcServer32`, default value, REG_SZ) keeps its key and type;
it is now written and read as UTF-16, so a non-ASCII folder is stored as its true name.
