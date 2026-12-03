/*+===================================================================
  File:      sound_input.h

  Summary:   Declares native Carbon Sound Input operations.

  Classes:   None.

  Functions: Declares ROMlib_carbon_sound_input.

  Origin:    Universal Interfaces 3.4.2 Sound.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SOUND_INPUT_H
#define ROMAW_CARBON_SOUND_INPUT_H
#include "carbonlib.h"

enum sound_input_operation {
    input_index,
    input_open,
    input_close,
    input_get,
    input_set,
    input_record,
    input_stop,
    input_pause,
    input_resume,
    input_status,
    input_to_bytes,
    input_to_ms,
    input_version,
    input_sign_in,
    input_sign_out
};

int ROMlib_carbon_sound_driver_is_open(int16_t ref);
int ROMlib_carbon_sound_driver_format(int16_t ref, uint32_t* rate, uint32_t* channels, uint32_t* bits);
int ROMlib_carbon_sound_driver_submit(int16_t ref, uint32_t spb, uint32_t buffer, uint32_t length,
                                      int asynchronous, uint32_t* request);
int ROMlib_carbon_sound_driver_progress(uint32_t request, uint32_t* actual, int release);
int ROMlib_carbon_sound_driver_action(int16_t ref, int stop, int paused);
int ROMlib_carbon_sound_owns_driver_request(uint32_t request);
int ROMlib_carbon_sound_driver_info(int16_t ref, uint32_t selector, uint32_t address, unsigned size, int setting);

int ROMlib_carbon_sound_input(ROMlib_carbon_ppc_frame* call, enum sound_input_operation operation);

#endif
