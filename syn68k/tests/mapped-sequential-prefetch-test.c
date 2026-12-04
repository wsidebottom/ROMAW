/*+===================================================================
  File:      mapped-sequential-prefetch-test.c

  Summary:   Verify retained FPU commands and split long displacements.

  Classes:   None.

  Functions: main

  Origin:    Original ROMAW regression for MC68040 sequential instruction prefetch.

  Copyright and Legal notices: Applicable license: MIT; see the SPDX notice below.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
#define main mapped_cache_main
#include "mapped-cache040-test.c"
#undef main
static unsigned reads;

static int fetch_record(void* o, uint32_t addr, unsigned char* bytes, unsigned size, uint32_t attrs, unsigned fc)
{
    if (fc == 6 && addr >= 0x8010 && addr < 0x8014)
        ++reads;
    return physical_read(o, addr, bytes, size, attrs, fc);
}

static void retained_opcode(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x800e;
    cpu_state.cacr = 0;
    memory.cache = NULL;
    memory.read = fetch_record;
    if (mode == 2)
        native.ram = (Syn68kNative040RAM){0};
    reads = 0;
    put(0x800e, 2, 0x4e71); /* NOP */
    put(0x8010, 2, 0x4e71); /* NOP */
    put(0x8012, 2, 0x7002); /* MOVEQ #2,D0 */
    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8010 && reads == 1);
    put(0x8012, 2, 0x7003);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8012 && reads == 1);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8014 && EM_D0 == 2 && reads == 1);
}

static Syn68kMMU040Native original_native;
static unsigned partial_fetches, opcode_fetch_fault;

static Syn68kMMU040Access partial_fetch(Syn68kMMU040Memory* bus, uint32_t addr, unsigned fc, unsigned size, int rmw,
                                        uint32_t* value)
{
    Syn68kMMU040Memory original = *bus;
    original.native = original_native.read ? &original_native : NULL;
    if (fc == 6 && addr == 0x8010 && size == 4) {
        ++partial_fetches;
        if (opcode_fetch_fault)
            return (Syn68kMMU040Access){.request = addr, .logical = addr, .size = size, .fc = fc, .bus_error = 1};
        uint32_t prefix;
        Syn68kMMU040Access access = syn68k_mmu040_read(&original, addr, fc, 2, rmw, &prefix);
        assert(access.completed == 2);
        access.logical += 2;
        access.size = 4;
        access.bus_error = 1;
        return access;
    }
    return syn68k_mmu040_read(&original, addr, fc, size, rmw, value);
}

static void partial_prefetch_restart(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x800e;
    cpu_state.cacr = 0;
    memory.cache = NULL;
    memory.read = fetch_record;
    Syn68kMMU040Native split = memory.native ? *memory.native : (Syn68kMMU040Native){0};
    original_native = split;
    split.read = partial_fetch;
    memory.native = &split;
    reads = partial_fetches = 0;

    put(8, 4, 0x9000);      /* Access error vector. */
    put(0x9000, 2, 0x4e73); /* RTE */
    put(0x800e, 2, 0x4e71); /* NOP */
    put(0x8010, 2, 0x7001); /* MOVEQ #1,D0 */
    put(0x8012, 2, 0x7202); /* MOVEQ #2,D1 */

    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8010 && partial_fetches == 1);
    put(0x8010, 2, 0x7003);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8012 && EM_D0 == 1);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.completed == 0 && run.step.vector == 2);
    assert(run.step.exception_pc == 0x8012 && run.step.fault_address == 0x8012 && EM_D1 == 0);
    assert(partial_fetches == 1);

    Syn68kMappedDelivery delivery;
    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x9000);
    assert(EM_A7 == 0xa000 - 60 && get(EM_A7 + 2, 4) == 0x8012 && get(EM_A7 + 20, 4) == 0x8012);
    split.read = original_native.read;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8012 && EM_A7 == 0xa000);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8014 && EM_D0 == 1 && EM_D1 == 2);
}

