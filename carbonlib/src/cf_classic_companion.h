/*+===================================================================
  File:      cf_classic_companion.h

  Summary:   Native entry points specific to the System 9 CoreFoundation fragment.

  Classes:   None.

  Functions: Private Classic CoreFoundation PowerPC frame handlers.

  Origin:    System 9 CoreFoundationLib date, tree, markup and encoding exports.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_CF_CLASSIC_COMPANION_H
#define ROMAW_CARBON_CF_CLASSIC_COMPANION_H

static int cf_classic_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("CoreFoundationLib", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x3f870 && ref->toc && !ref->toc_offset &&
        ref->toc_size == 0x5564)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int cf_classic_tree_matches(uint32 node, uint32 info, bool* matches)
{
    uint32 value, compare, equal;
    if (node > UINT32_MAX - 0x2b || !cfp_get(node + 0x18, &value))
        return 0;
    *matches = info == value;
    if (*matches)
        return 1;
    if (!cfp_get(node + 0x28, &compare))
        return 0;
    if (compare) {
        const uint32 args[] = {info, value};
        if (!cfp_callback(compare, args, NELEM(args), &equal))
            return 0;
        *matches = (uint8)equal != 0;
    }
    return 1;
}

static int cf_classic_find_tree(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32 first_link)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 root = call->words[0], info = call->words[1];
    uint32 node;
    if (!root || root > UINT32_MAX - 0x10 || !cfp_get(root + first_link, &node))
        return 0;
    for (uint32 fuel = 0x100000; node && fuel; --fuel) {
        bool matches;
        if (!cf_classic_tree_matches(node, info, &matches))
            return 0;
        if (matches) {
            call->words[0] = node;
            return 1;
        }
        if (!cfp_get(node + 0x0c, &node))
            return 0;
    }
    if (node)
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_cf_classic_CFTreeFindNextSibling(ROMlib_carbon_ppc_frame* call)
{
    return cf_classic_find_tree(call, "CFTreeFindNextSibling", 0x14c7c, 0x0c);
}

static int carbon_cf_classic_CFTreeFindFirstChild(ROMlib_carbon_ppc_frame* call)
{
    return cf_classic_find_tree(call, "CFTreeFindFirstChild", 0x14cf8, 0x10);
}

static int cf_classic_search_subtree(uint32 node, uint32 info, uint32 depth, uint32* budget, uint32* found)
{
    bool matches;
    if (!depth || !*budget || !cf_classic_tree_matches(node, info, &matches))
        return 0;
    --*budget;
    if (matches) {
        *found = node;
        return 1;
    }
    uint32 child;
    if (!cfp_get(node + 0x10, &child))
        return 0;
    while (child) {
        if (!cf_classic_search_subtree(child, info, depth - 1, budget, found))
            return 0;
        if (*found)
            return 1;
        if (!cfp_get(child + 0x0c, &child))
            return 0;
    }
    return 1;
}

static int carbon_cf_classic_CFTreeFind(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference("CFTreeFind", 0x14d74, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 budget = 0x100000, found = 0;
    if (!call->words[0] || !cf_classic_search_subtree(call->words[0], call->words[1], 512, &budget, &found))
        return 0;
    call->words[0] = found;
    return 1;
}

static int carbon_cf_classic_CFGregorianDateValidate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference("CFGregorianDateValidate", 0x15864, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const int32 year = (int32)call->words[0];
    const uint32 fields = call->words[1];
    const unsigned month = fields >> 24, day = (fields >> 16) & 255;
    const unsigned hour = (fields >> 8) & 255, minute = fields & 255;
    if (year <= 0 || month < 1 || month > 12 || day < 1 || day > 31 || hour >= 24 || minute >= 60) {
        call->words[0] = 0;
        return 1;
    }
    const uint64 seconds_bits = ((uint64)call->words[2] << 32) | call->words[3];
    if ((seconds_bits >> 52 & 0x7ff) == 0x7ff || (call->fpscr & 0xf8))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    double seconds;
    memcpy(&seconds, &seconds_bits, sizeof seconds);
    static const unsigned days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const int32 relative = year - 2000;
    const int32 century_position = relative % 400;
    const bool leap =
        relative % 4 == 0 && century_position != 100 && century_position != 200 && century_position != 300;
    call->words[0] = seconds >= 0 && seconds < 60 && day <= days[month - 1] + (month == 2 && leap);
    return 1;
}

static int carbon_cf_classic_CFXMLParserSetContext(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference("CFXMLParserSetContext", 0x1d448, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return call->words[0] && call->words[0] <= UINT32_MAX - 0x63 && cfp_write(call->words[0] + 0x60, call->words[1]);
}

static int carbon_cf_classic_CFXMLParserSetCallBacks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference("CFXMLParserSetCallBacks", 0x1d458, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 parser = call->words[0], callbacks = call->words[1];
    if (!parser || parser > UINT32_MAX - 0x5f || !callbacks)
        return 0;
    return cfp_move(parser + 0x48, callbacks, 24);
}

static int cf_classic_xml_tree_value(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, unsigned field)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 tree = call->words[0], description;
    if (!tree || tree > UINT32_MAX - 0x1b || !cfp_get(tree + 0x18, &description))
        return 0;
    if (field == 0) {
        call->words[0] = description;
        return 1;
    }
    return description && description <= UINT32_MAX - 7 && cfp_get(description + field - 1, &call->words[0]);
}

static int carbon_cf_classic_CFXMLTreeGetDescription(ROMlib_carbon_ppc_frame* call)
{
    return cf_classic_xml_tree_value(call, "CFXMLTreeGetDescription", 0x1ff2c, 0);
}

static int carbon_cf_classic_CFXMLTreeGetDataType(ROMlib_carbon_ppc_frame* call)
{
    return cf_classic_xml_tree_value(call, "CFXMLTreeGetDataType", 0x1ff58, 1);
}

static int carbon_cf_classic_CFXMLTreeGetString(ROMlib_carbon_ppc_frame* call)
{
    return cf_classic_xml_tree_value(call, "CFXMLTreeGetString", 0x1ff88, 5);
}

static int carbon_cf_classic_CFNumberOfCharsInUTF8Bytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = cf_classic_reference("CFNumberOfCharsInUTF8Bytes", 0x320f4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0], length = call->words[1];
    if (!length) {
        call->words[0] = 0;
        return 1;
    }
    if (!address || length > UINT32_MAX - address)
        return 0;
    const Byte* bytes = ROMlib_carbon_try_guest_memory(address, length, 0);
    if (!bytes)
        return 0;
    const Byte* widths = (const Byte*)ref.toc + 0x2f5c;
    uint32 count = 0, at = 0;
    while (at < length) {
        ++count;
        const unsigned width = 1 + widths[bytes[at]];
        if (width >= length - at)
            break;
        at += width;
    }
    call->words[0] = count;
    return 1;
}

#endif
