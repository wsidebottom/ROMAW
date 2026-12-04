/*+===================================================================
  File:      dates_companion.h

  Summary:   Native Date and time entries for the System 9 DateTimeUtils fragment.

  Classes:   None.

  Functions: Private DateTimeUtils PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 DateTimeUtils PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DATES_COMPANION_H
#define ROMAW_CARBON_DATES_COMPANION_H

static int dates_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                     ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("DateTimeUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3520 && reference->toc &&
        reference->toc_offset == 0xa0 && reference->toc_size == 0x1dc)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int dates_companion_to_seconds(uint32 record, uint32 output)
{
    uint16 raw[6];
    const void* input = ROMlib_carbon_guest_memory(record, sizeof(raw), 0);
    if (!input)
        return 0;
    memcpy(raw, input, sizeof(raw));
    const int year = (int16_t)CW(raw[0]);
    int month = (int16_t)(CW(raw[1]) - 1);
    const uint16 days_before_year = ((uint16)(year - 1904) * 1461u + 3) / 4;
    int days = days_before_year + (int16_t)CW(raw[2]) - 1;
    if (month > 1) {
        month -= 2;
        days += year % 4 == 0 ? 60 : 59;
    }
    days += (3917 * month + 52) / 128;
    const int time = (int16_t)CW(raw[3]) * 3600 + (int16_t)CW(raw[4]) * 60 + (int16_t)CW(raw[5]);
    return cfp_write(output, (uint16)days * UINT32_C(86400) + (uint32)time);
}

static int dates_companion_from_seconds(uint32 seconds, uint32 output)
{
    const uint32 days = seconds / 86400;
    const uint32 time = seconds % 86400;
    const uint32 year = 1904 + days * 4 / 1461;
    uint32 day_of_year = (days * 4 % 1461) / 4;
    const uint32 days_through_february = year % 4 == 0 ? 60 : 59;
    uint32 month = 1;
    if (day_of_year >= days_through_february) {
        month = 3;
        day_of_year -= days_through_february;
    }
    const uint32 scaled_days = day_of_year * 128 + 71;
    const uint32 month_index = scaled_days / 3919;
    const uint16 fields[] = {
        CW(year),      CW(month + month_index), CW((scaled_days % 3919) / 128 + 1), CW(time / 3600), CW(time / 60 % 60),
        CW(time % 60), CW((days + 5) % 7 + 1)};
    void* target = ROMlib_carbon_guest_memory(output, sizeof(fields), 1);
    if (!target)
        return 0;
    memcpy(target, fields, sizeof(fields));
    return 1;
}

static int dates_companion_read(const ROMlib_carbon_reference* reference, uint32 output, uint32* result)
{
    uint32 seconds;
    if (!cfp_private(reference, 0x2ff4, NULL, 0, result) || !cfp_get(0x20c, &seconds) || !cfp_write(output, seconds))
        return 0;
    *result = *result ? (uint32)-85 : 0;
    return 1;
}

static int dates_companion_set(const ROMlib_carbon_reference* reference, uint32 seconds, uint32* result)
{
    if (!cfp_write(0x20c, seconds) || !cfp_private(reference, 0x30d0, NULL, 0, result))
        return 0;
    if (*result) {
        *result = (uint32)-86;
        return 1;
    }
    _Alignas(8) uint32 readback;
    const uint32 output = US_TO_SYN68K(&readback);
    if (!cfp_private(reference, 0x3280, &output, 1, result))
        return 0;
    if (!*result && CL(readback) != seconds)
        *result = (uint32)-86;
    return 1;
}

static int dates_companion_format(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call, bool date,
                                  bool long_date, bool default_resource)
{
    _Alignas(8) uint16 record[14];
    const uint32 convert[] = {call->words[0], US_TO_SYN68K(record)};
    if (!cfp_private(reference, long_date ? 0x3370 : 0x32e0, convert, NELEM(convert), NULL))
        return 0;
    const uint32 output = call->words[2];
    Byte* length = ROMlib_carbon_guest_memory(output, 1, 1);
    if (!length)
        return 0;
    *length = 0;
    const uint32 form = date ? (int32_t)(int8_t)call->words[1] : (Byte)call->words[1];
    const uint32 lookup[] = {default_resource ? 0 : call->words[3], date && form != 0};
    uint32 resource;
    if (!cfp_private(reference, 0x1214, lookup, NELEM(lookup), &resource))
        return 0;
    if (!resource)
        return 1;
    const uint32 fields = US_TO_SYN68K(record + (long_date ? 1 : 0));
    if (date && !form) {
        const uint32 format[] = {resource, fields, output};
        return cfp_private(reference, 0x163c, format, NELEM(format), NULL);
    }
    const uint32 format[] = {resource, fields, form, output};
    return cfp_private(reference, date ? 0x1bc8 : 0x142c, format, NELEM(format), NULL);
}

static int carbon_dates___DateToSeconds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__DateToSeconds", 0x8a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_to_seconds(call->words[0], call->words[1]);
}

static int carbon_dates___SecondsToDate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__SecondsToDate", 0x978, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_from_seconds(call->words[0], call->words[1]);
}

static int carbon_dates___GetDateTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__GetDateTime", 0xa98, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 seconds;
    return cfp_get(0x20c, &seconds) && cfp_write(call->words[0], seconds);
}

static int carbon_dates___ReadDateTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__ReadDateTime", 0xa64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_read(&reference, call->words[0], &call->words[0]);
}

static int carbon_dates___SetDateTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__SetDateTime", 0xaa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_set(&reference, call->words[0], &call->words[0]);
}

static int carbon_dates___SetTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__SetTime", 0xb0c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 seconds;
    const uint32 convert[] = {call->words[0], US_TO_SYN68K(&seconds)};
    if (!cfp_private(&reference, 0x3298, convert, NELEM(convert), NULL))
        return 0;
    const uint32 value = CL(seconds);
    return cfp_private(&reference, 0x32b0, &value, 1, &call->words[0]);
}

static int carbon_dates___GetTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__GetTime", 0xb40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 seconds;
    const uint32 read = US_TO_SYN68K(&seconds);
    if (!cfp_private(&reference, 0x32c8, &read, 1, NULL))
        return 0;
    const uint32 convert[] = {CL(seconds), call->words[0]};
    return cfp_private(&reference, 0x32e0, convert, NELEM(convert), NULL);
}

static int carbon_dates___DateToSecondsTrap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__DateToSecondsTrap", 0x3188, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 seconds;
    if (!dates_companion_to_seconds(call->words[1], US_TO_SYN68K(&seconds)))
        return 0;
    call->words[0] = CL(seconds);
    return 1;
}

static int carbon_dates___ReadDateTimeTrap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__ReadDateTimeTrap", 0x31b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_read(&reference, call->words[1], &call->words[0]);
}

static int carbon_dates___SetDateTimeTrap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__SetDateTimeTrap", 0x31e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_set(&reference, call->words[1], &call->words[0]);
}

static int carbon_dates___ValidDate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__ValidDate", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 convert[] = {call->words[0], call->words[2]};
    if (!cfp_private(&reference, 0x3460, convert, NELEM(convert), NULL))
        return 0;
    const uint32 flags = call->words[1];
    if (flags & 0x80000000) {
        uint32 high, low;
        if (!cfp_get(call->words[2], &high) || !cfp_get(call->words[2] + 4, &low))
            return 0;
        if (high || ((flags & 0x08000000) && (low < 0x1e187e00 || low > 0xda319179))) {
            call->words[0] = 1;
            return 1;
        }
    }
    _Alignas(8) uint16 decoded[14];
    const uint32 normalize[] = {call->words[2], US_TO_SYN68K(decoded)};
    if (!cfp_private(&reference, 0x3370, normalize, NELEM(normalize), NULL))
        return 0;
    const void* original = ROMlib_carbon_guest_memory(call->words[0], 22, 0);
    if (!original)
        return 0;
    for (int field = 10; field >= 0; --field) {
        if ((flags & (1u << field)) && memcmp((const char*)original + field * 2, &decoded[field], 2)) {
            call->words[0] = field;
            return 1;
        }
    }
    call->words[0] = UINT32_MAX;
    return 1;
}

static int carbon_dates___IUTimePString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IUTimePString", 0x1540, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, false, false, false);
}

static int carbon_dates___IULTimeString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IULTimeString", 0x15a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, false, true, false);
}

static int carbon_dates___IUTimeString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IUTimeString", 0x1610, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, false, false, true);
}

static int carbon_dates___IUDatePString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IUDatePString", 0x1cbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, true, false, false);
}

static int carbon_dates___IULDateString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IULDateString", 0x1d60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, true, true, false);
}

static int carbon_dates___IUDateString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__IUDateString", 0x1e04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return dates_companion_format(&reference, call, true, false, true);
}

static int dates_companion_floor_divide(int value, int positive_divisor)
{
    return value / positive_divisor - (value % positive_divisor < 0);
}

static bool dates_companion_gregorian_leap(int year)
{
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

static int dates_companion_days_before_year(int year)
{
    const int previous = year - 1;
    const int leaps = dates_companion_floor_divide(previous, 4) - dates_companion_floor_divide(previous, 100) +
                      dates_companion_floor_divide(previous, 400);
    return 365 * previous + leaps - (2000 * 365 + 485);
}

static int dates_companion_month_length(int year, int month)
{
    static const uint8 lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return lengths[month] + (month == 1 && dates_companion_gregorian_leap(year));
}

enum {
    dates_companion_days_to_2001 = 35430,
    dates_companion_seconds_in_day = 86400,
};

static int carbon_dates___LongDateToSeconds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__LongDateToSeconds", 0xb84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const LongDateRec* input = ROMlib_carbon_guest_memory(call->words[0], sizeof(*input), 0);
    void* output = ROMlib_carbon_guest_memory(call->words[1], 2 * sizeof(uint32), 1);
    if (!input || !output)
        return 0;
    const int era = (int16)CW(input->era);
    int year = (int16)CW(input->year);
    if (era < 0)
        year = 1 - year;

    const int day = (int16)CW(input->day);
    const int day_of_year = (int16)CW(input->dayOfYear);
    int month = (int16)CW(input->month);
    if (month || day || !day_of_year)
        --month;
    const int year_offset = dates_companion_floor_divide(month, 12);
    year += year_offset;
    month -= year_offset * 12;

    int days = dates_companion_days_before_year(year);
    for (int index = 0; index < month; ++index)
        days += dates_companion_month_length(year, index);
    if (day)
        days += day;
    else if (day_of_year)
        days += day_of_year;
    else {
        const int start = days - 1;
        const int weekday = start - 7 * dates_companion_floor_divide(start, 7);
        days += 7 * (int16)CW(input->weekOfYear) - weekday + (int16)CW(input->dayOfWeek) - 6;
    }

    const int time = (int16)CW(input->hour) * 3600 + (int16)CW(input->minute) * 60 + (int16)CW(input->second);
    const uint64 seconds =
        (uint64)((int64_t)(days + dates_companion_days_to_2001 - 1) * dates_companion_seconds_in_day + time);
    const uint32 result[] = {CL((uint32)(seconds >> 32)), CL((uint32)seconds)};
    memcpy(output, result, sizeof(result));
    return 1;
}

static int carbon_dates___LongSecondsToDate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dates_companion_reference("__LongSecondsToDate", 0xe84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const void* input = ROMlib_carbon_guest_memory(call->words[0], 2 * sizeof(uint32), 0);
    void* output = ROMlib_carbon_guest_memory(call->words[1], offsetof(LongDateRec, res3), 1);
    if (!input || !output)
        return 0;
    uint32 raw[2];
    memcpy(raw, input, sizeof(raw));
    const int32 high = (int32)CL(raw[0]);
    const int64_t seconds = high >= 206 || high < -235 ? 0 : (int64_t)high * INT64_C(0x100000000) + CL(raw[1]);
    int days = (int)(seconds / dates_companion_seconds_in_day);
    int time = (int)(seconds % dates_companion_seconds_in_day);
    if (time < 0) {
        --days;
        time += dates_companion_seconds_in_day;
    }

    const int weekday_base = days + 5;
    const int weekday = weekday_base - 7 * dates_companion_floor_divide(weekday_base, 7) + 1;
    const int since_2001 = days - dates_companion_days_to_2001;
    const int cycle = dates_companion_floor_divide(since_2001, 146097);
    int year = 2001 + 400 * cycle;
    int day_of_year = since_2001 - 146097 * cycle;
    while (day_of_year >= 365 + dates_companion_gregorian_leap(year)) {
        day_of_year -= 365 + dates_companion_gregorian_leap(year);
        ++year;
    }

    int month = 0;
    int day = day_of_year;
    for (int length = dates_companion_month_length(year, month); day >= length;
         length = dates_companion_month_length(year, ++month))
        day -= length;
    const int week = day_of_year / 7 + 1 + (day_of_year % 7 >= weekday);
    const uint16 fields[] = {CW(year > 0 ? 0 : UINT16_MAX),
                             CW(year > 0 ? year : 1 - year),
                             CW(month + 1),
                             CW(day + 1),
                             CW(time / 3600),
                             CW(time / 60 % 60),
                             CW(time % 60),
                             CW(weekday),
                             CW(day_of_year + 1),
                             CW(week),
                             CW(time >= 43200),
                             0,
                             0};
    memcpy(output, fields, sizeof(fields));
    return 1;
}

#endif
