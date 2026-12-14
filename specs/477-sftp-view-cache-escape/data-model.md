# Data model - feature 477

- **Name in the cache** (UTF-8 / WTF-8, caller-chosen): valid when non-empty, free of `\`, `/`,
  `:`, and not made only of dots and spaces (`SalCacheTmpNameIsOneComponentU8`). Invalid → the cache
  answers NULL, `exists = TRUE`, `errorCode = DCGNE_INVALIDNAME`; no folder is created, no entry
  added.
- **Cache key** (`uniqueFileName`): unchanged; for SFTP `sftp:user@host:port/remote/path` with the
  real remote name.
