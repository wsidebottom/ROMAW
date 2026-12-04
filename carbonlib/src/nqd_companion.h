/*+===================================================================
  File:      nqd_companion.h

  Summary:   Native System 9 NQD operations.

  Classes:   None.

  Functions: Private NQD PowerPC frame handlers.

  Origin:    System 9 NQD fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_NQD_COMPANION_H
#define ROMAW_CARBON_NQD_COMPANION_H

static int nqd_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                   ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("NQD", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3e510 && reference->toc &&
        reference->toc_offset == 0x87c && reference->toc_size == 0x21b0)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int nqd_companion_device_global(ROMlib_carbon_ppc_frame* call, uint32 address)
{
    QDErr_H = CWC(noErr);
    return cfp_get(address, &call->words[0]);
}

static int nqd_companion_change_point(ROMlib_carbon_ppc_frame* call, void (*change)(Point, Point*))
{
    const uint32 address = call->words[1];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Point* point = ROMlib_carbon_guest_memory(address, sizeof *point, 1);
    if (!point)
        return 0;
    change(font_manager_companion_point(call->words[0]), point);
    return 1;
}

static int carbon_nqd_NQDGetDeviceList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetDeviceList", 0xe2f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_device_global(call, 0x8a8);
}

static int carbon_nqd_NQDGetGDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetGDevice", 0xe300, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_device_global(call, 0xcc8);
}

static int carbon_nqd_NQDGetMainDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetMainDevice", 0xe310, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_device_global(call, 0x8a4);
}

static int carbon_nqd_NQDGetNextDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetNextDevice", 0xe3d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 device = 0;
    if (call->words[0] && !cfp_get(call->words[0], &device))
        return 0;
    QDErr_H = CW(call->words[0] ? noErr : paramErr);
    if (device)
        return cfp_get(device + 0x1e, &call->words[0]);
    call->words[0] = 0;
    return 1;
}

static int carbon_nqd_NQDTestDeviceAttribute(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDTestDeviceAttribute", 0xed2c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 device = 0;
    if (call->words[0] && !cfp_get(call->words[0], &device))
        return 0;
    QDErr_H = CW(device ? noErr : paramErr);
    call->words[0] = 0;
    if (!device)
        return 1;
    uint16 flags;
    if (!toolbox_utils_read_half(device + 0x14, &flags))
        return 0;
    const unsigned shift = call->words[1] & 63;
    const uint32 mask = shift < 32 ? UINT32_C(1) << shift : 0;
    call->words[0] = ((uint32)(int32)(int16_t)flags & mask) != 0;
    return 1;
}

static int carbon_nqd_NQDAddPt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDAddPt", 0xed80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_change_point(call, C_AddPt);
}

static int carbon_nqd_NQDSubPt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSubPt", 0x1192c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_change_point(call, C_SubPt);
}

static int carbon_nqd_NQDSetPt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPt", 0x117d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Point* point = ROMlib_carbon_guest_memory(address, sizeof *point, 1);
    if (!point)
        return 0;
    C_SetPt(point, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDEqualPt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEqualPt", 0xee4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    call->words[0] = call->words[0] == call->words[1];
    return 1;
}

static int carbon_nqd_NQDEmptyRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEmptyRect", 0x18af0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address) {
        call->words[0] = true;
        return 1;
    }
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 0);
    if (!rectangle)
        return 0;
    call->words[0] = C_EmptyRect(rectangle);
    return 1;
}

static int carbon_nqd_NQDEqualRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEqualRect", 0x18b48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 left = call->words[0], right = call->words[1];
    QDErr_H = CW(left && right ? noErr : paramErr);
    if (!left || !right) {
        call->words[0] = false;
        return 1;
    }
    const Rect* first = ROMlib_carbon_guest_memory(left, sizeof *first, 0);
    const Rect* second = ROMlib_carbon_guest_memory(right, sizeof *second, 0);
    if (!first || !second)
        return 0;
    call->words[0] = C_EqualRect(first, second);
    return 1;
}

static int carbon_nqd_NQDInsetRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInsetRect", 0x18ba8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 1);
    if (!rectangle)
        return 0;
    const INTEGER dh = (INTEGER)call->words[1], dv = (INTEGER)call->words[2];
    rectangle->top = CW(CW(rectangle->top) + dv);
    rectangle->bottom = CW(CW(rectangle->bottom) - dv);
    rectangle->left = CW(CW(rectangle->left) + dh);
    rectangle->right = CW(CW(rectangle->right) - dh);
    return 1;
}

static int carbon_nqd_NQDOffsetRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOffsetRect", 0x18c64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 1);
    if (!rectangle)
        return 0;
    C_OffsetRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDPt2Rect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPt2Rect", 0x18cbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[2];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 1);
    if (!rectangle)
        return 0;
    C_Pt2Rect(font_manager_companion_point(call->words[0]), font_manager_companion_point(call->words[1]), rectangle);
    return 1;
}

static int carbon_nqd_NQDPtInRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPtInRect", 0x18d24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[1];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 0);
    if (!rectangle)
        return 0;
    call->words[0] = C_PtInRect(font_manager_companion_point(call->words[0]), rectangle);
    return 1;
}

static int carbon_nqd_NQDSectRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSectRect", 0x18ec4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 left = call->words[0], right = call->words[1], address = call->words[2];
    QDErr_H = CW(left && right ? noErr : paramErr);
    call->words[0] = false;
    if (!left || !right)
        return 1;
    const Rect* first = ROMlib_carbon_guest_memory(left, sizeof *first, 0);
    const Rect* second = ROMlib_carbon_guest_memory(right, sizeof *second, 0);
    Rect result;
    Rect* rectangle = address ? ROMlib_carbon_guest_memory(address, sizeof *rectangle, 1) : &result;
    if (!first || !second || !rectangle)
        return 0;
    call->words[0] = C_SectRect(first, second, rectangle);
    return 1;
}

static int carbon_nqd_NQDSetRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetRect", 0x18f48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    Rect* rectangle = ROMlib_carbon_guest_memory(address, sizeof *rectangle, 1);
    if (!rectangle)
        return 0;
    C_SetRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2], (INTEGER)call->words[3],
              (INTEGER)call->words[4]);
    return 1;
}

static int carbon_nqd_NQDUnionRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDUnionRect", 0x18f78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Rect* first = ROMlib_carbon_guest_memory(call->words[0], sizeof *first, 0);
    const Rect* second = ROMlib_carbon_guest_memory(call->words[1], sizeof *second, 0);
    Rect* rectangle = ROMlib_carbon_guest_memory(call->words[2], sizeof *rectangle, 1);
    if (!first || !second || !rectangle)
        return 0;
    const Rect result = {.top = CW(MIN(CW(first->top), CW(second->top))),
                         .left = CW(MIN(CW(first->left), CW(second->left))),
                         .bottom = CW(MAX(CW(first->bottom), CW(second->bottom))),
                         .right = CW(MAX(CW(first->right), CW(second->right)))};
    *rectangle = result;
    QDErr_H = CWC(noErr);
    return 1;
}

#endif
