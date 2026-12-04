/*+===================================================================
  File:      power_manager.h

  Summary:   Marshal Carbon Power Manager calls through live OS trap vectors.

  Classes:   None.

  Functions: Private frame adapters for the Carbon export registry.

  Origin:    Universal Interfaces 3.4.2 Power.h and the System 9 PowerMgrLib guest wrappers.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_POWER_MANAGER_H
#define ROMAW_CARBON_POWER_MANAGER_H

#include "rsys/ecf.h"

#include "carbonlib.h"
#include "rsys/osutil.h"
#include "rsys/serial.h"
#include <string.h>

static int power_dispatch(uint32_t selector, uint32_t info, uint32_t pointer, uint32_t* result)
{
    const ROMlib_carbon_ppc_frame arguments = {.words = {selector, pointer}};
    return ROMlib_carbon_call_register_vector(0x0678, info, 0xa09e, 1, &arguments, result);
}

#define CARBON_POWER(name, selector, info, argument)                                                 \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                          \
    {                                                                                               \
        uint32_t result;                                                                            \
        if (!power_dispatch((selector) | ((uint32_t)(argument) << 16), info, 0, &result))              \
            return 0;                                                                               \
        call->words[0] = ((info) & 0x30) == 0x10 ? (uint8_t)result : (((info) & 0x30) == 0x20 ? (uint32_t)(int32_t)(int16_t)result : result);                          \
        return 1;                                                                                   \
    }

CARBON_POWER(PMFeatures, 0x01, 0x71832, 0)
CARBON_POWER(GetSleepTimeout, 0x02, 0x71812, 0)
CARBON_POWER(SetSleepTimeout, 0x03, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(GetHardDiskTimeout, 0x04, 0x71812, 0)
CARBON_POWER(SetHardDiskTimeout, 0x05, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(HardDiskPowered, 0x06, 0x71812, 0)
CARBON_POWER(SpinDownHardDisk, 0x07, 0x71802, 0)
CARBON_POWER(IsSpindownDisabled, 0x08, 0x71812, 0)
CARBON_POWER(SetSpindownDisable, 0x09, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(AutoSleepControl, 0x0d, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(GetIntModemInfo, 0x0e, 0x71832, 0)
CARBON_POWER(SetIntModemState, 0x0f, 0x71802, (uint16_t)call->words[0])
CARBON_POWER(MaximumProcessorSpeed, 0x10, 0x71822, 0)
CARBON_POWER(CurrentProcessorSpeed, 0x11, 0x71822, 0)
CARBON_POWER(FullProcessorSpeed, 0x12, 0x71812, 0)
CARBON_POWER(SetProcessorSpeed, 0x13, 0x71812, (uint8_t)call->words[0])
CARBON_POWER(IsProcessorCyclingEnabled, 0x18, 0x71812, 0)
CARBON_POWER(EnableProcessorCycling, 0x19, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(BatteryCount, 0x1a, 0x71822, 0)
CARBON_POWER(DelaySystemIdle, 0x25, 0x71822, 0)
CARBON_POWER(GetBatteryVoltage, 0x1b, 0x71832, (uint16_t)call->words[0])
CARBON_POWER(GetDimmingTimeout, 0x1d, 0x71812, 0)
CARBON_POWER(SetDimmingTimeout, 0x1e, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(DimmingControl, 0x1f, 0x71802, (uint8_t)call->words[0])
CARBON_POWER(IsDimmingControlDisabled, 0x20, 0x71812, 0)
CARBON_POWER(IsAutoSlpControlDisabled, 0x21, 0x71812, 0)
CARBON_POWER(GetDimSuspendState, 0x2b, 0x71812, 0)
CARBON_POWER(SetDimSuspendState, 0x2c, 0x71802, (uint8_t)call->words[0])

CARBON_POWER(PMSelectorCount, 0x00, 0x71822, 0)
CARBON_POWER(GetSCSIDiskModeAddress, 0x14, 0x71822, 0)
CARBON_POWER(SetSCSIDiskModeAddress, 0x15, 0x71802, (uint16_t)call->words[0])

#undef CARBON_POWER

static int power_record_status(ROMlib_carbon_ppc_frame* call, uint32_t selector, unsigned extent, bool writable)
{
    const uint32_t address = call->words[0];
    uint32_t result = paramErr;
    if (address && ROMlib_carbon_try_guest_memory(address, extent, writable) &&
        !power_dispatch(selector, 0x2671822, address, &result))
        return 0;
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

#define CARBON_POWER_RECORD(name, selector, extent, writable)                    \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                      \
    {                                                                            \
        return power_record_status(call, selector, extent, writable);            \
    }

CARBON_POWER_RECORD(HardDiskQInstall, 0x0a, 16, true)
CARBON_POWER_RECORD(HardDiskQRemove, 0x0b, 16, true)
CARBON_POWER_RECORD(PMgrStateQInstall, 0x22, 20, true)
CARBON_POWER_RECORD(PMgrStateQRemove, 0x23, 20, true)
CARBON_POWER_RECORD(GetSoundMixerState, 0x29, 1, true)
CARBON_POWER_RECORD(SetSoundMixerState, 0x2a, 1, false)

#undef CARBON_POWER_RECORD

static int power_sleep_queue(ROMlib_carbon_ppc_frame* call, uint32_t trap_word)
{
    const uint32_t record = call->words[0];
    if (!record || !ROMlib_carbon_try_guest_memory(record, 12, true))
        return 1;
    const ROMlib_carbon_ppc_frame arguments = {.words = {record}};
    uint32_t ignored;
    return ROMlib_carbon_call_register_vector(0x0628, 0x79802, trap_word, 1, &arguments, &ignored);
}

static int carbon_SleepQInstall(ROMlib_carbon_ppc_frame* call)
{
    return power_sleep_queue(call, 0xa28a);
}

static int carbon_SleepQRemove(ROMlib_carbon_ppc_frame* call)
{
    return power_sleep_queue(call, 0xa48a);
}

static int carbon_ModemStatus(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    uint8_t* status = address ? ROMlib_carbon_try_guest_memory(address, 1, true) : NULL;
    if (!status) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    uint32_t modem;
    if (!power_dispatch(0x0e, 0x71832, 0, &modem))
        return 0;
    if (modem) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("InterfaceLib", "ModemStatus", &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        call->words[0] = (uint32_t)-4 /* unimpErr */;
        return 1;
    }
    *status = 1u << 1; /* Reserved bit, set even without a modem. */
    call->words[0] = noErr;
    return 1;
}

