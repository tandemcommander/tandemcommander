# Data model - 474

- **Policy value (per hive: user, machine)**: absent, or a 32-bit number read from `DisableRegistryTools`
  (`REG_DWORD`, or `REG_BINARY` of 4 bytes). Other forms count as absent.
- **Decision**: blocked = (user present and non-zero) or (machine present and non-zero).
- Nothing is stored or written.
