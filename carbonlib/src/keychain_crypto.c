/*+===================================================================
  File:      keychain_crypto.c

  Summary:   Uses Windows CNG to protect native Keychain storage.

  Classes:   None.

  Functions: ROMlib_keychain_random, ROMlib_keychain_derive,
             ROMlib_keychain_encrypt, ROMlib_keychain_decrypt.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <stdlib.h>
#include <string.h>

#include "keychain_crypto.h"

bool ROMlib_keychain_random(uint8_t* output, uint32_t size)
{
    if (!output || !size)
        return false;
    if (BCRYPT_SUCCESS(BCryptGenRandom(NULL, output, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG)))
        return true;
    SecureZeroMemory(output, size);
    return false;
}

bool ROMlib_keychain_derive(const uint8_t* password, uint32_t length, const uint8_t salt[keychain_salt_size],
                           uint8_t key[keychain_key_size])
{
    /* The native store format associates these parameters with its version. */
    const ULONGLONG rounds = 600000;
    BCRYPT_ALG_HANDLE provider = NULL;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, NULL,
                                                     BCRYPT_ALG_HANDLE_HMAC_FLAG))) {
        SecureZeroMemory(key, keychain_key_size);
        return false;
    }
    const NTSTATUS status = BCryptDeriveKeyPBKDF2(provider, (PUCHAR)password, length, (PUCHAR)salt, keychain_salt_size,
                                                  rounds, key, keychain_key_size, 0);
    BCryptCloseAlgorithmProvider(provider, 0);
    if (!BCRYPT_SUCCESS(status))
        SecureZeroMemory(key, keychain_key_size);
    return BCRYPT_SUCCESS(status);
}

static bool keychain_crypt(bool encrypt, const uint8_t key[keychain_key_size],
                           const uint8_t nonce[keychain_nonce_size], const uint8_t* aad, uint32_t aad_size,
                           const uint8_t* input, uint32_t size, uint8_t* output, uint8_t tag[keychain_tag_size])
{
    BCRYPT_ALG_HANDLE provider = NULL;
    BCRYPT_KEY_HANDLE handle = NULL;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&provider, BCRYPT_AES_ALGORITHM, NULL, 0);
    if (BCRYPT_SUCCESS(status))
        status = BCryptSetProperty(provider, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_GCM,
                                   sizeof BCRYPT_CHAIN_MODE_GCM, 0);
    if (BCRYPT_SUCCESS(status))
        status = BCryptGenerateSymmetricKey(provider, &handle, NULL, 0, (PUCHAR)key, keychain_key_size, 0);
    ULONG written = 0;
    if (BCRYPT_SUCCESS(status)) {
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
        BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = (PUCHAR)nonce;
        info.cbNonce = keychain_nonce_size;
        info.pbAuthData = (PUCHAR)aad;
        info.cbAuthData = aad_size;
        info.pbTag = tag;
        info.cbTag = keychain_tag_size;
        if (encrypt)
            status = BCryptEncrypt(handle, (PUCHAR)input, size, &info, NULL, 0, output, size, &written, 0);
        else
            status = BCryptDecrypt(handle, (PUCHAR)input, size, &info, NULL, 0, output, size, &written, 0);
    }
    if (handle)
        BCryptDestroyKey(handle);
    if (provider)
        BCryptCloseAlgorithmProvider(provider, 0);
    const bool success = BCRYPT_SUCCESS(status) && written == size;
    if (!success && size)
        SecureZeroMemory(output, size);
    return success;
}

bool ROMlib_keychain_encrypt(const uint8_t key[keychain_key_size], const uint8_t nonce[keychain_nonce_size],
                             const uint8_t* aad, uint32_t aad_size, const uint8_t* input, uint32_t size,
                             uint8_t* output, uint8_t tag[keychain_tag_size])
{
    const bool success = keychain_crypt(true, key, nonce, aad, aad_size, input, size, output, tag);
    if (!success)
        SecureZeroMemory(tag, keychain_tag_size);
    return success;
}

bool ROMlib_keychain_decrypt(const uint8_t key[keychain_key_size], const uint8_t nonce[keychain_nonce_size],
                             const uint8_t* aad, uint32_t aad_size, const uint8_t* input, uint32_t size,
                             uint8_t* output, const uint8_t tag[keychain_tag_size])
{
    uint8_t expected[keychain_tag_size];
    memcpy(expected, tag, sizeof expected);
    return keychain_crypt(false, key, nonce, aad, aad_size, input, size, output, expected);
}

bool ROMlib_keychain_replace_file(const char* path, const uint8_t* data, uint32_t size)
{
    static const char marker[] = ".romaw-keychain-";
    static const char hex[] = "0123456789abcdef";
    uint8_t random[12];
    if (!ROMlib_keychain_random(random, sizeof random))
        return false;
    const size_t length = strlen(path);
    const size_t suffix = sizeof marker + 2 * sizeof random;
    if (length > SIZE_MAX - suffix)
        return false;
    char* temporary = malloc(length + suffix);
    if (!temporary)
        return false;
    memcpy(temporary, path, length);
    memcpy(temporary + length, marker, sizeof marker - 1);
    char* cursor = temporary + length + sizeof marker - 1;
    for (size_t i = 0; i < sizeof random; ++i) {
        *cursor++ = hex[random[i] >> 4];
        *cursor++ = hex[random[i] & 15];
    }
    *cursor = 0;
    HANDLE file = CreateFileA(temporary, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    bool success = false;
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        const bool complete = WriteFile(file, data, size, &written, NULL) && written == size && FlushFileBuffers(file);
        const bool closed = CloseHandle(file) != 0;
        if (complete && closed)
            success = ReplaceFileA(path, temporary, NULL, 0, NULL, NULL) != 0;
        if (!success)
            DeleteFileA(temporary);
    }
    free(temporary);
    return success;
}
