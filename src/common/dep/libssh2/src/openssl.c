/* Copyright (C) Simon Josefsson
 * Copyright (C) The Written Word, Inc.
 * Copyright (C) Sara Golemon <sarag@libssh2.org>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms,
 * with or without modification, are permitted provided
 * that the following conditions are met:
 *
 *   Redistributions of source code must retain the above
 *   copyright notice, this list of conditions and the
 *   following disclaimer.
 *
 *   Redistributions in binary form must reproduce the above
 *   copyright notice, this list of conditions and the following
 *   disclaimer in the documentation and/or other materials
 *   provided with the distribution.
 *
 *   Neither the name of the copyright holder nor the names
 *   of any other contributors may be used to endorse or
 *   promote products derived from this software without
 *   specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
 * CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
 * USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */


#ifdef LIBSSH2_CRYPTO_C /* Compile this via crypto.c */

/* Tandem Commander local patch (feature 572): the backend for OpenSSL 3 only.
   It is the openssl.c of release 1.11.1 without the branches for older
   OpenSSL, wolfSSL and DSA, with the fixes upstream made after the release
   and our own; readme.txt names both. Private keys come from memory only and
   all go through private_key_from_memory(). */

#ifndef USE_OPENSSL_3
#error "this file is for OpenSSL 3; see readme.txt"
#endif
#if LIBSSH2_DSA || !LIBSSH2_RSA || !LIBSSH2_ECDSA || !LIBSSH2_ED25519
#error "RSA, ECDSA and Ed25519 are always built, DSA never; see readme.txt"
#endif

#include <stdlib.h>
#include <openssl/pemerr.h>
#include <openssl/pkcs12.h>

/* a shared secret of the largest curve, P-521 */
#define OSSL_MAX_SECRET_LEN 66

/* fetched once: a fetch for every packet costs more than the MAC of a short
   one */
static EVP_MAC *ossl_hmac = NULL;

int _libssh2_hmac_ctx_init(libssh2_hmac_ctx *ctx)
{
    *ctx = NULL;
    return 1;
}

static int _libssh2_hmac_init(libssh2_hmac_ctx *ctx,
                              void *key, size_t keylen,
                              const char *digest_name)
{
    OSSL_PARAM params[3];

    *ctx = ossl_hmac ? EVP_MAC_CTX_new(ossl_hmac) : NULL;
    if(!*ctx)
        return 0;

    params[0] = OSSL_PARAM_construct_octet_string(
        OSSL_MAC_PARAM_KEY, key, keylen);
    params[1] = OSSL_PARAM_construct_utf8_string(
        OSSL_MAC_PARAM_DIGEST, (char *)digest_name, 0);
    params[2] = OSSL_PARAM_construct_end();

    if(EVP_MAC_init(*ctx, NULL, 0, params) == 1)
        return 1;

    /* the callers clean up only what was initialized */
    EVP_MAC_CTX_free(*ctx);
    *ctx = NULL;
    return 0;
}

#if LIBSSH2_MD5
int _libssh2_hmac_md5_init(libssh2_hmac_ctx *ctx,
                           void *key, size_t keylen)
{
    return _libssh2_hmac_init(ctx, key, keylen, OSSL_DIGEST_NAME_MD5);
}
#endif

#if LIBSSH2_HMAC_RIPEMD
int _libssh2_hmac_ripemd160_init(libssh2_hmac_ctx *ctx,
                                 void *key, size_t keylen)
{
    return _libssh2_hmac_init(ctx, key, keylen, OSSL_DIGEST_NAME_RIPEMD160);
}
#endif

int _libssh2_hmac_sha1_init(libssh2_hmac_ctx *ctx,
                            void *key, size_t keylen)
{
    return _libssh2_hmac_init(ctx, key, keylen, OSSL_DIGEST_NAME_SHA1);
}

int _libssh2_hmac_sha256_init(libssh2_hmac_ctx *ctx,
                              void *key, size_t keylen)
{
    return _libssh2_hmac_init(ctx, key, keylen, OSSL_DIGEST_NAME_SHA2_256);
}

int _libssh2_hmac_sha512_init(libssh2_hmac_ctx *ctx,
                              void *key, size_t keylen)
{
    return _libssh2_hmac_init(ctx, key, keylen, OSSL_DIGEST_NAME_SHA2_512);
}

int _libssh2_hmac_update(libssh2_hmac_ctx *ctx,
                         const void *data, size_t datalen)
{
    return EVP_MAC_update(*ctx, data, datalen);
}

int _libssh2_hmac_final(libssh2_hmac_ctx *ctx, void *data)
{
    return EVP_MAC_final(*ctx, data, NULL, MAX_MACSIZE);
}

void _libssh2_hmac_cleanup(libssh2_hmac_ctx *ctx)
{
    EVP_MAC_CTX_free(*ctx);
    *ctx = NULL;
}

/* bytes write_bn() may write: length, a zero in front, the number */
#define BN_BYTES_MAX(bn) (4 + 1 + (size_t)BN_num_bytes(bn))

/* the number as an mpint: a zero in front when the top bit is set, nothing
   but the length when it is zero */
static unsigned char *
write_bn(unsigned char *buf, const BIGNUM *bn)
{
    int bn_bytes = BN_num_bytes(bn);
    int zero = bn_bytes > 0 && BN_num_bits(bn) % 8 == 0;

    _libssh2_htonu32(buf, (uint32_t)(bn_bytes + zero));
    buf += 4;
    if(zero)
        *buf++ = 0;
    BN_bn2bin(bn, buf);

    return buf + bn_bytes;
}

/* a copy of a big-endian number in the byte order of OSSL_PARAM; NULL: out of
   memory. An empty number gives a buffer too, so NULL has one meaning. */
static unsigned char *
native_bn(const unsigned char *data, size_t len)
{
    unsigned char *buf = OPENSSL_zalloc(len ? len : 1);
    size_t i;

    if(buf)
        for(i = 0; i < len; i++)
            buf[i] = data[len - 1 - i];

    return buf;
}

/* a big-endian number is 1 */
static int
is_one(const unsigned char *data, size_t len)
{
    while(len > 1 && !*data) {
        data++;
        len--;
    }

    return len == 1 && *data == 1;
}

int
_libssh2_openssl_random(void *buf, size_t len)
{
    if(len > INT_MAX) {
        return -1;
    }

    return RAND_bytes(buf, (int)len) == 1 ? 0 : -1;
}

int
_libssh2_rsa_new(libssh2_rsa_ctx ** rsa,
                 const unsigned char *edata,
                 unsigned long elen,
                 const unsigned char *ndata,
                 unsigned long nlen,
                 const unsigned char *ddata,
                 unsigned long dlen,
                 const unsigned char *pdata,
                 unsigned long plen,
                 const unsigned char *qdata,
                 unsigned long qlen,
                 const unsigned char *e1data,
                 unsigned long e1len,
                 const unsigned char *e2data,
                 unsigned long e2len,
                 const unsigned char *coeffdata, unsigned long coefflen)
{
    int ret = 0;
    EVP_PKEY_CTX *ctx = NULL;
    OSSL_PARAM params[4];
    int param_num = 0;
    unsigned char *nbuf = NULL;
    unsigned char *ebuf = NULL;
    unsigned char *dbuf = NULL;

    (void)pdata;
    (void)plen;
    (void)qdata;
    (void)qlen;
    (void)e1data;
    (void)e1len;
    (void)e2data;
    (void)e2len;
    (void)coeffdata;
    (void)coefflen;

    *rsa = NULL;

    if(!ndata || !nlen || !edata || !elen || (ddata && !dlen))
        return -1;

    /* the exponent is odd and 3 at least: with 1 everything is a valid
       signature */
    if(!(edata[elen - 1] & 1) || is_one(edata, elen))
        return -1;

    nbuf = native_bn(ndata, nlen);
    ebuf = native_bn(edata, elen);
    if(!nbuf || !ebuf)
        goto clean_exit;
    params[param_num++] =
        OSSL_PARAM_construct_BN(OSSL_PKEY_PARAM_RSA_N, nbuf, nlen);
    params[param_num++] =
        OSSL_PARAM_construct_BN(OSSL_PKEY_PARAM_RSA_E, ebuf, elen);

    if(ddata) {
        dbuf = native_bn(ddata, dlen);
        if(!dbuf)
            goto clean_exit;
        params[param_num++] =
            OSSL_PARAM_construct_BN(OSSL_PKEY_PARAM_RSA_D, dbuf, dlen);
    }

    params[param_num] = OSSL_PARAM_construct_end();

    ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, NULL);
    if(ctx && EVP_PKEY_fromdata_init(ctx) > 0)
        ret = EVP_PKEY_fromdata(ctx, rsa,
                                ddata ? EVP_PKEY_KEYPAIR : EVP_PKEY_PUBLIC_KEY,
                                params);

