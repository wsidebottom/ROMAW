/*+===================================================================
  File:      memory_companion.h

  Summary:   System 9 MemoryMgr entries for ROMAW-owned guest heaps.

  Classes:   None.

  Functions: Private MemoryMgr PowerPC frame handlers.

  Origin:    System 9 MemoryMgr transition vector and trap argument layouts,
             and ROMAW's native Memory Manager.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MEMORY_COMPANION_H
#define ROMAW_CARBON_MEMORY_COMPANION_H

static int memory_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                      ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MemoryMgr", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xc9a8 && reference->toc &&
        reference->toc_offset == 0xc0 && reference->toc_size == 0x2ec)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

#include "rsys/mman.h"

enum {
    memory_companion_clear = 0x200,
    memory_companion_system = 0x400,
};

static int memory_companion_complete(void)
{
    const int32_t error = (int16_t)CW(MemErr);
    EM_D0 = error;
    cpu_state.ccc = cpu_state.ccv = 0;
    cpu_state.ccnz = error != 0;
    cpu_state.ccn = error < 0;
    return 1;
}

static Handle memory_companion_handle(uint32 address)
{
    return address ? ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_Ptr), 0) : NULL;
}

static Ptr memory_companion_pointer(uint32 address)
{
    return address ? ROMlib_carbon_guest_memory(address, 1, 0) : NULL;
}

static int carbon_memory___NewEmptyHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__NewEmptyHandle", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Handle result = _NewEmptyHandle_flags((call->words[0] & memory_companion_system) != 0);
    call->words[0] = US_TO_SYN68K_CHECK0(result);
    return memory_companion_complete();
}

static int carbon_memory___NewHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__NewHandle", 0x40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Handle result = _NewHandle_flags((int32_t)call->words[1], (call->words[0] & memory_companion_system) != 0,
                                     (call->words[0] & memory_companion_clear) != 0);
    call->words[0] = US_TO_SYN68K_CHECK0(result);
    return memory_companion_complete();
}

static int carbon_memory___RecoverHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__RecoverHandle", 0x84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Handle result =
        _RecoverHandle_flags(memory_companion_pointer(call->words[1]), (call->words[0] & memory_companion_system) != 0);
    call->words[0] = US_TO_SYN68K_CHECK0(result);
    return 1;
}

static int carbon_memory___NewPtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__NewPtr", 0x138, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Ptr result = _NewPtr_flags((int32_t)call->words[1], (call->words[0] & memory_companion_system) != 0,
                               (call->words[0] & memory_companion_clear) != 0);
    call->words[0] = US_TO_SYN68K_CHECK0(result);
    return memory_companion_complete();
}

static int carbon_memory___FreeMem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__FreeMem", 0xac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = _FreeMem_flags((call->words[0] & memory_companion_system) != 0);
    return memory_companion_complete();
}

static int carbon_memory___StackSpace(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__StackSpace", 0xf4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 heap_end;
    if (call->stack < 0x28 || !cfp_get(0xbae, &heap_end) || !toolbox_utils_write_half(0x220, noErr))
        return 0;
    call->words[0] = ((call->stack - 0x28) & ~UINT32_C(15)) - heap_end;
    return memory_companion_complete();
}

static int carbon_memory___CompactMem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__CompactMem", 0x17c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = _CompactMem_flags((int32_t)call->words[1], (call->words[0] & memory_companion_system) != 0);
    return memory_companion_complete();
}

static int carbon_memory___MaxBlock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__MaxBlock", 0x1c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = _MaxBlock_flags((call->words[0] & memory_companion_system) != 0);
    return memory_companion_complete();
}

static int carbon_memory___GetZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__GetZone", 0x20c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    THz zone = GetZone();
    call->words[0] = US_TO_SYN68K_CHECK0(zone);
    return memory_companion_complete();
}

static int carbon_memory___HandleZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HandleZone", 0x250, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    THz zone = HandleZone(memory_companion_handle(call->words[1]));
    call->words[0] = US_TO_SYN68K_CHECK0(zone);
    return memory_companion_complete();
}

static int carbon_memory___PtrZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__PtrZone", 0x28c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    THz zone = PtrZone(memory_companion_pointer(call->words[1]));
    call->words[0] = US_TO_SYN68K_CHECK0(zone);
    return memory_companion_complete();
}

static int carbon_memory___HGetState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HGetState", 0x2c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = (int32_t)HGetState(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___GetHandleSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__GetHandleSize", 0x310, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = GetHandleSize(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___GetPtrSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__GetPtrSize", 0x358, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = GetPtrSize(memory_companion_pointer(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___MaxMem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__MaxMem", 0x3a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Size grow = 0;
    call->words[0] = _MaxMem_flags(&grow, (call->words[0] & memory_companion_system) != 0);
    EM_A0 = grow;
    return memory_companion_complete();
}

static int carbon_memory___DisposePtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__DisposePtr", 0x434, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    DisposPtr(memory_companion_pointer(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___MoreMasters(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__MoreMasters", 0x6b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    MoreMasters();
    return memory_companion_complete();
}

static int carbon_memory___PurgeMem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__PurgeMem", 0x754, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _PurgeMem_flags((int32_t)call->words[1], (call->words[0] & memory_companion_system) != 0);
    return memory_companion_complete();
}

static int carbon_memory___PurgeSpace(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__PurgeSpace", 0x78c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Size total = 0, contiguous = 0;
    _PurgeSpace_flags(&total, &contiguous, (call->words[0] & memory_companion_system) != 0);
    call->words[0] = total;
    EM_A0 = contiguous;
    return memory_companion_complete();
}

static int carbon_memory___ReallocHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__ReallocHandle", 0x7e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ReallocHandle(memory_companion_handle(call->words[1]), (int32_t)call->words[2]);
    return memory_companion_complete();
}

static int carbon_memory___ReserveMem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__ReserveMem", 0x824, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _ResrvMem_flags((int32_t)call->words[1], (call->words[0] & memory_companion_system) != 0);
    return memory_companion_complete();
}

static int carbon_memory___SetApplLimit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__SetApplLimit", 0x85c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 limit = call->words[1];
    Ptr pointer = limit ? (Ptr)SYN68K_TO_US(limit) : NULL;
    SetApplLimit(pointer);
    return memory_companion_complete();
}

static int carbon_memory___SetGrowZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__SetGrowZone", 0x894, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 target = call->words[1];
    SetGrowZone((ProcPtr)SYN68K_TO_US_CHECK0(target));
    return memory_companion_complete();
}

static int carbon_memory___SetHandleSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__SetHandleSize", 0x8cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    SetHandleSize(memory_companion_handle(call->words[1]), (int32_t)call->words[2]);
    return memory_companion_complete();
}

static int carbon_memory___SetPtrSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__SetPtrSize", 0x908, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    SetPtrSize(memory_companion_pointer(call->words[1]), (int32_t)call->words[2]);
    return memory_companion_complete();
}

static int carbon_memory___SetZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__SetZone", 0x944, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[1];
    if (!cfp_write(0x118, address) || !toolbox_utils_write_half(0x220, noErr))
        return 0;
    return memory_companion_complete();
}

static int carbon_memory___GetPageableSystemZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__GetPageableSystemZone", 0x1100, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, length, zone = 0;
    if (!cfp_get(0x2b6, &process))
        return 0;
    if (process) {
        if (!cfp_get(process + 2, &length))
            return 0;
        if ((int32_t)length >= 0x2de && !cfp_get(process + 0x2d2, &zone))
            return 0;
    }
    if ((!zone && !cfp_get(0x2a6, &zone)) || !toolbox_utils_write_half(0x220, noErr))
        return 0;
    call->words[0] = zone;
    return memory_companion_complete();
}

static int carbon_memory___DisposeHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__DisposeHandle", 0x3fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    DisposHandle(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___EmptyHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__EmptyHandle", 0x46c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    EmptyHandle(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HClrRBit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HClrRBit", 0x4a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HClrRBit(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HLock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HLock", 0x4dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HLock(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HNoPurge(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HNoPurge", 0x514, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HNoPurge(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HPurge(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HPurge", 0x54c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HPurge(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HSetRBit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HSetRBit", 0x584, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HSetRBit(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HUnlock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HUnlock", 0x5fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HUnlock(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___MoveHHi(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__MoveHHi", 0x6e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    MoveHHi(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___MoveHLow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__MoveHLow", 0x71c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ROMlib_MoveHLow(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HLockQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HLockQ", 0xf64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HLock(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HUnlockQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HUnlockQ", 0xf9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HUnlock(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HPurgeQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HPurgeQ", 0xfd4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HPurge(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HNoPurgeQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HNoPurgeQ", 0x100c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HNoPurge(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HGetStateQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HGetStateQ", 0x1044, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = (int32_t)HGetState(memory_companion_handle(call->words[1]));
    return memory_companion_complete();
}

static int carbon_memory___HSetState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HSetState", 0x5bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HSetState(memory_companion_handle(call->words[1]), (int8_t)call->words[2]);
    return memory_companion_complete();
}

static int carbon_memory___HSetStateQ(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__HSetStateQ", 0x108c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    HSetState(memory_companion_handle(call->words[1]), (int8_t)call->words[2]);
    return memory_companion_complete();
}

typedef struct {
    uint32 bytes;
    bool process_manager;
} memory_companion_system_reserve;

static int memory_companion_get_system_reserve(memory_companion_system_reserve* policy)
{
    uint32 expand, size;
    uint16 process_manager;
    if (!MR(SysZone) || !cfp_get(0x2b6, &expand) || !expand || !cfp_get(expand + 2, &size) || size < 0x1b2 ||
        !toolbox_utils_read_half(expand + 0x128, &process_manager) || !cfp_get(expand + 0x1ae, &policy->bytes))
        return 0;
    policy->process_manager = process_manager != 0;
    return 1;
}

static bool memory_companion_has_system_reserve(const memory_companion_system_reserve* policy)
{
    if (policy->process_manager)
        return ROMlib_system_high_free_bytes() >= policy->bytes;

    Size total, contiguous;
    _PurgeSpace_flags(&total, &contiguous, TRUE);
    return contiguous >= (int32)policy->bytes;
}

static int carbon_memory___EnoughSystemHeapSlop(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__EnoughSystemHeapSlop", 0xa98, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    memory_companion_system_reserve policy;
    if (!memory_companion_get_system_reserve(&policy))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = memory_companion_has_system_reserve(&policy);
    return 1;
}

static int carbon_memory___NewHandleSystemSafe(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__NewHandleSystemSafe", 0xa50, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    memory_companion_system_reserve policy;
    if (!memory_companion_get_system_reserve(&policy))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Handle handle = _NewHandle_flags((Size)call->words[1], TRUE, FALSE);
    if (handle && !memory_companion_has_system_reserve(&policy)) {
        DisposHandle(handle);
        MemErr = CWC(memFullErr);
        handle = NULL;
    }
    call->words[0] = US_TO_SYN68K_CHECK0(handle);
    return memory_companion_complete();
}

static int carbon_memory___NewPtrSystemSafe(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__NewPtrSystemSafe", 0xabc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    memory_companion_system_reserve policy;
    if (!memory_companion_get_system_reserve(&policy))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr pointer = _NewPtr_flags((Size)call->words[1], TRUE, FALSE);
    if (pointer && !memory_companion_has_system_reserve(&policy)) {
        DisposPtr(pointer);
        MemErr = CWC(memFullErr);
        pointer = NULL;
    }
    call->words[0] = US_TO_SYN68K_CHECK0(pointer);
    return memory_companion_complete();
}

static int carbon_memory___GetSystemHiFreeBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = memory_companion_reference("__GetSystemHiFreeBytes", 0xd50, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!MR(SysZone))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = ROMlib_system_high_free_bytes();
    MemErr = CWC(noErr);
    return memory_companion_complete();
}

#endif
