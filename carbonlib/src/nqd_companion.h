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
    if (!ROMlib_carbon_load_reference("NQD", name, reference)) {
        *reference = (ROMlib_carbon_reference){.code_offset = offset};
        return 1;
    }
    if (reference->code_offset == offset && reference->code_size == 0x3e510 && reference->toc &&
        reference->toc_offset == 0x87c && reference->toc_size == 0x21b0)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int nqd_companion_saved(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    if (reference->function)
        return ROMlib_carbon_invoke_frame(reference->function, call);

    /* Some System files expose the Toolbox vectors without the named NQD routine.
       Preserve those vectors for operations that need the saved implementation. */
    switch (reference->code_offset) {
#define NQD_TOOLBOX(name, trap, info, result_type, offset)
#define NQD_OFFSCREEN(name, info, selector, result_type, offset)
#define NQD_NATIVE(name, handler, offset)
#define NQD_COMPANION_TOOLBOX(name, trap, info, result_type, offset) \
    case offset:                                                     \
        return carbon_##name(call);
#define NQD_COMPANION_OFFSCREEN(name, info, selector, result_type, offset) \
    case offset:                                                           \
        return carbon_##name(call);
#define NQD_COMPANION_NATIVE(name, handler, offset) \
    case offset:                                    \
        return handler(call);
#include "nqd_entries.h"
#undef NQD_COMPANION_NATIVE
#undef NQD_COMPANION_OFFSCREEN
#undef NQD_COMPANION_TOOLBOX
#undef NQD_NATIVE
#undef NQD_OFFSCREEN
#undef NQD_TOOLBOX
    default:
        return 0;
    }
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

static uint32 nqd_companion_device_mask(uint32 attribute)
{
    const unsigned shift = attribute & 63;
    return shift < 32 ? UINT32_C(1) << shift : 0;
}

static int nqd_companion_read_color(ROMlib_carbon_ppc_frame* call, void (*read_color)(RGBColor*))
{
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address || !thePort)
        return 1;
    RGBColor* color = ROMlib_carbon_guest_memory(address, sizeof *color, 1);
    if (!color)
        return 0;
    read_color(color);
    return 1;
}

static int nqd_companion_port_point(ROMlib_carbon_ppc_frame* call, void (*operation)(Point*))
{
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address || !thePort)
        return 1;
    Point* point = ROMlib_carbon_guest_memory(address, sizeof *point, 1);
    if (!point)
        return 0;
    operation(point);
    return 1;
}

static int nqd_companion_qd_globals(const ROMlib_carbon_reference* reference, uint32* globals)
{
    if (reference->function)
        return cfp_private(reference, 0x3d56c, NULL, 0, globals);
    uint32 port_slot;
    if (!cfp_get(a5, &port_slot))
        return 0;
    if (!port_slot) {
        *globals = 0;
        return 1;
    }
    if (port_slot < grafSize - sizeof(HIDDEN_GrafPtr))
        return 0;
    *globals = port_slot - (grafSize - sizeof(HIDDEN_GrafPtr));
    return 1;
}

static int nqd_companion_move_pen(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                  bool relative)
{
    uint32 globals;
    QDErr_H = CWC(noErr);
    if (!nqd_companion_qd_globals(reference, &globals))
        return 0;
    if (!globals || (relative && !toolbox_utils_write_half(globals + 0x14, 0x8000)))
        return globals ? 0 : 1;
    if (!thePort)
        return 1;
    if (!relative && !toolbox_utils_write_half(globals + 0x14, 0x8000))
        return 0;
    Point* location = &PORT_PEN_LOC(thePort);
    const INTEGER horizontal = (INTEGER)call->words[0], vertical = (INTEGER)call->words[1];
    if (relative) {
        location->h = CW(CW(location->h) + horizontal);
        location->v = CW(CW(location->v) + vertical);
    }
    else
        C_SetPt(location, horizontal, vertical);
    if (CGrafPort_p(thePort))
        CPORT_PENLOC_HFRAC_X(theCPort) = CWC(0x8000);
    return 1;
}

static int carbon_nqd_NQDColorBit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDColorBit", 0x4dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    if (thePort)
        C_ColorBit((INTEGER)call->words[0]);
    return 1;
}

static int carbon_nqd_NQDGetCTSeed(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetCTSeed", 0x634, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 seed;
    QDErr_H = CWC(noErr);
    if (!cfp_get(0xd20, &seed))
        return 0;
    ++seed;
    if ((int32)seed >= 0 && seed < 0x3ff)
        seed = 0x3ff;
    call->words[0] = seed;
    return cfp_write(0xd20, seed);
}

static int carbon_nqd_NQDGetBackColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetBackColor", 0x5a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_read_color(call, C_GetBackColor);
}

static int carbon_nqd_NQDGetForeColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetForeColor", 0x660, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_read_color(call, C_GetForeColor);
}

static int carbon_nqd_NQDSetGDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetGDevice", 0xeca8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CW(call->words[0] ? noErr : paramErr);
    return !call->words[0] || cfp_write(0xcc8, call->words[0]);
}

static int carbon_nqd_NQDSetDeviceAttribute(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetDeviceAttribute", 0xeccc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 device = 0;
    if (call->words[0] && !cfp_get(call->words[0], &device))
        return 0;
    QDErr_H = CW(device ? noErr : paramErr);
    if (!device)
        return 1;
    uint16 flags;
    if (!toolbox_utils_read_half(device + 0x14, &flags))
        return 0;
    const uint16 mask = (uint16)nqd_companion_device_mask(call->words[1]);
    flags = (Byte)call->words[2] ? flags | mask : flags & (uint16)~mask;
    return toolbox_utils_write_half(device + 0x14, flags);
}

static int carbon_nqd_NQDGetPen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetPen", 0xf178, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_port_point(call, C_GetPen);
}

static int carbon_nqd_NQDGlobalToLocal(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGlobalToLocal", 0xf2b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_port_point(call, C_GlobalToLocal);
}

static int carbon_nqd_NQDLocalToGlobal(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDLocalToGlobal", 0xf620, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_port_point(call, C_LocalToGlobal);
}

static int carbon_nqd_NQDHidePen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDHidePen", 0xf34c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_HidePen();
    return 1;
}

static int carbon_nqd_NQDShowPen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDShowPen", 0x11800, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_ShowPen();
    return 1;
}

static int carbon_nqd_NQDPenMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPenMode", 0x10ffc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_PenMode((INTEGER)call->words[0]);
    return 1;
}

static int carbon_nqd_NQDPenSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPenSize", 0x110ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_PenSize((INTEGER)call->words[0], (INTEGER)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDPenNormal(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPenNormal", 0x11044, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (thePort && CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PenNormal();
    return 1;
}

static int carbon_nqd_NQDQDError(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDQDError", 0x11244, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = (int32)CW(QDErr_H);
    return 1;
}

static int carbon_nqd_NQDRandom(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRandom", 0x1124c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, seed;
    QDErr_H = CWC(noErr);
    if (!nqd_companion_qd_globals(&reference, &globals))
        return 0;
    if (!globals) {
        call->words[0] = 0;
        return 1;
    }
    if (!cfp_get(globals + 0x4c, &seed))
        return 0;
    const uint32 low = (seed & 0xffff) * 16807;
    const uint32 high = (seed >> 16) * 16807 + (low >> 16);
    seed = ((high & 0x7fff) << 16) + (high >> 15) + (low & 0xffff);
    if (seed >= 0x7fffffff)
        seed -= 0x7fffffff;
    if (!cfp_write(globals + 0x4c, seed))
        return 0;
    const INTEGER result = (INTEGER)seed;
    call->words[0] = result == INT16_MIN ? 0 : (int32)result;
    return 1;
}

static int carbon_nqd_NQDGetPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetPort", 0x178b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    QDErr_H = CW(output ? noErr : paramErr);
    if (!output)
        return 1;
    uint32 globals, current_port;
    return nqd_companion_qd_globals(&reference, &globals) && globals && cfp_get(globals + 0xca, &current_port) &&
           cfp_write(output, current_port);
}

static int carbon_nqd_NQDSetPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPort", 0x188c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    QDErr_H = CW(port ? noErr : paramErr);
    if (!port)
        return 1;
    uint32 globals;
    return nqd_companion_qd_globals(&reference, &globals) && globals &&
           toolbox_utils_write_half(globals + 0x14, 0x8000) && cfp_write(globals + 0xca, port);
}

static int carbon_nqd_NQDMoveTo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMoveTo", 0x1e0ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_move_pen(call, &reference, false);
}

static int carbon_nqd_NQDMove(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMove", 0x1e168, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_move_pen(call, &reference, true);
}

static int carbon_nqd_NQDGetPenState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetPenState", 0x31690, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address || !thePort)
        return 1;
    PenState* state = ROMlib_carbon_guest_memory(address, sizeof *state, 1);
    if (!state)
        return 0;
    if (!CGrafPort_p(thePort)) {
        C_GetPenState(state);
        return 1;
    }

    const uint32 port = US_TO_SYN68K(thePort);
    uint32 pattern;
    if (!cfp_get(port + 0x3a, &pattern))
        return 0;
    uint32 record = 0;
    uint16 type = 0;
    if (pattern && (!cfp_get(pattern, &record) || !toolbox_utils_read_half(record, &type)))
        return 0;
    if (!cfp_move(address, port + 0x30, 10))
        return 0;
    if (pattern && !type) {
        uint32 data_handle, data;
        if (!cfp_get(record + 6, &data_handle) || !cfp_get(data_handle, &data))
            return 0;
        return !data || cfp_move(address + 10, data, sizeof(Pattern));
    }
    const uint16 mode = (uint16)CW(state->pnMode) | 0x8000;
    return toolbox_utils_write_half(address + 8, mode) && cfp_write(address + 10, pattern) &&
           cfp_write(address + 14, 0);
}

static int carbon_nqd_NQDSetPenState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPenState", 0x11714, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address || !thePort)
        return 1;
    if (CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    const PenState* state = ROMlib_carbon_guest_memory(address, sizeof *state, 0);
    if (!state)
        return 0;
    if (CW(state->pnMode) & 0x8000)
        return nqd_companion_saved(&reference, call);
    C_SetPenState((PenState*)state);
    return 1;
}

enum { nqd_companion_region_error = -705 };

typedef struct {
    RgnHandle handle;
    uint32 data;
    uint16 size;
} nqd_region_view;

static int nqd_companion_region(uint32 address, nqd_region_view* view)
{
    *view = (nqd_region_view){0};
    if (!address)
        return 1;
    if (!cfp_get(address, &view->data))
        return 0;
    if (!view->data)
        return 1;
    if (!toolbox_utils_read_half(view->data, &view->size) || view->size < sizeof(Region) || (view->size & 0x8001) ||
        !ROMlib_carbon_guest_memory(view->data, view->size, 0))
        return 0;
    view->handle = ROMlib_carbon_guest_memory(address, sizeof *view->handle, 1);
    return view->handle != NULL;
}

static int nqd_companion_resize_region(uint32 address, nqd_region_view* view, uint16 size)
{
    if (view->size == size)
        return 1;
    SetHandleSize((Handle)view->handle, size);
    const OSErr status = MemErr;
    if (!cfp_get(address, &view->data) || !view->data)
        return 0;
    if (status) {
        const Region empty = {.rgnSize = CWC(sizeof(Region))};
        Region* output = ROMlib_carbon_guest_memory(view->data, sizeof *output, 1);
        if (!output)
            return 0;
        *output = empty;
        view->size = 0;
    }
    else
        view->size = size;
    QDErr_H = status;
    return 1;
}

static int nqd_companion_set_rect_region(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                         Rect bounds, bool clear_result_error)
{
    const uint32 address = call->words[0];
    nqd_region_view region;
    if (!nqd_companion_region(address, &region))
        return nqd_companion_saved(reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    if (!region.handle)
        return 1;

    if (!nqd_companion_resize_region(address, &region, sizeof(Region)))
        return 0;
    if (region.size) {
        Region* output = ROMlib_carbon_guest_memory(region.data, sizeof *output, 1);
        if (!output)
            return 0;
        *output = (Region){.rgnSize = CWC(sizeof(Region)), .rgnBBox = C_EmptyRect(&bounds) ? (Rect){0} : bounds};
    }
    if (clear_result_error)
        QDErr_H = CWC(noErr);
    return 1;
}

static int nqd_companion_region_operation(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                          void (*operation)(RgnHandle, RgnHandle, RgnHandle))
{
    nqd_region_view first, second, destination;
    if (!nqd_companion_region(call->words[0], &first) || !nqd_companion_region(call->words[1], &second) ||
        !nqd_companion_region(call->words[2], &destination))
        return nqd_companion_saved(reference, call);
    if (!first.handle || !second.handle || !destination.handle) {
        QDErr_H = CWC(nqd_companion_region_error);
        return 1;
    }
    QDErr_H = CWC(noErr);
    operation(first.handle, second.handle, destination.handle);
    return 1;
}

static int carbon_nqd_NQDNewRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDNewRgn", 0x19b54, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    RgnHandle handle = C_NewRgn();
    QDErr_H = MemErr;
    call->words[0] = handle ? US_TO_SYN68K(handle) : 0;
    return 1;
}

static int carbon_nqd_NQDDisposeRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDisposeRgn", 0x19540, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    if (!handle) {
        QDErr_H = CWC(nqd_companion_region_error);
        return 1;
    }
    RgnHandle region = ROMlib_carbon_guest_memory(handle, sizeof *region, 1);
    if (!region)
        return 0;
    C_DisposeRgn(region);
    QDErr_H = MemErr;
    return 1;
}

static int carbon_nqd_NQDCopyRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDCopyRgn", 0x1944c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source_handle = call->words[0], target_handle = call->words[1];
    nqd_region_view source, target;
    if (!nqd_companion_region(source_handle, &source) || !nqd_companion_region(target_handle, &target))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(source.handle && target.handle ? noErr : nqd_companion_region_error);
    if (!source.handle || !target.handle || source_handle == target_handle)
        return 1;
    if (!nqd_companion_resize_region(target_handle, &target, source.size) ||
        !nqd_companion_region(source_handle, &source))
        return 0;
    if (target.size != source.size)
        return 1;
    return cfp_move(target.data, source.data, source.size);
}

static int carbon_nqd_NQDEmptyRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEmptyRgn", 0x1957c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[0], &region))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    call->words[0] = !region.handle || C_EmptyRgn(region.handle);
    return 1;
}

