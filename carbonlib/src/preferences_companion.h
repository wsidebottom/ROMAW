/*+===================================================================
  File:      preferences_companion.h

  Summary:   Native System 9 PreferencesLib companion entry bodies.

  Classes:   None.

  Functions: Private PreferencesLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 PreferencesLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_PREFERENCES_COMPANION_H
#define ROMAW_CARBON_PREFERENCES_COMPANION_H

static int preferences_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                           ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("PreferencesLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x22f0 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0x1a8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_preferences_GetSharedPreferencesFileName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("GetSharedPreferencesFileName", 0x1750, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 selector = call->words[0], output = call->words[1];
    if (selector != 17 && selector != 19) {
        call->words[0] = (uint32)-0x10a5;
        return 1;
    }
    const uint32 arguments[] = {output, (uint32)-0x50dc, selector == 17 ? 1 : 2};
    call->words[0] = noErr;
    return !output || cfp_private(&reference, 0x2170, arguments, NELEM(arguments), NULL);
}

static int carbon_preferences_GetPrefsFileSpec(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("GetPrefsFileSpec", 0x19c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[1];
    if (!output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(16) Byte record[0x166];
    _Alignas(4) uint16 volume = 0;
    _Alignas(4) uint32 directory = 0;
    const uint32 record_address = US_TO_SYN68K(record);
    const uint32 lookup[] = {call->words[0], record_address, 0};
    uint32 status;
    if (!cfp_private(&reference, 0x1a7c, lookup, NELEM(lookup), &status))
        return 0;
    if (!(int16)status) {
        const uint32 find[] = {(uint32)-32768, 0x70726566, 1, US_TO_SYN68K(&volume), US_TO_SYN68K(&directory)};
        if (!cfp_private(&reference, 0x1f60, find, NELEM(find), &status))
            return 0;
        if (!(int16)status) {
            const uint32 spec[] = {(uint32)(int32)(int16)CW(volume), CL(directory), record_address + 0x126, output};
            if (!cfp_private(&reference, 0x1f78, spec, NELEM(spec), &status))
                return 0;
        }
    }
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

typedef struct preferences_companion_record {
    uint32 reference;
    uint32 collection;
    uint32 acquisitions;
    uint32 references;
    uint32 changes;
    Byte read_only;
    Byte metadata[0x166 - 21];
} preferences_companion_record;

_Static_assert(offsetof(preferences_companion_record, read_only) == 0x14, "Preferences record flags");
_Static_assert(sizeof(preferences_companion_record) >= 0x166, "Preferences record extent");

static int preferences_companion_lookup(const ROMlib_carbon_reference* reference, uint32 preference,
                                        preferences_companion_record* record, uint32* status)
{
    const uint32 lookup[] = {preference, US_TO_SYN68K(record), 0};
    return cfp_private(reference, 0x1a7c, lookup, NELEM(lookup), status);
}

static int preferences_companion_update(const ROMlib_carbon_reference* reference, uint32 preference,
                                        preferences_companion_record* record, uint32* status)
{
    const uint32 update[] = {preference, record ? US_TO_SYN68K(record) : 0};
    return cfp_private(reference, 0x1b54, update, NELEM(update), status);
}

static int preferences_companion_close_file(const ROMlib_carbon_reference* reference, int16 file, uint32 previous)
{
    const uint32 resource_file = (uint32)(int32)file;
    const bool closed = file == -1 || cfp_private(reference, 0x20e0, &resource_file, 1, NULL);
    return cfp_private(reference, 0x20f8, &previous, 1, NULL) && closed;
}

static int preferences_companion_acquire(const ROMlib_carbon_reference* reference, uint32 preference, uint32* status)
{
    _Alignas(16) preferences_companion_record record = {0};
    uint32 previous;
    if (!cfp_private(reference, 0x1f48, NULL, 0, &previous) ||
        !preferences_companion_lookup(reference, preference, &record, status))
        return 0;
    if ((int16)*status)
        return 1;
    const uint32 acquisitions = CL(record.acquisitions);
    if (acquisitions >= 0x7fff) {
        *status = (uint32)-0x10a7;
        return 1;
    }
    record.acquisitions = CL(acquisitions + 1);
    if (acquisitions)
        return preferences_companion_update(reference, preference, &record, status);

    uint32 collection;
    if (!cfp_private(reference, 0x2188, NULL, 0, &collection))
        return 0;
    if (!collection) {
        *status = (uint32)memFullErr;
        return 1;
    }
    record.collection = CL(collection);
    _Alignas(4) uint16 file = CW((uint16)-1);
    const uint32 record_address = US_TO_SYN68K(&record);
    const uint32 open[] = {preference, US_TO_SYN68K(&file), 1, record_address + 0x14, 0};
    const bool opened = cfp_private(reference, 0x17e4, open, NELEM(open), status);
    bool ok = opened;
    if (opened && !(int16)*status) {
        uint32 resource = 0;
        const uint32 find[] = {0x636f6c6e, record_address + 0x26}; /* 'coln' */
        ok = cfp_private(reference, 0x2008, find, NELEM(find), &resource);
        if (ok && resource) {
            const uint32 unflatten[] = {collection, resource};
            ok = cfp_private(reference, 0x21a0, unflatten, NELEM(unflatten), NULL);
        }
        else if (ok)
            record.changes = CL(UINT32_C(1));
        ok = preferences_companion_close_file(reference, (int16)CW(file), previous) && ok;
        file = CW((uint16)-1);
        if (ok && preferences_companion_update(reference, preference, &record, status) && !(int16)*status)
            return 1;
        if (!(int16)*status)
            ok = false;
    }
    else if (!opened)
        ok = preferences_companion_close_file(reference, (int16)CW(file), previous) && ok;

    return cfp_private(reference, 0x2128, &collection, 1, NULL) && ok;
}

