// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salpwdblob.h
//
// The stored forms of a saved password (feature 531). The first byte says which one:
//
//   1  scrambled by a published table (readable by anybody; the portable edition without
//      a Master Password still writes it, its passwords travel with the folder)
//   2  AES under a Master Password, PBKDF2-HMAC-SHA1 with 1000 rounds (only read)
//   3  bound to the Windows account: 03 | CryptProtectData(padded)
//   4  under a Master Password: 04 | rounds u32 LE | salt 16 | nonce 12 | ciphertext | tag 16,
//      key = PBKDF2-HMAC-SHA256(master password, salt, rounds), AES-256-GCM, the first
//      33 bytes are the authenticated data
//
//   padded = length u32 LE | bytes | zeros up to a multiple of 32 (hides the length)
//
// Header-only: the core (pwdmngr.cpp) makes and opens the values, plug-ins only ask
// SalPwdBlobNeedsConversion, saltests check all of it. Forms 1 and 2 live in pwdmngr.cpp.
// Contract: specs/531-one-time-code-dpapi/contracts/stored-password.md
//
//*****************************************************************************

#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <stdlib.h>
#include <string.h>
#include "salrandom.h"

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

#define SALPWD_FORM_SCRAMBLED 1
#define SALPWD_FORM_OLDAES 2
#define SALPWD_FORM_ACCOUNT 3
#define SALPWD_FORM_MASTER 4

#define SALPWD_ROUNDS 600000        // written
#define SALPWD_ROUNDS_MIN 100000    // accepted when read
#define SALPWD_ROUNDS_MAX 10000000  // a damaged value must not block the program for minutes
#define SALPWD_SALT 16
#define SALPWD_NONCE 12
#define SALPWD_TAG 16
#define SALPWD_KEY 32
#define SALPWD_HEADER (1 + 4 + SALPWD_SALT + SALPWD_NONCE) // the authenticated data of form 4
#define SALPWD_PAD 32
#define SALPWD_MAX_PLAIN (1024 * 1024)

// the form of a stored value, 0 = none or unknown
inline int SalPwdBlobForm(const BYTE* blob, int size)
{
    if (blob == NULL || size < 2 || blob[0] < SALPWD_FORM_SCRAMBLED || blob[0] > SALPWD_FORM_MASTER)
        return 0;
    return blob[0];
}

// TRUE when the value needs a Master Password to be opened
inline BOOL SalPwdBlobNeedsMaster(const BYTE* blob, int size)
{
    return blob != NULL && size > 0 && (blob[0] == SALPWD_FORM_OLDAES || blob[0] == SALPWD_FORM_MASTER);
}

// TRUE when the value is not in the form the program would write now, so its owner should open
// it and store it again. An unknown form is never touched.
inline BOOL SalPwdBlobNeedsConversion(const BYTE* blob, int size, BOOL usingMasterPassword, BOOL portable)
{
    int form = SalPwdBlobForm(blob, size);
    int wanted = usingMasterPassword ? SALPWD_FORM_MASTER : portable ? SALPWD_FORM_SCRAMBLED
                                                                     : SALPWD_FORM_ACCOUNT;
    return form != 0 && form != wanted;
}

inline void SalPwdWipeFree(void* mem, size_t size)
{
    if (mem != NULL)
    {
        SecureZeroMemory(mem, size);
        free(mem);
    }
}

inline void SalPwdPutU32(BYTE* p, DWORD v)
{
    p[0] = (BYTE)(v & 0xFF), p[1] = (BYTE)((v >> 8) & 0xFF), p[2] = (BYTE)((v >> 16) & 0xFF), p[3] = (BYTE)(v >> 24); // masked: /RTCc of a Debug core
}

inline DWORD SalPwdGetU32(const BYTE* p)
{
    return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24);
}

// padded form of 'len' bytes; NULL = no memory or too long; freed with SalPwdWipeFree
inline BYTE* SalPwdPad(const BYTE* plain, int len, int* paddedSize)
{
    *paddedSize = 0;
    if (len < 0 || len > SALPWD_MAX_PLAIN || plain == NULL && len > 0)
        return NULL;
    int size = (4 + len + SALPWD_PAD - 1) / SALPWD_PAD * SALPWD_PAD;
    BYTE* p = (BYTE*)calloc(size, 1);
    if (p == NULL)
        return NULL;
    SalPwdPutU32(p, (DWORD)len);
    if (len > 0)
        memcpy(p + 4, plain, len);
    *paddedSize = size;
    return p;
}