clean_exit:
    OPENSSL_clear_free(nbuf, nlen);
    OPENSSL_clear_free(ebuf, elen);
    OPENSSL_clear_free(dbuf, dlen);
    EVP_PKEY_CTX_free(ctx);

    return (ret == 1 && *rsa) ? 0 : -1;
}

/* the digest whose result has this length; NULL: none of ours */
static const EVP_MD *
md_by_length(size_t hash_len)
{
    switch(hash_len) {
    case SHA_DIGEST_LENGTH:
        return EVP_sha1();
    case SHA256_DIGEST_LENGTH:
        return EVP_sha256();
    case SHA384_DIGEST_LENGTH:
        return EVP_sha384();
    case SHA512_DIGEST_LENGTH:
        return EVP_sha512();
    default:
        return NULL;
    }
}

int
_libssh2_rsa_sha2_verify(libssh2_rsa_ctx * rsactx,
                         size_t hash_len,
                         const unsigned char *sig,
                         size_t sig_len,
                         const unsigned char *m, size_t m_len)
{
    unsigned char hash[EVP_MAX_MD_SIZE];
    const EVP_MD *md = md_by_length(hash_len);
    EVP_PKEY_CTX *ctx;
    int ret = 0;

    if(!md || EVP_Digest(m, m_len, hash, NULL, md, NULL) != 1)
        return -1;

    ctx = EVP_PKEY_CTX_new(rsactx, NULL);
    if(ctx &&
       EVP_PKEY_verify_init(ctx) > 0 &&
       EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING) > 0 &&
       EVP_PKEY_CTX_set_signature_md(ctx, md) > 0)
        ret = EVP_PKEY_verify(ctx, sig, sig_len, hash, hash_len);

    EVP_PKEY_CTX_free(ctx);

    return (ret == 1) ? 0 : -1;
}

#if LIBSSH2_RSA_SHA1
int
_libssh2_rsa_sha1_verify(libssh2_rsa_ctx * rsactx,
                         const unsigned char *sig,
                         size_t sig_len,
                         const unsigned char *m, size_t m_len)
{
    return _libssh2_rsa_sha2_verify(rsactx, SHA_DIGEST_LENGTH, sig, sig_len, m,
                                    m_len);
}
#endif

/* the curve of an EC key by its name, not by its length: secp256k1 has 256
   bits too. Returns 0 when it is one of the three of SSH. */
static int
ec_curve_of(libssh2_ecdsa_ctx *ec_ctx, libssh2_curve_type *type)
{
    char name[80];

    if(EVP_PKEY_get_group_name(ec_ctx, name, sizeof(name), NULL) != 1)
        return -1;

    switch(OBJ_txt2nid(name)) {
    case NID_X9_62_prime256v1:
        *type = LIBSSH2_EC_CURVE_NISTP256;
        return 0;
    case NID_secp384r1:
        *type = LIBSSH2_EC_CURVE_NISTP384;
        return 0;
    case NID_secp521r1:
        *type = LIBSSH2_EC_CURVE_NISTP521;
        return 0;
    default:
        return -1;
    }
}

/* _libssh2_ecdsa_get_curve_type
 *
 * returns key curve type that maps to libssh2_curve_type; every key made here
 * is of one of the three curves
 */
libssh2_curve_type
_libssh2_ecdsa_get_curve_type(libssh2_ecdsa_ctx *ec_ctx)
{
    libssh2_curve_type type = LIBSSH2_EC_CURVE_NISTP256;

    (void)ec_curve_of(ec_ctx, &type);

    return type;
}

/* _libssh2_ecdsa_curve_type_from_name
 *
 * returns 0 for success, key curve type that maps to libssh2_curve_type
 */
int
_libssh2_ecdsa_curve_type_from_name(const char *name,
                                    libssh2_curve_type *out_type)
{
    libssh2_curve_type type;

    if(!name || strlen(name) != 19)
        return -1;

    if(strcmp(name, "ecdsa-sha2-nistp256") == 0)
        type = LIBSSH2_EC_CURVE_NISTP256;
    else if(strcmp(name, "ecdsa-sha2-nistp384") == 0)
        type = LIBSSH2_EC_CURVE_NISTP384;
    else if(strcmp(name, "ecdsa-sha2-nistp521") == 0)
        type = LIBSSH2_EC_CURVE_NISTP521;
    else {
        return -1;
    }

    if(out_type) {
        *out_type = type;
    }

    return 0;
}

/* an uncompressed point: a 4 and two numbers of the size of the curve. SSH
   allows no other form in practice, and OpenSSL would also take a compressed
   one and the point at infinity, a single zero. */
static int
is_uncompressed_point(libssh2_curve_type curve,
                      const unsigned char *point, size_t point_len)
{
    size_t size = curve == LIBSSH2_EC_CURVE_NISTP256 ? 32 :
        curve == LIBSSH2_EC_CURVE_NISTP384 ? 48 :
        curve == LIBSSH2_EC_CURVE_NISTP521 ? 66 : 0;

    return size && point && point_len == 1 + 2 * size && point[0] == 4;
}

/* an EC key from its point and, for a private key, the number */
static int
ec_key_new(libssh2_ecdsa_ctx **ec_ctx, libssh2_curve_type curve,
           const unsigned char *point, size_t point_len,
           const unsigned char *priv, size_t priv_len)
{
    OSSL_PARAM params[4];
    EVP_PKEY_CTX *ctx = NULL;
    unsigned char *privbuf = NULL;
    const char *name = OBJ_nid2sn(curve);
    int n = 0;
    int ret = 0;

    *ec_ctx = NULL;

    if(!name || !is_uncompressed_point(curve, point, point_len) ||
       (priv && !priv_len))
        return -1;

    /* OpenSSL only reads from the parameters */
    params[n++] = OSSL_PARAM_construct_utf8_string(
        OSSL_PKEY_PARAM_GROUP_NAME, (char *)name, 0);
    params[n++] = OSSL_PARAM_construct_octet_string(
        OSSL_PKEY_PARAM_PUB_KEY, (void *)point, point_len);
    if(priv) {
        privbuf = native_bn(priv, priv_len);
        if(!privbuf)
            return -1;
        params[n++] = OSSL_PARAM_construct_BN(
            OSSL_PKEY_PARAM_PRIV_KEY, privbuf, priv_len);
    }
    params[n] = OSSL_PARAM_construct_end();

    ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, NULL);
    if(ctx && EVP_PKEY_fromdata_init(ctx) > 0)
        ret = EVP_PKEY_fromdata(ctx, ec_ctx,
                                priv ? EVP_PKEY_KEYPAIR : EVP_PKEY_PUBLIC_KEY,
                                params);

    OPENSSL_clear_free(privbuf, priv_len);
    EVP_PKEY_CTX_free(ctx);

    return (ret == 1 && *ec_ctx) ? 0 : -1;
}

/* _libssh2_ecdsa_curve_name_with_octal_new
 *
 * Creates a new public key given an octal string, length and type
 */
int
_libssh2_ecdsa_curve_name_with_octal_new(libssh2_ecdsa_ctx ** ec_ctx,
     const unsigned char *k,
     size_t k_len, libssh2_curve_type curve)
{
    return ec_key_new(ec_ctx, curve, k, k_len, NULL, 0);
}

