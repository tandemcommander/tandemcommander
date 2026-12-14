# Data model - feature 489

On-disk structures read by the plug-in (no new stored data).

| Structure | Values checked | Rule (salundeletedisk.h) | On failure |
|---|---|---|---|
| NTFS boot sector | BytesPerSector, SectorsPerCluster, ClustersPerMFTRecord | `SalNtfsRecordGeometry` | volume refused (`IDS_ERRORVOLUMETYPE`) |
| $MFT stream | size: >= 1 record, <= volume bytes | plug-in (ntfs.h) | `IDS_MFTRECORDDAMAGED` |
| MFT record | UpdateOffset + USA | `SalNtfsUsaFits` | record skipped (0: refused) |
| MFT record | BaseRecord | `SalNtfsRecordNumber` | record skipped |
| attribute | Length, NameOffset/NameLength, AttrOffset/AttrLength, DataRunsOffset, CompressionUnit, SI/FN/VI value sizes | `SalNtfsCheckAttribute`, `SalNtfsRecordAttributesOk` | record skipped |
| $FILE_NAME | ParentDir | `IsValidRef` range | virtual folder |
| data stream | resident vs non-resident | plug-in | other kind ignored |
| data run | length / offset field widths | `SalNtfsRunFieldsOk`, `SalNtfsRunValue*` | runs damaged (read error) |
| compressed unit | chunk headers, lengths, back references | `SalLznt1Decompress*` | raw data |
| FAT boot sector | BytsPerSec, SecPerClus, NumFATs, FATSz, TotSec, RootEntCnt, RootClus | `SalFatGeometryCheck` | volume refused |
| FAT chain | entries | `SalClusterChainLength` | chain ends |
| exFAT boot sector | exponents, FATs, FATLength, ClusterCount, RootDirFirstCluster | `SalExFatGeometryCheck` | volume refused |
| exFAT chain / directory | chain, contiguous size | `SalClusterChainLength`, `SalExFatDirClusterLimit`, `SalExFatContiguousFits` | directory not read |