static int power_change_idle(uint32_t selector)
{
    const ROMlib_carbon_ppc_frame arguments = {.words = {selector}};
    uint32_t ignored;
    return ROMlib_carbon_call_register_vector(0x0614, 0x71802, 0xa485, 1, &arguments, &ignored);
}

static int carbon_DisableIdle(ROMlib_carbon_ppc_frame* call)
{
    (void)call;
    return power_change_idle(1);
}

static int carbon_EnableIdle(ROMlib_carbon_ppc_frame* call)
{
    (void)call;
    return power_change_idle(0);
}

static int carbon_GetCPUSpeed(ROMlib_carbon_ppc_frame* call)
{
    const ROMlib_carbon_ppc_frame arguments = {.words = {UINT32_MAX}};
    return ROMlib_carbon_call_register_vector(0x0614, 0x71832, 0xa485, 1, &arguments, call->words);
}

static int carbon_GetScaledBatteryInfo(ROMlib_carbon_ppc_frame* call)
{
    uint32_t* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *output, 1) : NULL;
    if (!output)
        return 1;
    uint32_t result;
    const uint32_t selector = (call->words[0] << 16) | 0x0c;
    if (!power_dispatch(selector, 0x2671832, call->words[1], &result))
        return 0;
    const uint32_t encoded = CL(result);
    memcpy(output, &encoded, sizeof encoded);
    return 1;
}

static int carbon_GetBatteryTimes(ROMlib_carbon_ppc_frame* call)
{
    uint32_t result;
    const uint32_t output = call->words[1];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4 * sizeof(uint32_t), 1))
        return 1;
    return power_dispatch((call->words[0] << 16) | 0x1c, 0x2671802, output, &result);
}

static int carbon_MinimumProcessorSpeed(ROMlib_carbon_ppc_frame* call)
{
    uint32_t result;
    if (!power_dispatch(0x36, 0x71822, 0, &result))
        return 0;
    call->words[0] = (int16_t)result;
    return 1;
}

static int power_timer_dispatch(ROMlib_carbon_ppc_frame* call, uint32_t selector, int setting, int returns_status)
{
    const uint32_t record = call->words[0];
    uint32_t result = paramErr;
    const uint32_t info = returns_status ? 0x2671822 : 0x2671802;
    if (record && ROMlib_carbon_try_guest_memory(record, 6, !setting) &&
        !power_dispatch(selector, info, record, &result))
        return 0;
    if (returns_status)
        call->words[0] = (int16_t)result;
    return 1;
}