static int preferences_companion_release(const ROMlib_carbon_reference* reference, uint32 preference, uint32* status)
{
    _Alignas(16) preferences_companion_record record = {0};
    if (!preferences_companion_lookup(reference, preference, &record, status))
        return 0;
    if ((int16)*status)
        return 1;
    const uint32 acquisitions = CL(record.acquisitions);
    if (!acquisitions) {
        *status = (uint32)-0x10a6;
        return 1;
    }
    record.acquisitions = CL(acquisitions - 1);
    if (acquisitions == 1) {
        bool flushed = true;
        if (record.changes) {
            const uint32 flush[] = {preference, US_TO_SYN68K(&record)};
            flushed = cfp_private(reference, 0xb78, flush, NELEM(flush), status);
        }
        const uint32 collection = CL(record.collection);
        const bool disposed = cfp_private(reference, 0x2128, &collection, 1, NULL);
        record.collection = record.changes = 0;
        return preferences_companion_update(reference, preference, &record, NULL) && flushed && disposed;
    }
    return preferences_companion_update(reference, preference, &record, NULL);
}

static int preferences_companion_new(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                     bool system_process)
{
    _Alignas(4) uint32 process[2] = {0};
    const uint32 address = US_TO_SYN68K(process);
    if (!cfp_private(reference, system_process ? 0x2290 : 0x1e88, &address, 1, NULL))
        return 0;
    const uint32 create[] = {call->words[0], call->words[1], call->words[2], call->words[3], address, call->words[4]};
    return cfp_private(reference, 0x42c, create, NELEM(create), &call->words[0]);
}

typedef enum preferences_companion_operation {
    preference_item_get,
    preference_handle_get,
    preference_collection_get,
    preference_item_set,
    preference_handle_set,
    preference_collection_set,
    preference_item_remove,
} preferences_companion_operation;

static int preferences_companion_item(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                      preferences_companion_operation operation)
{
    const uint32 preference = call->words[0];
    uint32 status;
    if (!preferences_companion_acquire(reference, preference, &status))
        return 0;
    if ((int16)status) {
        call->words[0] = (uint32)(int32)(int16)status;
        return 1;
    }

    _Alignas(16) preferences_companion_record record = {0};
    bool ok = preferences_companion_lookup(reference, preference, &record, &status);
    const bool edit = operation >= preference_item_set;
    if (ok && !(int16)status) {
        const uint32 collection = CL(record.collection);
        const uint32 item[] = {collection, call->words[1], call->words[2], call->words[3], call->words[4]};
        if (edit && record.read_only && operation != preference_item_remove)
            status = (uint32)-54;
        else {
            switch (operation) {
            case preference_item_get:
                ok = cfp_private(reference, 0x2218, item, 5, &status);
                break;
            case preference_handle_get:
                ok = cfp_private(reference, 0x21e8, item, 4, &status);
                break;
            case preference_item_set:
                ok = (int32)call->words[3] > 0 ? cfp_private(reference, 0x2230, item, 5, &status)
                                               : cfp_private(reference, 0x21d0, item, 3, &status);
                break;
            case preference_handle_set:
                ok = cfp_private(reference, 0x2200, item, 4, &status);
                break;
            case preference_item_remove:
                ok = cfp_private(reference, 0x21d0, item, 3, &status);
                break;
            case preference_collection_get:
            case preference_collection_set: {
                const uint32 copy[] = {edit ? call->words[1] : collection, edit ? collection : call->words[1]};
                if (collection) {
                    uint32 result;
                    ok = cfp_private(reference, 0x21b8, copy, NELEM(copy), &result);
                    if (ok && !result)
                        status = (uint32)memFullErr;
                }
                break;
            }
            }
            if (edit && collection && ok && !(int16)status) {
                record.changes = CL(CL(record.changes) + 1);
                ok = preferences_companion_update(reference, preference, &record, NULL);
            }
        }
    }

    uint32 released;
    if (!preferences_companion_release(reference, preference, &released) || !ok)
        return 0;
    if (edit && !(int16)status)
        status = released;
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_preferences_NewPreferencesRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("NewPreferencesRef", 0x36c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_new(&reference, call, false);
}

static int carbon_preferences_NewSystemPreferencesRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("NewSystemPreferencesRef", 0x3cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_new(&reference, call, true);
}

static int carbon_preferences_AcquirePreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("AcquirePreferences", 0x8fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 status;
    if (!preferences_companion_acquire(&reference, call->words[0], &status))
        return 0;
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_preferences_ReleasePreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("ReleasePreferences", 0xaa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 status;
    if (!preferences_companion_release(&reference, call->words[0], &status))
        return 0;
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_preferences_DisposePreferencesRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("DisposePreferencesRef", 0x688, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 preference = call->words[0];
    _Alignas(16) preferences_companion_record record = {0};
    uint32 status;
    if (!preferences_companion_lookup(&reference, preference, &record, &status))
        return 0;
    if (!(int16)status) {
        record.references = CL(CL(record.references) - 1);
        if (!preferences_companion_update(&reference, preference, &record, &status))
            return 0;
        if (!(int16)status && !record.references) {
            do {
                if (!preferences_companion_release(&reference, preference, &status))
                    return 0;
            } while (!(int16)status);
            if ((int16)status == -0x10a6)
                status = noErr;
            if (!preferences_companion_update(&reference, preference, NULL, NULL))
                return 0;
        }
    }
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_preferences_GetPreferenceItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("GetPreferenceItem", 0xf10, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_item_get);
}

static int carbon_preferences_GetPreferenceItemHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("GetPreferenceItemHandle", 0x11dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_handle_get);
}

static int carbon_preferences_GetPrefsCollection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("GetPrefsCollection", 0x1484, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_collection_get);
}

static int carbon_preferences_SetPreferenceItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("SetPreferenceItem", 0xd58, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_item_set);
}

