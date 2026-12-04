/*+===================================================================
  File:      sound_plugins.h

  Summary:   Native Sound Hardware and Sound I/O plug-in dispatch.

  Origin:    Mac OS 9 SndHWPluginMgrLib and SndIOLib.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SOUND_PLUGINS_H
#define ROMAW_CARBON_SOUND_PLUGINS_H

enum {
    sound_plugin_size_SndHWPluginMgrLib = 0x3078,
    sound_plugin_toc_SndHWPluginMgrLib = 0x4c,
    sound_plugin_size_SndIOLib = 0x15ac,
    sound_plugin_toc_SndIOLib = 0x34,
    sound_plugin_void = INT32_MIN,
};

/* The native frame supplies the original registers. The plug-in is a
   guest record holding PPC transition vectors at the original slot offsets. */
static int sound_plugin_dispatch(ROMlib_carbon_ppc_frame* call, uint32_t slot, unsigned shift, unsigned byte,
                                 int32_t missing, bool signed_result)
{
    const uint32_t plugin = call->words[0];
    uint32_t vector = 0;
    if (plugin && !cfp_get(plugin + slot, &vector))
        return 0;
    if (!vector) {
        if (missing != sound_plugin_void)
            call->words[0] = (uint32_t)missing;
        return 1;
    }

    ROMlib_carbon_ppc_frame callback = *call;
    if (byte)
        callback.words[byte] = (uint8_t)callback.words[byte];
    if (shift) {
        for (unsigned i = 0; i < shift; ++i)
            callback.words[i] = callback.words[i + 1];
    }
    else {
        /* This form passes the original first argument and puts the
           callback descriptor in r9. */
        callback.words[6] = vector;
    }
    if (!ROMlib_carbon_invoke_transition_vector(vector, &callback))
        return 0;
    if (signed_result)
        callback.words[0] = (uint32_t)(int32_t)(int16_t)callback.words[0];
    *call = callback;
    return 1;
}

#define CARBON_SOUND_PLUGIN(library, name, offset, slot, shift, byte, missing, result_type)              \
    static int carbon_sound_plugin_##name(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                                    \
        ROMlib_carbon_reference reference;                                                               \
        if (ROMlib_carbon_probe_reference(#library, #name, &reference) &&                                 \
            (reference.code_offset != offset || reference.code_size != sound_plugin_size_##library ||    \
             reference.toc_offset != sound_plugin_toc_##library))                                         \
            return ROMlib_carbon_invoke_frame(reference.function, call);                                 \
        return sound_plugin_dispatch(call, slot, shift, byte, missing, sizeof(result_type) == 2);        \
    }
#include "sound_plugin_entries.h"
#undef CARBON_SOUND_PLUGIN

#endif
