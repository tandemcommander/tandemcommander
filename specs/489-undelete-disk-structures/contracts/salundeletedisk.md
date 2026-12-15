# Contract - `src/common/salundeletedisk.h` (feature 489)

Header-only, no globals, `<windows.h>`, `<string.h>` and `<stdlib.h>` only. Consumers: the Undelete plug-in's
library headers and saltests. Not part of the plug-in ABI.

| Function | Contract |
|---|---|
| `SalNtfsRecordGeometry(bps, spc, cpmr, &bytes, &sectors)` | true when bps is a power of two in 256..4096, spc >= 1, record 256 B..64 KB (cpmr < 0: 2^-cpmr with -cpmr in 8..16; cpmr > 0: cpmr x spc x bps <= 64 KB), and a record larger than a sector is a whole number of sectors; sectors = bytes / bps |
| `SalNtfsUsaFits(off, sectors, bytes)` | off + 2 x (sectors + 1) <= bytes |
| `SalNtfsRecordNumber(ref, items, &index)` | the low 48 bits < items |
| `SalNtfsCheckAttribute(rec, size, off, &next)` | End when fewer than 4 bytes remain or the type is 0xFFFFFFFF; Bad when the 16 fixed bytes do not fit, Length < 24 (resident) / 64 (non-resident) or past the record, the name, a resident value or the data runs start lie outside the attribute, the compression unit > 4, or a resident SI (< 48), FN (< 66 + 2 x name length) or VI (< 12) value is short; Ok and next = off + Length otherwise |
| `SalNtfsRecordAttributesOk(rec, size, first)` | every attribute Ok up to End |
| `SalNtfsRunFieldsOk(l, o)` | both <= 8 |
| `SalNtfsRunValueUnsigned / Signed(run, len)` | little endian of at most 8 bytes; 0 bytes = 0; signed extends from the top bit, never shifts by 64 |
| `SalLznt1DecompressChunk(src, len, dest, max)` | at most min(max, 4096) bytes written, input never read past len; -1 on a damaged chunk |
| `SalLznt1DecompressUnit(src, srcLen, dest, destLen)` | chunk by chunk inside both buffers; 0-length header zeroes the rest; -1 on damage or when no compressed chunk was met; else the last compressed chunk's result |
| `SalClusterChainLength(first, lo, hi, cap, next, isEnd)` | the number of distinct clusters from first until a terminator, an entry outside [lo, hi) or the first repeat (Brent's cycle detection: at most 3 x cap + 3 calls of next, no memory); at most cap; 0 when first is outside [lo, hi) or cap is 0 |
| `SalClusterRunEnd(lcn, length, left, count)` | lcn when lcn >= count; else lcn + min(length, left, count - lcn) - the end of the run's clusters a bitmap of count clusters holds, never past it |
| `SalFatGeometryCheck(...)` | bps power of two 128..4096, spc >= 1, NumFATs >= 1, FATSz >= 1, TotSec > overhead, >= 1 cluster, FAT entries >= clusters + 2, at most 0x0FFFFFF5 clusters, FAT32 root cluster in [2, clusters + 2); fills the layout |
| `SalExFatGeometryCheck(...)` | sector exp 9..12, cluster exp <= 25 - sector exp, 1..2 FATs, 1..0xFFFFFFF5 clusters, FAT entries >= clusters + 2, root in [2, clusters + 2) |
| `SalExFatDirClusterLimit(bpc, count)` | min(max(256 MB / bpc, 1), count) |
| `SalExFatContiguousFits(first, size, bpc, count, max, &n)` | first in [2, count + 2), n = ceil(size / bpc) in 1..max, first - 2 + n <= count |
| `SalExFatScanDirectory(buf, bytes, isRoot, &sets)` | the exFAT loader's first pass: counts file entry sets (0x05 / 0x85, skipping their secondaries); ends at type 0, after an unknown type or after a root-only type outside the root; returns where the second pass stops, never past bytes (review of 489) |
| `SalClusterOnPath(path, depth, cluster)` | cluster equals one of path[0..depth) - a directory that contains itself or an ancestor (review 4 of 489) |
| `SalDirClustersTotal(count)`, `SalDirClustersCap(limit, left)` | the directory clusters one listing reads in all: 8 x count + 8, where count is what the image or volume holds (`SalReadableClusters` of the medium's size - review 5 of 489), never the boot sector's claim alone; the next directory takes min(its limit, what is left) (review 3 of 489) |
| `SALEXFAT_MAX_DIR_BYTES_HELD`, `SalExFatDirClusterBudget(bpc, count, held)` | 1 GB of directory bytes held at once along the descended path; the budget = min(directory limit, (1 GB - held) / bpc), 0 when nothing is left (review 2 of 489) |
| `SalReadableClusters(imageBytes, bps, firstDataSector, spc, count)` | the clusters an image of imageBytes holds at least in part (partial sector and cluster count), at most count; count when imageBytes is 0 (not known) (review 2 of 489; the budget passes the volume's length too - review 5) |
| `SALEXFAT_MAX_DIR_DEPTH` / `SALEXFAT_MAX_DIR_VISITS` | 200 directory levels; a directory's first cluster is listed at most 8 times (a directory tree made into a lattice of shared clusters is otherwise exponential); the cap is FAT's; the exFAT loader counts no reads - it finds cycles by the path (`SalClusterOnPath`) and reads a directory along every path that reaches it, bounded by `SalDirClustersTotal` (reviews 4-6 of 489: any per-directory count hid a deleted folder's real path behind the copies renames and moves leave) |
| `CSalVisitCounter::Visit(key)` | the number of visits of key including this one, saturating at 255; -1 for key 0 or when memory runs out (the caller then stops descending); `Clear()` forgets all |
