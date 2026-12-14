# Contract - the name in the disk cache (feature 477)

Internal to the core; it makes explicit what the plug-in interface already states for
`CSalamanderForViewFileOnFSAbstract::AllocFileNameInCache` (`spl_fs.h`: 'nameInCache' is "the last
part of the original file's name"). No ABI change.

`BOOL SalCacheTmpNameIsOneComponentU8(const char* name)` (`src/common/salcachename.h`, pure):

| name | result |
|---|---|
| NULL, `""` | FALSE |
| contains `\`, `/` or `:` | FALSE |
| only `.` and ` ` (`.`, `..`, `...`, ` `, `. .`, `.. `) | FALSE |
| anything else (`ok.txt`, `.bashrc`, `a..b`, `a b`, `x.`, UTF-8 letters, `*`) | TRUE |

`CDiskCache::GetName` with a non-NULL `tmpName` for a key it does not know, and
`CCacheDirData::GetName`: a FALSE name → return NULL, `*exists = TRUE`, `*errorCode =
DCGNE_INVALIDNAME`; nothing on disk is touched.