// the bytes of a padded form, zero-terminated behind '*len'; NULL when it is not one
inline BYTE* SalPwdUnpad(const BYTE* padded, int size, int* len)
{
    *len = 0;
    if (padded == NULL || size < SALPWD_PAD || size % SALPWD_PAD != 0)
        return NULL;
    DWORD l = SalPwdGetU32(padded);
    if (l > SALPWD_MAX_PLAIN || (int)l > size - 4 || (4 + (int)l + SALPWD_PAD - 1) / SALPWD_PAD * SALPWD_PAD != size)
        return NULL;
    for (int i = 4 + (int)l; i < size; i++)
        if (padded[i] != 0)
            return NULL;
    BYTE* p = (BYTE*)malloc((size_t)l + 1);
    if (p == NULL)
        return NULL;
    memcpy(p, padded + 4, l);
    p[l] = 0;
    *len = (int)l;
    return p;
}

// key = PBKDF2-HMAC-SHA256(password, salt, rounds)
inline BOOL SalPwdDeriveKey(const char* password, const BYTE* salt, DWORD rounds, BYTE* key /* SALPWD_KEY */)
{
    BCRYPT_ALG_HANDLE alg = NULL;
    if (password == NULL || !BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
        return FALSE;
    BOOL ok = BCRYPT_SUCCESS(BCryptDeriveKeyPBKDF2(alg, (PUCHAR)password, (ULONG)strlen(password), (PUCHAR)salt,
                                                   SALPWD_SALT, rounds, key, SALPWD_KEY, 0));
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok)
        SecureZeroMemory(key, SALPWD_KEY);
    return ok;
}

// AES-256-GCM in one step; 'out' has the size of 'in'
inline BOOL SalPwdGcm(BOOL encrypt, const BYTE* key, const BYTE* nonce, const BYTE* aad, int aadSize,
                      const BYTE* in, int size, BYTE* out, BYTE* tag)
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_KEY_HANDLE k = NULL;
    BOOL ok = FALSE;
    if (BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_AES_ALGORITHM, NULL, 0)) &&
        BCRYPT_SUCCESS(BCryptSetProperty(alg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                                         sizeof(BCRYPT_CHAIN_MODE_GCM), 0)) &&
        BCRYPT_SUCCESS(BCryptGenerateSymmetricKey(alg, &k, NULL, 0, (PUCHAR)key, SALPWD_KEY, 0)))
    {
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
        BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = (PUCHAR)nonce;
        info.cbNonce = SALPWD_NONCE;
        info.pbAuthData = (PUCHAR)aad;
        info.cbAuthData = aadSize;
        info.pbTag = tag;
        info.cbTag = SALPWD_TAG;
        ULONG done = 0;
        NTSTATUS st = encrypt ? BCryptEncrypt(k, (PUCHAR)in, size, &info, NULL, 0, out, size, &done, 0)
                              : BCryptDecrypt(k, (PUCHAR)in, size, &info, NULL, 0, out, size, &done, 0);
        ok = BCRYPT_SUCCESS(st) && done == (ULONG)size;
    }
    if (k != NULL)
        BCryptDestroyKey(k);
    if (alg != NULL)
        BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// form 4 with a given nonce (a nonce is never used twice with one key: use SalPwdSealMaster)
inline BOOL SalPwdSealMasterWith(const BYTE* key, const BYTE* salt, DWORD rounds, const BYTE* nonce,
                                 const BYTE* plain, int len, BYTE** blob, int* size)
{
    *blob = NULL;
    *size = 0;
    int paddedSize;
    BYTE* padded = SalPwdPad(plain, len, &paddedSize);
    if (padded == NULL)
        return FALSE;
    int total = SALPWD_HEADER + paddedSize + SALPWD_TAG;
    BYTE* b = (BYTE*)malloc(total);
    BOOL ok = FALSE;
    if (b != NULL)
    {
        b[0] = SALPWD_FORM_MASTER;
        SalPwdPutU32(b + 1, rounds);
        memcpy(b + 5, salt, SALPWD_SALT);
        memcpy(b + 5 + SALPWD_SALT, nonce, SALPWD_NONCE);
        ok = SalPwdGcm(TRUE, key, b + 5 + SALPWD_SALT, b, SALPWD_HEADER, padded, paddedSize, b + SALPWD_HEADER,
                       b + SALPWD_HEADER + paddedSize);
        if (ok)
        {
            *blob = b;
            *size = total;
        }
        else
            free(b);
    }
    SalPwdWipeFree(padded, paddedSize);
    return ok;
}

