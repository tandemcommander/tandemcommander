// SPDX-FileCopyrightText: 2027 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include <winsock2.h>
#include <windows.h>
#include <limits.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include <openssl/asn1t.h>
#include <openssl/bio.h>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/pkcs12.h>
#include <openssl/x509.h>
#include <libssh/libssh.h>

#include "sshkey.h"

#include "../../common/salnocpcalls.h" // the last one

// of the library, not in its public headers (libssh/pki_priv.h)
extern "C" int bcrypt_pbkdf(const char* pass, size_t passlen, const unsigned char* salt, size_t saltlen,
                            unsigned char* key, size_t keylen, unsigned int rounds);
// see sshlink.cpp; what is freed is wiped
extern "C" void* tc_libssh_malloc(size_t size);
extern "C" void tc_libssh_free(void* block);

// A file may name as many rounds as it likes, and the login cannot be stopped while they are counted. These are the
// limits of feature 572, far more than any program writes: seconds, and for bcrypt under two minutes (6 ms a round).
#define PBE_ROUNDS_MAX 10000000
#define SCRYPT_COST_MAX (1 << 26) // N * r * p
// OpenSSL takes 32 MB for it and answers a file that needs more like a wrong passphrase; (N + 2 + p) * r blocks of
// 128 bytes
#define SCRYPT_BLOCKS_MAX (32 * 1024 * 1024 / 128)
#define BCRYPT_ROUNDS_MAX (1 << 14)

static const char OPENSSH_BEGIN[] = "-----BEGIN OPENSSH PRIVATE KEY-----";
static const char OPENSSH_END[] = "-----END OPENSSH PRIVATE KEY-----";
static const unsigned char OPENSSH_MAGIC[] = "openssh-key-v1"; // with its zero

// The passphrase of an encrypted PKCS#8 file costs no more than the limits. A cost that cannot be read - a way of
// encryption not known here, or no memory (feature 575) - does not fit: PKCS8_decrypt() would count whatever the file says.
static BOOL Pkcs8CostFits(const X509_SIG* p8)
{
    const X509_ALGOR* alg = NULL;
    X509_SIG_get0(p8, &alg, NULL);
    int nid = OBJ_obj2nid(alg->algorithm);
    const ASN1_TYPE* param = alg->parameter;

    PBE2PARAM* pbe2 = NULL;
    PBKDF2PARAM* kdf = NULL;
    SCRYPT_PARAMS* scrypt = NULL;
    PBEPARAM* pbe = NULL;
    if (nid == NID_pbes2)
    {
        pbe2 = (PBE2PARAM*)ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBE2PARAM), param);
        if (pbe2 != NULL)
        {
            nid = OBJ_obj2nid(pbe2->keyfunc->algorithm);
            param = pbe2->keyfunc->parameter;
            if (nid == NID_id_pbkdf2)
                kdf = (PBKDF2PARAM*)ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBKDF2PARAM), param);
            else if (nid == NID_id_scrypt)
                scrypt = (SCRYPT_PARAMS*)ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(SCRYPT_PARAMS), param);
        }
    }
    else
        pbe = (PBEPARAM*)ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBEPARAM), param);

    BOOL fits = FALSE;
    uint64_t n, r, p;
    const ASN1_INTEGER* rounds = kdf != NULL ? kdf->iter : pbe != NULL ? pbe->iter : NULL;
    if (rounds != NULL)
        fits = ASN1_INTEGER_get_uint64(&n, rounds) == 1 && n != 0 && n <= PBE_ROUNDS_MAX;
    if (scrypt != NULL)
    {
        fits = ASN1_INTEGER_get_uint64(&n, scrypt->costParameter) == 1 &&
               ASN1_INTEGER_get_uint64(&r, scrypt->blockSize) == 1 &&
               ASN1_INTEGER_get_uint64(&p, scrypt->parallelizationParameter) == 1 &&
               n != 0 && r != 0 && p != 0 && r <= SCRYPT_BLOCKS_MAX;
        if (fits)
        {
            uint64_t most = SCRYPT_BLOCKS_MAX / r;
            fits = n <= most && p <= most && n + 2 + p <= most && n * p <= SCRYPT_COST_MAX / r;
        }
    }

    PBE2PARAM_free(pbe2);
    PBKDF2PARAM_free(kdf);
    SCRYPT_PARAMS_free(scrypt);
    PBEPARAM_free(pbe);
    return fits;
}

