/*+===================================================================
  File:      cf_set_queries.c

  Summary:   CoreFoundation set queries and value enumeration using the shared native hash lookup.

  Classes:   None.

  Functions: ROMlib_cfset_contains, ROMlib_cfset_count, ROMlib_cfset_count_value, ROMlib_cfset_value,
             ROMlib_cfset_values

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

#include "cf_batch.h"

uint32 ROMlib_cfset_count(uint32 set)
{
    ROMlib_carbon_reference reference;
    uint32 result = 0;
    if (cfp_reference("CFSetGetCount", 0x1f128, &set, 1, &reference, &result))
        result = cfp_read(set + 12);
    return result;
}

uint32 ROMlib_cfset_count_value(uint32 set, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {set, value}, result = 0, bucket;
    if (cfp_reference("CFSetGetCountOfValue", 0x1f130, arguments, 2, &reference, &result))
        result = ROMlib_cfc_set_lookup(set, value, &bucket) && bucket != 0;
    return result;
}

uint32 ROMlib_cfset_contains(uint32 set, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {set, value}, result = 0, bucket;
    if (cfp_reference("CFSetContainsValue", 0x1f1d8, arguments, 2, &reference, &result))
        result = ROMlib_cfc_set_lookup(set, value, &bucket) && bucket != 0;
    return result;
}

uint32 ROMlib_cfset_value(uint32 set, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {set, value}, result = 0, bucket;
    if (cfp_reference("CFSetGetValue", 0x1f210, arguments, 2, &reference, &result)) {
        if (!ROMlib_cfc_set_lookup(set, value, &bucket))
            return 0;
        result = bucket ? cfp_read(bucket + 4) : 0;
    }
    return result;
}

void ROMlib_cfset_values(uint32 set, uint32 output)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {set, output}, ignored = 0;
    if (!cfp_reference("CFSetGetValues", 0x1f37c, arguments, 2, &reference, &ignored))
        return;
    uint32 buckets = cfp_read(set + 48), count = cfp_read(set + 20);
    if ((int32)count <= 0)
        return;
    for (uint32 i = 0; i < count; ++i) {
        uint32 bucket = buckets + i * 8;
        uint32 state, value;
        if (!cfp_get(bucket, &state))
            return;
        if ((state >> 30) == 3) {
            if (!cfp_get(bucket + 4, &value) || !cfp_write(output, value))
                return;
            output += 4;
        }
    }
}