int
_libssh2_ecdsa_verify(libssh2_ecdsa_ctx * ecdsa_ctx,
                      const unsigned char *r, size_t r_len,
                      const unsigned char *s, size_t s_len,
                      const unsigned char *m, size_t m_len)
{
    libssh2_curve_type type = _libssh2_ecdsa_get_curve_type(ecdsa_ctx);
    const EVP_MD *md;
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int hash_len = 0;
    EVP_PKEY_CTX *ctx = NULL;
    ECDSA_SIG *sig = NULL;
    BIGNUM *pr = NULL;
    BIGNUM *ps = NULL;
    unsigned char *der = NULL;
    int der_len = 0;
    int ret = 0;

    if(type == LIBSSH2_EC_CURVE_NISTP256)
        md = EVP_sha256();
    else if(type == LIBSSH2_EC_CURVE_NISTP384)
        md = EVP_sha384();
    else
        md = EVP_sha512();

    if(r_len > OSSL_MAX_SECRET_LEN + 1 || s_len > OSSL_MAX_SECRET_LEN + 1)
        return -1;

    sig = ECDSA_SIG_new();
    pr = BN_bin2bn(r, (int)r_len, NULL);
    ps = BN_bin2bn(s, (int)s_len, NULL);
    if(!sig || !pr || !ps || ECDSA_SIG_set0(sig, pr, ps) != 1) {
        BN_free(pr);
        BN_free(ps);
        goto clean_exit;
    }

    der_len = i2d_ECDSA_SIG(sig, &der);
    if(der_len <= 0)
        goto clean_exit;

    ctx = EVP_PKEY_CTX_new(ecdsa_ctx, NULL);
    if(ctx &&
       EVP_Digest(m, m_len, hash, &hash_len, md, NULL) == 1 &&
       EVP_PKEY_verify_init(ctx) > 0)
        ret = EVP_PKEY_verify(ctx, der, der_len, hash, hash_len);

clean_exit:
    EVP_PKEY_CTX_free(ctx);
    OPENSSL_free(der);
    ECDSA_SIG_free(sig);

    return (ret == 1) ? 0 : -1;
}

static int
is_aesgcm(_libssh2_cipher_type(algo))
{
#if LIBSSH2_AES_GCM
    return algo == EVP_aes_128_gcm || algo == EVP_aes_256_gcm;
#else
    (void)algo;
    return 0;
#endif
}

int
_libssh2_cipher_init(_libssh2_cipher_ctx * h,
                     _libssh2_cipher_type(algo),
                     unsigned char *iv, unsigned char *secret, int encrypt)
{
    *h = EVP_CIPHER_CTX_new();
    if(!*h)
        return 1;

    if(EVP_CipherInit_ex(*h, algo(), NULL, secret, iv, encrypt) == 1 &&
       /* Sets both fixed and invocation_counter parts of IV */
       (!is_aesgcm(algo) ||
        EVP_CIPHER_CTX_ctrl(*h, EVP_CTRL_AEAD_SET_IV_FIXED, -1, iv) == 1))
        return 0;

    EVP_CIPHER_CTX_free(*h);
    *h = NULL;

    return 1;
}

#if LIBSSH2_AES_GCM
/* The first block starts with the 4 bytes of the packet length, which are
   authenticated, not encrypted; the last one ends with the tag. */
static int
aesgcm_crypt(_libssh2_cipher_ctx ctx, int encrypt,
             unsigned char *block, size_t blocksize, int firstlast)
{
    unsigned char buf[2 * EVP_MAX_BLOCK_LENGTH];
    unsigned char lastiv[1];
    const size_t aadlen = IS_FIRST(firstlast) ? 4 : 0;
    const size_t taglen = IS_LAST(firstlast) ? 16 : 0;
    size_t cryptlen;

    /* the sizes come from the other side */
    if(blocksize < aadlen + taglen || blocksize > sizeof(buf))
        return 1;
    cryptlen = blocksize - aadlen - taglen;

    /* Every step counts: a failure is not allowed to be covered by the
       success of the next one. EVP_Cipher() returns the number of bytes here,
       or -1. */
    if(IS_FIRST(firstlast) &&
       /* Increments invocation_counter portion of IV */
       (EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_IV_GEN, 1, lastiv) != 1 ||
        EVP_Cipher(ctx, NULL, block, (unsigned int)aadlen) < 0))
        return 1;

    if(IS_LAST(firstlast) && !encrypt &&
       EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, (int)taglen,
                           block + blocksize - taglen) != 1)
        return 1;

    if(cryptlen > 0) {
        if(EVP_Cipher(ctx, buf, block + aadlen, (unsigned int)cryptlen) < 0)
            return 1;
        memcpy(block + aadlen, buf, cryptlen);
        OPENSSL_cleanse(buf, cryptlen);
    }

    if(IS_LAST(firstlast)) {
        /* decrypt: verify the tag; encrypt: compute and store it */
        if(EVP_Cipher(ctx, NULL, NULL, 0) < 0)
            return 1;
        if(encrypt &&
           EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, (int)taglen,
                               block + blocksize - taglen) != 1)
            return 1;
    }

    return 0;
}
#endif /* LIBSSH2_AES_GCM */

int
_libssh2_cipher_crypt(_libssh2_cipher_ctx * ctx,
                      _libssh2_cipher_type(algo),
                      int encrypt, unsigned char *block, size_t blocksize,
                      int firstlast)
{
    unsigned char buf[EVP_MAX_BLOCK_LENGTH];

#if LIBSSH2_AES_GCM
    if(is_aesgcm(algo))
        return aesgcm_crypt(*ctx, encrypt, block, blocksize, firstlast);
#endif
    (void)algo;
    (void)encrypt;
    (void)firstlast;

    if(blocksize > sizeof(buf) ||
       EVP_Cipher(*ctx, buf, block, (unsigned int)blocksize) <= 0)
        return 1;

    memcpy(block, buf, blocksize);
    OPENSSL_cleanse(buf, blocksize);

    return 0;
}

void _libssh2_openssl_crypto_init(void)
{
    if(!ossl_hmac)
        ossl_hmac = EVP_MAC_fetch(NULL, OSSL_MAC_NAME_HMAC, NULL);
}

void _libssh2_openssl_crypto_exit(void)
{
    EVP_MAC_free(ossl_hmac);
    ossl_hmac = NULL;
}

int
_libssh2_curve25519_new(LIBSSH2_SESSION *session,
                        unsigned char **out_public_key,
                        unsigned char **out_private_key)
{
    EVP_PKEY *key = NULL;
    EVP_PKEY_CTX *pctx = NULL;
    unsigned char *priv = NULL, *pub = NULL;
    size_t priv_len = LIBSSH2_ED25519_KEY_LEN;
    size_t pub_len = LIBSSH2_ED25519_KEY_LEN;
    int rc = -1;

    pctx = EVP_PKEY_CTX_new_id(EVP_PKEY_X25519, NULL);
    if(!pctx ||
       EVP_PKEY_keygen_init(pctx) != 1 ||
       EVP_PKEY_keygen(pctx, &key) != 1)
        goto clean_exit;

    priv = LIBSSH2_ALLOC(session, priv_len);
    pub = LIBSSH2_ALLOC(session, pub_len);
    if(!priv || !pub)
        goto clean_exit;

    if(EVP_PKEY_get_raw_private_key(key, priv, &priv_len) != 1 ||
       priv_len != LIBSSH2_ED25519_KEY_LEN ||
       EVP_PKEY_get_raw_public_key(key, pub, &pub_len) != 1 ||
       pub_len != LIBSSH2_ED25519_KEY_LEN)
        goto clean_exit;

    /* success */
    if(out_private_key) {
        *out_private_key = priv;
        priv = NULL;
    }
    if(out_public_key) {
        *out_public_key = pub;
        pub = NULL;
    }
    rc = 0;

clean_exit:

    EVP_PKEY_CTX_free(pctx);
    EVP_PKEY_free(key);
    if(priv) {
        _libssh2_explicit_zero(priv, LIBSSH2_ED25519_KEY_LEN);
        LIBSSH2_FREE(session, priv);
    }
    if(pub)
        LIBSSH2_FREE(session, pub);

    return rc;
}

