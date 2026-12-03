/*+===================================================================
  File:      keychain_crypto.h

  Summary:   Defines authenticated encryption for the native Keychain store.

  Classes:   None.

  Functions: Key derivation, salt generation and authenticated encryption.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_CRYPTO_H
#define ROMAW_CARBON_KEYCHAIN_CRYPTO_H

#include <stdbool.h>
#include <stdint.h>

enum {
    keychain_salt_size = 16,
    keychain_key_size = 32,
    keychain_nonce_size = 12,
    keychain_tag_size = 16,
};

bool ROMlib_keychain_random(uint8_t* output, uint32_t size);
bool ROMlib_keychain_derive(const uint8_t* password, uint32_t length, const uint8_t salt[keychain_salt_size],
                           uint8_t key[keychain_key_size]);
bool ROMlib_keychain_encrypt(const uint8_t key[keychain_key_size], const uint8_t nonce[keychain_nonce_size],
                             const uint8_t* aad, uint32_t aad_size, const uint8_t* input, uint32_t size,
                             uint8_t* output, uint8_t tag[keychain_tag_size]);
bool ROMlib_keychain_decrypt(const uint8_t key[keychain_key_size], const uint8_t nonce[keychain_nonce_size],
                             const uint8_t* aad, uint32_t aad_size, const uint8_t* input, uint32_t size,
                             uint8_t* output, const uint8_t tag[keychain_tag_size]);

bool ROMlib_keychain_replace_file(const char* path, const uint8_t* data, uint32_t size);

#endif
