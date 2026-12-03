/*+===================================================================
  File:      osa_storage.h

  Summary:   Implements AppleScriptLib storage types on classic Mac handles.

  Classes:   None.

  Functions: OSA storage trailer inspection, update, and removal.

  Origin:    AppleScriptLib in the Macintosh On RISC SDK and OSAComp.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_OSA_STORAGE_H
#define ROMAW_CARBON_OSA_STORAGE_H

enum osa_storage_operation { osa_storage_get, osa_storage_add, osa_storage_remove };
enum { osa_storage_trailer_size = 12, osa_storage_missing = -1752 };

static int carbon_osa_storage(ROMlib_carbon_ppc_frame* call, enum osa_storage_operation operation)
{
    Handle storage = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *storage, 0) : NULL;
    if (!storage) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    const Size size = GetHandleSize(storage);
    OSErr status = MemError();
    if (status) {
        call->words[0] = (uint32_t)(int32_t)status;
        return 1;
    }

    uint32_t footer[3];
    Byte* tagged = NULL;
    const uint32_t marker = UINT32_C(0xfadedead);
    if (size >= osa_storage_trailer_size && !(size & 1) && STARH(storage)) {
        Byte* candidate = (Byte*)STARH(storage) + size - osa_storage_trailer_size;
        memcpy(footer, candidate, sizeof footer);
        if (CL(footer[2]) == marker && (CL(footer[1]) >> 16) == 1)
            tagged = candidate;
    }
    switch (operation) {
    case osa_storage_get:
        if (!tagged)
            status = osa_storage_missing;
        else {
            void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof footer[0], 1) : NULL;
            if (output)
                memcpy(output, footer, sizeof footer[0]);
            else
                status = paramErr;
        }
        break;
    case osa_storage_add:
        footer[0] = CL(call->words[1]);
        if (tagged)
            memcpy(tagged, footer, sizeof footer[0]);
        else {
            const Size span = osa_storage_trailer_size + (size & 1);
            if (size > INT32_MAX - span) {
                status = memFullErr;
                break;
            }
            SetHandleSize(storage, size + span);
            status = MemError();
            if (!status) {
                Byte* data = (Byte*)STARH(storage);
                footer[1] = CL(UINT32_C(0x10000) | (uint32_t)span);
                footer[2] = CL(marker);
                if (span != osa_storage_trailer_size)
                    data[size] = 0;
                memcpy(data + size + span - sizeof footer, footer, sizeof footer);
            }
        }
        break;
    case osa_storage_remove:
        if (tagged) {
            const uint16_t span = (uint16_t)CL(footer[1]);
            if ((span != osa_storage_trailer_size && span != osa_storage_trailer_size + 1) || span > size)
                status = osa_storage_missing;
            else {
                SetHandleSize(storage, size - span);
                status = MemError();
            }
        }
        break;
    }
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_OSAGetStorageType(ROMlib_carbon_ppc_frame* call)
{
    return carbon_osa_storage(call, osa_storage_get);
}

static int carbon_OSAAddStorageType(ROMlib_carbon_ppc_frame* call)
{
    return carbon_osa_storage(call, osa_storage_add);
}

static int carbon_OSARemoveStorageType(ROMlib_carbon_ppc_frame* call)
{
    return carbon_osa_storage(call, osa_storage_remove);
}

#endif
