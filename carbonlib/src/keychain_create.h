/*+===================================================================
  File:      keychain_create.h

  Summary:   Creates encrypted native Keychain files through Standard File.

  Classes:   None.

  Functions: Static KeychainLib creation and version adapters.

  Origin:    KeychainHI.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_CREATE_H
#define ROMAW_CARBON_KEYCHAIN_CREATE_H

#include "StdFilePkg.h"

static int keychain_create(ROMlib_carbon_ppc_frame* call, const char* name, bool pascal_string)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (!keychain_interaction_allowed)
        return font_result(call, keychain_interaction_not_allowed);
    if (!call->words[0])
        return font_result(call, keychain_interaction_required);
    Byte* output = call->words[1] ? font_output(call->words[1], 4) : NULL;
    if (call->words[1] && !output)
        return font_result(call, paramErr);
    keychain_query_attribute password;
    OSErr status = keychain_password_field(call->words[0], pascal_string, &password);
    if (status)
        return font_result(call, status);

    static const Byte empty[] = {'K', 'C', 'I', '1', 0, 0, 0, 0};
    Byte wire[keychain_header_size + sizeof empty];
    memcpy(wire, "RKC1", 4);
    font_store32(wire + 4, sizeof empty);
    Byte key[keychain_key_size];
    if (!ROMlib_keychain_random(wire + keychain_salt_offset, keychain_salt_size + keychain_nonce_size) ||
        !ROMlib_keychain_derive(password.data, password.size, wire + keychain_salt_offset, key) ||
        !ROMlib_keychain_encrypt(key, wire + keychain_nonce_offset, wire, keychain_tag_offset, empty, sizeof empty,
                                 wire + keychain_header_size, wire + keychain_tag_offset)) {
        keychain_wipe(key, sizeof key);
        return font_result(call, ioErr);
    }

    Str255 prompt = {19, 'S', 'a', 'v', 'e', ' ', 'a', ' ', 'n', 'e', 'w', ' ', 'k', 'e', 'y', 'c', 'h', 'a', 'i', 'n'};
    Str255 suggested = {8, 'K', 'e', 'y', 'c', 'h', 'a', 'i', 'n'};
    StandardFileReply reply = {0};
    C_StandardPutFile(prompt, suggested, &reply);
    if (!reply.sfGood || reply.sfReplacing) {
        keychain_wipe(key, sizeof key);
        return font_result(call, reply.sfGood ? dupFNErr : userCanceledErr);
    }
    Byte* payload = malloc(sizeof empty);
    if (!payload) {
        keychain_wipe(key, sizeof key);
        return font_result(call, memFullErr);
    }
    memcpy(payload, empty, sizeof empty);
    const FSSpec spec = reply.sfFile;
    status = keychain_create_file(spec, wire, sizeof wire);
    if (!status) {
        Byte reference[4];
        status = keychain_open_store(spec, reference);
        if (!status) {
            keychain_store** slot = keychain_store_slot(font_read32(reference));
            keychain_store* store = *slot;
            store->payload = payload;
            store->payload_size = sizeof empty;
            memcpy(store->header, wire, sizeof store->header);
            memcpy(store->key, key, sizeof store->key);
            payload = NULL;
            if (!keychain_default_store) {
                keychain_default_store = store;
                ++store->internal_owners;
            }
            if (output)
                memcpy(output, reference, sizeof reference);
            else
                keychain_release_store(slot, false);
        }
        else {
            FSSpec created = spec;
            C_FSpDelete(&created);
        }
    }
    keychain_wipe(key, sizeof key);
    free(payload);
    return font_result(call, status);
}

static int carbon_KCCreateKeychain(ROMlib_carbon_ppc_frame* call)
{
    return keychain_create(call, "KCCreateKeychain", true);
}

static int carbon_kccreatekeychain(ROMlib_carbon_ppc_frame* call)
{
    return keychain_create(call, "kccreatekeychain", false);
}

static int carbon_KCGetKeychainManagerVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", "KCGetKeychainManagerVersion", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (call->words[0]) {
        Byte* version = font_output(call->words[0], 4);
        if (!version)
            return font_result(call, paramErr);
        font_store32(version, UINT32_C(0x02008000));
    }
    return font_result(call, noErr);
}

#endif