// The key was encrypted by something this OpenSSL does not have: no passphrase helps.
static BOOL UnknownEncryption()
{
    BOOL found = FALSE;
    unsigned long e;
    while ((e = ERR_get_error()) != 0)
    {
        int reason = ERR_GET_REASON(e);
        if (ERR_GET_LIB(e) == ERR_LIB_EVP &&
            (reason == ERR_R_UNSUPPORTED || reason == ERR_R_FETCH_FAILED || reason == EVP_R_UNKNOWN_CIPHER ||
             reason == EVP_R_UNKNOWN_DIGEST || reason == EVP_R_UNKNOWN_PBE_ALGORITHM || reason == EVP_R_UNSUPPORTED_CIPHER ||
             reason == EVP_R_UNSUPPORTED_PRF || reason == EVP_R_UNSUPPORTED_KEY_DERIVATION_FUNCTION ||
             reason == EVP_R_UNSUPPORTED_ALGORITHM))
            found = TRUE;
        if (ERR_GET_LIB(e) == ERR_LIB_PEM && reason == PEM_R_UNSUPPORTED_ENCRYPTION)
            found = TRUE;
    }
    return found;
}

struct CPassphrase
{
    const char* Text;
    BOOL Asked;
};

static int GivePassphrase(char* buf, int size, int writing, void* context)
{
    CPassphrase* p = (CPassphrase*)context;
    p->Asked = TRUE;
    size_t len = strlen(p->Text);
    if (len == 0 || size <= 0 || len > (size_t)size)
        return -1;
    memcpy(buf, p->Text, len);
    return (int)len;
}

// the library never asks anybody: without this it reads a passphrase from the console
static int RefusePassphrase(const char* prompt, char* buf, size_t len, int echo, int verify, void* context)
{
    return -1;
}

// the key in a PEM block of this name
static CSshKeyResult KeyFromDer(EVP_PKEY** key, const char* name, const unsigned char* der, long derSize,
                                const char* passphrase)
{
    if (strcmp(name, PEM_STRING_PKCS8) == 0)
    {
        // not by PEM_read_bio_PrivateKey(), which answers a key of another kind like a wrong passphrase
        X509_SIG* p8 = d2i_X509_SIG(NULL, &der, derSize);
        if (p8 == NULL)
            return skrUnusable;
        CSshKeyResult result = skrUnusable;
        if (Pkcs8CostFits(p8))
        {
            result = skrLocked;
            if (passphrase[0] != 0)
            {
                PKCS8_PRIV_KEY_INFO* info = PKCS8_decrypt(p8, passphrase, (int)strlen(passphrase));
                if (info != NULL)
                {
                    *key = EVP_PKCS82PKEY(info);
                    PKCS8_PRIV_KEY_INFO_free(info);
                    result = skrUnusable; // unless there is a key
                }
                else if (UnknownEncryption())
                    result = skrUnusable;
            }
        }
        X509_SIG_free(p8);
        return *key != NULL ? skrOk : result;
    }
    if (strcmp(name, PEM_STRING_PKCS8INF) == 0)
    {
        PKCS8_PRIV_KEY_INFO* info = d2i_PKCS8_PRIV_KEY_INFO(NULL, &der, derSize);
        if (info != NULL)
            *key = EVP_PKCS82PKEY(info);
        PKCS8_PRIV_KEY_INFO_free(info);
    }
    else if (strcmp(name, PEM_STRING_RSA) == 0)
        *key = d2i_PrivateKey(EVP_PKEY_RSA, NULL, &der, derSize);
    else if (strcmp(name, PEM_STRING_ECPRIVATEKEY) == 0)
        *key = d2i_PrivateKey(EVP_PKEY_EC, NULL, &der, derSize);
    return *key != NULL ? skrOk : skrUnusable;
}