static void pending_snan_fetch_priority(unsigned mode, unsigned opcode_fault)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x800c;
    cpu_state.cacr = 0;
    memory.cache = NULL;
    memory.read = fetch_record;
    Syn68kMMU040Native split = memory.native ? *memory.native : (Syn68kMMU040Native){0};
    original_native = split;
    split.read = partial_fetch;
    memory.native = &split;
    reads = partial_fetches = 0;

    cpu_state.fpu.regs[0] = (Syn68kFP80){0x7fff, UINT64_C(0x8123456789abcdef)};
    cpu_state.fpu.fpcr = 0x4000;
    EM_D0 = 0x12345678;
    put(8, 4, 0x9000);
    put(0x9000, 2, 0x4e73); /* Access-error handler RTE. */
    put(0x800c, 2, 0xf200);
    put(0x800e, 2, 0x6400); /* FMOVE.S FP0,D0 posts SNAN. */
    put(0x8010, 2, 0xf280); /* FNOP opcode survives the speculative fault. */
    put(0x8012, 2, 0);

    Syn68kMappedRun run;
    opcode_fetch_fault = opcode_fault;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    opcode_fetch_fault = 0;
    assert(run.completed == 1 && cpu.pc == 0x8010 && EM_D0 == 0x12345678 && partial_fetches == 1);
    assert(cpu_state.fpu.pending_vector == 54 && cpu.prefetch_valid == 2 && cpu.prefetch_access[1].bus_error);
    if (opcode_fault) {
        assert(cpu.prefetch_access[0].bus_error);
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.completed == 0 && run.step.vector == 2 &&
               run.step.format == 7 && run.step.exception_pc == 0x8010 && run.step.fault_address == 0x8010);
        Syn68kMappedDelivery delivery;
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x9000);
        assert(get(EM_A7 + 2, 4) == 0x8010 && get(EM_A7 + 20, 4) == 0x8010);
        assert(!(get(EM_A7 + 12, 2) & 0xf000)); /* SNAN remains pending in the FPU. */
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x8010 && EM_A7 == 0xa000 && cpu_state.fpu.pending_vector == 54);
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.completed == 0 && run.step.vector == 54 &&
           run.step.format == 0 && run.step.exception_pc == 0x8010 && partial_fetches == 1);
}

static void trace_before_posted_snan(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x800c;
    cpu_state.sr |= 0x8000;
    cpu_state.fpu.regs[0] = (Syn68kFP80){0x7fff, UINT64_C(0x8123456789abcdef)};
    cpu_state.fpu.fpcr = 0x4000;
    EM_D0 = 0x12345678;
    put(36, 4, 0x9000);    /* Trace vector. */
    put(0x9000, 2, 0x0257); /* ANDI.W #$7fff,(SP) */
    put(0x9002, 2, 0x7fff);
    put(0x9004, 2, 0x4e73); /* RTE */
    put(0x800c, 2, 0xf200);
    put(0x800e, 2, 0x6400); /* FMOVE.S FP0,D0 */
    put(0x8010, 2, 0xf280); /* FNOP */
    put(0x8012, 2, 0);

    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 9 && run.step.format == 2 &&
           run.step.exception_pc == 0x8010 && EM_D0 == 0x12345678 && cpu_state.fpu.pending_vector == 54);
    Syn68kMappedDelivery delivery;
    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x9000);
    assert(get(EM_A7, 2) & 0x8000);
    assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
    assert(run.completed == 2 && cpu.pc == 0x8010 && EM_A7 == 0xa000 && cpu_state.fpu.pending_vector == 54);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.completed == 0 && run.step.vector == 54 &&
           run.step.format == 0 && run.step.exception_pc == 0x8010);
}

static int byte_immediate_fault;
static unsigned byte_immediate_cycles;