static int carbon_nqd_NQDEqualRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEqualRgn", 0x195e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view first, second;
    if (!nqd_companion_region(call->words[0], &first) || !nqd_companion_region(call->words[1], &second))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(first.handle && second.handle ? noErr : nqd_companion_region_error);
    call->words[0] = false;
    if (!first.handle || !second.handle)
        return 1;
    if (first.handle == second.handle || (C_EmptyRgn(first.handle) && C_EmptyRgn(second.handle))) {
        call->words[0] = true;
        return 1;
    }
    if (first.size == second.size) {
        const void* left = ROMlib_carbon_guest_memory(first.data, first.size, 0);
        const void* right = ROMlib_carbon_guest_memory(second.data, second.size, 0);
        if (!left || !right)
            return 0;
        call->words[0] = !memcmp(left, right, first.size);
    }
    return 1;
}

static int carbon_nqd_NQDSetRectRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetRectRgn", 0x1a02c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Rect bounds = {.top = CW((INTEGER)call->words[2]),
                         .left = CW((INTEGER)call->words[1]),
                         .bottom = CW((INTEGER)call->words[4]),
                         .right = CW((INTEGER)call->words[3])};
    return nqd_companion_set_rect_region(call, &reference, bounds, false);
}

static int carbon_nqd_NQDSetEmptyRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetEmptyRgn", 0x19fc4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_set_rect_region(call, &reference, (Rect){0}, true);
}

static int carbon_nqd_NQDRectRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRectRgn", 0x19f14, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[0], &region))
        return nqd_companion_saved(&reference, call);
    if (!region.handle || !call->words[1]) {
        QDErr_H = CWC(region.handle ? paramErr : nqd_companion_region_error);
        return 1;
    }
    const Rect* bounds = ROMlib_carbon_guest_memory(call->words[1], sizeof *bounds, 0);
    return bounds && nqd_companion_set_rect_region(call, &reference, *bounds, true);
}

static int carbon_nqd_NQDOffsetRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOffsetRgn", 0x19bac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[0], &region))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    if (region.handle)
        C_OffsetRgn(region.handle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDInsetRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInsetRgn", 0x196ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[0], &region) || (region.handle && region.size != sizeof(Region)))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    if (region.handle)
        C_InsetRgn(region.handle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDDiffRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDiffRgn", 0x1950c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_region_operation(call, &reference, C_DiffRgn);
}

static int carbon_nqd_NQDUnionRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDUnionRgn", 0x1a108, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_region_operation(call, &reference, C_UnionRgn);
}

static int carbon_nqd_NQDXorRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDXorRgn", 0x1a13c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_region_operation(call, &reference, C_XorRgn);
}

static int carbon_nqd_NQDSectRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSectRgn", 0x19f90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_region_operation(call, &reference, C_SectRgn);
}

static int carbon_nqd_NQDPtInRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPtInRgn", 0x19cfc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[1], &region))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    call->words[0] = region.handle && C_PtInRgn(font_manager_companion_point(call->words[0]), region.handle);
    return 1;
}

static int carbon_nqd_NQDRectInRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRectInRgn", 0x19dc8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    nqd_region_view region;
    if (!nqd_companion_region(call->words[1], &region) || !call->words[0] ||
        (region.handle && region.size != sizeof(Region)))
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(region.handle ? noErr : nqd_companion_region_error);
    const Rect* rectangle = ROMlib_carbon_guest_memory(call->words[0], sizeof *rectangle, 0);
    call->words[0] = false;
    if (!region.handle)
        return 1;
    const Region* record = ROMlib_carbon_guest_memory(region.data, sizeof *record, 0);
    if (!rectangle || !record)
        return 0;
    Rect intersection;
    call->words[0] = !C_EmptyRect((Rect*)rectangle) && !C_EmptyRect((Rect*)&record->rgnBBox) &&
                     C_SectRect(rectangle, &record->rgnBBox, &intersection);
    return 1;
}

static bool nqd_companion_drawing_port(void)
{
    return thePort && !PORT_GRAF_PROCS(thePort) && !PORT_PIC_SAVE(thePort) && !PORT_POLY_SAVE(thePort) &&
           !PORT_REGION_SAVE(thePort);
}

static RgnHandle nqd_companion_draw_region(uint32 address)
{
    nqd_region_view region;
    return nqd_companion_region(address, &region) ? region.handle : NULL;
}

static PolyHandle nqd_companion_draw_polygon(uint32 address)
{
    uint32 data;
    uint16 size;
    if (!cfp_get(address, &data) || !data || !toolbox_utils_read_half(data, &size) ||
        size < offsetof(Polygon, polyPoints) || (size - offsetof(Polygon, polyPoints)) % sizeof(Point) ||
        !ROMlib_carbon_guest_memory(data, size, 0))
        return NULL;
    return ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_PolyPtr), 1);
}

static PixPatHandle nqd_companion_draw_pixpat(uint32 address)
{
    uint32 data;
    if (!cfp_get(address, &data) || !data || !ROMlib_carbon_guest_memory(data, sizeof(PixPat), 0))
        return NULL;
    return ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_PixPatPtr), 1);
}

static int carbon_nqd_NQDFrameRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFrameRect", 0x1d854, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FrameRect(rectangle);
    return 1;
}

static int carbon_nqd_NQDPaintRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintRect", 0x1d844, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintRect(rectangle);
    return 1;
}

static int carbon_nqd_NQDEraseRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEraseRect", 0x1d864, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_EraseRect(rectangle);
    return 1;
}

static int carbon_nqd_NQDInvertRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertRect", 0x1d8a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertRect(rectangle);
    return 1;
}

static int carbon_nqd_NQDFillRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillRect", 0x1d8b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[1], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillRect(rectangle, copy);
    return 1;
}

static int carbon_nqd_NQDFillCRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCRect", 0x1d93c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[1]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCRect(rectangle, pattern);
    return 1;
}

static int carbon_nqd_NQDFrameOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFrameOval", 0x1d44c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FrameOval(rectangle);
    return 1;
}

static int carbon_nqd_NQDPaintOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintOval", 0x1d43c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintOval(rectangle);
    return 1;
}

static int carbon_nqd_NQDEraseOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEraseOval", 0x1d45c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_EraseOval(rectangle);
    return 1;
}

static int carbon_nqd_NQDInvertOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertOval", 0x1d46c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertOval(rectangle);
    return 1;
}

static int carbon_nqd_NQDFillOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillOval", 0x1d47c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[1], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillOval(rectangle, copy);
    return 1;
}

static int carbon_nqd_NQDFillCOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCOval", 0x1d500, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[1]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCOval(rectangle, pattern);
    return 1;
}

static int carbon_nqd_NQDFrameRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFrameRgn", 0x1db94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FrameRgn(region);
    return 1;
}

static int carbon_nqd_NQDPaintRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintRgn", 0x1db84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintRgn(region);
    return 1;
}

static int carbon_nqd_NQDEraseRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEraseRgn", 0x1dba4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_EraseRgn(region);
    return 1;
}

static int carbon_nqd_NQDInvertRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertRgn", 0x1dbb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertRgn(region);
    return 1;
}

static int carbon_nqd_NQDFillRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillRgn", 0x1dbc4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[1], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillRgn(region, copy);
    return 1;
}

static int carbon_nqd_NQDFillCRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCRgn", 0x1dc48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[1]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCRgn(region, pattern);
    return 1;
}

static int carbon_nqd_NQDFramePoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFramePoly", 0x1d650, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FramePoly(polygon);
    return 1;
}

static int carbon_nqd_NQDPaintPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintPoly", 0x1d640, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintPoly(polygon);
    return 1;
}

static int carbon_nqd_NQDErasePoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDErasePoly", 0x1d660, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_ErasePoly(polygon);
    return 1;
}

static int carbon_nqd_NQDInvertPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertPoly", 0x1d670, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertPoly(polygon);
    return 1;
}

static int carbon_nqd_NQDFillPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillPoly", 0x1d680, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[1], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillPoly(polygon, copy);
    return 1;
}

static int carbon_nqd_NQDFillCPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCPoly", 0x1d704, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[1]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[1]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCPoly(polygon, pattern);
    return 1;
}

static int carbon_nqd_NQDFrameArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFrameArc", 0x1cefc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FrameArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDPaintArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintArc", 0x1cee0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDEraseArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEraseArc", 0x1cf18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_EraseArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDInvertArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertArc", 0x1cf34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDFillArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillArc", 0x1d224, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[3]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[3], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2], copy);
    return 1;
}

static int carbon_nqd_NQDFillCArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCArc", 0x1d2d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[3]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[3]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCArc(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2], pattern);
    return 1;
}

static int carbon_nqd_NQDFrameRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFrameRoundRect", 0x1df40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FrameRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDPaintRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPaintRoundRect", 0x1df24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PaintRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDEraseRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDEraseRoundRect", 0x1df5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_EraseRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDInvertRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertRoundRect", 0x1df78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_InvertRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDFillRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillRoundRect", 0x1df94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[3]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    const Byte* pattern = ROMlib_carbon_guest_memory(call->words[3], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    C_FillRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2], copy);
    return 1;
}

static int carbon_nqd_NQDFillCRoundRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDFillCRoundRect", 0x1e040, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[0];
    if (!object_address || !call->words[3]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!nqd_companion_drawing_port() || !CGrafPort_p(thePort))
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[3]);
    if (!pattern)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_FillCRoundRect(rectangle, (INTEGER)call->words[1], (INTEGER)call->words[2], pattern);
    return 1;
}

static int carbon_nqd_NQDStdRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdRect", 0x1aa00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdRect(verb, rectangle);
    return 1;
}

static int carbon_nqd_NQDStdOval(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdOval", 0x1b0a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdOval(verb, rectangle);
    return 1;
}

static int carbon_nqd_NQDStdRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdRgn", 0x1ab94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    RgnHandle region = nqd_companion_draw_region(object_address);
    if (!region)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdRgn(verb, region);
    return 1;
}

static int carbon_nqd_NQDStdPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdPoly", 0x1b754, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    PolyHandle polygon = nqd_companion_draw_polygon(object_address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdPoly(verb, polygon);
    return 1;
}

static int carbon_nqd_NQDStdArc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdArc", 0x1b218, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdArc(verb, rectangle, (INTEGER)call->words[2], (INTEGER)call->words[3]);
    return 1;
}

static int carbon_nqd_NQDStdRRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdRRect", 0x1b3ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object_address = call->words[1];
    if (!object_address) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const GrafVerb verb = (GrafVerb)(Byte)call->words[0];
    if (!nqd_companion_drawing_port() || (unsigned)verb > fill)
        return nqd_companion_saved(&reference, call);
    Rect* rectangle = ROMlib_carbon_guest_memory(object_address, sizeof *rectangle, 0);
    if (!rectangle)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdRRect(verb, rectangle, (INTEGER)call->words[2], (INTEGER)call->words[3]);
    return 1;
}

static int nqd_companion_gworld_device(uint32 port, uint32* device)
{
    if (!port)
        return 1;
    uint16 version;
    if (!toolbox_utils_read_half(port + 6, &version))
        return 0;
    if ((version & 0xc001) != 0xc001)
        return 1;
    uint32 variables, data;
    return cfp_get(port + 8, &variables) && variables && cfp_get(variables, &data) && data &&
           cfp_get(data + 0x1a, device);
}

static int nqd_companion_port_clip(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference, bool set)
{
    const uint32 address = call->words[0];
    if (!address || !thePort) {
        QDErr_H = CWC(!address && set ? nqd_companion_region_error : paramErr);
        return 1;
    }
    const RgnHandle clip = PORT_CLIP_REGION(thePort);
    const uint32 clip_address = clip ? US_TO_SYN68K(clip) : 0;
    nqd_region_view requested, current;
    if (!nqd_companion_region(address, &requested) || !requested.handle ||
        !nqd_companion_region(clip_address, &current) || !current.handle)
        return nqd_companion_saved(reference, call);
    ROMlib_carbon_ppc_frame copy = *call;
    copy.words[0] = set ? address : clip_address;
    copy.words[1] = set ? clip_address : address;
    return carbon_nqd_NQDCopyRgn(&copy);
}

static int nqd_companion_dispose_handle(uint32 address, OSErr missing, bool report_memory_error)
{
    QDErr_H = CW(address ? noErr : missing);
    if (!address)
        return 1;
    Handle handle = ROMlib_carbon_guest_memory(address, sizeof *handle, 1);
    if (!handle)
        return 0;
    DisposHandle(handle);
    if (report_memory_error)
        QDErr_H = MemErr;
    return 1;
}

static int nqd_companion_draw_line(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                   void (*operation)(INTEGER, INTEGER))
{
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(reference, call);
    QDErr_H = CWC(noErr);
    operation((INTEGER)call->words[0], (INTEGER)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDSetGWorld(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetGWorld", 0x2ff68, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 device = call->words[1], globals;
    QDErr_H = CWC(noErr);
    if (!nqd_companion_qd_globals(&reference, &globals) || !globals)
        return 0;
    if (!nqd_companion_gworld_device(port, &device))
        return nqd_companion_saved(&reference, call);
    if (!device && !cfp_get(0x8a4, &device))
        return 0;
    return cfp_write(globals + 0xca, port) && cfp_write(0xcc8, device);
}

static int carbon_nqd_NQDPortSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPortSize", 0x187cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!thePort)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_PortSize((INTEGER)call->words[0], (INTEGER)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDMovePortTo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMovePortTo", 0x18004, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    if (thePort)
        C_MovePortTo((INTEGER)call->words[0], (INTEGER)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDSetOrigin(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetOrigin", 0x11608, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    if (!thePort)
        return 1;
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    C_SetOrigin((INTEGER)call->words[0], (INTEGER)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDGetClip(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetClip", 0x172f8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_port_clip(call, &reference, false);
}

static int carbon_nqd_NQDSetClip(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetClip", 0x1882c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_port_clip(call, &reference, true);
}

static int carbon_nqd_NQDClipRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDClipRect", 0x16614, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !thePort) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const Rect* rectangle = ROMlib_carbon_guest_memory(call->words[0], sizeof *rectangle, 0);
    if (!rectangle)
        return 0;
    ROMlib_carbon_ppc_frame request = *call;
    request.words[0] = PORT_CLIP_REGION(thePort) ? US_TO_SYN68K(PORT_CLIP_REGION(thePort)) : 0;
    const uint32 region = request.words[0];
    nqd_region_view view;
    if (!nqd_companion_region(region, &view) || !view.handle)
        return nqd_companion_saved(&reference, call);
    return nqd_companion_set_rect_region(&request, &reference, *rectangle, false);
}

static int carbon_nqd_NQDKillPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDKillPoly", 0x163b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_dispose_handle(call->words[0], -706, true);
}

static int carbon_nqd_NQDOffsetPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOffsetPoly", 0x163f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CWC(address ? noErr : -706);
    if (!address || (!((INTEGER)call->words[1]) && !((INTEGER)call->words[2])))
        return 1;
    PolyHandle polygon = nqd_companion_draw_polygon(address);
    if (!polygon)
        return nqd_companion_saved(&reference, call);
    C_OffsetPoly(polygon, (INTEGER)call->words[1], (INTEGER)call->words[2]);
    return 1;
}

static int carbon_nqd_NQDKillPicture(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDKillPicture", 0x13cf0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    uint32 data = 0;
    if (address && !cfp_get(address, &data))
        return 0;
    return nqd_companion_dispose_handle(data ? address : 0, paramErr, false);
}

static int carbon_nqd_NQDSetPortBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPortBits", 0x32e7c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CWC(address && thePort ? noErr : paramErr);
    if (!address || !thePort || CGrafPort_p(thePort))
        return 1;
    BitMap* bitmap = ROMlib_carbon_guest_memory(address, sizeof *bitmap, 0);
    if (!bitmap)
        return 0;
    C_SetPortBits(bitmap);
    return 1;
}

static int carbon_nqd_NQDSetPortPix(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPortPix", 0x32f34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    QDErr_H = CWC(address && thePort ? noErr : paramErr);
    if (!address || !thePort || !CGrafPort_p(thePort))
        return 1;
    HIDDEN_RAW_SET(CPORT_PIXMAP_X(theCPort), CL(address));
    return 1;
}

static int carbon_nqd_NQDLineTo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDLineTo", 0x1e1f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_draw_line(call, &reference, C_LineTo);
}

