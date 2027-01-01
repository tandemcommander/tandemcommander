# Dependencies

## Dependency Management

Open Salamander has **zero external package managers** — no NuGet, no
vcpkg, no Conan. All third-party libraries are embedded as source code
in the repository or provided as pre-built binaries in
`src\plugins\shared\libs\`.

## Included Third-Party Libraries

| Library | Location | License | GPLv3 OK | Used By |
|---------|----------|---------|----------|---------|
| zlib 1.4 | src/common/dep/zlib/ | zlib License | Yes | salamand (service for the ftp and uniso plugins; pnglite), saltests |
| bzip2 1.0.8 | src/common/dep/bzip2/ | BSD-like | Yes | salamand, tar plugin, saltests (one copy since 471) |
| AES (Gladman) | src/common/dep/crypt/ | BSD | Yes | salamand (encryption) |
| SQLite 3.55.0 | src/common/dep/sqlite/ | Public Domain | Yes | salamand (`utils\sqlite.dll`, the Google Drive folder) |
| PNGLite | src/common/dep/pnglite/ | zlib License | Yes | salamand (PNG support) |
| NanoSVG | src/common/dep/nanosvg/ | zlib License | Yes | salamand (SVG icons) |
| fmt | src/common/dep/fmt/ | MIT | Yes | salamand (formatting) |
| WIL | src/common/dep/wil/ | MIT | Yes | salamand, plugins |
| libssh 0.12.2 | src/common/dep/libssh/ | LGPL 2.1 | Yes | sftp plugin (the SSH client) |
| OpenSSL 3.5.10 | src/common/dep/openssl/ | Apache 2.0 | Yes | sftp plugin and libssh in it |
| libexif | src/plugins/pictview/ | LGPL 2.1 | Yes | pictview plugin |
| CHMLIB | src/plugins/unchm/ | LGPL 2.1 | Yes | unchm plugin |

### Library Details

**zlib** — General-purpose compression. Used by the main application,
which offers it to plugins (FTP MODE Z, UnISO disk images), and by
PNGLite. ZIP and TAR have their own Info-ZIP inflate.
Embedded as C source files (adler32.c, compress.c, crc32.c, deflate.c,
inffast.c, inflate.c, inftrees.c, trees.c, zutil.c).

**bzip2** — Alternative compression algorithm. Embedded as C source
with `BZ_NO_STDIO` preprocessor definition.

**AES (Brian Gladman)** — AES encryption implementation. Used for
encrypted archive support. Files: aescrypt.c, aeskey.c, aestab.c,
fileenc.c, hmac.c, pwd2key.c, sha1.c.

**SQLite** — Embedded relational database. The main application reads
the folder of Google Backup and Sync with it (`src/shiconov.cpp`). Built as a separate DLL project (sqlite.vcxproj) with
`SQLITE_API=extern __declspec(dllexport)`.

**libssh** — the SSH client (feature 573, in place of libssh2), a static library
(`libssh.vcxproj`) linked into `sftp.spl`. The tree is written by
`tools/libssh/import_libssh.py` from the release and the patches in its
`patches/` and never edited by hand. Only the client is compiled: no server, scp,
compression, GSSAPI or configuration files; it reads no file and no environment
variable. Its SFTP part is not used - the plugin has its own
(`src/plugins/sftp/sshlink.cpp`), the only file besides `sshkey.cpp` that calls
the library. Switches and the way to a new version: its `readme.txt`.

**OpenSSL** — libcrypto only, a static library (`openssl.vcxproj`) linked into
`sftp.spl`; no DLL is shipped. The repository holds the sources with the files
OpenSSL's Configure generates, so the build needs neither Perl nor NASM. The
tree is written by `tools/openssl/import_openssl.py` and never edited by hand.
It reads no configuration file, environment variable or module. Switches, duties
of who links it and the way to a new version: its `readme.txt`. It is not a
FIPS-validated module.

The versions of zlib, SQLite, libssh and OpenSSL above, that of the 7-Zip engine
(`src/plugins/7zip/7za`), in `doc/third_party.txt` and in the sources are
compared by `tools/check_vendored_versions.py` on every build (features 532, 553, 572, 573).

**The list of all third-party parts** (feature 560) is `tools/sbom/components.json`:
version, licence, origin, subset, local changes, binaries. Every build compares it
with the sources and `doc/third_party.txt`, `build.cmd dist` makes the SBOM of the
release from it, a weekly workflow asks the vulnerability databases. A new or
updated dependency changes it: `tools/sbom/README.md`.

**WIL (Windows Implementation Library)** — Microsoft's lightweight
C++ helpers for Windows programming. Header-only library providing
RAII wrappers, error handling, and COM helpers.

**fmt** — Modern C++ formatting library. Used as an alternative to
printf-style formatting.

**NanoSVG** — Lightweight SVG parser and rasterizer. Used for
scalable icon rendering.

**PNGLite** — Minimal PNG reader. Used for loading PNG images
without heavy dependencies.


## Missing / External Dependencies

These dependencies are required by certain plugins but are NOT included
in the repository.

| Dependency | Required By | Issue | Impact | Proposed Solution |
|------------|-------------|-------|--------|-------------------|
| pvw32cnv.dll | pictview | Proprietary image engine, not open-sourced | PictView cannot convert all image formats | Replace with [WIC](https://learn.microsoft.com/en-us/windows/win32/wic/-wic-about-windows-imaging-codec) (Windows Imaging Component) |
| unrar.dll | unrar (off in `plugins.cfg`) | Not shipped. The UnRAR licence **permits** redistribution (clause 3, <https://spdx.org/licenses/UnRAR.html>); the real issue is that the "unRAR restriction" is not GPL-compatible (feature 084 research R4) | RAR archives are read by the 7zip plug-in (feature 087), whose source-built engine — 7-Zip 26.06 — contains 7-Zip's RAR decoder (same unRAR restriction, documented in `doc/third_party.txt`) | Keep the plug-in off |
| OpenSSL 1.0 DLLs | ftp | Libraries not included; the plug-in is written for the old interface and cannot use the OpenSSL above | FTP plugin lacks FTPS (SSL/TLS) support | Build from [openssl.org](https://www.openssl.org/) source or use vcpkg |

### Build Impact of Missing Dependencies

| Plugin | Can Build? | Functionality Loss |
|--------|-----------|-------------------|
| pictview | Yes (partial) | Some image formats not supported without pvw32cnv.dll |
| unrar | Yes (compiles) | Cannot function at runtime without unrar.dll (not needed: see above) |
| ftp | Yes (partial) | No SSL/TLS support without OpenSSL |

## Windows SDK Dependencies

The application links against standard Windows SDK libraries:

| Library | Purpose |
|---------|---------|
| kernel32.lib | Core Windows API (implicit) |
| user32.lib | Window management (implicit) |
| gdi32.lib | Graphics (implicit) |
| htmlhelp.lib | HTML Help system |
| comctl32.lib | Common controls (ListView, TreeView, etc.) |
| mpr.lib | WAN networking functions |
| wsock32.lib | Windows Sockets |
| netapi32.lib | Network management |
| msimg32.lib | Image manipulation (AlphaBlend, etc.) |
| shlwapi.lib | Shell utility functions |
| winhttp.lib + delayimp.lib | The check for a new version (feature 123): one HTTPS request to `api.github.com`. `winhttp.dll` is **delay-loaded** (`DelayLoadDLLs` in `src/vcxproj/sal_base.props`), so it is loaded only when a check runs, on the worker thread; a program with the check turned off never loads it. The only other WinHTTP user in the tree is the Markdown Viewer plugin (`mdview/remotefetch.cpp`); the two requests have opposite contracts and deliberately share no code. |

## Pre-Built Binaries

`src\plugins\shared\libs\` contains pre-built library files for x86
and x64 platforms. These are referenced by plugins that need shared
binary components.

## License Compatibility Summary

The installer and the portable edition are distributed under the **GNU GPL
version 3 or later**; our own source files stay "version 2 or later" (feature
571). The reason: Apache 2.0 (grammars of the Code Viewer, OpenSSL 3) is
compatible with version 3 of the GPL and not with version 2, and a plug-in and
the program are one combined program. So every part that is built into or shipped
with the packages must be GPLv3-compatible:

- fits: public domain, MIT, BSD, zlib, bzip2, ISC, Apache 2.0, MPL 2.0, LGPL 2.1
  or later, GPL "version 2 or later";
- does not fit: GPL "version 2 only", and GPL "version 3 only", which would take
  "or later" away from the packages.

The table of every shipped part with its licence and the reason, and the
questions that are still open (WTL, the Info-ZIP derived code, MD5, the ISZ SDK,
the TWAIN header, the unRAR restriction), is in
`specs/571-packages-gpl3/research.md`.

The libraries of the table above are compatible:
- Public Domain (SQLite) — no restrictions
- BSD/MIT/zlib (zlib, bzip2, AES, PNGLite, NanoSVG, fmt, WIL, cmark-gfm) — permissive
- LGPL 2.1 (libexif, CHMLIB) — compatible when dynamically linked

The missing pvw32cnv.dll is proprietary and cannot be distributed.
Any replacement must be GPLv3-compatible.