/* the shared secret of our key and the key of the other side */
static int
derive_secret(_libssh2_bn *k, EVP_PKEY *own, EVP_PKEY *peer)
{
    unsigned char secret[OSSL_MAX_SECRET_LEN];
    size_t secret_len = 0;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(own, NULL);
    int rc = -1;

    /* derive_set_peer checks that the point lies on the curve; for X25519 the
       derivation refuses a secret of zeros (RFC 8731, section 3) */
    if(ctx &&
       EVP_PKEY_derive_init(ctx) == 1 &&
       EVP_PKEY_derive_set_peer(ctx, peer) == 1 &&
       EVP_PKEY_derive(ctx, NULL, &secret_len) == 1 &&
       secret_len <= sizeof(secret) &&
       EVP_PKEY_derive(ctx, secret, &secret_len) == 1 &&
       BN_bin2bn(secret, (int)secret_len, k))
        rc = 0;

    _libssh2_explicit_zero(secret, sizeof(secret));
    EVP_PKEY_CTX_free(ctx);

    return rc;
}

int
_libssh2_curve25519_gen_k(_libssh2_bn **k,
                          uint8_t private_key[LIBSSH2_ED25519_KEY_LEN],
                          uint8_t server_public_key[LIBSSH2_ED25519_KEY_LEN])
{
    EVP_PKEY *peer_key = NULL, *own_key = NULL;
    int rc = -1;

    if(!k || !*k)
        return -1;

    peer_key = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL,
                                           server_public_key,
                                           LIBSSH2_ED25519_KEY_LEN);
    own_key = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL,
                                           private_key,
                                           LIBSSH2_ED25519_KEY_LEN);
    if(peer_key && own_key)
        rc = derive_secret(*k, own_key, peer_key);

    EVP_PKEY_free(peer_key);
    EVP_PKEY_free(own_key);

    return rc;
}

int
_libssh2_ed25519_new_public(libssh2_ed25519_ctx ** ed_ctx,
                            LIBSSH2_SESSION * session,
                            const unsigned char *raw_pub_key,
                            const size_t key_len)
{
    if(!ed_ctx)
        return -1;

    *ed_ctx = EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, NULL,
                                          raw_pub_key, key_len);
    if(!*ed_ctx)
        return _libssh2_error(session, LIBSSH2_ERROR_PROTO,
                              "could not create ED25519 public key");

    return 0;
}

int
_libssh2_ed25519_sign(libssh2_ed25519_ctx *ctx, LIBSSH2_SESSION *session,
                      uint8_t **out_sig, size_t *out_sig_len,
                      const uint8_t *message, size_t message_len)
{
    EVP_MD_CTX *md_ctx = EVP_MD_CTX_new();
    size_t sig_len = LIBSSH2_ED25519_SIG_LEN;
    unsigned char *sig = LIBSSH2_CALLOC(session, sig_len);

    *out_sig = NULL;
    *out_sig_len = 0;

    if(md_ctx && sig &&
       EVP_DigestSignInit(md_ctx, NULL, NULL, NULL, ctx) == 1 &&
       EVP_DigestSign(md_ctx, sig, &sig_len, message, message_len) == 1 &&
       sig_len == LIBSSH2_ED25519_SIG_LEN) {
        *out_sig = sig;
        *out_sig_len = sig_len;
        sig = NULL;
    }

    if(sig)
        LIBSSH2_FREE(session, sig);
    EVP_MD_CTX_free(md_ctx);

    return *out_sig ? 0 : -1;
}

int
_libssh2_ed25519_verify(libssh2_ed25519_ctx *ctx, const uint8_t *s,
                        size_t s_len, const uint8_t *m, size_t m_len)
{
    EVP_MD_CTX *md_ctx = EVP_MD_CTX_new();
    int ret = 0;

    if(md_ctx &&
       EVP_DigestVerifyInit(md_ctx, NULL, NULL, NULL, ctx) == 1)
        ret = EVP_DigestVerify(md_ctx, s, s_len, m, m_len);

    EVP_MD_CTX_free(md_ctx);

    return (ret == 1) ? 0 : -1;
}

int
_libssh2_rsa_sha2_sign(LIBSSH2_SESSION * session,
                       libssh2_rsa_ctx * rsactx,
                       const unsigned char *hash,
                       size_t hash_len,
                       unsigned char **signature, size_t *signature_len)
{
    const EVP_MD *md = md_by_length(hash_len);
    int size = EVP_PKEY_get_size(rsactx);
    size_t sig_len = size > 0 ? (size_t)size : 0;
    EVP_PKEY_CTX *ctx;
    unsigned char *sig;
    int ret = 0;

    if(!md || hash_len == SHA_DIGEST_LENGTH)
        return _libssh2_error(session, LIBSSH2_ERROR_PROTO,
                              "Unsupported hash digest length");
    if(!sig_len)
        return -1;

    sig = LIBSSH2_ALLOC(session, sig_len);
    if(!sig)
        return -1;

    ctx = EVP_PKEY_CTX_new(rsactx, NULL);
    if(ctx &&
       EVP_PKEY_sign_init(ctx) > 0 &&
       EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_PADDING) > 0 &&
       EVP_PKEY_CTX_set_signature_md(ctx, md) > 0)
        ret = EVP_PKEY_sign(ctx, sig, &sig_len, hash, hash_len);
    EVP_PKEY_CTX_free(ctx);

    if(ret != 1) {
        LIBSSH2_FREE(session, sig);
        return -1;
    }

    *signature = sig;
    *signature_len = sig_len;

    return 0;
}

#if LIBSSH2_RSA_SHA1
int
_libssh2_rsa_sha1_sign(LIBSSH2_SESSION * session,
                       libssh2_rsa_ctx * rsactx,
                       const unsigned char *hash,
                       size_t hash_len,
                       unsigned char **signature, size_t *signature_len)
{
    /* never: userauth.c signs with SHA-2 only, this is the second lock */
    (void)rsactx;
    (void)hash;
    (void)hash_len;
    (void)signature;
    (void)signature_len;
    return _libssh2_error(session, LIBSSH2_ERROR_ALGO_UNSUPPORTED,
                          "No RSA signature with SHA-1");
}
#endif

int
_libssh2_ecdsa_sign(LIBSSH2_SESSION * session, libssh2_ecdsa_ctx * ec_ctx,
                    const unsigned char *hash, size_t hash_len,
                    unsigned char **signature, size_t *signature_len)
{
    const BIGNUM *pr = NULL, *ps = NULL;
    const unsigned char *p;
    unsigned char *der = NULL;
    unsigned char *out = NULL;
    int size = EVP_PKEY_get_size(ec_ctx);
    size_t der_len = size > 0 ? (size_t)size : 0;
    ECDSA_SIG *sig = NULL;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(ec_ctx, NULL);
    int rc = -1;

    if(!ctx || !der_len)
        goto clean_exit;

    der = OPENSSL_malloc(der_len);
    if(!der ||
       EVP_PKEY_sign_init(ctx) <= 0 ||
       EVP_PKEY_sign(ctx, der, &der_len, hash, hash_len) != 1)
        goto clean_exit;

    p = der;
    sig = d2i_ECDSA_SIG(NULL, &p, (long)der_len);
    if(!sig)
        goto clean_exit;
    ECDSA_SIG_get0(sig, &pr, &ps);

    out = LIBSSH2_CALLOC(session, BN_BYTES_MAX(pr) + BN_BYTES_MAX(ps));
    if(!out)
        goto clean_exit;

    *signature = out;
    *signature_len = (size_t)(write_bn(write_bn(out, pr), ps) - out);
    rc = 0;

clean_exit:
    OPENSSL_free(der);
    ECDSA_SIG_free(sig);
    EVP_PKEY_CTX_free(ctx);

    return rc;
}

/* The digests. The functions return 1 for success and 0 for failure, the ones
   that do everything at once 0 for success. */
static int
hash_init(EVP_MD_CTX **ctx, const EVP_MD *md)
{
    *ctx = EVP_MD_CTX_new();
    if(*ctx && EVP_DigestInit_ex(*ctx, md, NULL) == 1)
        return 1;

    EVP_MD_CTX_free(*ctx);
    *ctx = NULL;

    return 0;
}

static int
hash_final(EVP_MD_CTX **ctx, unsigned char *out)
{
    int ret = EVP_DigestFinal_ex(*ctx, out, NULL);

    EVP_MD_CTX_free(*ctx);
    *ctx = NULL;

    return ret;
}