static int carbon_nqd_NQDLine(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDLine", 0x1e2b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_draw_line(call, &reference, C_Line);
}

static int nqd_companion_write_color(ROMlib_carbon_ppc_frame* call, void (*operation)(RGBColor*))
{
    const uint32 address = call->words[0];
    QDErr_H = CWC(address ? noErr : paramErr);
    if (!address || !thePort)
        return 1;
    const RGBColor* color = ROMlib_carbon_guest_memory(address, sizeof *color, 0);
    if (!color)
        return 0;
    RGBColor copy = *color;
    operation(&copy);
    return 1;
}

static int nqd_companion_mono_pattern(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                      void (*operation)(Pattern))
{
    if (!thePort) {
        QDErr_H = CWC(noErr);
        return 1;
    }
    if (!call->words[0] || CGrafPort_p(thePort))
        return nqd_companion_saved(reference, call);
    const void* pattern = ROMlib_carbon_guest_memory(call->words[0], sizeof(Pattern), 0);
    if (!pattern)
        return 0;
    Pattern copy;
    memcpy(copy, pattern, sizeof copy);
    QDErr_H = CWC(noErr);
    operation(copy);
    return 1;
}

static int carbon_nqd_NQDBackColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDBackColor", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_BackColor((LONGINT)call->words[0]);
    return 1;
}

static int carbon_nqd_NQDForeColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDForeColor", 0x524, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    C_ForeColor((LONGINT)call->words[0]);
    return 1;
}

static int carbon_nqd_NQDRGBBackColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRGBBackColor", 0x928, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_write_color(call, C_RGBBackColor);
}

static int carbon_nqd_NQDRGBForeColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRGBForeColor", 0x9f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_write_color(call, C_RGBForeColor);
}

static int carbon_nqd_NQDPenPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPenPat", 0x1873c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_mono_pattern(call, &reference, C_PenPat);
}

static int carbon_nqd_NQDBackPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDBackPat", 0x1653c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_mono_pattern(call, &reference, C_BackPat);
}

static int carbon_nqd_NQDHiliteColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDHiliteColor", 0x1791c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_write_color(call, C_HiliteColor);
}

static int carbon_nqd_NQDOpColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOpColor", 0x1835c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_write_color(call, C_OpColor);
}

static int carbon_nqd_SaveTempMemState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_companion_reference("SaveTempMemState", 0x8e14, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 record;
    const uint32 slot = US_TO_SYN68K(ref.toc) + 0x1b0c;
    return call->words[0] && cfp_get(slot, &record) && record && cfp_move(call->words[0], record, 16);
}

static int carbon_nqd_RestoreTempMemState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_companion_reference("RestoreTempMemState", 0x8d68, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 saved = call->words[0];
    const uint32 slot = US_TO_SYN68K(ref.toc) + 0x1b0c;
    uint32 current, identity, used, capacity;
    if (!saved || !cfp_get(saved, &identity) || !cfp_get(saved + 8, &used) || !cfp_get(saved + 0xc, &capacity) ||
        !cfp_get(slot, &current) || !current)
        return 0;
    for (unsigned i = 0; current && i < UINT16_MAX; ++i) {
        uint32 candidate, next;
        if (!cfp_get(current, &candidate) || !cfp_get(current + 4, &next))
            return 0;
        if (candidate == identity || !next)
            return cfp_write(current + 0xc, capacity) && cfp_write(current + 8, used) && cfp_write(slot, current);
        uint32 handle;
        if (!cfp_private(&ref, 0x3d80c, &current, 1, &handle))
            return 0;
        if (handle && !cfp_private(&ref, 0x3d68c, &handle, 1, NULL))
            return 0;
        if (!cfp_write(slot, next))
            return 0;
        current = next;
    }
    return 0;
}

static int nqd_private_picture_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                         ROMlib_carbon_reference* ref)
{
    const int disposition = nqd_companion_reference(name, offset, call, ref);
    return disposition == 1 && !ref->function ? 0 : disposition;
}

static int carbon_nqd_NQDStdGetPic(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("NQDStdGetPic", 0x144e4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    const int16_t count = call->words[1];
    if (!output || count < 0) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    QDErr_H = CWC(noErr);
    uint32 globals, handle, picture, offset;
    if (!cfp_private(&ref, 0x3d56c, NULL, 0, &globals) || !globals || !cfp_get(globals + 0x2e, &handle) || !handle ||
        !cfp_get(handle, &picture) || !cfp_get(globals + 0x16, &offset))
        return 0;
    if (picture > UINT32_MAX - offset)
        return 0;
    const uint32 source = picture + offset;
    return !source || cfp_move(output, source, count);
}

static int carbon_nqd_NQDStdOpcode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("NQDStdOpcode", 0x1459c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint16_t opcode = call->words[2];
    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 raw = 0;
    if (opcode == 0xc00) {
        uint32 header;
        return cfp_get(toc + 0x1b60, &header) && cfp_private(&ref, 0x32ce4, &header, 1, NULL);
    }
    if (opcode == 0x200) {
        const uint32 read[] = {US_TO_SYN68K(&raw), 4};
        uint32 globals, port;
        uint16_t version;
        if (!cfp_private(&ref, 0x3d434, read, NELEM(read), NULL) || !cfp_private(&ref, 0x3d56c, NULL, 0, &globals) ||
            !globals || !cfp_get(globals + 0xca, &port))
            return 0;
        if (!port)
            return 1;
        const uint32 origin = CL(raw);
        return toolbox_utils_read_half(port + 6, &version) &&
               ((int16_t)version >= 0 || cfp_private(&ref, 0x3d38c, &origin, 1, NULL));
    }
    if (!(opcode & 0x7f00))
        return 1;
    uint32 count = (opcode >> 8) * 2;
    if (opcode >= 0x8100) {
        const uint32 read[] = {US_TO_SYN68K(&raw), 4};
        if (!cfp_private(&ref, 0x3d434, read, NELEM(read), NULL))
            return 0;
        count = CL(raw);
    }
    return cfp_private(&ref, 0x12504, &count, 1, NULL);
}

static uint32 nqd_private_transfer_fields(const ROMlib_carbon_reference* ref, uint32 port)
{
    uint32 globals;
    if (!port && (!cfp_private(ref, 0x3d56c, NULL, 0, &globals) || !globals || !cfp_get(globals + 0xca, &port)))
        return 0;
    uint16_t version;
    uint32 fields, handle;
    if (!port || port > UINT32_MAX - 8 || !toolbox_utils_read_half(port + 6, &version) || (int16_t)version >= 0 ||
        !cfp_get(port + 8, &handle) || !handle || !cfp_get(handle, &fields) || !fields || fields > UINT32_MAX - 0x56)
        return 0;
    return fields;
}

static int nqd_private_transfer_result(ROMlib_carbon_ppc_frame* call, OSErr result)
{
    QDErr_H = CWC(result);
    call->words[0] = result;
    return 1;
}

static int carbon_nqd_NQDGetPortCustomXFerProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("NQDGetPortCustomXFerProc", 0x32da8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    const uint32 fields = nqd_private_transfer_fields(&ref, call->words[0]);
    if (!fields)
        return nqd_private_transfer_result(call, paramErr);
    for (unsigned index = 0; index < 3; ++index) {
        const uint32 output = call->words[index + 1];
        uint32 previous, value;
        if (!output || !cfp_get(output, &previous))
            return nqd_private_transfer_result(call, paramErr);
        if (previous && (!cfp_get(fields + 0x42 + 4 * index, &value) || !cfp_write(output, value)))
            return 0;
    }
    return nqd_private_transfer_result(call, noErr);
}

static int carbon_nqd_NQDSetPortCustomXFerProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("NQDSetPortCustomXFerProc", 0x32fcc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (call->words[2] >= 4)
        return nqd_private_transfer_result(call, paramErr);
    QDErr_H = CWC(noErr);
    const uint32 fields = nqd_private_transfer_fields(&ref, call->words[0]);
    if (!fields)
        return nqd_private_transfer_result(call, paramErr);

    uint32 values[5] = {0};
    if (call->words[1]) {
        values[0] = CL(call->words[1]);
        values[1] = CL(call->words[2]);
        values[2] = CL(call->words[3]);
    }
    void* memory = ROMlib_carbon_guest_memory(fields + 0x42, sizeof values, 1);
    if (!memory)
        return 0;
    memcpy(memory, values, sizeof values);
    return nqd_private_transfer_result(call, noErr);
}

static int carbon_nqd_QDSaveRegionBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("QDSaveRegionBits", 0x33a8c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 region = call->words[0];
    uint32 raw_count = 0;
    const uint32 count_args[] = {0, region, US_TO_SYN68K(&raw_count)};
    if (region && !cfp_private(&ref, 0x33874, count_args, NELEM(count_args), NULL))
        return 0;
    const uint32 count = CL(raw_count);
    uint32 result = 0;
    if (count && count <= INT32_MAX / 4 - 1) {
        const uint32 size = 4 * (count + 1);
        if (!cfp_private(&ref, 0x3daf4, &size, 1, &result))
            return 0;
        if (result) {
            const uint32 save[] = {1, region, result};
            if (!cfp_write(result, count + 1) || !cfp_private(&ref, 0x33874, save, NELEM(save), NULL)) {
                cfp_private(&ref, 0x3dcbc, &result, 1, NULL);
                return 0;
            }
        }
    }
    call->words[0] = result;
    return 1;
}

static int carbon_nqd_QDDisposeRegionBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("QDDisposeRegionBits", 0x33b60, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0]) {
        call->words[0] = paramErr;
        return 1;
    }
    if (!cfp_private(&ref, 0x3dcbc, call->words, 1, NULL))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_nqd_QDRestoreRegionBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("QDRestoreRegionBits", 0x33b98, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1]) {
        call->words[0] = paramErr;
        return 1;
    }
    const uint32 region = call->words[0], restore[] = {2, region, call->words[1]};
    return cfp_private(&ref, 0x33874, restore, NELEM(restore), NULL) &&
           cfp_private(&ref, 0x3d3a4, &restore[2], 1, &call->words[0]);
}

static int nqd_unpack_row_bytes(uint32 pixmap, uint16 encoded, uint32* row_bytes)
{
    *row_bytes = encoded & 0x7fff;
    if (*row_bytes != 0x3f3f)
        return 1;
    uint32 handle, extension, size, marker;
    if (!cfp_get(pixmap + 0x2e, &handle))
        return 0;
    if (!handle || (handle & 3) || !cfp_get(handle, &extension) || !extension || (extension & 1))
        return 1;
    if (!cfp_get(extension, &size) || size < 0x28 || !cfp_get(extension + 0x20, &marker) || marker != TICK("pmEx"))
        return 1;
    return cfp_get(extension + 0x1c, row_bytes);
}

