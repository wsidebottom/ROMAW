/*+===================================================================
  File:      driver_services_atomics.h

  Summary:   Adapts Driver Services atomic operations to the shared atomic lock.

  Classes:   None.

  Functions: Private PowerPC frame adapters for DriverServicesLib atomics.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401, including its unsigned
             byte-lane rotation and DSLGlobalsLib unaligned-operation counters.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_ATOMICS_H
#define ROMAW_CARBON_DRIVER_SERVICES_ATOMICS_H

typedef enum {
    driver_atomic_add,
    driver_atomic_and,
    driver_atomic_or,
    driver_atomic_xor,
    driver_atomic_compare,
} driver_atomic_operation;

static uint32 driver_atomic_rotate(uint32 value, unsigned bits)
{
    return bits ? (value << bits) | (value >> (32 - bits)) : value;
}

static uint32 driver_atomic_update(uint32 previous, uint32 operand, driver_atomic_operation operation)
{
    switch (operation) {
    case driver_atomic_add:
        return previous + operand;
    case driver_atomic_and:
        return previous & operand;
    case driver_atomic_or:
        return previous | operand;
    default:
        return previous ^ operand;
    }
}

static int driver_atomic_narrow(ROMlib_carbon_ppc_frame* call, uint32 address, unsigned width, uint32 operand,
                                driver_atomic_operation operation)
{
    if (!address)
        return 0;
    volatile uint32* word = (volatile uint32*)driver_queue_memory(address & ~UINT32_C(3), 4);
    if (!word)
        return 0;
    const unsigned lanes = ((address & 3) + width) * 8 & 31;
    const uint32 mask = width == 1 ? UINT8_MAX : UINT16_MAX;
    uint32 value, previous, replacement;
    do {
        value = ROMlib_carbon_bit_or_atomic(0, word);
        uint32 rotated = driver_atomic_rotate(value, lanes);
        previous = rotated & mask;
        rotated = (rotated & ~mask) | (driver_atomic_update(previous, operand, operation) & mask);
        replacement = driver_atomic_rotate(rotated, (32 - lanes) & 31);
    } while (!ROMlib_carbon_compare_and_swap(value, replacement, word));
    if (operation == driver_atomic_add)
        previous = width == 1 ? (int32)(int8_t)previous : (int32)(int16_t)previous;
    call->words[0] = previous;
    return 1;
}

static int driver_atomic_word(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32 address,
                              uint32 operand, int counter_offset, driver_atomic_operation operation)
{
    volatile uint32* word = (volatile uint32*)driver_queue_memory(address, 4);
    if (!word)
        return 0;

    volatile LONGINT* counter = NULL;
    ROMlib_carbon_reference reference;
    if ((address & 3) && ROMlib_carbon_probe_reference("DriverServicesLib", name, &reference)) {
        if (!driver_services_profile_matches(&reference, offset))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        uint32 slot;
        if (!cfp_get(US_TO_SYN68K(reference.toc) + counter_offset, &slot))
            return 0;
        counter = (volatile LONGINT*)driver_queue_memory(slot, 4);
        if (!counter)
            return 0;
    }
    const virtual_int_state_t interrupts = counter ? block_virtual_ints() : 0;
    switch (operation) {
    case driver_atomic_add:
        call->words[0] = ROMlib_carbon_add_atomic(operand, (volatile LONGINT*)word);
        break;
    case driver_atomic_and:
        call->words[0] = ROMlib_carbon_bit_and_atomic(operand, word);
        break;
    case driver_atomic_or:
        call->words[0] = ROMlib_carbon_bit_or_atomic(operand, word);
        break;
    case driver_atomic_xor:
        call->words[0] = ROMlib_carbon_bit_xor_atomic(operand, word);
        break;
    case driver_atomic_compare:
        call->words[0] = ROMlib_carbon_compare_and_swap(call->words[0], operand, word) != 0;
        break;
    }
    if (counter) {
        ROMlib_carbon_increment_atomic(counter);
        restore_virtual_ints(interrupts);
    }
    return 1;
}

#define DRIVER_ATOMIC_WORD(name, offset, address, operand, counter, operation)                             \
    static int carbon_driver_##name(ROMlib_carbon_ppc_frame* call)                                         \
    {                                                                                                      \
        return driver_atomic_word(call, #name, offset, call->words[address], operand, counter, operation); \
    }

DRIVER_ATOMIC_WORD(AddAtomic, 0x43fc, 1, call->words[0], -0xac, driver_atomic_add)
DRIVER_ATOMIC_WORD(IncrementAtomic, 0x4424, 0, 1, -0xf8, driver_atomic_add)
DRIVER_ATOMIC_WORD(DecrementAtomic, 0x444c, 0, UINT32_MAX, -0xbc, driver_atomic_add)
DRIVER_ATOMIC_WORD(BitOrAtomic, 0x4474, 1, call->words[0], -0xcc, driver_atomic_or)
DRIVER_ATOMIC_WORD(BitAndAtomic, 0x449c, 1, call->words[0], -0xa4, driver_atomic_and)
DRIVER_ATOMIC_WORD(BitXorAtomic, 0x44c4, 1, call->words[0], -0xb8, driver_atomic_xor)
DRIVER_ATOMIC_WORD(CompareAndSwap, 0x44ec, 2, call->words[1], -0xb4, driver_atomic_compare)

#undef DRIVER_ATOMIC_WORD

#define DRIVER_ATOMIC_NARROW(name, width, address, operand, operation)                      \
    static int carbon_driver_##name(ROMlib_carbon_ppc_frame* call)                          \
    {                                                                                       \
        return driver_atomic_narrow(call, call->words[address], width, operand, operation); \
    }

DRIVER_ATOMIC_NARROW(AddAtomic8, 1, 1, call->words[0], driver_atomic_add)
DRIVER_ATOMIC_NARROW(IncrementAtomic8, 1, 0, 1, driver_atomic_add)
DRIVER_ATOMIC_NARROW(DecrementAtomic8, 1, 0, UINT32_MAX, driver_atomic_add)
DRIVER_ATOMIC_NARROW(AddAtomic16, 2, 1, call->words[0], driver_atomic_add)
DRIVER_ATOMIC_NARROW(IncrementAtomic16, 2, 0, 1, driver_atomic_add)
DRIVER_ATOMIC_NARROW(DecrementAtomic16, 2, 0, UINT32_MAX, driver_atomic_add)
DRIVER_ATOMIC_NARROW(BitAndAtomic8, 1, 1, call->words[0], driver_atomic_and)
DRIVER_ATOMIC_NARROW(BitOrAtomic8, 1, 1, call->words[0], driver_atomic_or)
DRIVER_ATOMIC_NARROW(BitXorAtomic8, 1, 1, call->words[0], driver_atomic_xor)
DRIVER_ATOMIC_NARROW(BitAndAtomic16, 2, 1, call->words[0], driver_atomic_and)
DRIVER_ATOMIC_NARROW(BitOrAtomic16, 2, 1, call->words[0], driver_atomic_or)
DRIVER_ATOMIC_NARROW(BitXorAtomic16, 2, 1, call->words[0], driver_atomic_xor)

#undef DRIVER_ATOMIC_NARROW

static int driver_atomic_test(ROMlib_carbon_ppc_frame* call, bool set)
{
    const uint32 address = call->words[1];
    if (!address)
        return 0;
    Byte* word = driver_queue_memory(address & ~UINT32_C(3), 4);
    if (!word)
        return 0;
    Byte* lane = word + (address & 3);
    call->words[0] =
        set ? ROMlib_carbon_test_and_set(call->words[0], lane) : ROMlib_carbon_test_and_clear(call->words[0], lane);
    return 1;
}

static int carbon_driver_TestAndSet(ROMlib_carbon_ppc_frame* call)
{
    return driver_atomic_test(call, true);
}

static int carbon_driver_TestAndClear(ROMlib_carbon_ppc_frame* call)
{
    return driver_atomic_test(call, false);
}

#endif