#define OSSL_HASH(name)                                                 \
int                                                                     \
_libssh2_##name##_init(libssh2_##name##_ctx *ctx)                       \
{                                                                       \
    return hash_init(ctx, EVP_##name());                                \
}                                                                       \
                                                                        \
int                                                                     \
_libssh2_##name##_update(libssh2_##name##_ctx *ctx,                     \
                         const void *data, size_t len)                  \
{                                                                       \
    return EVP_DigestUpdate(*ctx, data, len);                           \
}                                                                       \
                                                                        \
int                                                                     \
_libssh2_##name##_final(libssh2_##name##_ctx *ctx, unsigned char *out)  \
{                                                                       \
    return hash_final(ctx, out);                                        \
}

#define OSSL_HASH_AT_ONCE(name)                                         \
int                                                                     \
_libssh2_##name(const unsigned char *message, size_t len,               \
                unsigned char *out)                                     \
{                                                                       \
    return EVP_Digest(message, len, out, NULL, EVP_##name(),            \
                      NULL) == 1 ? 0 : 1;                               \
}

OSSL_HASH(sha1)
OSSL_HASH_AT_ONCE(sha1)
OSSL_HASH(sha256)
OSSL_HASH_AT_ONCE(sha256)
OSSL_HASH(sha384)
OSSL_HASH_AT_ONCE(sha384)
OSSL_HASH(sha512)
OSSL_HASH_AT_ONCE(sha512)
#if LIBSSH2_MD5 || LIBSSH2_MD5_PEM
OSSL_HASH(md5)
#endif

/*
 * _libssh2_ecdsa_create_key
 *
 * Creates a local private key based on input curve
 * and returns octal value and octal length
 *
 */
int
_libssh2_ecdsa_create_key(LIBSSH2_SESSION *session,
                          _libssh2_ec_key **out_private_key,
                          unsigned char **out_public_key_octal,
                          size_t *out_public_key_octal_len,
                          libssh2_curve_type curve_type)
{
    unsigned char octal[EC_MAX_POINT_LEN];
    size_t octal_len = 0;
    _libssh2_ec_key *key = NULL;
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, NULL);
    unsigned char *copy = NULL;

    if(ctx &&
       EVP_PKEY_keygen_init(ctx) > 0 &&
       EVP_PKEY_CTX_set_ec_paramgen_curve_nid(ctx, curve_type) > 0 &&
       EVP_PKEY_keygen(ctx, &key) == 1 &&
       EVP_PKEY_get_octet_string_param(key, OSSL_PKEY_PARAM_PUB_KEY,
                                       octal, sizeof(octal),
                                       &octal_len) == 1)
        copy = LIBSSH2_ALLOC(session, octal_len);
    EVP_PKEY_CTX_free(ctx);

    if(!copy) {
        EVP_PKEY_free(key);
        return -1;
    }

    memcpy(copy, octal, octal_len);
    *out_public_key_octal = copy;
    if(out_public_key_octal_len)
        *out_public_key_octal_len = octal_len;
    if(out_private_key)
        *out_private_key = key;
    else
        EVP_PKEY_free(key);

    return 0;
}

/* _libssh2_ecdh_gen_k
 *
 * Computes the shared secret K given a local private key,
 * remote public key and length
 */
int
_libssh2_ecdh_gen_k(_libssh2_bn **k, _libssh2_ec_key *private_key,
                    const unsigned char *server_public_key,
                    size_t server_public_key_len)
{
    libssh2_curve_type type;
    EVP_PKEY *peer_key = NULL;
    int rc;

    if(!k || !*k || !private_key || ec_curve_of(private_key, &type))
        return -1;

    if(ec_key_new(&peer_key, type, server_public_key, server_public_key_len,
                  NULL, 0))
        return -1;

    rc = derive_secret(*k, private_key, peer_key);
    EVP_PKEY_free(peer_key);

    return rc;
}

/*
 * Private keys
 */

struct passphrase_arg {
    const char *passphrase;
    int asked;
};

/* OpenSSL's own callback would ask on the console, so there always is this
   one. A passphrase that does not fit is not cut. */
static int
passphrase_cb(char *buf, int size, int rwflag, void *arg)
{
    struct passphrase_arg *pa = arg;
    size_t len = pa->passphrase ? strlen(pa->passphrase) : 0;

    (void)rwflag;

    pa->asked = 1;
    if(!len || size <= 0 || len > (size_t)size)
        return -1;

    memcpy(buf, pa->passphrase, len);

    return (int)len;
}

/* the key was encrypted by something this OpenSSL does not have: no
   passphrase helps */
static int
unknown_encryption(void)
{
    unsigned long e;
    int found = 0;

    while((e = ERR_get_error()) != 0) {
        if(ERR_GET_LIB(e) == ERR_LIB_EVP &&
           (ERR_GET_REASON(e) == ERR_R_UNSUPPORTED ||
            ERR_GET_REASON(e) == ERR_R_FETCH_FAILED ||
            ERR_GET_REASON(e) == EVP_R_UNKNOWN_CIPHER ||
            ERR_GET_REASON(e) == EVP_R_UNKNOWN_DIGEST ||
            ERR_GET_REASON(e) == EVP_R_UNKNOWN_PBE_ALGORITHM ||
            ERR_GET_REASON(e) == EVP_R_UNSUPPORTED_CIPHER ||
            ERR_GET_REASON(e) == EVP_R_UNSUPPORTED_PRF ||
            ERR_GET_REASON(e) == EVP_R_UNSUPPORTED_KEY_DERIVATION_FUNCTION ||
            ERR_GET_REASON(e) == EVP_R_UNSUPPORTED_ALGORITHM))
            found = 1;
        if(ERR_GET_LIB(e) == ERR_LIB_PEM &&
           ERR_GET_REASON(e) == PEM_R_UNSUPPORTED_ENCRYPTION)
            found = 1;
    }

    return found;
}

static int
rsa_from_openssh(EVP_PKEY **key, struct string_buf *buf)
{
    unsigned char *n, *e, *d, *coeff, *p, *q;
    size_t nlen, elen, dlen, coefflen, plen, qlen;

    if(_libssh2_get_bignum_bytes(buf, &n, &nlen) ||
       _libssh2_get_bignum_bytes(buf, &e, &elen) ||
       _libssh2_get_bignum_bytes(buf, &d, &dlen) ||
       _libssh2_get_bignum_bytes(buf, &coeff, &coefflen) ||
       _libssh2_get_bignum_bytes(buf, &p, &plen) ||
       _libssh2_get_bignum_bytes(buf, &q, &qlen))
        return -1;

    return _libssh2_rsa_new(key,
                            e, (unsigned long)elen,
                            n, (unsigned long)nlen,
                            d, (unsigned long)dlen,
                            p, (unsigned long)plen,
                            q, (unsigned long)qlen,
                            NULL, 0, NULL, 0,
                            coeff, (unsigned long)coefflen);
}

static int
ecdsa_from_openssh(EVP_PKEY **key, libssh2_curve_type type,
                   struct string_buf *buf)
{
    unsigned char *curve, *point, *exponent;
    size_t curvelen, pointlen, exponentlen;
    const char *curve_name = type == LIBSSH2_EC_CURVE_NISTP256 ? "nistp256" :
        type == LIBSSH2_EC_CURVE_NISTP384 ? "nistp384" : "nistp521";
    EVP_PKEY_CTX *ctx;
    int ok;

    if(_libssh2_get_string(buf, &curve, &curvelen) ||
       curvelen != 8 || memcmp(curve, curve_name, 8) != 0 ||
       _libssh2_get_string(buf, &point, &pointlen) ||
       _libssh2_get_bignum_bytes(buf, &exponent, &exponentlen) ||
       ec_key_new(key, type, point, pointlen, exponent, exponentlen))
        return -1;

    /* the number and the point belong together */
    ctx = EVP_PKEY_CTX_new_from_pkey(NULL, *key, NULL);
    ok = ctx && EVP_PKEY_pairwise_check(ctx) == 1;
    EVP_PKEY_CTX_free(ctx);
    if(!ok) {
        EVP_PKEY_free(*key);
        *key = NULL;
        return -1;
    }

    return 0;
}