static int byte_immediate_bus(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                              unsigned fc)
{
    if (fc == 6 && address == 0x8014 && size == 4 && !byte_immediate_fault)
        put(0x8012, 2, 0xa503); /* Replace the backing value after the pipe fetched it. */
    if (fc == 6 && address >= 0x8012 && address < 0x8014) {
        ++byte_immediate_cycles;
        if (byte_immediate_fault && address == 0x8012 && size == 2)
            return 0;
    }
    return physical_read(opaque, address, bytes, size, attributes, fc);
}

static void byte_immediate(unsigned mode, int fault)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = fault ? 0x800e : 0x8000;
    cpu_state.cacr = 0;
    memory.cache = NULL;
    memory.read = byte_immediate_bus;
    if (mode == 2)
        native.ram = (Syn68kNative040RAM){0};
    byte_immediate_fault = fault;
    byte_immediate_cycles = 0;

    put(8, 4, 0x9000);
    put(32 * 4, 4, 0x800e);
    put(0x8000, 2, 0x4e40); /* TRAP #0 */
    put(0x800e, 2, 0xf23c);
    put(0x8010, 2, 0x5800); /* FMOVE.B #-2,FP0 */
    put(0x8012, 2, 0xa5fe);
    put(0x9000, 2, 0x4e73); /* RTE */

    Syn68kMappedRun run;
    Syn68kMappedDelivery delivery;
    if (!fault) {
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 32);
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x800e);
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    if (fault) {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.completed == 0 && run.step.vector == 2);
        assert(run.step.exception_pc == 0x800e && run.step.fault_address == 0x8012 && run.step.access.size == 2);
        assert(byte_immediate_cycles == 1 && cpu_state.fpu.regs[0].exponent == 0);
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x9000);
        assert(EM_A7 == 0xa000 - 60 && get(EM_A7 + 2, 4) == 0x800e && get(EM_A7 + 20, 4) == 0x8012);
        byte_immediate_fault = 0;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x800e && EM_A7 == 0xa000);
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(byte_immediate_cycles == 2);
    }
    else {
        assert(byte_immediate_cycles == 0);
        assert(get(0x8012, 2) == 0xa503);
    }
    assert(run.completed == 1 && cpu.pc == 0x8014);
    assert(cpu_state.fpu.regs[0].exponent == 0xc000);
    assert(cpu_state.fpu.regs[0].significand == UINT64_C(0x8000000000000000));
}

static unsigned status_next_reads;

static int status_refill_bus(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                             unsigned fc)
{
    if (fc == 6 && address == 0x8014 && size == 4)
        put(0x8012, 2, 0x7202); /* Replace the already prefetched MOVEQ. */
    if (fc == 6 && address == 0x8012)
        ++status_next_reads;
    return physical_read(opaque, address, bytes, size, attributes, fc);
}

static void status_refill(unsigned mode)
{
    const unsigned forms[][3] = {
        {0x46fc, 0x2000, 0x2004}, /* MOVE.W #imm,SR */
        {0x007c, 0x0000, 0x0004}, /* ORI.W #imm,SR */
        {0x027c, 0xffff, 0xfffb}, /* ANDI.W #imm,SR */
        {0x0a7c, 0x0000, 0x0004}, /* EORI.W #imm,SR */
    };
    for (unsigned form = 0; form < sizeof forms / sizeof forms[0]; ++form)
        for (unsigned change = 0; change < 2; ++change) {
            Syn68kMappedCPU cpu = setup(mode);
            cpu.pc = 0x8000;
            cpu_state.cacr = 0;
            memory.cache = NULL;
            memory.read = status_refill_bus;
            if (mode == 2)
                native.ram = (Syn68kNative040RAM){0};
            status_next_reads = 0;
            cpu_state.ccnz = form != 2;
            put(32 * 4, 4, 0x800e);
            put(0x8000, 2, 0x4e40); /* TRAP #0 */
            put(0x800e, 2, forms[form][0]);
            put(0x8010, 2, forms[form][change + 1]);
            put(0x8012, 2, 0x7201); /* MOVEQ #1,D1 */

            Syn68kMappedRun run;
            Syn68kMappedDelivery delivery;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 32);
            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x800e);
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.completed == 1 && cpu.pc == 0x8012);
            assert((COMPUTE_SR_FROM_CPU_STATE() & 0xf71f) == (0x2000 | ((form == 2) ^ change) * 4));
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.completed == 1 && cpu.pc == 0x8014 && EM_D1 == 2 && status_next_reads == 1);
        }
}