static int carbon_nqd_BitsToPix(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("BitsToPix", 0xc58, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 bitmap = call->words[0], output = call->words[1], device = call->words[2];
    if (!bitmap || bitmap > UINT32_MAX - 0x31 || !output || output > UINT32_MAX - 0x33)
        return 0;
    uint32 base;
    uint16 raw_rows;
    if (!cfp_get(bitmap, &base) || !toolbox_utils_read_half(bitmap + 4, &raw_rows))
        return 0;
    if ((raw_rows & 0xc000) == 0xc000) {
        if (!base || !cfp_get(base, &bitmap) || !bitmap || bitmap > UINT32_MAX - 0x31 || !cfp_get(bitmap, &base) ||
            !toolbox_utils_read_half(bitmap + 4, &raw_rows))
            return 0;
    }
    Rect bounds;
    const void* source_bounds = ROMlib_carbon_try_guest_memory(bitmap + 6, sizeof bounds, 0);
    if (!source_bounds)
        return 0;
    memcpy(&bounds, source_bounds, sizeof bounds);
    Rect effective = bounds;
    uint32 bitmap_base;
    if (!cfp_get(0x824, &bitmap_base))
        return 0;
    uint32 pixmap = bitmap;
    const bool screen = base == bitmap_base;
    const bool source_pixmap = (raw_rows & 0x8000) != 0;
    const bool color = screen || source_pixmap;
    if (screen) {
        uint32 gdevice, handle;
        if ((!device && !cfp_get(0xcc8, &device)) || !device || !cfp_get(device, &gdevice) || !gdevice ||
            !cfp_get(gdevice + 0x16, &handle) || !handle || !cfp_get(handle, &pixmap) || !pixmap ||
            !cfp_get(pixmap, &base) || !toolbox_utils_read_half(pixmap + 4, &raw_rows))
            return 0;
        if (RECT_HEIGHT(&bounds) > 0 && RECT_WIDTH(&bounds) > 0) {
            const void* device_bounds = ROMlib_carbon_try_guest_memory(pixmap + 6, sizeof effective, 0);
            if (!device_bounds)
                return 0;
            memcpy(&effective, device_bounds, sizeof effective);
            OffsetRect(&effective, CW(bounds.left), CW(bounds.top));
        }
    }
    else if (color) {
        uint16 version;
        if (!toolbox_utils_read_half(bitmap + 0x0e, &version) || ((version & 2) && !cfp_get(base, &base)))
            return 0;
    }

    uint32 row_bytes = raw_rows & 0x7fff;
    if (color && !nqd_unpack_row_bytes(pixmap, raw_rows, &row_bytes))
        return 0;
    uint32 format[5] = {0, 0, 1, 1, 1}, table = 0;
    if (color) {
        static const uint32 fields[] = {0x0e, 0x1e, 0x20, 0x22, 0x24};
        for (unsigned i = 0; i < NELEM(fields); ++i) {
            uint16 value;
            if (!toolbox_utils_read_half(pixmap + fields[i], &value))
                return 0;
            format[i] = (int32)(int16)value;
        }
        if (!cfp_get(pixmap + 0x2a, &table))
            return 0;
    }
    if (!table && format[2] == 1) {
        uint32 slot;
        if (!cfp_get(US_TO_SYN68K(ref.toc) - 0x254, &slot) || !slot || !cfp_get(slot, &table))
            return 0;
    }
    Byte shift;
    if (format[2] > 32 || !toolbox_utils_read_byte(US_TO_SYN68K(ref.toc) + 0x1344 + format[2], &shift))
        return 0;
    Byte* dest = ROMlib_carbon_try_guest_memory(output, 0x34, 1);
    if (!dest)
        return 0;
    if (!cfp_write(output, base) || !cfp_write(output + 4, row_bytes) ||
        !cfp_write(output + 0x28, (int32)(int8)shift) ||
        ((!color || screen || table || format[2] >= 9) && !cfp_write(output + 0x24, table)))
        return 0;
    for (unsigned i = 0; i < NELEM(format); ++i)
        if (!cfp_write(output + 0x10 + 4 * i, format[i]))
            return 0;
    memcpy(dest + 8, &effective, sizeof effective);
    dest[0x2c] = source_pixmap;
    dest[0x2d] = screen;
    memcpy(dest + 0x30, &bounds, 4);
    return 1;
}

static bool nqd_read_region_word(const Byte* region, uint32 size, uint32* at, int16* value)
{
    if (*at + 2 > size)
        return false;
    uint16 bytes;
    memcpy(&bytes, region + *at, sizeof bytes);
    *at += 2;
    *value = (int16)CW(bytes);
    return true;
}

static int carbon_nqd_TrimRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("TrimRect", 0x4a24, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 region_handle = call->words[0];
    const bool clip = (uint8)call->words[2] != 0;
    uint32 size;
    const Byte* region = region_handle ? cfp_handle_data(region_handle, &size, 0) : NULL;
    Rect* rect = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *rect, clip) : NULL;
    if (!region || size < 10 || !rect)
        return 0;
    uint32 cursor = 0;
    int16 used;
    if (!nqd_read_region_word(region, size, &cursor, &used) || (uint16)used > size || (uint16)used < 10)
        return 0;
    if (used == 10) {
        Rect bounds;
        memcpy(&bounds, region + 2, sizeof bounds);
        bool visible = clip ? SectRect(rect, &bounds, rect) : RECT_WIDTH(&bounds) > 0 && RECT_HEIGHT(&bounds) > 0;
        call->words[0] = visible ? 0 : UINT32_MAX;
        return 1;
    }

    const int16 left = CW(rect->left), right = CW(rect->right), top = CW(rect->top), bottom = CW(rect->bottom);
    if (left >= right || top >= bottom) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    Byte* edges = calloc((unsigned)(right - left), 1);
    if (!edges) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    bool inside = false, changed = false, valid = true;
    cursor = 10;
    for (;;) {
        int16 y;
        if (!(valid = nqd_read_region_word(region, (uint16)used, &cursor, &y)) || y == 0x7fff || y >= bottom)
            break;
        if (y > top && !clip)
            break;
        for (;;) {
            int16 x0, x1;
            if (!(valid = nqd_read_region_word(region, (uint16)used, &cursor, &x0)) || x0 == 0x7fff)
                break;
            if (!(valid = nqd_read_region_word(region, (uint16)used, &cursor, &x1)) || x1 <= x0 || x1 == 0x7fff) {
                valid = false;
                break;
            }
            if (y > top) {
                changed |= x0 < right && x1 > left;
            }
            else {
                if (x0 <= left)
                    inside = !inside;
                else if (x0 < right)
                    edges[x0 - left] ^= 1;
                if (x1 <= left)
                    inside = !inside;
                else if (x1 < right)
                    edges[x1 - left] ^= 1;
            }
        }
        if (!valid || changed)
            break;
    }
    unsigned count = 0;
    int16 first = 0, second = 0;
    for (int x = left + 1; x < right && count < 3; ++x) {
        if (!edges[x - left])
            continue;
        if (count++ == 0)
            first = x;
        else
            second = x;
    }
    free(edges);
    if (!valid)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (count > 2 || (inside && count == 2) || (!clip && count) || changed)
        call->words[0] = 1;
    else if (!count)
        call->words[0] = inside ? 0 : UINT32_MAX;
    else {
        if (inside)
            rect->right = CW(first);
        else {
            rect->left = CW(first);
            if (count == 2)
                rect->right = CW(second);
        }
        call->words[0] = RECT_WIDTH(rect) > 0 ? 0 : UINT32_MAX;
    }
    return 1;
}

static int carbon_nqd_MakeScaleTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = nqd_private_picture_reference("MakeScaleTable", 0x277b8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 pix = call->words[0], depth, handle, palette = 0;
    uint16 flags = 0;
    if (!pix || pix > UINT32_MAX - 0x2b || !cfp_get(pix + 0x18, &depth) || !cfp_get(pix + 0x24, &handle))
        return 0;
    if (depth > 8)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (handle && (!cfp_get(handle, &palette) || !palette || !toolbox_utils_read_half(palette + 4, &flags)))
        return 0;

    const uint32 allocate[] = {pix, 16};
    uint32 table;
    if (!cfp_private(&ref, 0x27630, allocate, NELEM(allocate), &table))
        return 0;
    if (!table) {
        call->words[0] = 0;
        return 1;
    }
    bool monochrome_palette = false;
    if (!call->words[4]) {
        uint32 handle, device, type;
        if (!cfp_get(0xcc8, &handle) || !handle || !cfp_get(handle, &device) || !device ||
            !cfp_get(device + 0x0c, &type))
            return 0;
        monochrome_palette = type == 0;
    }
    const RGBColor *a = NULL, *b = NULL;
    if (!(flags & 0x4000) && call->words[1]) {
        a = ROMlib_carbon_try_guest_memory(call->words[2], sizeof *a, 0);
        b = ROMlib_carbon_try_guest_memory(call->words[3], sizeof *b, 0);
        if (!a || !b)
            return 0;
    }
    for (unsigned i = 0; i < (1U << depth); ++i) {
        const uint32 entry = table + i * 8;
        uint32 pixel;
        uint16 index;
        if (flags & 0x4000) {
            if (!toolbox_utils_read_half(entry, &index) ||
                !cfp_private(&ref, 0x3d5b4, (uint32[]){index & 255}, 1, &pixel))
                return 0;
            if (!toolbox_utils_read_half(0xd6e, &index))
                return 0;
            if (index && !cfp_private(&ref, 0x3d5cc, (uint32[]){entry + 2}, 1, &pixel))
                return 0;
        }
        else {
            RGBColor* rgb = ROMlib_carbon_try_guest_memory(entry + 2, sizeof *rgb, 1);
            if (!rgb)
                return 0;
            if (a) {
                rgb->red = (rgb->red & b->red) | (~rgb->red & a->red);
                rgb->green = (rgb->green & b->green) | (~rgb->green & a->green);
                rgb->blue = (rgb->blue & b->blue) | (~rgb->blue & a->blue);
            }
            if (monochrome_palette)
                pixel = 1 - ((CW(rgb->red) * 5U + CW(rgb->green) * 9U + CW(rgb->blue) * 2U) >> 19);
            else if (!cfp_private(&ref, 0x3d5cc, (uint32[]){entry + 2}, 1, &pixel))
                return 0;
        }
        if (!cfp_write(table + 4 * i, pixel))
            return 0;
    }
    call->words[0] = table;
    return 1;
}

static int nqd_packbits_parameters(ROMlib_carbon_ppc_frame* call, uint32* input, uint32* output, unsigned* length)
{
    const int16 size = call->words[2];
    if (!call->words[0] || !call->words[1] || size < 0) {
        QDErr_H = CWC(paramErr);
        return 2;
    }
    if (!cfp_get(call->words[0], input) || !cfp_get(call->words[1], output) ||
        !ROMlib_carbon_try_guest_memory(call->words[0], 4, 1) || !ROMlib_carbon_try_guest_memory(call->words[1], 4, 1))
        return 0;
    QDErr_H = CWC(noErr);
    *length = size;
    return 1;
}

static size_t nqd_packbits_repeat(const Byte* bytes, size_t length)
{
    size_t repeat = 1;
    while (repeat < length && repeat < 128 && bytes[repeat] == bytes[0])
        ++repeat;
    return repeat;
}

static int carbon_nqd_NQDPackBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPackBits", 0x10de0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 input, output;
    unsigned length;
    const int addresses = nqd_packbits_parameters(call, &input, &output, &length);
    if (addresses != 1)
        return addresses == 2;
    if (!length)
        return 1;

    const Byte* bytes = ROMlib_carbon_try_guest_memory(input, length, 0);
    if (!bytes || (uint64_t)input + length > UINT32_MAX)
        return 0;
    size_t consumed = 0, written = 0;
    while (consumed < length) {
        const Byte* packet = bytes + consumed;
        const size_t repeat = nqd_packbits_repeat(packet, length - consumed);
        if (repeat >= 3) {
            if ((uint64_t)output + written + 2 > UINT32_MAX)
                return 0;
            Byte* encoded = ROMlib_carbon_try_guest_memory(output + written, 2, 1);
            if (!encoded)
                return 0;
            encoded[0] = (Byte)(1 - (int)repeat);
            encoded[1] = packet[0];
            consumed += repeat;
            written += 2;
        }
        else {
            size_t literal = 0;
            do {
                ++literal;
            } while (literal < 128 && consumed + literal < length &&
                     nqd_packbits_repeat(packet + literal, length - consumed - literal) < 3);

            if ((uint64_t)output + written + literal + 1 > UINT32_MAX)
                return 0;
            Byte* encoded = ROMlib_carbon_try_guest_memory(output + written, literal + 1, 1);
            if (!encoded)
                return 0;
            memmove(encoded + 1, packet, literal);
            encoded[0] = (Byte)(literal - 1);
            consumed += literal;
            written += literal + 1;
        }
    }
    return cfp_write(call->words[0], input + length) && cfp_write(call->words[1], output + written);
}

static int carbon_nqd_NQDUnpackBits(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDUnpackBits", 0x1196c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 input, output;
    unsigned length;
    const int addresses = nqd_packbits_parameters(call, &input, &output, &length);
    if (addresses != 1)
        return addresses == 2;
    if (!length)
        return 1;
    Byte* destination = ROMlib_carbon_try_guest_memory(output, length, 1);
    if (!destination || (uint64_t)output + length > UINT32_MAX)
        return 0;

    unsigned produced = 0;
    while (produced < length) {
        Byte encoded;
        if (input == UINT32_MAX || !toolbox_utils_read_byte(input, &encoded))
            return 0;
        ++input;
        const int8 control = encoded;
        if (control < 0) {
            const unsigned count = MIN((unsigned)(1 - control), length - produced);
            Byte value;
            if (input == UINT32_MAX || !toolbox_utils_read_byte(input, &value))
                return 0;
            ++input;
            memset(destination + produced, value, count);
            produced += count;
        }
        else {
            const unsigned count = MIN((unsigned)control + 1, length - produced);
            const Byte* literal = ROMlib_carbon_try_guest_memory(input, count, 0);
            if (!literal || (uint64_t)input + count > UINT32_MAX)
                return 0;
            memmove(destination + produced, literal, count);
            input += count;
            produced += count;
        }
    }
    return cfp_write(call->words[0], input) && cfp_write(call->words[1], output + length);
}

static uint16 nqd_scaled_dimension(int16 value, int32 source, int32 destination)
{
    if (value <= 0)
        return 0;
    const uint32 rounded = (uint32)(destination * value) + ((uint32)source >> 1);
    const uint32 scaled = rounded / (uint32)source;
    return MIN(MAX(scaled, 1U), (uint32)INT16_MAX);
}

static int carbon_nqd_NQDScalePt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDScalePt", 0x112e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 point = call->words[0], source = call->words[1], destination = call->words[2];
    QDErr_H = CW(point && source && destination ? noErr : paramErr);
    if (!point || !source || !destination)
        return 1;

    const Rect* from = ROMlib_carbon_try_guest_memory(source, sizeof *from, 0);
    const Rect* into = ROMlib_carbon_try_guest_memory(destination, sizeof *into, 0);
    Point* result = ROMlib_carbon_try_guest_memory(point, sizeof *result, 1);
    if (!from || !into || !result)
        return 0;
    const int32 height = (int16)CW(from->bottom) - (int16)CW(from->top);
    const int32 target_height = (int16)CW(into->bottom) - (int16)CW(into->top);
    if (!height)
        return 1;
    if (height != target_height)
        result->v = CW(nqd_scaled_dimension(CW(result->v), height, target_height));
    const int32 width = (int16)CW(from->right) - (int16)CW(from->left);
    const int32 target_width = (int16)CW(into->right) - (int16)CW(into->left);
    if (width && width != target_width)
        result->h = CW(nqd_scaled_dimension(CW(result->h), width, target_width));
    return 1;
}

static int nqd_slope_value(const ROMlib_carbon_reference* reference, int angle, uint32* slope)
{
    int normalized = angle % 180;
    if (angle < 0)
        normalized += 180;
    if (normalized == 90) {
        *slope = INT32_MAX;
        return 1;
    }
    if (!reference->toc) {
        *slope = C_SlopeFromAngle(angle);
        return 1;
    }
    const unsigned acute = normalized >= 91 ? 180 - normalized : normalized;
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint16 integral = acute >= 45, fraction;
    if (acute >= 64 && !toolbox_utils_read_half(toc + 0x1964 + 2 * acute, &integral))
        return 0;
    if (!toolbox_utils_read_half(toc + 0x1a1c + 2 * acute, &fraction))
        return 0;
    const uint32 magnitude = ((uint32)integral << 16) + fraction;
    *slope = normalized < 90 ? -magnitude : magnitude;
    return 1;
}