static int
ed25519_from_openssh(EVP_PKEY **key, struct string_buf *buf)
{
    unsigned char *pub, *priv;
    size_t publen, privlen;
    unsigned char derived[LIBSSH2_ED25519_KEY_LEN];
    size_t derivedlen = sizeof(derived);

    /* the first half of the private key is the number, the second one the
       public key once more */
    if(_libssh2_get_string(buf, &pub, &publen) ||
       publen != LIBSSH2_ED25519_KEY_LEN ||
       _libssh2_get_string(buf, &priv, &privlen) ||
       privlen != LIBSSH2_ED25519_PRIVATE_KEY_LEN)
        return -1;

    *key = EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, NULL, priv,
                                        LIBSSH2_ED25519_KEY_LEN);
    if(*key &&
       EVP_PKEY_get_raw_public_key(*key, derived, &derivedlen) == 1 &&
       derivedlen == sizeof(derived) &&
       memcmp(derived, pub, sizeof(derived)) == 0)
        return 0;

    EVP_PKEY_free(*key);
    *key = NULL;

    return -1;
}

/* behind the key: a comment and the bytes 1, 2, 3, ... up to the block */
static int
openssh_tail(struct string_buf *buf)
{
    unsigned char *comment;
    size_t commentlen;
    unsigned char i = 1;

    if(_libssh2_get_string(buf, &comment, &commentlen))
        return -1;

    while(buf->dataptr < buf->data + buf->len)
        if(*buf->dataptr++ != i++)
            return -1;

    return 0;
}

/* a file "BEGIN OPENSSH PRIVATE KEY" */
static int
openssh_key_from_memory(LIBSSH2_SESSION *session, EVP_PKEY **key,
                        const char *data, size_t data_len,
                        const char *passphrase)
{
    struct string_buf *buf = NULL;
    unsigned char *name;
    size_t name_len;
    char type[20];
    libssh2_curve_type curve;
    int rc;

    rc = _libssh2_openssh_pem_parse_memory(session,
                                           (const unsigned char *)passphrase,
                                           data, data_len, &buf);
    if(rc == LIBSSH2_ERROR_DECRYPT)
        /* a cipher with a tag says it this way */
        rc = LIBSSH2_ERROR_KEYFILE_AUTH_FAILED;
    if(rc || !buf)
        return (rc == LIBSSH2_ERROR_KEYFILE_AUTH_FAILED ||
                rc == LIBSSH2_ERROR_ALLOC) ? rc : LIBSSH2_ERROR_FILE;

    rc = -1;
    if(_libssh2_get_string(buf, &name, &name_len) == 0 &&
       name_len < sizeof(type)) {
        memcpy(type, name, name_len);
        type[name_len] = '\0';

        if(strcmp(type, "ssh-rsa") == 0)
            rc = rsa_from_openssh(key, buf);
        else if(strcmp(type, "ssh-ed25519") == 0)
            rc = ed25519_from_openssh(key, buf);
        else if(_libssh2_ecdsa_curve_type_from_name(type, &curve) == 0)
            rc = ecdsa_from_openssh(key, curve, buf);

        if(rc == 0 && openssh_tail(buf)) {
            EVP_PKEY_free(*key);
            *key = NULL;
            rc = -1;
        }
    }

    _libssh2_string_buf_free(session, buf);

    return rc ? LIBSSH2_ERROR_FILE : 0;
}

/* a file may name as many rounds as it likes, and the login cannot be
   cancelled while they are counted. These are seconds, and far more than any
   program writes. */
#define PBE_ROUNDS_MAX 10000000
#define SCRYPT_COST_MAX (1 << 26) /* N * r * p */
/* OpenSSL takes 32 MB for it and answers a file that needs more like a wrong
   passphrase; (N + 2 + p) * r blocks of 128 bytes */
#define SCRYPT_BLOCKS_MAX (32 * 1024 * 1024 / 128)

/* the cost of the passphrase of an encrypted PKCS#8 file is within the
   limits; what is not known here is left to PKCS8_decrypt(), which refuses
   it */
static int
pkcs8_cost_ok(const X509_SIG *p8)
{
    const X509_ALGOR *alg = NULL;
    const ASN1_TYPE *param;
    PBE2PARAM *pbe2 = NULL;
    PBKDF2PARAM *kdf = NULL;
    SCRYPT_PARAMS *scrypt = NULL;
    PBEPARAM *pbe = NULL;
    const ASN1_INTEGER *rounds = NULL;
    uint64_t n, r, p, most;
    int nid;
    int ok = 1;

    X509_SIG_get0(p8, &alg, NULL);
    nid = OBJ_obj2nid(alg->algorithm);
    param = alg->parameter;

    if(nid == NID_pbes2) {
        pbe2 = ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBE2PARAM), param);
        if(pbe2) {
            nid = OBJ_obj2nid(pbe2->keyfunc->algorithm);
            param = pbe2->keyfunc->parameter;
            if(nid == NID_id_pbkdf2)
                kdf = ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBKDF2PARAM),
                                                param);
            else if(nid == NID_id_scrypt)
                scrypt = ASN1_TYPE_unpack_sequence(
                    ASN1_ITEM_rptr(SCRYPT_PARAMS), param);
        }
    }
    else
        pbe = ASN1_TYPE_unpack_sequence(ASN1_ITEM_rptr(PBEPARAM), param);

    if(kdf)
        rounds = kdf->iter;
    else if(pbe)
        rounds = pbe->iter;

    if(rounds)
        ok = ASN1_INTEGER_get_uint64(&n, rounds) == 1 && n &&
            n <= PBE_ROUNDS_MAX;
    if(scrypt) {
        ok = ASN1_INTEGER_get_uint64(&n, scrypt->costParameter) == 1 &&
            ASN1_INTEGER_get_uint64(&r, scrypt->blockSize) == 1 &&
            ASN1_INTEGER_get_uint64(&p, scrypt->parallelizationParameter) == 1
            && n && r && p && r <= SCRYPT_BLOCKS_MAX;
        if(ok) {
            most = SCRYPT_BLOCKS_MAX / r;
            ok = n <= most && p <= most && n + 2 + p <= most &&
                n * p <= SCRYPT_COST_MAX / r;
        }
    }

    PBE2PARAM_free(pbe2);
    PBKDF2PARAM_free(kdf);
    SCRYPT_PARAMS_free(scrypt);
    PBEPARAM_free(pbe);

    return ok;
}

/* an encrypted PKCS#8 file, "BEGIN ENCRYPTED PRIVATE KEY". Decrypted here and
   not by PEM_read_bio_PrivateKey(), which answers a key of a kind we do not
   have like a wrong passphrase. */
static int
encrypted_pkcs8_from_memory(EVP_PKEY **key, X509_SIG *p8,
                            const char *passphrase)
{
    PKCS8_PRIV_KEY_INFO *info;

    if(!pkcs8_cost_ok(p8))
        return LIBSSH2_ERROR_FILE;
    if(!passphrase || !*passphrase)
        return LIBSSH2_ERROR_KEYFILE_AUTH_FAILED;

    info = PKCS8_decrypt(p8, passphrase, (int)strlen(passphrase));
    if(!info)
        return unknown_encryption() ? LIBSSH2_ERROR_FILE :
            LIBSSH2_ERROR_KEYFILE_AUTH_FAILED;

    *key = EVP_PKCS82PKEY(info);
    PKCS8_PRIV_KEY_INFO_free(info);

    return *key ? 0 : LIBSSH2_ERROR_FILE;
}

/* the key in a PEM block of this name */
static int
key_from_der(EVP_PKEY **key, const char *name,
             const unsigned char *der, long der_len, const char *passphrase)
{
    X509_SIG *p8;
    PKCS8_PRIV_KEY_INFO *info;
    int rc;

    if(strcmp(name, PEM_STRING_PKCS8) == 0) {
        p8 = d2i_X509_SIG(NULL, &der, der_len);
        if(!p8)
            return LIBSSH2_ERROR_FILE;
        rc = encrypted_pkcs8_from_memory(key, p8, passphrase);
        X509_SIG_free(p8);
        return rc;
    }

    if(strcmp(name, PEM_STRING_PKCS8INF) == 0) {
        info = d2i_PKCS8_PRIV_KEY_INFO(NULL, &der, der_len);
        if(info)
            *key = EVP_PKCS82PKEY(info);
        PKCS8_PRIV_KEY_INFO_free(info);
    }
    else if(strcmp(name, PEM_STRING_RSA) == 0)
        *key = d2i_PrivateKey(EVP_PKEY_RSA, NULL, &der, der_len);
    else if(strcmp(name, PEM_STRING_ECPRIVATEKEY) == 0)
        *key = d2i_PrivateKey(EVP_PKEY_EC, NULL, &der, der_len);

    return *key ? 0 : LIBSSH2_ERROR_FILE;
}