inline BOOL SalPwdSealMaster(const BYTE* key, const BYTE* salt, DWORD rounds, const BYTE* plain, int len,
                             BYTE** blob, int* size)
{
    *blob = NULL;
    *size = 0;
    BYTE nonce[SALPWD_NONCE];
    return SalGenRandom(nonce, SALPWD_NONCE) &&
           SalPwdSealMasterWith(key, salt, rounds, nonce, plain, len, blob, size);
}

// salt and rounds of a form 4 value; FALSE when its shape is not valid
inline BOOL SalPwdMasterParams(const BYTE* blob, int size, const BYTE** salt, DWORD* rounds)
{
    if (blob == NULL || size < SALPWD_HEADER + SALPWD_PAD + SALPWD_TAG || blob[0] != SALPWD_FORM_MASTER ||
        (size - SALPWD_HEADER - SALPWD_TAG) % SALPWD_PAD != 0)
        return FALSE;
    *rounds = SalPwdGetU32(blob + 1);
    *salt = blob + 5;
    return *rounds >= SALPWD_ROUNDS_MIN && *rounds <= SALPWD_ROUNDS_MAX;
}

// opens a form 4 value; '*plain' (zero-terminated behind '*len') is freed with SalPwdWipeFree
inline BOOL SalPwdOpenMaster(const BYTE* key, const BYTE* blob, int size, BYTE** plain, int* len)
{
    *plain = NULL;
    *len = 0;
    const BYTE* salt;
    DWORD rounds;
    if (!SalPwdMasterParams(blob, size, &salt, &rounds))
        return FALSE;
    int paddedSize = size - SALPWD_HEADER - SALPWD_TAG;
    BYTE* padded = (BYTE*)malloc(paddedSize);
    if (padded == NULL)
        return FALSE;
    BYTE tag[SALPWD_TAG];
    memcpy(tag, blob + size - SALPWD_TAG, SALPWD_TAG);
    if (SalPwdGcm(FALSE, key, blob + 5 + SALPWD_SALT, blob, SALPWD_HEADER, blob + SALPWD_HEADER, paddedSize, padded, tag))
        *plain = SalPwdUnpad(padded, paddedSize, len);
    SalPwdWipeFree(padded, paddedSize);
    return *plain != NULL;
}

// the fixed entropy of form 3: not a secret, it only keeps another program's blind
// CryptUnprotectData of the value from succeeding
inline void SalPwdAccountEntropy(DATA_BLOB* entropy)
{
    static const WCHAR text[] = L"Tandem Commander saved password";
    entropy->pbData = (BYTE*)text;
    entropy->cbData = sizeof(text) - sizeof(WCHAR);
}

// form 3: bound to the Windows account of the current user
inline BOOL SalPwdSealAccount(const BYTE* plain, int len, BYTE** blob, int* size)
{
    *blob = NULL;
    *size = 0;
    int paddedSize;
    BYTE* padded = SalPwdPad(plain, len, &paddedSize);
    if (padded == NULL)
        return FALSE;
    DATA_BLOB in = {(DWORD)paddedSize, padded}, entropy, out = {0, NULL};
    SalPwdAccountEntropy(&entropy);
    if (CryptProtectData(&in, NULL, &entropy, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out))
    {
        BYTE* b = (BYTE*)malloc((size_t)out.cbData + 1);
        if (b != NULL)
        {
            b[0] = SALPWD_FORM_ACCOUNT;
            memcpy(b + 1, out.pbData, out.cbData);
            *blob = b;
            *size = (int)out.cbData + 1;
        }
        LocalFree(out.pbData);
    }
    SalPwdWipeFree(padded, paddedSize);
    return *blob != NULL;
}

inline BOOL SalPwdOpenAccount(const BYTE* blob, int size, BYTE** plain, int* len)
{
    *plain = NULL;
    *len = 0;
    if (blob == NULL || size < 2 || blob[0] != SALPWD_FORM_ACCOUNT)
        return FALSE;
    DATA_BLOB in = {(DWORD)(size - 1), (BYTE*)blob + 1}, entropy, out = {0, NULL};
    SalPwdAccountEntropy(&entropy);
    if (!CryptUnprotectData(&in, NULL, &entropy, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &out))
        return FALSE;
    *plain = SalPwdUnpad(out.pbData, (int)out.cbData, len);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return *plain != NULL;
}