static int carbon_nqd_NQDSlopeFromAngle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSlopeFromAngle", 0x11844, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    return nqd_slope_value(&reference, (int16)call->words[0], &call->words[0]);
}

static int carbon_nqd_NQDAngleFromSlope(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDAngleFromSlope", 0xedc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    const uint32 slope = call->words[0];
    const bool negative = (int32)slope < 0;
    const int32 threshold = (negative ? -slope : slope) - 500;
    int angle = 180;
    for (; angle > 90; --angle) {
        uint32 candidate;
        const int lookup = angle == 180 ? 0 : angle;
        if (!nqd_slope_value(&reference, lookup, &candidate))
            return 0;
        if ((int32)candidate >= threshold)
            break;
    }
    call->words[0] = negative ? 180 - angle : angle;
    return 1;
}

static int nqd_offscreen_pixmap(uint32 address, uint32* record)
{
    *record = 0;
    return !address || cfp_get(address, record);
}

static bool nqd_owned_pixmap(uint32 address)
{
    PixMapHandle pixels = SYN68K_TO_US_CHECK0(address);
    return pixels && lookup_gw_info_by_gw_pixmap(pixels);
}

static int nqd_offscreen_purge(const ROMlib_carbon_reference* reference, uint32 handle, bool enable)
{
    uint32 pixmap;
    if (!nqd_offscreen_pixmap(handle, &pixmap))
        return 0;
    QDErr_H = CW(handle && (pixmap || enable) ? noErr : paramErr);
    if (!pixmap)
        return 1;
    if (!reference->function || nqd_owned_pixmap(handle)) {
        PixMapHandle pixels = SYN68K_TO_US_CHECK0(handle);
        if (enable)
            C_AllowPurgePixels(pixels);
        else
            C_NoPurgePixels(pixels);
        return 1;
    }
    uint32 data;
    if (!cfp_private(reference, 0x3ac68, &pixmap, 1, &data) ||
        (data && !cfp_private(reference, enable ? 0x3d5fc : 0x3d86c, &data, 1, NULL)))
        return 0;
    if (!enable)
        QDErr_H = MemErr;
    return 1;
}

static int carbon_nqd_NQDAllowPurgePixels(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDAllowPurgePixels", 0x2eb78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_offscreen_purge(&reference, call->words[0], true);
}

static int carbon_nqd_NQDNoPurgePixels(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDNoPurgePixels", 0x2fdc4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_offscreen_purge(&reference, call->words[0], false);
}

static int nqd_offscreen_lock(const ROMlib_carbon_reference* reference, uint32 handle, bool lock, uint32* locked)
{
    *locked = 0;
    uint32 pixmap;
    if (!nqd_offscreen_pixmap(handle, &pixmap))
        return 0;
    QDErr_H = CW(pixmap || !lock ? noErr : paramErr);
    if (!pixmap)
        return 1;
    if (!reference->function || nqd_owned_pixmap(handle)) {
        PixMapHandle pixels = SYN68K_TO_US_CHECK0(handle);
        if (lock)
            *locked = C_LockPixels(pixels);
        else
            C_UnlockPixels(pixels);
        return 1;
    }

    uint16 version;
    if (!toolbox_utils_read_half(pixmap + 0xe, &version))
        return 0;
    if (lock) {
        uint32 base;
        if (!cfp_get(pixmap, &base))
            return 0;
        if (version == 2) {
            if (!base)
                return 1;
            uint32 storage;
            if (!cfp_get(base, &storage))
                return 0;
            if (!storage)
                return 1;
            const uint32 attach[] = {pixmap, base};
            if (!cfp_private(reference, 0x1774, attach, NELEM(attach), NULL) ||
                !cfp_private(reference, 0x3d824, &base, 1, NULL) || !cfp_get(base, &storage) ||
                !cfp_write(pixmap, storage) || !toolbox_utils_write_half(pixmap + 0xe, 1))
                return 0;
            QDErr_H = MemErr;
        }
        *locked = version != 4 || base != 0;
    }
    else if (version == 1) {
        uint32 data;
        if (!cfp_private(reference, 0x3ac68, &pixmap, 1, &data) || !cfp_private(reference, 0x3d83c, &data, 1, NULL) ||
            !cfp_write(pixmap, data) || !toolbox_utils_write_half(pixmap + 0xe, 2))
            return 0;
        QDErr_H = CWC(noErr);
    }
    return 1;
}

static int carbon_nqd_NQDLockPixels(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDLockPixels", 0x2efc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    return nqd_offscreen_lock(&reference, handle, true, &call->words[0]);
}

static int carbon_nqd_NQDUnlockPixels(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDUnlockPixels", 0x300c0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 ignored;
    return nqd_offscreen_lock(&reference, call->words[0], false, &ignored);
}

static int carbon_nqd_NQDSetPixelsState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetPixelsState", 0x2ffe8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], flags = call->words[1];
    uint32 pixmap, ignored;
    if (!nqd_offscreen_pixmap(handle, &pixmap))
        return 0;
    if (!pixmap) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    return nqd_offscreen_purge(&reference, handle, (flags & pixelsPurgeable) != 0) &&
           nqd_offscreen_lock(&reference, handle, (flags & pixelsLocked) != 0, &ignored);
}

static int nqd_color_callback(ROMlib_carbon_ppc_frame* call, unsigned field, bool add)
{
    const uint32 callback = call->words[0];
    QDErr_H = CW(callback ? noErr : paramErr);
    if (!callback)
        return 1;
    uint32 device, body;
    if (!cfp_get(0xcc8, &device) || !device || !cfp_get(device, &body) || !body)
        return 0;

    uint32 link = body + field, node;
    if (!cfp_get(link, &node))
        return 0;
    if (add) {
        Handle fresh = NewHandle(8);
        QDErr_H = MemErr;
        if (!fresh)
            return 1;
        const uint32 address = US_TO_SYN68K(fresh);
        uint32 record;
        if (!cfp_get(address, &record) || !record || !cfp_write(record, node) || !cfp_write(record + 4, callback) ||
            !cfp_write(link, address)) {
            DisposHandle(fresh);
            return 0;
        }
        ROMlib_invalidate_conversion_tables();
        return 1;
    }

    for (unsigned traversed = 0; node && traversed < 0x10000; ++traversed) {
        uint32 record, target, next;
        if (!cfp_get(node, &record) || !record || !cfp_get(record + 4, &target) || !cfp_get(record, &next))
            return 0;
        if (target == callback) {
            if (!cfp_write(link, next))
                return 0;
            DisposHandle(SYN68K_TO_US_CHECK0(node));
            ROMlib_invalidate_conversion_tables();
            return 1;
        }
        link = record;
        node = next;
    }
    return node == 0;
}

static int carbon_nqd_NQDAddComp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDAddComp", 0xdf84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_color_callback(call, offsetof(GDevice, gdCompProc), true);
}

static int carbon_nqd_NQDAddSearch(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDAddSearch", 0xe024, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_color_callback(call, offsetof(GDevice, gdSearchProc), true);
}

static int carbon_nqd_NQDDelComp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDelComp", 0xe0c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_color_callback(call, offsetof(GDevice, gdCompProc), false);
}

static int carbon_nqd_NQDDelSearch(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDelSearch", 0xe164, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_color_callback(call, offsetof(GDevice, gdSearchProc), false);
}

static int nqd_standard_procs(const ROMlib_carbon_reference* reference, uint32 output, bool color)
{
    QDErr_H = CW(output ? noErr : paramErr);
    if (!output)
        return 1;
    const uint32 addresses[] = {0x1008, 0x1040, 0x1080, 0x10bc, 0x10d8, 0x10f4, 0x1114,
                                0x1144, 0x11ac, 0x11c4, 0x11b4, 0x11b8, 0x11c0};
    const unsigned words = color ? 20 : NELEM(addresses);
    uint32* destination = ROMlib_carbon_try_guest_memory(output, words * 4, 1);
    if (!destination)
        return 0;
    uint32 defaults[20] = {0};
    if (reference->function) {
        for (unsigned index = 0; index < NELEM(addresses); ++index)
            if (!cfp_get(addresses[index], &defaults[index]))
                return 0;
    }
    if (!defaults[0]) {
        if (color)
            C_SetStdCProcs((CQDProcs*)destination);
        else
            C_SetStdProcs((QDProcs*)destination);
        return 1;
    }
    if (color) {
        uint32 process;
        if (!cfp_get(0x1de0, &defaults[13]) || !cfp_get(0x2b6, &process) ||
            (process && !cfp_get(process + 0x2da, &defaults[15])))
            return 0;
    }
    for (unsigned index = 0; index < words; ++index)
        defaults[index] = CL(defaults[index]);
    memcpy(destination, defaults, words * 4);
    return 1;
}

static int carbon_nqd_NQDSetStdProcs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetStdProcs", 0x189c0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_standard_procs(&reference, call->words[0], false);
}

static int carbon_nqd_NQDSetStdCProcs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetStdCProcs", 0x18928, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_standard_procs(&reference, call->words[0], true);
}

static int nqd_copy_handle_bytes(const ROMlib_carbon_reference* reference, uint32 source, uint32 destination)
{
    const uint32 arguments[] = {source, destination};
    return source == destination || cfp_private(reference, 0x8884, arguments, NELEM(arguments), NULL);
}

static uint32 nqd_pixmap_extension(uint32 pixmap)
{
    uint32 extension, data, signature, length;
    if (!cfp_get(pixmap + 0x2e, &extension) || !extension || (extension & 3) || !cfp_get(extension, &data) || !data ||
        (data & 1) || !cfp_get(data, &length) || length < 0x28 || !cfp_get(data + 0x20, &signature) ||
        signature != TICK("pmEx"))
        return 0;
    return extension;
}

static int nqd_dispose_pixmap(uint32 handle)
{
    uint32 pixmap;
    if (!nqd_offscreen_pixmap(handle, &pixmap))
        return 0;
    QDErr_H = CW(pixmap ? noErr : paramErr);
    if (!pixmap)
        return 1;

    uint32 table;
    if (!cfp_get(pixmap + 0x2a, &table))
        return 0;
    const uint32 extension = nqd_pixmap_extension(pixmap);
    if (table) {
        DisposHandle(SYN68K_TO_US_CHECK0(table));
        QDErr_H = MemErr;
        if (!cfp_write(pixmap + 0x2a, 0))
            return 0;
    }
    if (extension) {
        DisposHandle(SYN68K_TO_US_CHECK0(extension));
        QDErr_H = MemErr;
        if (!cfp_write(pixmap + 0x2e, 0))
            return 0;
    }
    if (QDErr_H == CWC(noErr)) {
        DisposHandle(SYN68K_TO_US_CHECK0(handle));
        QDErr_H = MemErr;
    }
    return 1;
}

static int carbon_nqd_NQDDisposeCTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDisposeCTable", 0x16cb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[0];
    QDErr_H = CW(table ? noErr : paramErr);
    if (table) {
        if (!ROMlib_carbon_try_guest_memory(table, 4, 0))
            return 0;
        DisposHandle(SYN68K_TO_US_CHECK0(table));
        QDErr_H = MemErr;
    }
    return 1;
}

static int carbon_nqd_NQDDisposePixMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDisposePixMap", 0x16cf4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function || nqd_owned_pixmap(call->words[0]))
        return carbon_NQDDisposePixMap(call);
    return nqd_dispose_pixmap(call->words[0]);
}

static int nqd_create_pixmap(uint32* result)
{
    *result = 0;
    uint32 device, record, device_map, old_map;
    if (!cfp_get(0xcc8, &device) || !device || !cfp_get(device, &record) || !record ||
        !cfp_get(record + 0x16, &device_map) || !cfp_get(device_map, &old_map))
        return 0;
    _Alignas(8) Byte initial[0x2a];
    if (!cfp_move(US_TO_SYN68K(initial), old_map, sizeof(initial)))
        return 0;

    Handle pixmap = NewHandleClear(0x32);
    Handle table = pixmap ? NewHandleClear(0x18) : NULL;
    const int16 error = MemErr;
    if (!table) {
        if (pixmap)
            DisposHandle(pixmap);
        QDErr_H = error;
        return 1;
    }
    const uint32 handle = US_TO_SYN68K(pixmap);
    uint32 map;
    const bool ready = cfp_get(handle, &map) && cfp_move(map, US_TO_SYN68K(initial), sizeof(initial)) &&
                       toolbox_utils_write_half(map + 0xe, 0) && cfp_write(map + 0x16, 0x480000) &&
                       cfp_write(map + 0x1a, 0x480000) && cfp_write(map + 0x2a, US_TO_SYN68K(table));
    if (!ready) {
        DisposHandle(table);
        DisposHandle(pixmap);
        return 0;
    }
    QDErr_H = CWC(noErr);
    *result = handle;
    return 1;
}

static int carbon_nqd_NQDNewPixMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDNewPixMap", 0x180b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDNewPixMap(call);
    return nqd_create_pixmap(&call->words[0]);
}

static int nqd_copy_pixmap(const ROMlib_carbon_reference* reference, uint32 source, uint32 destination)
{
    uint32 from, into, source_table, destination_table;
    if (!nqd_offscreen_pixmap(source, &from) || !nqd_offscreen_pixmap(destination, &into))
        return 0;
    QDErr_H = CW(from && into ? noErr : paramErr);
    if (!from || !into || source == destination)
        return 1;
    if (!cfp_get(from + 0x2a, &source_table) || !cfp_get(into + 0x2a, &destination_table))
        return 0;

    const uint32 source_extension = nqd_pixmap_extension(from);
    uint32 extension = nqd_pixmap_extension(into);
    if (source_extension) {
        uint32 data, capacity;
        if (!cfp_get(source_extension, &data) || !cfp_get(data, &capacity) || capacity > INT32_MAX ||
            !ROMlib_carbon_try_guest_memory(data, capacity, 0))
            return 0;
        if (!extension) {
            Handle created = NewHandle(capacity);
            QDErr_H = MemErr;
            if (!created)
                return 1;
            extension = US_TO_SYN68K(created);
        }
        else if ((uint32)GetHandleSize(SYN68K_TO_US_CHECK0(extension)) < capacity) {
            SetHandleSize(SYN68K_TO_US_CHECK0(extension), capacity);
            QDErr_H = MemErr;
            if (QDErr_H != CWC(noErr))
                return 1;
        }
        uint32 target;
        if (!cfp_get(source_extension, &data) || !cfp_get(extension, &target) || !cfp_move(target, data, capacity))
            return 0;
    }
    else if (extension) {
        DisposHandle(SYN68K_TO_US_CHECK0(extension));
        extension = 0;
    }

    return cfp_move(into, from, 0x32) && cfp_write(into + 0x2e, extension) &&
           cfp_write(into + 0x2a, destination_table) &&
           nqd_copy_handle_bytes(reference, source_table, destination_table);
}