static int carbon_GetWakeupTimer(ROMlib_carbon_ppc_frame* call)
{
    return power_timer_dispatch(call, 0x16, 0, 0);
}

static int carbon_SetWakeupTimer(ROMlib_carbon_ppc_frame* call)
{
    return power_timer_dispatch(call, 0x17, 1, 0);
}

static int carbon_GetWUTime(ROMlib_carbon_ppc_frame* call)
{
    void* time = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 4, true) : NULL;
    Byte* flag = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 1, true) : NULL;
    if (!time || !flag) {
        call->words[0] = paramErr;
        return 1;
    }

    _Alignas(16) Byte record[6] = {0};
    uint32_t result;
    if (!power_dispatch(0x16, 0x2671822, US_TO_SYN68K(record), &result))
        return 0;
    if ((int16_t)result == noErr) {
        memcpy(time, record, 4);
        *flag = record[4] != 0;
    }
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_SetWUTime(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t time = call->words[0];
    const uint32_t encoded = CL(time);
    _Alignas(16) Byte record[6] = {0};
    memcpy(record, &encoded, sizeof encoded);
    record[4] = time > (uint32_t)(ROMlib_get_local_clock() >> 16);

    uint32_t result;
    if (!power_dispatch(0x17, 0x2671822, US_TO_SYN68K(record), &result))
        return 0;
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_DisableWUTime(ROMlib_carbon_ppc_frame* call)
{
    _Alignas(16) Byte record[6] = {0};
    const uint32_t address = US_TO_SYN68K(record);
    uint32_t result;
    if (!power_dispatch(0x16, 0x2671822, address, &result))
        return 0;
    if ((int16_t)result == noErr && record[4]) {
        record[4] = 0;
        if (!power_dispatch(0x17, 0x2671822, address, &result))
            return 0;
    }
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_GetStartupTimer(ROMlib_carbon_ppc_frame* call)
{
    return power_timer_dispatch(call, 0x26, 0, 1);
}

static int carbon_SetStartupTimer(ROMlib_carbon_ppc_frame* call)
{
    return power_timer_dispatch(call, 0x27, 1, 1);
}

#define CARBON_SERIAL_POWER(name, port, powered)                         \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)              \
    {                                                                    \
        ROMlib_serial_set_power(port, powered);                           \
        call->words[0] = noErr;                                           \
        return 1;                                                        \
    }

CARBON_SERIAL_POWER(AOn, 0, TRUE)
CARBON_SERIAL_POWER(AOnIgnoreModem, 0, TRUE)
CARBON_SERIAL_POWER(AOff, 0, FALSE)
CARBON_SERIAL_POWER(BOn, 1, TRUE)
CARBON_SERIAL_POWER(BOff, 1, FALSE)

#undef CARBON_SERIAL_POWER

static int carbon_BatteryStatus(ROMlib_carbon_ppc_frame* call)
{
    Byte* state = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 1, 1) : NULL;
    Byte* charge = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 1, 1) : NULL;
    if (!state || !charge) {
        call->words[0] = paramErr;
        return 1;
    }
    Byte status, power;
    if (!ROMlib_win_portable_battery_status(&status, &power)) {
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_load_reference("InterfaceLib", "BatteryStatus", &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        call->words[0] = -4;
        return 1;
    }
    *state = status;
    *charge = power;
    call->words[0] = noErr;
    return 1;
}

static int carbon_IdleUpdate(ROMlib_carbon_ppc_frame* call)
{
    const ROMlib_carbon_ppc_frame arguments = {0};
    return ROMlib_carbon_call_register_vector(0x0614, 0x71832, 0xa285, 1, &arguments, &call->words[0]);
}

static int carbon_UpdateSystemActivity(ROMlib_carbon_ppc_frame* call)
{
    return power_dispatch(((uint32_t)(uint8_t)call->words[0] << 16) | 0x24, 0x71822, 0, &call->words[0]);
}

static int carbon_GetLastActivity(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0] || !ROMlib_carbon_try_guest_memory(call->words[0], 6, 1)) {
        call->words[0] = paramErr;
        return 1;
    }
    return power_dispatch(0x28, 0x2671822, call->words[0], &call->words[0]);
}


static int carbon_PMScaledBattery(ROMlib_carbon_ppc_frame* call)
{
    const ROMlib_carbon_ppc_frame arguments = {.words = {((uint32_t)(uint16_t)call->words[0] << 16) | 9}};
    return ROMlib_carbon_call_register_vector(0x067c, 0x71832, 0xa09f, 1, &arguments, &call->words[0]);
}

#endif