/* Every private key comes this way: the OpenSSH format, the classic PEM and
   PKCS#8, each with or without a passphrase. The result is an RSA key, an
   ECDSA key of one of our three curves, or an Ed25519 key.
   LIBSSH2_ERROR_KEYFILE_AUTH_FAILED: the passphrase is wrong or missing;
   LIBSSH2_ERROR_FILE: no key we can use, whatever the passphrase. */
static int
private_key_from_memory(LIBSSH2_SESSION *session, EVP_PKEY **key,
                        const char *data, size_t data_len,
                        const char *passphrase)
{
    struct passphrase_arg pa;
    libssh2_curve_type curve;
    unsigned char *der = NULL;
    long der_len = 0;
    char *name = NULL;
    BIO *bp;
    int found;
    int rc;

    *key = NULL;

    if(!data || data_len > INT_MAX)
        return _libssh2_error(session, LIBSSH2_ERROR_FILE, "No private key");

    /* only the errors of this call are looked at, none is left behind */
    ERR_clear_error();

    bp = BIO_new_mem_buf(data, (int)data_len);
    if(!bp)
        return _libssh2_error(session, LIBSSH2_ERROR_ALLOC,
                              "Unable to allocate memory for a private key");
    pa.passphrase = passphrase;
    pa.asked = 0;
    /* One block, the first with a key, and then what its name says. Not
       PEM_read_bio_PrivateKey(): it looks into the data itself and would
       decrypt a PKCS#8 that came to it under another name, or behind a
       damaged block, without the limits of pkcs8_cost_ok(). */
    found = PEM_bytes_read_bio(&der, &der_len, &name, PEM_STRING_EVP_PKEY, bp,
                               passphrase_cb, &pa) == 1;
    BIO_free(bp);

    if(found) {
        rc = key_from_der(key, name, der, der_len, passphrase);
        OPENSSL_free(name);
        OPENSSL_clear_free(der, (size_t)der_len);
        if(rc == LIBSSH2_ERROR_FILE && pa.asked)
            /* a classic PEM whose padding was right by chance */
            rc = LIBSSH2_ERROR_KEYFILE_AUTH_FAILED;
    }
    else if(pa.asked)
        rc = unknown_encryption() ? LIBSSH2_ERROR_FILE :
            LIBSSH2_ERROR_KEYFILE_AUTH_FAILED;
    else
        rc = openssh_key_from_memory(session, key, data, data_len,
                                     passphrase);

    if(rc == 0 &&
       !EVP_PKEY_is_a(*key, "RSA") && !EVP_PKEY_is_a(*key, "ED25519") &&
       !(EVP_PKEY_is_a(*key, "EC") && ec_curve_of(*key, &curve) == 0)) {
        EVP_PKEY_free(*key);
        *key = NULL;
        rc = LIBSSH2_ERROR_FILE;
    }

    ERR_clear_error();

    if(rc == LIBSSH2_ERROR_KEYFILE_AUTH_FAILED)
        return _libssh2_error(session, rc,
                              "Wrong passphrase for private key");
    if(rc == LIBSSH2_ERROR_ALLOC)
        return _libssh2_error(session, rc,
                              "Unable to allocate memory for a private key");
    if(rc)
        return _libssh2_error(session, LIBSSH2_ERROR_FILE,
                              "Unsupported private key file format");

    return 0;
}

/* the same when only one kind of key will do */
static int
private_key_of_kind(LIBSSH2_SESSION *session, EVP_PKEY **key,
                    const char *kind, const char *data, size_t data_len,
                    unsigned const char *passphrase)
{
    int rc = private_key_from_memory(session, key, data, data_len,
                                     (const char *)passphrase);

    if(rc == 0 && !EVP_PKEY_is_a(*key, kind)) {
        EVP_PKEY_free(*key);
        *key = NULL;
        rc = _libssh2_error(session, LIBSSH2_ERROR_PROTO,
                            "Private key of another kind");
    }

    return rc;
}

int
_libssh2_rsa_new_private_frommemory(libssh2_rsa_ctx ** rsa,
                                    LIBSSH2_SESSION * session,
                                    const char *filedata,
                                    size_t filedata_len,
                                    unsigned const char *passphrase)
{
    return private_key_of_kind(session, rsa, "RSA", filedata, filedata_len,
                               passphrase);
}

int
_libssh2_ecdsa_new_private_frommemory(libssh2_ecdsa_ctx ** ec_ctx,
                                      LIBSSH2_SESSION * session,
                                      const char *filedata,
                                      size_t filedata_len,
                                      unsigned const char *passphrase)
{
    return private_key_of_kind(session, ec_ctx, "EC", filedata, filedata_len,
                               passphrase);
}

int
_libssh2_ed25519_new_private_frommemory(libssh2_ed25519_ctx ** ed_ctx,
                                        LIBSSH2_SESSION * session,
                                        const char *filedata,
                                        size_t filedata_len,
                                        unsigned const char *passphrase)
{
    return private_key_of_kind(session, ed_ctx, "ED25519", filedata,
                               filedata_len, passphrase);
}

/* the public half as SSH sends it: the name of the method and the blob */
static int
public_key_of(LIBSSH2_SESSION *session, EVP_PKEY *key,
              unsigned char **method, size_t *method_len,
              unsigned char **pubkeydata, size_t *pubkeydata_len)
{
    const char *name = NULL;
    unsigned char *method_buf = NULL;
    unsigned char *blob = NULL;
    unsigned char *s;
    size_t name_len;
    BIGNUM *e = NULL;
    BIGNUM *n = NULL;
    unsigned char raw[EC_MAX_POINT_LEN];
    size_t raw_len = sizeof(raw);
    libssh2_curve_type curve = LIBSSH2_EC_CURVE_NISTP256;
    size_t blob_max = 0;
    int is_ec = 0;

    if(EVP_PKEY_is_a(key, "RSA")) {
        if(EVP_PKEY_get_bn_param(key, OSSL_PKEY_PARAM_RSA_E, &e) == 1 &&
           EVP_PKEY_get_bn_param(key, OSSL_PKEY_PARAM_RSA_N, &n) == 1) {
            name = "ssh-rsa";
            blob_max = BN_BYTES_MAX(e) + BN_BYTES_MAX(n);
        }
    }
    else if(EVP_PKEY_is_a(key, "ED25519")) {
        if(EVP_PKEY_get_raw_public_key(key, raw, &raw_len) == 1) {
            name = "ssh-ed25519";
            blob_max = 4 + raw_len;
        }
    }
    else if(ec_curve_of(key, &curve) == 0 &&
            /* a PKCS#8 file may ask for the short form of the point */
            EVP_PKEY_set_utf8_string_param(key,
                OSSL_PKEY_PARAM_EC_POINT_CONVERSION_FORMAT,
                OSSL_PKEY_EC_POINT_CONVERSION_FORMAT_UNCOMPRESSED) == 1 &&
            EVP_PKEY_get_octet_string_param(key, OSSL_PKEY_PARAM_PUB_KEY,
                                            raw, sizeof(raw),
                                            &raw_len) == 1) {
        is_ec = 1;
        name = curve == LIBSSH2_EC_CURVE_NISTP256 ? "ecdsa-sha2-nistp256" :
            curve == LIBSSH2_EC_CURVE_NISTP384 ? "ecdsa-sha2-nistp384" :
            "ecdsa-sha2-nistp521";
        blob_max = 4 + 8 + 4 + raw_len;
    }

    if(!name) {
        BN_free(e);
        BN_free(n);
        return _libssh2_error(session, LIBSSH2_ERROR_FILE,
                              "Unable to extract public key "
                              "from private key file");
    }

    name_len = strlen(name);
    method_buf = LIBSSH2_ALLOC(session, name_len);
    blob = LIBSSH2_ALLOC(session, 4 + name_len + blob_max);
    if(!method_buf || !blob) {
        if(method_buf)
            LIBSSH2_FREE(session, method_buf);
        if(blob)
            LIBSSH2_FREE(session, blob);
        BN_free(e);
        BN_free(n);
        return _libssh2_error(session, LIBSSH2_ERROR_ALLOC,
                              "Unable to allocate memory for "
                              "private key data");
    }

    memcpy(method_buf, name, name_len);
    s = blob;
    _libssh2_store_str(&s, name, name_len);
    if(n) {
        s = write_bn(s, e);
        s = write_bn(s, n);
    }
    else {
        if(is_ec)
            _libssh2_store_str(&s, name + 11, 8);
        _libssh2_store_str(&s, (const char *)raw, raw_len);
    }
    BN_free(e);
    BN_free(n);

    *method = method_buf;
    if(method_len)
        *method_len = name_len;
    *pubkeydata = blob;
    if(pubkeydata_len)
        *pubkeydata_len = (size_t)(s - blob);

    return 0;
}