static int carbon_nqd_NQDCopyPixMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDCopyPixMap", 0x16a24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDCopyPixMap(call);
    return nqd_copy_pixmap(&reference, call->words[0], call->words[1]);
}

static int carbon_nqd_NQDNewPixPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDNewPixPat", 0x181d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDNewPixPat(call);
    call->words[0] = 0;
    Handle pattern = NewHandle(0x1c);
    uint32 pixmap = 0;
    const bool created = pattern && nqd_create_pixmap(&pixmap);
    Handle pixels = pixmap ? NewHandleClear(8) : NULL;
    Handle expanded = pixels ? NewHandle(0) : NULL;
    Handle layout = expanded ? NewHandleClear(0x16) : NULL;
    const int16 error = pixmap || !pattern ? MemErr : QDErr_H;
    if (layout) {
        const uint32 handle = US_TO_SYN68K(pattern);
        const uint32 stipple = 0xaa55aa55;
        uint32 value;
        if (cfp_get(handle, &value) && toolbox_utils_write_half(value, 1) && cfp_write(value + 2, pixmap) &&
            cfp_write(value + 6, US_TO_SYN68K(pixels)) && cfp_write(value + 0xa, US_TO_SYN68K(expanded)) &&
            toolbox_utils_write_half(value + 0xe, UINT16_MAX) && cfp_write(value + 0x10, US_TO_SYN68K(layout)) &&
            cfp_write(value + 0x14, stipple) && cfp_write(value + 0x18, stipple)) {
            call->words[0] = handle;
            return 1;
        }
        DisposHandle(layout);
    }
    if (expanded)
        DisposHandle(expanded);
    if (pixels)
        DisposHandle(pixels);
    if (pixmap)
        nqd_dispose_pixmap(pixmap);
    if (pattern)
        DisposHandle(pattern);
    QDErr_H = error;
    return (!pattern || created) && !layout;
}

static int carbon_nqd_NQDCopyPixPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDCopyPixPat", 0x16b90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDCopyPixPat(call);

    uint32 source, destination;
    if (!nqd_offscreen_pixmap(call->words[0], &source) || !nqd_offscreen_pixmap(call->words[1], &destination))
        return 0;
    const uint32 halves[] = {0, 0xe}, words[] = {0x14, 0x18};
    uint16 type;
    if (source && !toolbox_utils_read_half(source, &type))
        return 0;
    QDErr_H = CW(source && destination && type <= 3 ? noErr : paramErr);
    if (QDErr_H != CWC(noErr) || source == destination)
        return 1;
    for (unsigned index = 0; index < NELEM(halves); ++index)
        if (!cfp_move(destination + halves[index], source + halves[index], 2) ||
            !cfp_move(destination + words[index], source + words[index], 4))
            return 0;

    const unsigned fields[] = {2, 6, 0xa, 0x10};
    for (unsigned index = 0; index < NELEM(fields); ++index) {
        uint32 from, into;
        if (!cfp_get(source + fields[index], &from) || !cfp_get(destination + fields[index], &into) ||
            !(index == 0 ? nqd_copy_pixmap(&reference, from, into) : nqd_copy_handle_bytes(&reference, from, into)))
            return 0;
    }
    return 1;
}

static int nqd_clear_pattern_references(uint32 pattern)
{
    uint32 list, body;
    if (!cfp_get(0xd66, &list) || (list && !cfp_get(list, &body)))
        return 0;
    if (!list || !body)
        return 1;

    uint16 count;
    if (!toolbox_utils_read_half(body, &count))
        return 0;
    for (unsigned index = 0; index < count; ++index) {
        uint32 port;
        if (!cfp_get(body + 2 + 4 * index, &port))
            return 0;
        if (!port)
            break;
        uint16 version;
        if (!toolbox_utils_read_half(port + 6, &version))
            return 0;
        if (!(version & 0x8000))
            continue;
        const unsigned offsets[] = {0x3a, 0x20, 0x3e};
        for (unsigned slot = 0; slot < NELEM(offsets); ++slot) {
            const uint32 address = port + offsets[slot];
            uint32 candidate;
            if (!cfp_get(address, &candidate) || (candidate == pattern && !cfp_write(address, 0)))
                return 0;
        }
    }
    return 1;
}

static int carbon_nqd_NQDDisposePixPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDisposePixPat", 0x16db0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDDisposePixPat(call);

    const uint32 handle = call->words[0];
    uint32 pattern;
    if (!nqd_offscreen_pixmap(handle, &pattern))
        return 0;
    uint16 kind = UINT16_MAX;
    if (pattern && !toolbox_utils_read_half(pattern, &kind))
        return 0;
    QDErr_H = CW(kind <= 3 ? noErr : paramErr);
    if (kind > 3)
        return 1;

    Handle source = SYN68K_TO_US_CHECK0(handle);
    const Byte state = HGetState(source);
    HLock(source);
    const unsigned fields[] = {2, 6, 0xa, 0x10};
    for (unsigned index = 0; index < NELEM(fields); ++index) {
        uint32 member;
        if (!cfp_get(pattern + fields[index], &member)) {
            HSetState(source, state);
            return 0;
        }
        if (!member)
            continue;
        if (index == 0) {
            if (!nqd_dispose_pixmap(member)) {
                HSetState(source, state);
                return 0;
            }
        }
        else
            DisposHandle(SYN68K_TO_US_CHECK0(member));
        if (!cfp_write(pattern + fields[index], 0)) {
            HSetState(source, state);
            return 0;
        }
    }
    const bool removed = nqd_clear_pattern_references(handle);
    HUnlock(source);
    DisposHandle(source);
    return removed;
}

static int nqd_recording_port(const ROMlib_carbon_reference* reference, uint32* globals, uint32* port)
{
    return nqd_companion_qd_globals(reference, globals) && *globals && cfp_get(*globals + 0xca, port) && *port;
}

static int carbon_nqd_NQDOpenRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOpenRgn", 0x19c68, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDOpenRgn(call);
    uint32 globals, port;
    if (!nqd_recording_port(&reference, &globals, &port))
        return 0;

    Handle recording = NewHandle(0x100);
    QDErr_H = MemErr;
    if (!cfp_write(globals + 0x36, US_TO_SYN68K(recording))) {
        if (recording)
            DisposHandle(recording);
        return 0;
    }
    if (!recording)
        return 1;
    if (!cfp_write(port + 0x60, 1) || !toolbox_utils_write_half(globals + 0x34, 0) ||
        !toolbox_utils_write_half(globals + 0x32, 0x100))
        return 0;
    return cfp_private(&reference, 0x3dd1c, NULL, 0, NULL);
}

static int carbon_nqd_NQDCloseRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDCloseRgn", 0x19320, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDCloseRgn(call);

    const uint32 output = call->words[0];
    QDErr_H = CW(output ? noErr : -0x2c1);
    if (!output)
        return 1;
    uint32 globals, port, active;
    if (!nqd_recording_port(&reference, &globals, &port) || !cfp_get(port + 0x60, &active))
        return 0;
    if (!active)
        return 1;

    uint32 handle;
    uint16 used, capacity;
    if (!cfp_get(globals + 0x36, &handle) || !toolbox_utils_read_half(globals + 0x34, &used) ||
        !toolbox_utils_read_half(globals + 0x32, &capacity) || !cfp_write(port + 0x60, 0))
        return 0;
    bool converted = cfp_private(&reference, 0x3d6bc, NULL, 0, NULL);
    int16 error = noErr;
    if (converted && capacity == 0x7fff)
        error = -500;
    else if (converted) {
        uint32 data, rows;
        converted = handle && cfp_get(handle, &data);
        if (converted) {
            const uint32 sort[] = {data, used / 4, 0};
            converted = cfp_private(&reference, 0x1926c, sort, NELEM(sort), NULL) &&
                        cfp_private(&reference, 0x19298, sort, 2, &rows);
            if (converted) {
                const uint32 build[] = {handle, rows, output};
                converted = cfp_private(&reference, 0x5474, build, NELEM(build), NULL);
            }
        }
    }
    if (handle)
        DisposHandle(SYN68K_TO_US_CHECK0(handle));
    QDErr_H = CW(error);
    return converted;
}

static int carbon_nqd_NQDOpenPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOpenPoly", 0x161ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDOpenPoly(call);

    uint32 globals, port;
    QDErr_H = CWC(noErr);
    if (!nqd_recording_port(&reference, &globals, &port) || !cfp_private(&reference, 0x3dd1c, NULL, 0, NULL))
        return 0;
    Handle recording = NewHandleClear(0x8a);
    QDErr_H = MemErr;
    call->words[0] = 0;
    if (!recording)
        return 1;
    const uint32 handle = US_TO_SYN68K(recording);
    uint32 body;
    if (!cfp_get(handle, &body) || !toolbox_utils_write_half(body, 10) || !cfp_write(globals + 0x28, handle) ||
        !toolbox_utils_write_half(globals + 0x26, 0x8a) || !cfp_write(port + 0x64, 1)) {
        cfp_write(globals + 0x28, 0);
        DisposHandle(recording);
        cfp_private(&reference, 0x3d6bc, NULL, 0, NULL);
        return 0;
    }
    call->words[0] = handle;
    return 1;
}

static int carbon_nqd_NQDClosePoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDClosePoly", 0x1628c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDClosePoly(call);

    uint32 globals, port, handle, data;
    QDErr_H = CWC(noErr);
    if (!nqd_recording_port(&reference, &globals, &port) || !cfp_get(globals + 0x28, &handle))
        return 0;
    if (!handle)
        return 1;
    uint16 length;
    if (!cfp_get(handle, &data) || !toolbox_utils_read_half(data, &length) || length < 10 || ((length - 10) & 3) ||
        !ROMlib_carbon_try_guest_memory(data, length, 1) || !cfp_write(port + 0x64, 0))
        return 0;

    if (length > 10) {
        int16 top = INT16_MAX, left = INT16_MAX, bottom = INT16_MIN, right = INT16_MIN;
        for (unsigned offset = 10; offset < length; offset += 4) {
            uint32 point;
            if (!cfp_get(data + offset, &point))
                return 0;
            const int16 v = point >> 16, h = point;
            top = MIN(top, v);
            left = MIN(left, h);
            bottom = MAX(bottom, v);
            right = MAX(right, h);
        }
        if (!toolbox_utils_write_half(data + 2, top) || !toolbox_utils_write_half(data + 4, left) ||
            !toolbox_utils_write_half(data + 6, bottom) || !toolbox_utils_write_half(data + 8, right))
            return 0;
    }

    if (!cfp_private(&reference, 0x3d6bc, NULL, 0, NULL))
        return 0;
    SetHandleSize(SYN68K_TO_US_CHECK0(handle), length);
    QDErr_H = MemErr;
    return 1;
}

static int nqd_current_device(uint32* handle, uint32* device)
{
    *device = 0;
    return cfp_get(0xcc8, handle) && (!*handle || cfp_get(*handle, device));
}

static int nqd_device_colors(uint32 pixmap, uint32* table, uint16* last)
{
    uint32 handle;
    return cfp_get(pixmap + 0x2a, &handle) && handle && cfp_get(handle, table) && *table &&
           toolbox_utils_read_half(*table + 6, last) && *last <= INT16_MAX;
}

static int nqd_color_to_index(const ROMlib_carbon_reference* reference, uint32 address, uint32* index)
{
    *index = 0;
    QDErr_H = CW(address ? noErr : paramErr);
    if (!address)
        return 1;
    uint32 handle, device, search;
    if (!nqd_current_device(&handle, &device))
        return 0;
    if (!device)
        return 1;
    _Alignas(8) RGBColor color;
    const uint32 color_address = US_TO_SYN68K(&color);
    if (!cfp_move(color_address, address, sizeof(color)) || !cfp_get(device + 0xc, &search))
        return 0;
    if (search) {
        _Alignas(8) uint32 candidate = 0;
        const uint32 arguments[] = {search, color_address, US_TO_SYN68K(&candidate)};
        uint32 found;
        if (!cfp_private(reference, 0x7c, arguments, NELEM(arguments), &found))
            return 0;
        if (found) {
            *index = CL(candidate);
            return 1;
        }
    }
    uint32 map_handle, map;
    uint16 device_type, depth;
    if (!cfp_get(handle, &device) || !device || !toolbox_utils_read_half(device + 4, &device_type) ||
        !cfp_get(device + 0x16, &map_handle) || !cfp_get(map_handle, &map) || !map ||
        !toolbox_utils_read_half(map + 0x20, &depth))
        return 0;
    if (device_type == 2) {
        const uint32 r = CW(color.red), g = CW(color.green), b = CW(color.blue);
        *index =
            depth == 32 ? ((r >> 8) << 16) | (g & 0xff00) | (b >> 8) : ((r >> 11) << 10) | ((g >> 11) << 5) | (b >> 11);
        return 1;
    }
    _Alignas(8) uint32 candidate = 0;
    const uint32 arguments[] = {color_address, US_TO_SYN68K(&candidate), handle};
    if (!cfp_private(reference, 0x124, arguments, NELEM(arguments), NULL))
        return 0;
    *index = CL(candidate);
    return 1;
}

static int nqd_index_to_color(uint32 index, uint32 output)
{
    QDErr_H = CW(output ? noErr : paramErr);
    if (!output)
        return 1;
    uint32 handle, device, map_handle, map;
    uint16 device_type, depth;
    if (!nqd_current_device(&handle, &device) || !device || !toolbox_utils_read_half(device + 4, &device_type) ||
        !cfp_get(device + 0x16, &map_handle) || !cfp_get(map_handle, &map) || !map ||
        !toolbox_utils_read_half(map + 0x20, &depth))
        return 0;
    if (device_type != 2) {
        uint32 table;
        uint16 last;
        if (!nqd_device_colors(map, &table, &last))
            return 0;
        return cfp_move(output, table + 10 + 8 * MIN(index, (uint32)last), 6);
    }
    const unsigned fields[] = {depth == 32 ? 16 : 10, depth == 32 ? 8 : 5, 0};
    for (unsigned channel = 0; channel < NELEM(fields); ++channel) {
        uint16 value = index >> fields[channel];
        if (depth == 32) {
            value &= 0xff;
            value = (value << 8) | value;
        }
        else {
            value &= 31;
            value = (value << 11) | (value << 6) | (value << 1) | (value >> 4);
        }
        if (!toolbox_utils_write_half(output + 2 * channel, value))
            return 0;
    }
    return 1;
}

