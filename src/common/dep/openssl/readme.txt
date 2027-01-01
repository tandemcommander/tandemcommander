OpenSSL - cryptographic library (libcrypto only)

Vendored version: release 3.5.10 (1 December 2026)
  archive openssl-3.5.10.tar.gz
  SHA-256 809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
  tag openssl-3.5.10, commit 938b2b47eb2a7c2d12fd0f23aa14b560249883ca
License: Apache License 2.0 (LICENSE.txt; notices: doc\third_party.txt, doc\license\openssl_file_notices.txt)
The 3.5 series gets long-term support (fixes of security) until 8 April 2030.

Who uses it: libssh2 inside the SFTP plug-in (feature 572), nobody else. It is linked into sftp.spl; no DLL is shipped. There is no TLS in it: the
FTP plug-in's src\plugins\ftp\openssl holds only old headers of another interface and has nothing to do with this library.

What is here
  The sources that the static libcrypto and its default provider are made of, in upstream's layout, WITH the files that OpenSSL's Configure and
  makefile generate (headers, tables, assembler code for ml64). So the build needs Visual Studio and nothing else: no Perl, no NASM.
  Everything is written by tools\openssl\import_openssl.py, except this file and two in vcxproj\. NEVER EDIT A FILE HERE: a fix comes with a new
  release, or as a rule of the script. "import_openssl.py <archive> --check" says whether the tree is what the script makes.
  vcxproj\openssl.vcxproj       the static library (a project of salamand.sln, built before sftp)
  vcxproj\openssl_files.props   the list of sources (written by the script)
  vcxproj\tc_openssl_env.h      see "environment" below

How it is configured (SWITCHES in the script), and why. It runs inside a plug-in that is loaded and unloaded in the process of the user:
  no-autoload-config, no-module, no-dso, no-engine   no openssl.cnf is looked for, nothing can be loaded from a file or folder
  no-ui-console       it can never ask for a passphrase itself; the plug-in asks, in its own dialog
  no-atexit, no-pinshared   it can be unloaded. Whoever links it MUST call OPENSSL_cleanup() after the last use and before the module goes, and
                      OPENSSL_thread_stop() at the end of each thread that used it (sftp: ReleaseSSH(), SFTPConnectThreadProc()). There is no
                      DllMain for it. After OPENSSL_cleanup() the library cannot be started again until the module is loaded anew.
  no-sock, no-http, no-tls ...   no network of its own
  the other no-*      algorithms that libssh2 does not use. MD5 and DES stay: classic PEM files with a passphrase need them, nothing else does.
                      ML-KEM stays for the post-quantum key exchange, which the plug-in does not offer yet.
  environment         getenv and GetEnvironmentVariable find nothing in the sources that call them (OPENSSL_CONF, OPENSSL_ia32cap, ...): the project
                      puts tc_openssl_env.h in front of each. The script finds these sources anew at every import.
  registry            not read: the folders are fixed texts ("*none") that no file can have as a name.
  OPENSSL_NO_FILENAMES   Release only: otherwise the folder names of the build machine are in the plug-in. The Debug library keeps them, the
                      hostile-server suite needs them.
It is not the FIPS provider and no validated module.

How to update (a new 3.5.x: security fixes, do it soon; read https://openssl-library.org/news/)
  1. Download the archive and its .sha256 file from https://github.com/openssl/openssl/releases; put the version, date, SHA-256 and commit above.
  2. python tools\openssl\import_openssl.py <archive>   (about a minute; Visual Studio and the Perl of Git for Windows are enough)
  3. Read "git diff": new files, new sources that read the environment, a changed list.
  4. The version in tools\sbom\components.json (also commit and source_sha256), doc\third_party.txt and architecture\04-dependencies.md
     (tools\check_vendored_versions.py compares them); python tools\build_vendored_notices.py; python tools\sbom\sbom.py check and cve.
  5. Build, then src\plugins\sftp\test\: run_hostile_packets.cmd (three runs, see its head), run_hostile_open.cmd, run_keyauth.cmd; and
     specs\572-sftp-openssl\probe\library572.py with a Release tree (imports, environment, paths).
  A new series (after 3.5) also needs the switches read again: its Configure may bring new algorithms and new ways to read a file.
