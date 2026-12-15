# Data model - 491

- **Named stream** (`DATA_STREAM_I<char>`, `library/snapshot.h`): `DSName` (UTF-8, read from the image,
  untrusted; NULL for the unnamed stream), `DSSize`, data.
- **Decision** (`SalUndeleteStreamNameUsableU8(DSName)`): usable / refused. Refused -> asked (Skip, Skip
  all, Cancel) unless `SkipAllBadStreamNames` is set.
- **Operation state** (`CPluginFSInterface`): `SkipAllBadStreamNames` - FALSE at the start of Copy / Move
  out of Undelete and of F3; TRUE after *Skip all*.