static int carbon_nqd_NQDColor2Index(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDColor2Index", 0x360, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDColor2Index(call);
    const uint32 color = call->words[0];
    return nqd_color_to_index(&reference, color, &call->words[0]);
}

static int carbon_nqd_NQDIndex2Color(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDIndex2Color", 0x6f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDIndex2Color(call);
    return nqd_index_to_color(call->words[0], call->words[1]);
}

static int carbon_nqd_NQDRealColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDRealColor", 0xab8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDRealColor(call);

    const uint32 input = call->words[0];
    call->words[0] = 0;
    QDErr_H = CW(input ? noErr : paramErr);
    if (!input)
        return 1;
    uint32 index, handle, device, conversion, table;
    _Alignas(8) RGBColor rounded;
    if (!nqd_color_to_index(&reference, input, &index) || !nqd_current_device(&handle, &device))
        return 0;
    if (!device)
        return 1;
    uint16 resolution;
    if (!nqd_index_to_color(index, US_TO_SYN68K(&rounded)) || !cfp_get(device + 6, &conversion) ||
        !cfp_get(conversion, &table) || !toolbox_utils_read_half(table + 4, &resolution))
        return 0;
    const unsigned shift = (16 - resolution) & 63;
    if (shift >= 32) {
        call->words[0] = 1;
        return 1;
    }
    const RGBColor* color = ROMlib_carbon_try_guest_memory(input, sizeof *color, 0);
    if (!color)
        return 0;
    call->words[0] = ((uint32)CW(color->red) >> shift) == ((uint32)CW(rounded.red) >> shift) &&
                     ((uint32)CW(color->green) >> shift) == ((uint32)CW(rounded.green) >> shift) &&
                     ((uint32)CW(color->blue) >> shift) == ((uint32)CW(rounded.blue) >> shift);
    QDErr_H = CWC(noErr);
    return 1;
}

static int carbon_nqd_NQDGetMaxDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetMaxDevice", 0xe320, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 rectangle = call->words[0];
    call->words[0] = 0;
    QDErr_H = CW(rectangle ? noErr : paramErr);
    if (!rectangle)
        return 1;

    const Rect* area = ROMlib_carbon_try_guest_memory(rectangle, sizeof *area, 0);
    uint32 handle;
    int depth = 0;
    if (!area || !cfp_get(0x8a8, &handle))
        return 0;
    for (unsigned visited = 0; handle && visited < 0x10000; ++visited) {
        uint32 device;
        if (!cfp_get(handle, &device) || !device)
            return 0;
        const GDevice* info = ROMlib_carbon_try_guest_memory(device, sizeof *info, 0);
        if (!info)
            return 0;
        Rect overlap;
        if ((CW(info->gdFlags) & 0x8000) && C_SectRect((Rect*)&info->gdRect, (Rect*)area, &overlap)) {
            uint32 pixmap, pixels;
            uint16 candidate;
            if (!cfp_get(device + 0x16, &pixmap) || !cfp_get(pixmap, &pixels) ||
                !toolbox_utils_read_half(pixels + 0x20, &candidate))
                return 0;
            if ((int16)candidate > depth) {
                depth = (int16)candidate;
                call->words[0] = handle;
            }
        }
        if (!cfp_get(device + 0x1e, &handle))
            return 0;
    }
    return handle == 0;
}

static int carbon_nqd_NQDMapPoly(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMapPoly", 0x16470, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDMapPoly(call);

    const uint32 handle = call->words[0], source = call->words[1], destination = call->words[2];
    QDErr_H = CW(handle ? noErr : -0x2c2);
    if (!handle)
        return 1;
    const Rect* from = ROMlib_carbon_try_guest_memory(source, sizeof *from, 0);
    const Rect* into = ROMlib_carbon_try_guest_memory(destination, sizeof *into, 0);
    if (!from || !into || (int16)CW(from->top) >= (int16)CW(from->bottom) ||
        (int16)CW(from->left) >= (int16)CW(from->right) || (int16)CW(into->top) >= (int16)CW(into->bottom) ||
        (int16)CW(into->left) >= (int16)CW(into->right)) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!memcmp(from, into, sizeof *from))
        return 1;
    uint32 data;
    uint16 length;
    if (!cfp_get(handle, &data) || !toolbox_utils_read_half(data, &length) || length < 10 || ((length - 10) & 3) ||
        !ROMlib_carbon_try_guest_memory(data, length, 1))
        return 0;
    const uint32 arguments[] = {(length - 10) / 4 + 2, data + 2, source, destination};
    uint32 status;
    if (!cfp_private(&reference, 0xf6bc, arguments, NELEM(arguments), &status))
        return 0;
    QDErr_H = CW(status);
    return 1;
}

static int nqd_open_picture(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call, bool color)
{
    const uint32 input = call->words[0];
    call->words[0] = 0;
    QDErr_H = CW(input ? noErr : paramErr);
    if (!input)
        return 1;

    _Alignas(8) Byte header[32] = {0};
    _Alignas(8) Rect bounds = {0};
    const uint32 picture_header = US_TO_SYN68K(header), rectangle = US_TO_SYN68K(&bounds);
    if (color) {
        uint16 version;
        if (!cfp_move(picture_header + 6, input + 8, 8) || !cfp_move(picture_header + 14, input, 8) ||
            !toolbox_utils_read_half(input + 0x10, &version))
            return 0;
        if (version) {
            if (!cfp_move(picture_header + 2, input + 0x10, 4) || !cfp_move(picture_header + 22, input + 0x14, 4))
                return 0;
        }
        else if (!toolbox_utils_write_half(picture_header + 2, UINT16_MAX - 1))
            return 0;
        const unsigned axes[] = {0, 2};
        for (unsigned index = 0; index < NELEM(axes); ++index) {
            const unsigned axis = axes[index];
            uint16 start, end;
            uint32 resolution;
            if (!toolbox_utils_read_half(input + axis, &start) || !toolbox_utils_read_half(input + axis + 4, &end) ||
                !cfp_get(input + (axis ? 8 : 12), &resolution))
                return 0;
            const int64_t span = (int16)end - (int16)start;
            const int64_t dots = resolution ? span * 0x480000 / (int32)resolution : INT32_MAX;
            if (!toolbox_utils_write_half(rectangle + axis + 4, (uint16)dots))
                return 0;
        }
    }
    else {
        if (!cfp_move(rectangle, input, sizeof(bounds)) || !cfp_write(picture_header + 2, UINT32_MAX))
            return 0;
        const unsigned fields[] = {2, 0, 6, 4};
        for (unsigned index = 0; index < NELEM(fields); ++index) {
            uint16 coordinate;
            if (!toolbox_utils_read_half(input + fields[index], &coordinate) ||
                !cfp_write(picture_header + 6 + 4 * index, (uint32)coordinate << 16))
                return 0;
        }
    }
    const uint32 arguments[] = {color ? rectangle : input, color ? 0x2ff : 1, picture_header};
    return cfp_private(reference, 0x13db4, arguments, NELEM(arguments), &call->words[0]);
}

static int carbon_nqd_NQDOpenPicture(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOpenPicture", 0x142b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return reference.function ? nqd_open_picture(&reference, call, false) : carbon_NQDOpenPicture(call);
}

static int carbon_nqd_NQDOpenCPicture(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDOpenCPicture", 0x14194, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return reference.function ? nqd_open_picture(&reference, call, true) : carbon_NQDOpenCPicture(call);
}

static int carbon_nqd_NQDClosePicture(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDClosePicture", 0x11fa8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDClosePicture(call);

    QDErr_H = CWC(noErr);
    uint32 globals, port, handle, data;
    if (!nqd_companion_qd_globals(&reference, &globals) || !globals || !cfp_get(globals + 0xca, &port))
        return 0;
    if (!port)
        return 1;
    if (!cfp_get(port + 0x5c, &handle))
        return 0;
    if (!handle)
        return 1;
    const uint32 terminator = 0xff;
    uint32 bytes, picture;
    if (!cfp_private(&reference, 0x3d344, &terminator, 1, NULL) || !cfp_get(handle, &data) ||
        !cfp_get(data + 8, &bytes) || !cfp_get(data, &picture))
        return 0;
    if (bytes) {
        SetHandleSize(SYN68K_TO_US_CHECK0(picture), bytes);
        QDErr_H = MemErr;
        if (QDErr_H != CWC(noErr))
            return 1;
    }
    const unsigned resources[] = {0xc, 0x8c, 0x84, 0x88, 0x80};
    uint32 children[NELEM(resources)];
    for (unsigned index = 0; index < NELEM(resources); ++index)
        if (!cfp_get(data + resources[index], &children[index]))
            return 0;
    for (unsigned index = 0; index < NELEM(resources); ++index) {
        if (!children[index])
            continue;
        if (index < 2)
            DisposHandle(SYN68K_TO_US_CHECK0(children[index]));
        else if (!cfp_private(&reference, 0x3d6a4, &children[index], 1, NULL))
            return 0;
    }
    DisposHandle(SYN68K_TO_US_CHECK0(handle));
    const bool closed = cfp_write(port + 0x5c, 0) && cfp_private(&reference, 0x3d6bc, NULL, 0, NULL);
    QDErr_H = CWC(noErr);
    return closed;
}

static int carbon_nqd_NQDPicComment(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPicComment", 0x14344, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDPicComment(call);
    QDErr_H = CWC(noErr);
    uint32 globals, port, procedures, function;
    if (!nqd_recording_port(&reference, &globals, &port) || !cfp_get(port + 0x68, &procedures) ||
        !cfp_get(procedures ? procedures + 0x24 : 0x11c4, &function))
        return 0;
    const uint32 arguments[] = {function, 0xe80, (int16)call->words[0], (int16)call->words[1], call->words[2]};
    return function ? cfp_private(&reference, 0x3d554, arguments, NELEM(arguments), NULL) : carbon_NQDPicComment(call);
}

static int carbon_nqd_NQDStdComment(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdComment", 0x143b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return carbon_NQDStdComment(call);
    QDErr_H = CWC(noErr);
    uint32 globals, port, recording;
    if (!nqd_recording_port(&reference, &globals, &port) || !cfp_get(port + 0x5c, &recording))
        return 0;
    if (!recording)
        return 1;
    const uint32 data = call->words[2], kind = (uint16)call->words[0];
    const int16 size = call->words[1];
    uint32 opcode = size > 0 ? 0xa1 : 0xa0;
    if (size > 0 && !data) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!cfp_private(&reference, 0x3d344, &opcode, 1, NULL) || !cfp_private(&reference, 0x3d35c, &kind, 1, NULL))
        return 0;
    if (size <= 0)
        return 1;
    const uint32 bytes = size;
    if (!cfp_private(&reference, 0x3d35c, &bytes, 1, NULL))
        return 0;

    Handle payload = SYN68K_TO_US_CHECK0(data);
    const Byte state = HGetState(payload);
    HLock(payload);
    uint32 address;
    const bool have_data = cfp_get(data, &address);
    const uint32 arguments[] = {have_data ? address : 0, bytes};
    const bool recorded = have_data && cfp_private(&reference, 0x3d314, arguments, NELEM(arguments), NULL);
    HSetState(payload, state);
    return recorded;
}

static int nqd_initialize_device_map(const ROMlib_carbon_reference* reference, uint32 device, uint32 record,
                                     uint32 pixmap, int16 driver, uint32 mode)
{
    uint16 attributes;
    Byte cursor;
    uint32 base_address;
    if (!toolbox_utils_read_half(record + 0x14, &attributes) || !toolbox_utils_read_byte(0x8f3, &cursor) ||
        !cfp_get(pixmap, &base_address))
        return 0;
    const bool hide_cursor = !cursor && (attributes & 0x2000);
    if (hide_cursor && !cfp_import(reference, 0x3da64, "InterfaceLib", "HideCursor", NULL, 0, NULL))
        return 0;

    const uint32 configure[] = {record, (uint32)(int32)driver, mode};
    bool ok = toolbox_utils_write_half(record, (uint16)driver) &&
              (mode == UINT32_MAX || !driver || cfp_private(reference, 0xe400, configure, NELEM(configure), NULL)) &&
              toolbox_utils_read_half(record + 0x14, &attributes);
    if (ok) {
        const uint32 device_bounds = record + 0x22, image_bounds = pixmap + 6;
        ok = attributes & 0x400 ? cfp_move(image_bounds, device_bounds, 8) : cfp_move(device_bounds, image_bounds, 8);
    }

    uint32 clut, cursor_device;
    ok = ok && cfp_get(0xd66, &cursor_device);
    if (ok && cursor_device && cursor_device != UINT32_MAX) {
        const uint32 update[] = {base_address, pixmap};
        ok = (!(attributes & 0x800) || cfp_private(reference, 0xe738, update, NELEM(update), NULL)) &&
             toolbox_utils_read_byte(0x8f3, &cursor);
        if (ok && !cursor) {
            ok = cfp_import(reference, 0x3da7c, "InterfaceLib", "AllocCursor", NULL, 0, NULL) &&
                 cfp_import(reference, 0x3da94, "InterfaceLib", "ShowCursor", NULL, 0, NULL);
        }
    }
    return ok && cfp_get(0xdc8, &clut) &&
           (clut == UINT32_MAX ||
            cfp_import(reference, 0x3daac, "InterfaceLib", "RestoreDeviceClut", &device, 1, NULL));
}

static int carbon_nqd_NQDInitGDevice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInitGDevice", 0xe890, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return 0;

    const uint32 device = call->words[2], mode = call->words[1];
    const int16 driver = call->words[0];
    uint32 record = 0;
    if (device && !cfp_get(device, &record))
        return 0;
    if (!record) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    QDErr_H = CWC(noErr);

    uint32 original_device;
    if (!cfp_get(0xcc8, &original_device))
        return 0;
    Handle device_handle = SYN68K_TO_US_CHECK0(device);
    const Byte state = HGetState(device_handle);
    HLock(device_handle);
    uint32 map;
    bool initialized = cfp_get(device, &record) && cfp_get(record + 0x16, &map);
    if (initialized && map) {
        Handle map_handle = SYN68K_TO_US_CHECK0(map);
        const Byte map_state = HGetState(map_handle);
        HLock(map_handle);
        uint32 pixmap;
        initialized = cfp_get(map, &pixmap) &&
                      (!pixmap || nqd_initialize_device_map(&reference, device, record, pixmap, driver, mode));
        HSetState(map_handle, map_state);
    }
    HSetState(device_handle, state);
    return cfp_write(0xcc8, original_device) && initialized;
}