// reads the fields of an OpenSSH file
class CSshFields
{
public:
    CSshFields(const unsigned char* data, size_t size) : Data(data), Left(size), Ok(TRUE) {}

    unsigned long Number()
    {
        const unsigned char* p = Bytes(4);
        return p != NULL ? ((unsigned long)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3] : 0;
    }
    const unsigned char* Bytes(size_t size)
    {
        if (!Ok || size > Left)
        {
            Ok = FALSE;
            return NULL;
        }
        const unsigned char* p = Data;
        Data += size;
        Left -= size;
        return p;
    }
    const unsigned char* String(size_t* size)
    {
        *size = Number();
        return Bytes(*size);
    }

    const unsigned char* Data;
    size_t Left;
    BOOL Ok;
};

// feature 575: an Ed25519 key stands in the file as its secret and, three times, as the public half. One that does not belong
// to the secret makes signatures that are wrong, and two of them give the secret away. 'rest' is the private part behind
// its two check numbers, 'outside' the public half of the file (NULL = none)
static CSshKeyResult CheckEd25519(CSshFields rest, const unsigned char* outside)
{
    size_t typeSize, publicSize, secretSize;
    rest.String(&typeSize);
    const unsigned char* inside = rest.String(&publicSize);
    const unsigned char* secret = rest.String(&secretSize);
    if (!rest.Ok || outside == NULL || publicSize != 32 || secretSize != 64)
        return skrUnusable;
    unsigned char made[32];
    size_t madeSize = sizeof(made);
    EVP_PKEY* pkey = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, secret, 32);
    BOOL ok = pkey != NULL && EVP_PKEY_get_raw_public_key(pkey, made, &madeSize) == 1 && madeSize == sizeof(made);
    EVP_PKEY_free(pkey);
    if (!ok)
        return skrMemory; // any 32 bytes are a secret
    return memcmp(made, inside, 32) == 0 && memcmp(made, secret + 32, 32) == 0 && memcmp(made, outside, 32) == 0 ? skrOk : skrMismatch;
}

// Gives the library a file that has no passphrase any more.
static CSshKeyResult ImportPlain(const char* text, ssh_key_struct** key)
{
    ssh_key result = NULL;
    if (ssh_pki_import_privkey_base64(text, NULL, RefusePassphrase, NULL, &result) != SSH_OK)
        return skrUnusable;
    switch (ssh_key_type(result))
    {
    case SSH_KEYTYPE_RSA:
    case SSH_KEYTYPE_ECDSA_P256:
    case SSH_KEYTYPE_ECDSA_P384:
    case SSH_KEYTYPE_ECDSA_P521:
    case SSH_KEYTYPE_ED25519:
        *key = result;
        return skrOk;
    }
    ssh_key_free(result);
    return skrUnusable;
}

static CSshKeyResult ImportOpenSSLKey(EVP_PKEY* pkey, ssh_key_struct** key)
{
    BIO* bio = BIO_new(BIO_s_mem()); // wipes what it frees
    if (bio == NULL)
        return skrMemory;
    CSshKeyResult result = skrMemory;
    char* text = NULL;
    if (PEM_write_bio_PKCS8PrivateKey(bio, pkey, NULL, NULL, 0, NULL, NULL) == 1 && BIO_write(bio, "", 1) == 1 &&
        BIO_get_mem_data(bio, &text) > 0)
        result = ImportPlain(text, key);
    BIO_free(bio);
    return result;
}

static BOOL Is(const unsigned char* text, size_t size, const char* what)
{
    return strlen(what) == size && memcmp(text, what, size) == 0;
}