static void status_discards_fault(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x800e;
    cpu_state.cacr = 0;
    memory.cache = NULL;
    Syn68kMMU040Native split = memory.native ? *memory.native : (Syn68kMMU040Native){0};
    original_native = split;
    split.read = partial_fetch;
    memory.native = &split;
    partial_fetches = 0;
    EM_D0 = 0x2000;
    put(0x800e, 2, 0x4e71); /* NOP */
    put(0x8010, 2, 0x46c0); /* MOVE.W D0,SR */
    put(0x8012, 2, 0x7202); /* MOVEQ #2,D1 */

    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8010 && partial_fetches == 1);
    assert(cpu.prefetch_valid == 2 && cpu.prefetch_access[1].bus_error);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8012);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.completed == 1 && cpu.pc == 0x8014 && EM_D1 == 2 && partial_fetches == 1);
}

int main(int argc, char** argv)
{
    assert(argc <= 2);
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc == 2 ? argv[1] : ""));
    for (unsigned mode = 0; mode < 2; ++mode) {
        Syn68kMappedCPU cpu = setup(mode);
        cpu.pc = 0x800e;
        cpu_state.cacr = 0;
        memory.cache = NULL;
        memory.read = fetch_record;
        reads = 0;
        put(0x800e, 2, 0x4e71);
        put(0x8010, 2, 0xf200);
        put(0x8012, 2, 0x0018); /* FABS FP0,FP0. */
        cpu_state.fpu.regs[0].exponent = 0xbfff;
        cpu_state.fpu.regs[0].significand = UINT64_C(0x8000000000000000);
        Syn68kMappedRun run;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x8010 && reads == 1);
        put(0x8012, 2, 0x007f);
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x8014 && reads == 1);
        assert(cpu_state.fpu.regs[0].exponent == 0x3fff);
    }
    for (unsigned mode = 0; mode < 2; ++mode) {
        Syn68kMappedCPU cpu = setup(mode);
        cpu.pc = 0x800e;
        memory.cache = NULL;
        memory.read = fetch_record;
        reads = 0;
        put(0x800e, 2, 0x4e71);
        put(0x8010, 2, 0x66ff); /* BNE.L to $8030. */
        put(0x8012, 4, 0x0000001e);
        put(0x8030, 2, 0x7002);
        cpu_state.ccnz = 1;
        Syn68kMappedRun run;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x8010 && reads == 1);
        put(0x8012, 2, 0x0100);
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && cpu.pc == 0x8030 && reads == 1);
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.completed == 1 && EM_D0 == 2);
    }
    for (unsigned mode = 0; mode < 3; ++mode)
        retained_opcode(mode);
    for (unsigned mode = 0; mode < 3; ++mode)
        partial_prefetch_restart(mode);
    for (unsigned mode = 0; mode < 3; ++mode)
        for (unsigned opcode_fault = 0; opcode_fault < 2; ++opcode_fault)
            pending_snan_fetch_priority(mode, opcode_fault);
    for (unsigned mode = 0; mode < 3; ++mode)
        trace_before_posted_snan(mode);
    for (unsigned mode = 0; mode < 3; ++mode)
        for (int fault = 0; fault < 2; ++fault)
            byte_immediate(mode, fault);
    for (unsigned mode = 0; mode < 3; ++mode) {
        status_refill(mode);
        status_discards_fault(mode);
    }
    printf(
        "52 guest FPU, retained opcode, split branch, partial fetch and SR refill cases passed; emitted=%llu hits=%llu\n",
        (unsigned long long)syn68k_native_compile_count(), (unsigned long long)syn68k_aot_hit_count());
}