static int nqd_misc_add_record(const ROMlib_carbon_reference* reference, uint32 parameters, uint32 head, bool callback,
                               uint32* result, int16* error)
{
    const uint32 size = callback ? 0x1c : 0x14;
    if (callback) {
        if (!cfp_write(parameters, 0x100))
            return 0;
    }
    else if (!cfp_clear(parameters + 0x10, 8))
        return 0;

    uint32 record, previous;
    if (!cfp_import(reference, 0x3daf4, "InterfaceLib", "NewPtr", &size, 1, &record))
        return 0;
    if (!record) {
        const int16 memory_error = (int16)CW(MemErr);
        if (callback)
            *result = (uint32)(int32)memory_error;
        else {
            *result = UINT32_MAX;
            *error = memory_error;
        }
        return 1;
    }
    bool ok = cfp_get(head, &previous);
    if (ok && callback)
        ok = cfp_move(record + 4, parameters + 4, 16) && cfp_write(record + 0x18, previous);
    else if (ok) {
        ok = cfp_move(record + 4, parameters + 8, 8) && cfp_move(record, parameters, 4) &&
             cfp_move(record + 0x10, parameters + 4, 4) && cfp_write(record + 0xc, previous) &&
             cfp_write(parameters + 0x10, record + 4) && cfp_write(parameters + 0x14, record);
    }
    if (ok)
        ok = cfp_write(head, record);
    if (!ok) {
        cfp_import(reference, 0x3dcbc, "InterfaceLib", "DisposePtr", &record, 1, NULL);
        return 0;
    }
    return 1;
}

static int nqd_misc_remove_record(const ROMlib_carbon_reference* reference, uint32 parameters, uint32 head,
                                  bool callback, uint32* result)
{
    uint32 record, wanted, identifier = 0, link = head;
    const uint32 next_offset = callback ? 0x18 : 0xc;
    if (!cfp_get(head, &record) || !cfp_get(parameters + (callback ? 4 : 0x14), &wanted) ||
        (callback && !cfp_get(parameters + 8, &identifier)))
        return 0;
    while (record) {
        uint32 value = record, tag = identifier, next;
        if (!cfp_get(record + next_offset, &next) ||
            (callback && (!cfp_get(record + 4, &value) || !cfp_get(record + 8, &tag))))
            return 0;
        if (value == wanted && tag == identifier) {
            if (!cfp_write(link, next) ||
                !cfp_import(reference, 0x3dcbc, "InterfaceLib", "DisposePtr", &record, 1, NULL))
                return 0;
            if (!callback)
                return cfp_write(parameters + 0x10, 0);
            *result = (uint32)(int32)(int16)CW(MemErr);
            return 1;
        }
        link = record + next_offset;
        if (next == record)
            return 0;
        record = next;
    }
    *result = UINT32_MAX;
    return 1;
}

static int nqd_misc_swap_dispatch_slots(uint32 table, uint32 sizes)
{
    for (unsigned index = 0; index < 7; ++index) {
        uint32 count;
        if (!cfp_get(sizes + 4 * index, &count))
            return 0;
        if ((int32)count < 2)
            continue;
        uint32 first;
        if (count > UINT32_MAX / 12 || !cfp_get(table + 4 * index, &first))
            return 0;
        const uint32 last = first + 12 * (count - 1);
        _Alignas(16) Byte temporary[12];
        const uint32 buffer = US_TO_SYN68K(temporary);
        if (last < first || !cfp_move(buffer, first, sizeof(temporary)) || !cfp_move(first, last, sizeof(temporary)) ||
            !cfp_move(last, buffer, sizeof(temporary)))
            return 0;
    }
    return 1;
}

static int nqd_misc_override_implementation(const ROMlib_carbon_reference* reference, uint32 toc, uint32 data,
                                            uint32* result)
{
    uint32 procedure, selector, functions;
    if (!cfp_get(data + 4, &procedure) || !cfp_get(data + 8, &selector) || !cfp_get(toc - 0x524, &functions))
        return 0;
    _Alignas(16) uint32 args[] = {CL(functions), 0, CL(selector)};
    const uint32 address = US_TO_SYN68K(args);
    if (procedure != toc + 0x19c) {
        const uint32 parameters[] = {address, procedure};
        return cfp_private(reference, 0xfe70, parameters, NELEM(parameters), result);
    }
    if (selector > 6) {
        *result = UINT32_MAX;
        return 1;
    }
    uint32 complete;
    do {
        if (!cfp_private(reference, 0xfadc, &address, 1, &complete))
            return 0;
    } while (!complete);
    return 1;
}

static int nqd_misc_dispatch(const ROMlib_carbon_reference* reference, uint32 selector, uint32 data, uint32 toc,
                             uint32* result, int16* error)
{
    uint32 slot, state, sizes;
    switch (selector) {
    case 0:
        return cfp_write(data, 0x100);
    case 1:
        return cfp_move(data + 4, toc - 0x520, 4);
    case 2:
    case 6:
    case 7:
    case 8:
        if (!cfp_get(toc - 0x4fc, &slot) || !cfp_get(slot, &state))
            return 0;
        if ((state == 0) != (selector == 8)) {
            *result = UINT32_MAX;
            return 1;
        }
        if (selector == 8)
            return cfp_get(toc - 0x504, &sizes) && nqd_misc_swap_dispatch_slots(toc + 0x2174, sizes) &&
                   cfp_write(slot, 1);
        if (selector == 2)
            return nqd_misc_override_implementation(reference, toc, data, result);
        if (selector == 6) {
            const uint32 query[] = {data, 0};
            return cfp_private(reference, 0xfe70, query, NELEM(query), result);
        }
        return cfp_private(reference, 0xfadc, &data, 1, result);
    case 3:
    case 4:
    case 9:
    case 10: {
        const bool callback = selector >= 9;
        if (!cfp_get(toc - (callback ? 0x500 : 0x870), &slot))
            return 0;
        return selector == 3 || selector == 9 ? nqd_misc_add_record(reference, data, slot, callback, result, error)
                                              : nqd_misc_remove_record(reference, data, slot, callback, result);
    }
    case 5:
        return cfp_get(data + 0x14, &slot) && cfp_move(slot + 4, data + 8, 8);
    case 11:
    case 12:
        return cfp_private(reference, selector == 11 ? 0x106f8 : 0x107b4, &data, 1, result);
    default:
        *result = UINT32_MAX;
        return 1;
    }
}

static int carbon_nqd_NQDNQDMisc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDNQDMisc", 0x10868, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return 0;

    const uint32 selector = call->words[0], data = call->words[1], toc = US_TO_SYN68K(reference.toc);
    call->words[0] = 0;
    QDErr_H = CWC(noErr);
    if (!data) {
        QDErr_H = CWC(paramErr);
        return 1;
    }

    int16 error = noErr;
    const bool handled = nqd_misc_dispatch(&reference, selector, data, toc, &call->words[0], &error);
    QDErr_H = CW(error);
    return handled;
}

static int carbon_nqd_QDNativeDeviceLoop(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("QDNativeDeviceLoop", 0x1c0c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!reference.function)
        return 0;

    const uint32 region = call->words[0], callback = call->words[1], user_data = call->words[2];
    QDErr_H = CWC(noErr);
    if (!callback) {
        QDErr_H = CWC(paramErr);
        return 1;
    }

    uint32 device, main_device, record, next;
    if (!cfp_get(0xcc8, &device) || !cfp_get(0x8a4, &main_device))
        return 0;
    const uint32 previous_device = device;
    if (device == main_device && !cfp_get(0x8a8, &device))
        return 0;
    if (!device || !cfp_get(device, &record) || !cfp_get(record + 0x1e, &next))
        return 0;
    if (next)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    RgnHandle temporary = NULL;
    if (!region) {
        Rect bounds;
        uint32 display;
        if (!previous_device || !cfp_get(previous_device, &display))
            return 0;
        const void* destination_bounds = ROMlib_carbon_guest_memory(display + 0x22, sizeof(bounds), 0);
        if (!destination_bounds)
            return 0;
        memcpy(&bounds, destination_bounds, sizeof(bounds));
        temporary = NewRgn();
        if (!temporary) {
            QDErr_H = MemErr;
            return 1;
        }
        RectRgn(temporary, &bounds);
    }

    uint32 map, pixels;
    uint16 depth, flags;
    const bool complete = cfp_get(record + 0x16, &map) && cfp_get(map, &pixels) &&
                          toolbox_utils_read_half(pixels + 0x20, &depth) &&
                          toolbox_utils_read_half(record + 0x14, &flags);
    bool drawn = false;
    if (complete) {
        const uint32 draw[] = {(uint32)(int32)(int16)depth, (uint32)(int32)(int16)flags, device, user_data};
        drawn = cfp_callback(callback, draw, NELEM(draw), NULL);
    }
    if (temporary)
        DisposeRgn(temporary);
    return drawn;
}

static int nqd_companion_apply_pixpat(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                      void (*apply)(PixPatHandle))
{
    uint32 data;
    uint16 type;
    const uint32 handle = call->words[0];
    if (!handle || (cfp_get(handle, &data) && !data)) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!cfp_get(handle, &data) || !toolbox_utils_read_half(data, &type))
        return 0;
    if (type > 3) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    const PixPatHandle pattern = nqd_companion_draw_pixpat(handle);
    if (!thePort || !pattern)
        return nqd_companion_saved(reference, call);
    QDErr_H = CWC(noErr);
    apply(pattern);
    return 1;
}

static int carbon_nqd_NQDBackPixPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDBackPixPat", 0x165b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_apply_pixpat(call, &reference, C_BackPixPat);
}

static int carbon_nqd_NQDPenPixPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPenPixPat", 0x18770, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return nqd_companion_apply_pixpat(call, &reference, C_PenPixPat);
}

static int carbon_nqd_NQDInvertColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDInvertColor", 0x890, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    RGBColor* color = ROMlib_carbon_guest_memory(call->words[0], sizeof *color, 1);
    if (!color)
        return 0;
    const GDHandle device = MR(TheGDevice);
    if (device && STARH(device) && GD_COMP_PROC(device))
        return nqd_companion_saved(&reference, call);
    C_InvertColor(color);
    QDErr_H = CWC(noErr);
    return 1;
}

static int carbon_nqd_NQDPtToAngle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDPtToAngle", 0x11104, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[2]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    Rect* bounds = ROMlib_carbon_guest_memory(call->words[0], sizeof *bounds, 0);
    INTEGER* angle = ROMlib_carbon_guest_memory(call->words[2], sizeof *angle, 1);
    if (!bounds || !angle)
        return 0;
    QDErr_H = CWC(noErr);
    C_PtToAngle(bounds, font_manager_companion_point(call->words[1]), angle);
    return 1;
}

static int carbon_nqd_NQDGetCPixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetCPixel", 0xf0b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[2];
    QDErr_H = CW(output ? noErr : paramErr);
    if (!output)
        return 1;
    RGBColor* color = ROMlib_carbon_guest_memory(output, sizeof *color, 1);
    if (!color)
        return 0;
    C_GetCPixel((int16)call->words[0], (int16)call->words[1], color);
    return 1;
}

static int carbon_nqd_NQDGetPixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDGetPixel", 0xf1e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    QDErr_H = CWC(noErr);
    call->words[0] = thePort && C_GetPixel((int16)call->words[0], (int16)call->words[1]);
    return 1;
}

static int carbon_nqd_NQDSetCPixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDSetCPixel", 0x113f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[2];
    QDErr_H = CW(input ? noErr : paramErr);
    if (!input || !thePort)
        return 1;
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    RGBColor* color = ROMlib_carbon_guest_memory(input, sizeof *color, 0);
    if (!color)
        return 0;
    const GrafPtr port = thePort;
    const INTEGER mode = PORT_PEN_MODE_X(port);
    C_SetCPixel((int16)call->words[0], (int16)call->words[1], color);
    PORT_PEN_MODE_X(port) = mode;
    return 1;
}

static int carbon_nqd_NQDMapRgn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMapRgn", 0x19984, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0]) {
        QDErr_H = CW(-705);
        return 1;
    }
    const RgnHandle region = nqd_companion_draw_region(call->words[0]);
    Rect* source = ROMlib_carbon_guest_memory(call->words[1], sizeof *source, 0);
    Rect* destination = ROMlib_carbon_guest_memory(call->words[2], sizeof *destination, 0);
    if (!region || !source || !destination)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_MapRgn(region, source, destination);
    return 1;
}

static int carbon_nqd_NQDDrawPicture(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDDrawPicture", 0x13794, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 data;
    const uint32 picture = call->words[0];
    if (!picture || (cfp_get(picture, &data) && !data)) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    PicHandle handle = ROMlib_carbon_guest_memory(picture, sizeof *handle, 1);
    Rect* bounds = ROMlib_carbon_guest_memory(call->words[1], sizeof *bounds, 0);
    if (!handle || !bounds)
        return 0;
    QDErr_H = CWC(noErr);
    C_DrawPicture(handle, bounds);
    return 1;
}

static int carbon_nqd_NQDMakeRGBPat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDMakeRGBPat", 0x17e78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0]) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    PixPatHandle pattern = nqd_companion_draw_pixpat(call->words[0]);
    RGBColor* color = ROMlib_carbon_guest_memory(call->words[1], sizeof *color, 0);
    if (!pattern || !color)
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_MakeRGBPat(pattern, color);
    QDErr_H = CW(MemError());
    return 1;
}

static int carbon_nqd_NQDStdLine(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdLine", 0x1ae4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!thePort)
        return nqd_companion_saved(&reference, call);
    if (!nqd_companion_drawing_port())
        return nqd_companion_saved(&reference, call);
    QDErr_H = CWC(noErr);
    C_StdLine(font_manager_companion_point(call->words[0]));
    return 1;
}

static int carbon_nqd_NQDStdPutPic(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = nqd_companion_reference("NQDStdPutPic", 0x147a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0];
    const int16 count = call->words[1];
    if (!source || count < 0) {
        QDErr_H = CWC(paramErr);
        return 1;
    }
    QDErr_H = CWC(noErr);
    if (!thePort || !PORT_PIC_SAVE(thePort) || !count)
        return 1;
    Ptr bytes = ROMlib_carbon_guest_memory(source, count, 0);
    if (!bytes)
        return 0;
    C_StdPutPic(bytes, count);
    return 1;
}

#endif