int
_libssh2_pub_priv_keyfilememory(LIBSSH2_SESSION *session,
                                unsigned char **method,
                                size_t *method_len,
                                unsigned char **pubkeydata,
                                size_t *pubkeydata_len,
                                const char *privatekeydata,
                                size_t privatekeydata_len,
                                const char *passphrase)
{
    EVP_PKEY *key = NULL;
    int rc;

    _libssh2_debug((session,
                   LIBSSH2_TRACE_AUTH,
                   "Computing public key from private key."));

    rc = private_key_from_memory(session, &key, privatekeydata,
                                 privatekeydata_len, passphrase);
    if(rc == 0)
        rc = public_key_of(session, key, method, method_len,
                           pubkeydata, pubkeydata_len);
    EVP_PKEY_free(key);

    return rc;
}

/*
 * What the plug-in does not use and what is therefore not built: a key that
 * libssh2 would read from a file itself (by a code-page name), and keys kept
 * in a security key.
 */

static int
no_such_key_source(LIBSSH2_SESSION *session)
{
    return _libssh2_error(session, LIBSSH2_ERROR_METHOD_NOT_SUPPORTED,
                          "Keys from files and security keys "
                          "are not supported in this build");
}

int
_libssh2_rsa_new_private(libssh2_rsa_ctx ** rsa,
                         LIBSSH2_SESSION * session,
                         const char *filename, unsigned const char *passphrase)
{
    (void)filename;
    (void)passphrase;
    *rsa = NULL;
    return no_such_key_source(session);
}

int
_libssh2_ecdsa_new_private(libssh2_ecdsa_ctx ** ec_ctx,
       LIBSSH2_SESSION * session,
       const char *filename, unsigned const char *passphrase)
{
    (void)filename;
    (void)passphrase;
    *ec_ctx = NULL;
    return no_such_key_source(session);
}

int
_libssh2_ed25519_new_private(libssh2_ed25519_ctx ** ed_ctx,
                             LIBSSH2_SESSION * session,
                             const char *filename, const uint8_t *passphrase)
{
    (void)filename;
    (void)passphrase;
    *ed_ctx = NULL;
    return no_such_key_source(session);
}

int
_libssh2_pub_priv_keyfile(LIBSSH2_SESSION *session,
                          unsigned char **method,
                          size_t *method_len,
                          unsigned char **pubkeydata,
                          size_t *pubkeydata_len,
                          const char *privatekey,
                          const char *passphrase)
{
    (void)method;
    (void)method_len;
    (void)pubkeydata;
    (void)pubkeydata_len;
    (void)privatekey;
    (void)passphrase;
    return no_such_key_source(session);
}

int
_libssh2_sk_pub_keyfilememory(LIBSSH2_SESSION *session,
                              unsigned char **method,
                              size_t *method_len,
                              unsigned char **pubkeydata,
                              size_t *pubkeydata_len,
                              int *algorithm,
                              unsigned char *flags,
                              const char **application,
                              const unsigned char **key_handle,
                              size_t *handle_len,
                              const char *privatekeydata,
                              size_t privatekeydata_len,
                              const char *passphrase)
{
    (void)method;
    (void)method_len;
    (void)pubkeydata;
    (void)pubkeydata_len;
    (void)algorithm;
    (void)flags;
    (void)application;
    (void)key_handle;
    (void)handle_len;
    (void)privatekeydata;
    (void)privatekeydata_len;
    (void)passphrase;
    return no_such_key_source(session);
}

/*
 * Diffie-Hellman
 */

void
_libssh2_dh_init(_libssh2_dh_ctx *dhctx)
{
    *dhctx = BN_new();                          /* Random from client */
}

/* 1 < value < p - 1, and not only a few bits: with any other value of the
   server the secret is known to everybody (upstream: ssh2_dh_validate) */
static int
dh_validate(const _libssh2_bn *value, const _libssh2_bn *p)
{
    BIGNUM *limit;
    int i, bits, bits_set = 0;
    int ok;

    if(!value || !p || BN_is_negative(value) ||
       BN_cmp(value, BN_value_one()) <= 0)
        return -1;

    limit = BN_dup(p);
    ok = limit && BN_sub_word(limit, 1) == 1 && BN_cmp(value, limit) < 0;
    BN_free(limit);
    if(!ok)
        return -1;

    bits = BN_num_bits(value);
    for(i = 0; i < bits && bits_set < 4; i++)
        bits_set += BN_is_bit_set(value, i);

    return bits_set < 4 ? -1 : 0;
}

int
_libssh2_dh_key_pair(_libssh2_dh_ctx *dhctx, _libssh2_bn *public,
                     _libssh2_bn *g, _libssh2_bn *p, int group_order,
                     _libssh2_bn_ctx *bnctx)
{
    if(!*dhctx || !public || !g || !p || !bnctx || group_order <= 0)
        return -1;

    /* Generate x and e; the time of the computation must not tell x */
    BN_set_flags(*dhctx, BN_FLG_CONSTTIME);
    if(BN_priv_rand(*dhctx, group_order * 8 - 1, BN_RAND_TOP_ANY,
                    BN_RAND_BOTTOM_ANY) != 1 ||
       BN_mod_exp(public, g, *dhctx, p, bnctx) != 1)
        return -1;

    return 0;
}

int
_libssh2_dh_secret(_libssh2_dh_ctx *dhctx, _libssh2_bn *secret,
                   _libssh2_bn *f, _libssh2_bn *p,
                   _libssh2_bn_ctx *bnctx)
{
    if(!*dhctx || !secret || !bnctx || dh_validate(f, p))
        return -1;

    /* Compute the shared secret */
    return BN_mod_exp(secret, f, *dhctx, p, bnctx) == 1 ? 0 : -1;
}

void
_libssh2_dh_dtor(_libssh2_dh_ctx *dhctx)
{
    BN_clear_free(*dhctx);
    *dhctx = NULL;
}

int
_libssh2_bn_from_bin(_libssh2_bn *bn, size_t len, const unsigned char *val)
{
    if(!bn || len > INT_MAX || !BN_bin2bn(val, (int)len, bn)) {
        return -1;
    }

    return 0;
}

/* _libssh2_supported_key_sign_algorithms
 *
 * Return supported key hash algo upgrades, see crypto.h. Without "ssh-rsa":
 * an RSA key never signs with SHA-1.
 */
const char *
_libssh2_supported_key_sign_algorithms(LIBSSH2_SESSION *session,
                                       unsigned char *key_method,
                                       size_t key_method_len)
{
    (void)session;

    if((key_method_len == 7 &&
        memcmp(key_method, "ssh-rsa", key_method_len) == 0) ||
       (key_method_len == 28 &&
        memcmp(key_method, "ssh-rsa-cert-v01@openssh.com",
               key_method_len) == 0)
       ) {
        return "rsa-sha2-512,rsa-sha2-256";
    }

    return NULL;
}

#endif /* LIBSSH2_CRYPTO_C */
