# Data model - 445

- **SalEnvEntry**: `Name` (UTF-16, never starts with `=`, no `=` after its first unit), `Value` (UTF-16,
  may be empty). Exact copies of what the environment block holds - never converted.
- **Environment snapshot**: `std::vector<SalEnvEntry>` sorted by `SalEnvNameCompare` (ordinal,
  case-insensitive). Entries of the block that start with `=` (per-drive current directories) are not in it.
- **Remembered differences** (`EnvVariablesDiff`): the entries of the start snapshot whose name the
  regenerated snapshot lacks (`SalEnvLauncherOnly`), kept for the life of the process, recomputed when the
  option is switched on in the configuration.
- Lifecycle: start (option on) -> snapshot -> regenerate -> snapshot -> differences -> re-add those absent;
  "Environment" notification -> regenerate -> snapshot -> re-add those of the differences still absent.
