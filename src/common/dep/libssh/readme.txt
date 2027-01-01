libssh - SSH library (the client only)

Vendored version: release 0.12.2 (28 July 2026)
  archive libssh-0.12.2.tar.xz
  SHA-256 49560f677d96e3706a904ac2de1116e25f3680937d51e5c92198fcba4a1c1e9f
  signature checked: key 88A2 28D8 9B07 C2C7 7D0C 7809 03D5 DF8C FDD3 E8E7 (Jakub Jelen), the one libssh.org names
License: LGPL version 2.1 (some files: or later) with an exception for OpenSSL (COPYING); parts under a BSD license (BSD). Notices: doc\third_party.txt,
  doc\license\. It is linked into sftp.spl, so its sources are here and with the sources of every release.

Who uses it: the SFTP plug-in (feature 573; libssh2 before), nobody else, and there only sshlink.cpp and sshkey.cpp. The cryptography is
src\common\dep\openssl. No DLL is shipped.

What is here
  The sources of the client in upstream's layout, with our patches ALREADY APPLIED, and the version header its CMake would make. Everything
  outside patches\ and vcxproj\ (and this file) is written by tools\libssh\import_libssh.py. NEVER EDIT A FILE HERE: change the patch, run the
  script. "import_libssh.py <archive> --check" says whether the tree is what the release and the patches make.
  patches\                      our changes, one file for each subject; each place has a comment "Tandem Commander, NN-name"
  vcxproj\config.h              what CMake would find out, and why each part is off (by hand)
  vcxproj\openssl\             two old headers of OpenSSL libssh asks for
  vcxproj\tc_libssh_env.h       in front of every source: no environment variable is read; its memory is ours
  vcxproj\tc_libssh_memory.c    blocks are cleared before they are freed (passwords, keys, decrypted packets)
  vcxproj\libssh.vcxproj        the static library (a project of salamand.sln, built before sftp)

Not compiled: the SFTP client of the library (sftp.c, sftp_aio.c, sftp_common.c; the plug-in has its own, see
  specs\573-sftp-libssh\research.md), scp, the server, GSSAPI, FIDO2, PKCS#11, zlib, the starting of programs.

The patches (lines added / removed), and what fails without them (measured; rows of src\plugins\sftp\test\hostile_packets_server.py)
  01-wait      +148 -6   A wait is done in short pieces on a socket that never blocks, and asks the plug-in in between: cancel, time-out.
                         Counts what brings an operation forward (ssh_get_progress): messages that bring nothing only 32 times. sshlink.cpp is
                         built on it. Rows: stop-*, busy-*, *-silent, *-busy, *-trickle, *-slow*.
  02-errors    +169 -18  What is impossible in the protocol ends the connection instead of a line in a log; after an error nothing more is
                         sent; requests of the server are refused; queues are limited; a renewal cannot bring another host key.
                         21 rows, among them renewal-with-another-host-key, *-empty-payload, service-accept-*, kbdint-*, channel-*-short,
                         renewal-no-mac-*, no-memory-for-own-mac-*, upload-rekey-global-request; and 163 of the refusals of memory.
  03-socket    +2 -2     SSH_OPTIONS_FD took only 16 bits of the socket's number: numbers above 65535, in a program with many handles.
  04-rsa       +36 -0    An RSA key signs with rsa-sha2-512, and the plug-in can ask for rsa-sha2-256 (servers that announce nothing); it
                         can ask which signatures the server announced. Never SHA-1. sshlink.cpp is built on it. Rows: sign-*; matrix572.py.
  05-no-files  +6 -0     known_hosts, ~/.ssh and the folder of the user are not looked for. Probe: specs\573-sftp-libssh\probe\library573.py.
  06-lock      +5 -34    The lock of the initialization needs no DllMain: a plug-in is loaded and unloaded.
  07-renewal   +5 -3     A server may renew the keys during the login; a request made during a renewal waits for its end.
                         7 rows: renewal-in-*, renewal-while-user-thinks, renewal-no-mac-in-*, kex-mlkem-in-login.
  08-memory    +21 -9    Places that used a pointer without asking whether there was memory: 140 of the 4,348 refusals (the rows "memory").

  09-wipe      +3 -0     The hash of a key's passphrase is cleared from the stack. Nothing fails without it; found by reading.
  10-group     +1 -1     A server that exchanges a Diffie-Hellman group is asked for 4096 bits, not 2048. Rows: good-gex, *-gex.
  11-signature +3 -2     The server signs with the method both sides agreed on; any other of the client's list was taken too. Rows: hostkey-rsa-*.

How to update (read https://www.libssh.org/security/ and the release notes; a fix of security soon)
  1. Download libssh-0.12.x.tar.xz and its .asc from https://www.libssh.org/files/0.12/; check the signature; put the version, the date and
     the SHA-256 above.
  2. python tools\libssh\import_libssh.py <archive>. A patch that does not apply is named. Most are a few lines at the edge of a function; what
     upstream has fixed in the meantime is taken out of the patch, and out of the list above.
  3. Read "git diff". New options of its CMake belong into vcxproj\config.h; a new source that reads a file, a variable or starts something
     is a question for FR-013 of the feature.
  4. The version in tools\sbom\components.json, doc\third_party.txt and architecture\04-dependencies.md (tools\check_vendored_versions.py
     compares them), and in PRIVACY.md (the program names itself SSH-2.0-libssh_<version> to a server); python tools\build_vendored_notices.py;
     python tools\sbom\sbom.py check and cve.
  5. Build, then src\plugins\sftp\test\: run_hostile_packets.cmd (four runs, see its head); with Docker
     specs\573-sftp-libssh\probe\openssh573.py (1,500 key exchanges, threads, a slow line).
  A new series (0.13) also needs config.h read again, and the functions sshlink.cpp declares itself.
