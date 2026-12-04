/*+===================================================================
  File:      date_time_cache.h

  Summary:   System 9 international date cache initialization.

  Origin:    System 9 DateTimeUtils fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DATE_TIME_CACHE_H
#define ROMAW_CARBON_DATE_TIME_CACHE_H

static int carbon_date_cache_write_byte(uint32 address, Byte value)
{
    Byte* field = ROMlib_carbon_try_guest_memory(address, sizeof value, 1);
    if (!field)
        return 0;
    *field = value;
    return 1;
}

static int carbon_date_cache_fields(const ROMlib_carbon_reference* reference, uint32 output, uint32 source,
                                    uint32 space, uint32 table)
{
    if (table == 0) {
        const uint32 am[] = {source + 0x10, output + 0x16a, 4, 1, space};
        const uint32 pm[] = {source + 0xc, output + 0x17a, 4, 1, space};
        const uint32 suffix[] = {source + 0x15, output + 0x18a, 1, 1, space};
        Byte first, second, separator;
        return cfp_private(reference, 0x1efc, am, NELEM(am), NULL) &&
               cfp_private(reference, 0x1efc, pm, NELEM(pm), NULL) &&
               cfp_private(reference, 0x1efc, suffix, NELEM(suffix), NULL) &&
               toolbox_utils_read_byte(source + 0x14, &first) &&
               toolbox_utils_read_byte(source + 9, &second) &&
               toolbox_utils_read_byte(source + 7, &separator) &&
               carbon_date_cache_write_byte(output + 0x19a, first) &&
               carbon_date_cache_write_byte(output + 0x19b, second) &&
               carbon_date_cache_write_byte(output + 0x19e, separator);
    }

    Byte order, separator;
    if (!toolbox_utils_read_byte(source + 0x131, &order) ||
        !toolbox_utils_read_byte(source + 0x133, &separator))
        return 0;
    Byte mode = 1;
    if (order != UINT8_MAX) {
        int32 mode_bits = (int8)order;
        while ((mode_bits & 3) == 1 || (mode_bits & 3) == 2)
            mode_bits >>= 2;
        mode = (mode_bits & 3) == 3 ? 2 : 0;
    }
    const uint32 months[] = {output + 0xaa, source + 0x70, 12, space};
    const uint32 weekdays[] = {output + 0x3a, source, 7, space};
    return carbon_date_cache_write_byte(output + 0x19f, mode) &&
           carbon_date_cache_write_byte(output + 0x1a0, separator) &&
           cfp_private(reference, 0x2050, months, NELEM(months), NULL) &&
           cfp_private(reference, 0x2050, weekdays, NELEM(weekdays), NULL);
}

static int carbon_date_cache__InitDateCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("DateTimeUtils", "__InitDateCache", &reference))
        return 0;
    const uint32 output = call->words[0];
    if (reference.code_offset != 0x20cc || reference.code_size != 0x3520 || !reference.toc ||
        reference.toc_offset != 0xa0 || reference.toc_size != 0x1dc ||
        !ROMlib_carbon_try_guest_memory(output, 0x1e6, 1))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 script, spacing;
    if (!cfp_import(&reference, 0x3388, "InterfaceLib", "IntlScript", NULL, 0, &script))
        return 0;
    const uint32 variable[] = {script, 6};
    if (!cfp_import(&reference, 0x33a0, "InterfaceLib", "GetScriptVariable", variable, NELEM(variable), &spacing))
        return 0;
    Byte space = 0x20;
    if (spacing) {
        _Alignas(16) Byte character[256] = {0};
        const uint32 lookup[] = {script, 1, US_TO_SYN68K(character)};
        if (!cfp_private(&reference, 0x1e30, lookup, NELEM(lookup), &spacing))
            return 0;
        space = spacing ? character[1] : 0xa0;
    }

    _Alignas(16) uint32 seconds[2] = {0};
    const uint32 current = US_TO_SYN68K(&seconds[1]);
    uint32 date[] = {US_TO_SYN68K(seconds), output + 2};
    if (!cfp_import(&reference, 0x32c8, "InterfaceLib", "GetDateTime", &current, 1, NULL) ||
        !cfp_import(&reference, 0x3370, "InterfaceLib", "LongSecondsToDate", date, NELEM(date), NULL))
        return 0;
    seconds[0] = seconds[1] = 0;
    date[1] = output + 0x1e;
    if (!cfp_import(&reference, 0x3370, "InterfaceLib", "LongSecondsToDate", date, NELEM(date), NULL))
        return 0;

    for (uint32 table = 0; table < 2; ++table) {
        uint32 handle, status, source;
        if (!cfp_import(&reference, 0x33b8, "InterfaceLib", "GetIntlResource", &table, 1, &handle) ||
            !cfp_import(&reference, 0x33d0, "InterfaceLib", "ResError", NULL, 0, &status))
            return 0;
        if (status) {
            call->words[0] = (int16)status;
            return 1;
        }
        if (!handle || (table == 0 && !cfp_get(handle, &source)) ||
            !cfp_import(&reference, 0x33e8, "InterfaceLib", "HLock", &handle, 1, NULL))
            return 0;
        const int filled = (table == 0 || cfp_get(handle, &source)) && source &&
                           carbon_date_cache_fields(&reference, output, source, (int8)space, table);
        if (!cfp_import(&reference, 0x3400, "InterfaceLib", "HUnlock", &handle, 1, NULL) || !filled)
            return 0;
    }

    _Alignas(16) Byte tokens[32] = {0};
    if (!cfp_write(output + 0x1aa, US_TO_SYN68K(tokens)) || !cfp_write(output + 0x1ae, 2) ||
        !cfp_write(output + 0x1b2, 0) || !cfp_write(output + 0x1c2, 0))
        return 0;
    for (uint32 offset = 0x1c6; offset <= 0x1e0; offset += 2) {
        if (!toolbox_utils_write_half(output + offset, 0x7f))
            return 0;
    }
    const uint32 table = 4, tokenize = output + 0x1a2;
    uint32 handle, status;
    if (!cfp_import(&reference, 0x33b8, "InterfaceLib", "GetIntlResource", &table, 1, &handle) ||
        !cfp_write(output + 0x1e2, handle) || !cfp_write(tokenize, output + 0x19a) ||
        !cfp_write(output + 0x1a6, 2) ||
        !cfp_import(&reference, 0x3418, "InterfaceLib", "IntlTokenize", &tokenize, 1, &status))
        return 0;
    if (status) {
        call->words[0] = (uint32)-32768;
        return 1;
    }
    if (!toolbox_utils_write_half(output + 0x19a, ((uint16)tokens[0] << 8) | tokens[1]) ||
        !cfp_write(output + 0x1ae, 32) ||
        !toolbox_utils_write_half(output + 0x19c, ((uint16)tokens[14] << 8) | tokens[15]))
        return 0;
    call->words[0] = 0;
    return 1;
}

#endif