static const struct
{
    const char* Name;
    const EVP_CIPHER* (*Cipher)(void);
    BOOL Tag;
} KeyCiphers[] = {
    {"aes256-ctr", EVP_aes_256_ctr, FALSE},
    {"aes192-ctr", EVP_aes_192_ctr, FALSE},
    {"aes128-ctr", EVP_aes_128_ctr, FALSE},
    {"aes256-cbc", EVP_aes_256_cbc, FALSE},
    {"rijndael-cbc@lysator.liu.se", EVP_aes_256_cbc, FALSE},
    {"aes192-cbc", EVP_aes_192_cbc, FALSE},
    {"aes128-cbc", EVP_aes_128_cbc, FALSE},
    {"3des-cbc", EVP_des_ede3_cbc, FALSE},
    {"aes256-gcm@openssh.com", EVP_aes_256_gcm, TRUE},
    {"aes128-gcm@openssh.com", EVP_aes_128_gcm, TRUE},
};

// 'out' has room for 'size' bytes; 'tag' has 16 of them
static CSshKeyResult Decrypt(int index, const unsigned char* keyAndIv, const unsigned char* in, int size,
                             const unsigned char* tag, unsigned char* out)
{
    const EVP_CIPHER* cipher = KeyCiphers[index].Cipher();
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL)
        return skrMemory;
    CSshKeyResult result = skrMemory;
    int done = 0, rest = 0;
    if (EVP_DecryptInit_ex(ctx, cipher, NULL, keyAndIv, keyAndIv + EVP_CIPHER_get_key_length(cipher)) == 1 &&
        EVP_CIPHER_CTX_set_padding(ctx, 0) == 1 &&
        (tag == NULL || EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_AEAD_SET_TAG, 16, (void*)tag) == 1) &&
        EVP_DecryptUpdate(ctx, out, &done, in, size) == 1)
    {
        // with a tag this is the check of it
        result = EVP_DecryptFinal_ex(ctx, out + done, &rest) == 1 && done + rest == size ? skrOk : skrLocked;
    }
    EVP_CIPHER_CTX_free(ctx);
    return result;
}

// the plain private part of the file is written to 'out' (room for the whole file)
static CSshKeyResult DecryptOpenSSH(CSshFields* file, const unsigned char* cipher, size_t cipherSize,
                                    const unsigned char* options, size_t optionsSize, const unsigned char* secret,
                                    size_t secretSize, const char* passphrase, unsigned char* out)
{
    int index = 0;
    while (index < _countof(KeyCiphers) && !Is(cipher, cipherSize, KeyCiphers[index].Name))
        index++;
    if (index == _countof(KeyCiphers))
        return skrUnusable;
    const EVP_CIPHER* evp = KeyCiphers[index].Cipher();
    int keySize = EVP_CIPHER_get_key_length(evp);
    int ivSize = EVP_CIPHER_get_iv_length(evp);
    int block = KeyCiphers[index].Tag || EVP_CIPHER_get_block_size(evp) == 1 ? 16 : EVP_CIPHER_get_block_size(evp);

    CSshFields kdf(options, optionsSize);
    size_t saltSize;
    const unsigned char* salt = kdf.String(&saltSize);
    unsigned long rounds = kdf.Number();
    const unsigned char* tag = KeyCiphers[index].Tag ? file->Bytes(16) : NULL;
    if (!kdf.Ok || !file->Ok || saltSize == 0 || rounds == 0 || rounds > BCRYPT_ROUNDS_MAX || secretSize == 0 ||
        secretSize % block != 0)
        return skrUnusable;
    if (passphrase[0] == 0)
        return skrLocked;

    unsigned char keyAndIv[EVP_MAX_KEY_LENGTH + EVP_MAX_IV_LENGTH];
    CSshKeyResult result = skrMemory; // the only thing that can be missing here
    if (bcrypt_pbkdf(passphrase, strlen(passphrase), salt, saltSize, keyAndIv, keySize + ivSize, rounds) == 0)
        result = Decrypt(index, keyAndIv, secret, (int)secretSize, tag, out);
    SecureZeroMemory(keyAndIv, sizeof(keyAndIv));
    return result;
}

