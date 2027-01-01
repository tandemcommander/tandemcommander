// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// ****************************************************************************
// A private key file for the login (feature 573; the limits come from feature 572).
//
// The file is read and decrypted here and the library gets the plain key only: it counts the passphrase as many
// times as the file says, fails on an OpenSSH file encrypted with a cipher that has a tag, and its only answer is
// "no", so a wrong passphrase could not be told from a file that no passphrase opens.
// ****************************************************************************

struct ssh_key_struct;

enum CSshKeyResult
{
    skrOk,
    skrLocked,   // the passphrase is wrong, or none was given
    skrUnusable, // no key we can use, whatever the passphrase: damaged, of another kind, or its cost is over the limits
    skrMemory,
    skrMismatch, // an Ed25519 key whose halves do not belong together (feature 575): it must not sign anything
};

// Classic PEM, PKCS#8 and OpenSSH files with an RSA, ECDSA (P-256, P-384, P-521) or Ed25519 key. 'data' is the whole
// file, 'passphrase' may be NULL or "". The caller frees '*key' with SshFreeKey.
CSshKeyResult SshLoadKey(const char* data, int size, const char* passphrase, ssh_key_struct** key);
void SshFreeKey(ssh_key_struct* key); // NULL is fine; the parts of the key are wiped

// feature 575: OpenSSL wipes what it knows to be secret, but its readers of key files and its parameters leave the private
// numbers in blocks they give back. With this every block is wiped. Before the first use of OpenSSL; FALSE = too late.
BOOL SshWipeOpenSSLMemory();
void SshWipeBlock(void* block); // of malloc; NULL is fine