static int carbon_preferences_SetPreferenceItemHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("SetPreferenceItemHandle", 0x1050, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_handle_set);
}

static int carbon_preferences_SetPrefsCollection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("SetPrefsCollection", 0x15c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_collection_set);
}

static int carbon_preferences_RemovePreferenceItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("RemovePreferenceItem", 0x1314, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return preferences_companion_item(&reference, call, preference_item_remove);
}

static int carbon_preferences_RemovePreferences(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = preferences_companion_reference("RemovePreferences", 0x744, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 preference = call->words[0];
    uint32 previous, status;
    if (!cfp_private(&reference, 0x1f48, NULL, 0, &previous))
        return 0;
    do {
        if (!preferences_companion_release(&reference, preference, &status))
            return 0;
    } while (!(int16)status);
    if ((int16)status != -0x10a6) {
        call->words[0] = (uint32)(int32)(int16)status;
        return 1;
    }
    _Alignas(16) preferences_companion_record record = {0};
    if (!preferences_companion_lookup(&reference, preference, &record, &status))
        return 0;
    if ((int16)status) {
        call->words[0] = (uint32)(int32)(int16)status;
        return 1;
    }

    _Alignas(4) uint16 file = CW((uint16)-1);
    const uint32 open[] = {preference, US_TO_SYN68K(&file), 1, 0, 0};
    bool ok = cfp_private(&reference, 0x17e4, open, NELEM(open), &status);
    if (ok && !(int16)status) {
        const uint32 find[] = {0x636f6c6e, US_TO_SYN68K(&record) + 0x26};
        uint32 resource;
        ok = cfp_private(&reference, 0x2008, find, NELEM(find), &resource);
        if (ok && resource) {
            ok = cfp_private(&reference, 0x2248, &resource, 1, NULL) &&
                 cfp_private(&reference, 0x1fa8, NULL, 0, &status);
            if (ok && !(int16)status) {
                uint32 types;
                ok = cfp_private(&reference, 0x1e58, &resource, 1, NULL) &&
                     cfp_private(&reference, 0x2260, NULL, 0, &types);
                if (ok) {
                    const uint32 resource_file = (uint32)(int32)(int16)CW(file);
                    ok = cfp_private(&reference, 0x20e0, &resource_file, 1, NULL);
                    file = CW((uint16)-1);
                }
                if (ok) {
                    _Alignas(4) FSSpec spec;
                    const uint32 spec_address = US_TO_SYN68K(&spec);
                    ROMlib_carbon_ppc_frame spec_call = {.words = {preference, spec_address}};
                    ok = carbon_preferences_GetPrefsFileSpec(&spec_call);
                    if (ok && !(int16)spec_call.words[0]) {
                        const bool removed = (int16)types || cfp_private(&reference, 0x2278, &spec_address, 1, NULL);
                        const uint32 flush[] = {0, (uint32)(int32)(int16)CW(spec.vRefNum)};
                        ok = cfp_private(&reference, 0x2110, flush, NELEM(flush), NULL) && removed;
                    }
                }
            }
        }
        if (ok && !(int16)status)
            ok = preferences_companion_update(&reference, preference, NULL, &status);
    }
    const bool restored = preferences_companion_close_file(&reference, (int16)CW(file), previous);
    call->words[0] = (uint32)(int32)(int16)status;
    return restored && ok;
}

#endif