static unsigned char* PutString(unsigned char* at, const void* data, size_t size)
{
    for (int i = 0; i < 4; i++)
        at[i] = (unsigned char)((size >> (24 - 8 * i)) & 0xFF); // (masked: the Debug build checks such a conversion)
    memmove(at + 4, data, size);
    return at + 4 + size;
}

// A "BEGIN OPENSSH PRIVATE KEY" file. What was checked here is written anew, without the passphrase, and the library
// reads that: there is no second reading of the file that could see something else in it.
static CSshKeyResult LoadOpenSSH(const char* text, const char* passphrase, ssh_key_struct** key)
{
    const char* begin = strstr(text, OPENSSH_BEGIN);
    const char* end = begin != NULL ? strstr(begin, OPENSSH_END) : NULL;
    if (end == NULL)
        return skrUnusable;
    begin += sizeof(OPENSSH_BEGIN) - 1;

    // one block for all: the base64 text without its white space, the file, the private part and the new file
    size_t room = end - begin;
    unsigned char* work = (unsigned char*)tc_libssh_malloc(6 * room + 400);
    if (work == NULL)
        return skrMemory;
    char* base64 = (char*)work;
    size_t length = 0;
    for (const char* p = begin; p < end; p++)
        if (*p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
            base64[length++] = *p;
    unsigned char* raw = work + room;
    int rawSize = length != 0 && length % 4 == 0 && length <= INT_MAX
                      ? EVP_DecodeBlock(raw, (const unsigned char*)base64, (int)length)
                      : -1;
    unsigned char* plain = raw + room;
    unsigned char* out = plain + room;

    CSshKeyResult result = skrUnusable;
    CSshFields file(raw, rawSize > 0 ? rawSize : 0);
    const unsigned char* magic = file.Bytes(sizeof(OPENSSH_MAGIC));
    size_t cipherSize, kdfSize, optionsSize, publicSize, secretSize;
    const unsigned char* cipher = file.String(&cipherSize);
    const unsigned char* kdf = file.String(&kdfSize);
    const unsigned char* options = file.String(&optionsSize);
    unsigned long keys = file.Number();
    const unsigned char* publicPart = file.String(&publicSize);
    const unsigned char* secret = file.String(&secretSize);
    if (file.Ok && memcmp(magic, OPENSSH_MAGIC, sizeof(OPENSSH_MAGIC)) == 0 && keys == 1)
    {
        // a key of another kind is useless with any passphrase
        CSshFields publicFields(publicPart, publicSize);
        size_t typeSize;
        const unsigned char* type = publicFields.String(&typeSize);
        BOOL known = type != NULL && (Is(type, typeSize, "ssh-rsa") || Is(type, typeSize, "ssh-ed25519") ||
                                      Is(type, typeSize, "ecdsa-sha2-nistp256") ||
                                      Is(type, typeSize, "ecdsa-sha2-nistp384") ||
                                      Is(type, typeSize, "ecdsa-sha2-nistp521"));
        BOOL encrypted = !Is(cipher, cipherSize, "none");
        if (known && !encrypted && Is(kdf, kdfSize, "none"))
        {
            memcpy(plain, secret, secretSize);
            result = skrOk;
        }
        else if (known && encrypted && Is(kdf, kdfSize, "bcrypt"))
            result = DecryptOpenSSH(&file, cipher, cipherSize, options, optionsSize, secret, secretSize, passphrase, plain);
        if (result == skrOk)
        {
            CSshFields fields(plain, secretSize);
            unsigned long check1 = fields.Number();
            unsigned long check2 = fields.Number();
            if (!fields.Ok || check1 != check2)
                result = encrypted ? skrLocked : skrUnusable;
            else if (Is(type, typeSize, "ssh-ed25519"))
            {
                size_t halfSize;
                const unsigned char* half = publicFields.String(&halfSize);
                result = CheckEd25519(fields, halfSize == 32 ? half : NULL);
            }
        }
        if (result == skrOk)
        {
            // the new file in front of its base64 text
            unsigned char* at = out;
            memcpy(at, OPENSSH_MAGIC, sizeof(OPENSSH_MAGIC));
            at = PutString(at + sizeof(OPENSSH_MAGIC), "none", 4);
            at = PutString(at, "none", 4);
            at = PutString(at, "", 0);
            memcpy(at, "\0\0\0\1", 4);
            at = PutString(at + 4, publicPart, publicSize);
            at = PutString(at, plain, secretSize);
            char* newText = (char*)at;
            memcpy(newText, OPENSSH_BEGIN, sizeof(OPENSSH_BEGIN) - 1);
            newText += sizeof(OPENSSH_BEGIN) - 1;
            *newText++ = '\n';
            newText += EVP_EncodeBlock((unsigned char*)newText, out, (int)(at - out));
            *newText++ = '\n';
            memcpy(newText, OPENSSH_END, sizeof(OPENSSH_END));
            result = ImportPlain((char*)at, key);
        }
    }
    tc_libssh_free(work);
    return result;
}

CSshKeyResult SshLoadKey(const char* data, int size, const char* passphrase, ssh_key_struct** key)
{
    *key = NULL;
    if (data == NULL || size <= 0)
        return skrUnusable;
    if (passphrase == NULL)
        passphrase = "";

    char* text = (char*)tc_libssh_malloc((size_t)size + 1);
    if (text == NULL)
        return skrMemory;
    memcpy(text, data, size);
    text[size] = 0;

    ERR_clear_error(); // only the errors of this call are looked at, none is left behind
    CSshKeyResult result = skrMemory;
    BIO* bio = BIO_new_mem_buf(text, size);
    if (bio != NULL)
    {
        // One block, the first with a key, and then what its name says. Not PEM_read_bio_PrivateKey(): it looks into
        // the data itself and would decrypt a PKCS#8 that came to it under another name, or behind a damaged block,
        // without the limits of Pkcs8CostFits().
        CPassphrase asked = {passphrase, FALSE};
        unsigned char* der = NULL;
        long derSize = 0;
        char* name = NULL;
        BOOL found = PEM_bytes_read_bio(&der, &derSize, &name, PEM_STRING_EVP_PKEY, bio, GivePassphrase, &asked) == 1;
        BIO_free(bio);
        if (found)
        {
            EVP_PKEY* pkey = NULL;
            result = KeyFromDer(&pkey, name, der, derSize, passphrase);
            OPENSSL_free(name);
            OPENSSL_clear_free(der, derSize);
            if (result == skrOk)
                result = ImportOpenSSLKey(pkey, key);
            else if (result == skrUnusable && asked.Asked)
                result = skrLocked; // a classic PEM whose padding was right by chance
            EVP_PKEY_free(pkey);
        }
        else if (asked.Asked)
            result = UnknownEncryption() ? skrUnusable : skrLocked;
        else
            result = LoadOpenSSH(text, passphrase, key);
    }
    ERR_clear_error();
    tc_libssh_free(text);
    return result;
}

void SshWipeBlock(void* block)
{
    if (block != NULL)
        SecureZeroMemory(block, _msize(block));
}

static void* OpenSSLAlloc(size_t size, const char* file, int line)
{
    return size != 0 ? malloc(size) : NULL; // (as the one of OpenSSL does it)
}

static void OpenSSLFree(void* block, const char* file, int line)
{
    SshWipeBlock(block);
    free(block);
}

static void* OpenSSLRealloc(void* block, size_t size, const char* file, int line)
{
    size_t old = block != NULL ? _msize(block) : 0;
    if (size != 0 && size <= old)
        return block;
    void* moved = OpenSSLAlloc(size, file, line);
    if (moved == NULL && size != 0)
        return NULL; // the old block stays
    if (old != 0 && moved != NULL)
        memcpy(moved, block, old);
    OpenSSLFree(block, file, line);
    return moved;
}

BOOL SshWipeOpenSSLMemory()
{
    return CRYPTO_set_mem_functions(OpenSSLAlloc, OpenSSLRealloc, OpenSSLFree) == 1;
}

void SshFreeKey(ssh_key_struct* key)
{
    ssh_key_free(key);
}
