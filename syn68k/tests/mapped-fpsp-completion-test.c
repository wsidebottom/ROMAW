/*+===================================================================
  File:      mapped-fpsp-completion-test.c

  Summary:   Tests FPSP short and busy frame continuation through mapped FRESTORE and FSAVE.

  Classes:   None.

  Functions: main (test entry point); __wrap_syn68k_fpu_finish_frame (native path guard).

  Origin:    Syn68k regression suite.

  Copyright and Legal notices: MIT license identifier below.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
/* Completed FPSP E1 frames retire without a zero-vector replay. */
#define main unused_mmu_fpu_main
#include "mmu040-fpu-test.c"
#undef main
#include "mapped-cpu.h"
#include "native040.h"
#include "jit-x64.h"
#include <stdlib.h>
#include "fpu-captured.h"

static int require_direct_restore;
int __real_syn68k_fpu_finish_frame(const Syn68kFPUFrame*, Syn68kMMU040Memory*, Syn68kFPUStep*);

int __wrap_syn68k_fpu_finish_frame(const Syn68kFPUFrame* frame, Syn68kMMU040Memory* memory, Syn68kFPUStep* result)
{
    assert(!require_direct_restore);
    return __real_syn68k_fpu_finish_frame(frame, memory, result);
}

static void completion_case(unsigned config, unsigned page, unsigned busy, unsigned post, unsigned precision,
                            unsigned rounding, unsigned mask, unsigned command_kind, unsigned flags_kind,
                            unsigned oldstate)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    int stale_conversion = busy == 5;
    int no_stage = busy >= 4;
    unsigned size = !busy || busy == 4 ? 52 : 100, base = physical(0x20040);
    int writeback = size == 100 && busy >= 2 && !no_stage;
    memset(ram + base, 0, size);
    put32(base, size == 100 ? 0x41600000 : 0x41300000);
    if (stale_conversion)
        ram[base + 8] = 0xfe;
    ram[base + size - 40] = 0x60;
    static const unsigned commands[] = {0x040e, 0x0401, 0x5c00}; /* FSIN, FINT, FMOVECR. */
    put32(base + size - 36, commands[command_kind] << 16);
    ram[base + size - 28] = (no_stage ? 0 : writeback ? 6 : 4) | (flags_kind & 1);
    ram[base + size - 27] = flags_kind & 2 ? 0x80 : 0; /* Optionally X. */
    put32(base + size - 12, 0x7fff0000);
    put32(base + size - 8, 0xc0000000);
    cpu_state.fpu.fpcr = precision * 0x40 + rounding * 0x10 + ((mask & 1) || mask == 4 ? 0x4000 : 0);
    cpu_state.fpu.fpsr = 0x08000088 | ((mask & 2) || mask == 4 ? 0x4000 : 0);
    if (writeback) {
        put32(base + 0x18, 0x3fff0000);
        put32(base + 0x1c, 0x80000000); /* Older E3 value = 1. */
        /* gen_except can derive CMDREG3 from the completed software opcode. */
        unsigned command = commands[command_kind];
        unsigned command3 = (command & 0x03c3) | ((command & 4) << 3) | ((command & 0x38) >> 1);
        put32(base + 0x34, (busy == 3 ? command3 : 0x0012) << 16);
        if (mask == 3)
            cpu_state.fpu.fpsr |= 0x1000;
    }
    cpu_state.fpu.fpiar = 0x12345678;
    for (unsigned r = 0; r < 8; ++r)
        cpu_state.fpu.regs[r] = (Syn68kFP80){0x4000 + r, UINT64_C(0x8000000000000000) + r};
    cpu_state.fpu.null_state = oldstate == 0;
    if (oldstate == 2) {
        cpu_state.fpu.frame_size = 52;
        cpu_state.fpu.pending_vector = 55;
        memset(cpu_state.fpu.frame, 0x69, sizeof cpu_state.fpu.frame);
    }
    Syn68kFPUState before = cpu_state.fpu;
    EM_A0 = 0x20040;
    EM_A1 = 0x20100;
    code_word(0x10000, post ? 0xf358 : 0xf350);
    code_word(0x10002, 0xf280); /* FNOP. */
    code_word(0x10004, 0);
    code_word(0x10006, 0xf311); /* FSAVE (A1). */
    memset(ram + physical(0x20100), 0xa5, 100);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    require_direct_restore = config & 1;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    require_direct_restore = 0;
    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
    assert(EM_A0 == 0x20040 + post * size && EM_A1 == 0x20100);
    if (writeback && mask != 3)
        before.regs[0] = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
    assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
    assert(before.fpcr == cpu_state.fpu.fpcr && before.fpsr == cpu_state.fpu.fpsr &&
           before.fpiar == cpu_state.fpu.fpiar && !cpu_state.fpu.null_state);
    unsigned expected_vector = stale_conversion         ? 0
                               : writeback && mask == 3 ? 53
                               : flags_kind != 3        ? 11
                               : !no_stage && mask >= 3 ? 54
                                                        : 0;
    if (writeback && mask != 3 && expected_vector)
        assert((cpu_state.fpu.frame[0x48] & 6) == 4);
    if (cpu_state.fpu.pending_vector != expected_vector || cpu_state.fpu.frame_size != (expected_vector ? size : 0)) {
        fprintf(stderr,
                "FPSP completion config=%u page=%u busy=%u post=%u precision=%u rounding=%u mask=%u "
                "command=%u flags=%u old=%u frame=%u pending=%u\n",
                config, page, busy, post, precision, rounding, mask, command_kind, flags_kind, oldstate,
                cpu_state.fpu.frame_size, cpu_state.fpu.pending_vector);
        abort();
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    if (expected_vector) {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == expected_vector && cpu.pc == 0x10002);
        cpu.pc = 0x10006; /* Run the handler's FSAVE without building an exception stack. */
    }
    else
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10006);

    uint8 expected_frame[100] = {0x41};
    unsigned save_size = 4;
    if (expected_vector) {
        unsigned skip = size == 100 && expected_vector == 54 ? 48 : 0;
        save_size = size - skip;
        memcpy(expected_frame, cpu_state.fpu.frame + skip, save_size);
        expected_frame[0] = 0x41;
        expected_frame[1] = save_size - 4;
        expected_frame[2] = expected_frame[3] = 0;
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10008);
    assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    unsigned address = physical(0x20100);
    assert(!memcmp(ram + address, expected_frame, save_size));
    for (unsigned i = save_size; i < 100; ++i)
        assert(ram[address + i] == 0xa5);
    assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
    assert(before.fpcr == cpu_state.fpu.fpcr && before.fpsr == cpu_state.fpu.fpsr &&
           before.fpiar == cpu_state.fpu.fpiar);

    if (busy == 2 && expected_vector == 53 && flags_kind == 3) {
        /* The handler has acknowledged the older overflow. Restore its saved
           frame again with the younger SNAN still pending. */
        cpu_state.fpu.fpsr &= ~0x1000u;
        cpu.pc = 0x10000;
        EM_A0 = 0x20100;
        require_direct_restore = config & 1;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        require_direct_restore = 0;
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
        assert(EM_A0 == 0x20100 + post * size);
        assert(cpu_state.fpu.frame_size == size && cpu_state.fpu.pending_vector == 54);
        assert((cpu_state.fpu.frame[0x48] & 6) == 4);
        before.regs[0] = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
        assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
        assert(before.fpcr == cpu_state.fpu.fpcr && (before.fpsr & ~0x1000u) == cpu_state.fpu.fpsr &&
               before.fpiar == cpu_state.fpu.fpiar);
    }
}

static void software_writeback_case(unsigned config, unsigned page, unsigned post, unsigned precision, unsigned valid)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    const unsigned frame = 0x20040, base = physical(frame);
    memset(ram + base, 0, 100);
    put32(base, 0x41600000);
    put32(base + 0x18, 0x3fff0000);
    put32(base + 0x1c, 0xc0000000); /* Handler repaired WBTEMP to 1.5. */
    put32(base + 0x28, 0x13572468);
    put32(base + 0x34, (valid ? 0x01b2u : 0x01b1u) << 16);
    put32(base + 0x40, 0x05a60000); /* FSCALE.X FP1,FP3 with a software-generated CMDREG3. */
    ram[base + 0x48] = 3;           /* E3 and S */
    ram[base + 0x49] = 0x80;        /* X */
    cpu_state.fpu.fpcr = precision << 6;
    cpu_state.fpu.fpsr = 0x08980088; /* The handler has acknowledged the arithmetic exception. */
    cpu_state.fpu.fpiar = 0x12345678;
    cpu_state.fpu.regs[3] = (Syn68kFP80){0x4001, UINT64_C(0x8000000000000000)};
    Syn68kFPUState before = cpu_state.fpu;
    EM_A0 = frame;
    code_word(0x10000, post ? 0xf358 : 0xf350);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    require_direct_restore = (config & 1) && valid;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    require_direct_restore = 0;
    if (valid) {
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
        assert(EM_A0 == frame + 100 * post && !cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
        before.regs[3] = (Syn68kFP80){0x3fff, UINT64_C(0xc000000000000000)};
        assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
        assert(cpu_state.fpu.fpsr == before.fpsr && cpu_state.fpu.fpcr == before.fpcr &&
               cpu_state.fpu.fpiar == before.fpiar && !cpu_state.fpu.null_state);
    }
    else {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 14);
        assert(cpu.pc == 0x10000 && EM_A0 == frame && !memcmp(&before, &cpu_state.fpu, sizeof before));
    }
}

enum IntegerMoveFault { MOVE_OK, MOVE_BUS_FAULT, MOVE_ATC_FAULT };

static void integer_moveout_exception(unsigned config, unsigned page, unsigned width, enum IntegerMoveFault fault,
                                      unsigned kind, unsigned nested, unsigned partial)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    const unsigned boundary = 0x20000 + page_size, output = 0x20600, stack = 0x20400;
    const unsigned operand = partial && fault == MOVE_ATC_FAULT ? boundary - 1 : boundary + 0x80 + partial;
    const unsigned access_handler = 0x10100, fpu_handler = 0x10140, next = 0x10004;
    unsigned format = width == 8 ? 6 : width == 16 ? 4 : 0;
    unsigned snan = kind >= 2, endpoint = kind == 1, vector = snan ? 54 : 52;
    uint64_t source = snan ? UINT64_C(0x8123456789abcdef) : UINT64_C(0x8000000000000000);
    unsigned source_exp = snan ? (kind == 3 ? 0xffff : 0x7fff) : 0x8000 | (0x3ffe + width + !endpoint);
    uint64_t etemp = snan ? source | UINT64_C(0x4000000000000000) : source;
    uint32_t integer = snan ? source >> (64 - width) : UINT32_MAX << (width - 1);
    uint64_t mantissa = UINT64_MAX << (width - 1);
    cpu_state.fpu.regs[0] = (Syn68kFP80){source_exp, source};
    cpu_state.fpu.fpcr = kind == 3 ? 0x4000 : 0;
    EM_A0 = operand;
    EM_A1 = output;
    EM_A7 = stack;
    EM_D0 = 0xa5a5a5a5;
    cpu_state.vbr = 0x20800;
    put32(physical(cpu_state.vbr + 8), access_handler);
    put32(physical(cpu_state.vbr + vector * 4), fpu_handler);
    code_word(0x10000, 0xf210);
    code_word(0x10002, 0x6000 | format << 10); /* FMOVE.B/W/L FP0,(A0). */
    code_word(access_handler, 0xf518); /* PFLUSHA after repair. */
    code_word(access_handler + 2, 0x206f); /* MOVEA.L WB1A/WB2A(SP),A0. */
    code_word(access_handler + 4, fault == MOVE_BUS_FAULT ? 40 : 32);
    unsigned rotate_wb1 = partial && fault == MOVE_BUS_FAULT;
    code_word(access_handler + 6, rotate_wb1 || width == 32 ? 0x202f : width == 16 ? 0x302f : 0x102f);
    code_word(access_handler + 8, fault == MOVE_BUS_FAULT ? 44 : 40 - width / 8);
    unsigned cleanup_pc = access_handler + 10, cleanup_steps = 5;
    if (rotate_wb1) {
        code_word(cleanup_pc, 0xe198); /* ROL.L #8,D0 unwinds WB1's bus-lane rotation. */
        cleanup_pc += 2;
        ++cleanup_steps;
        if (width == 16) {
            code_word(cleanup_pc, 0x4840); /* SWAP D0 moves the word to the low half. */
            cleanup_pc += 2;
            ++cleanup_steps;
        }
    }
    code_word(cleanup_pc, width == 8 ? 0x1080 : width == 16 ? 0x3080 : 0x2080); /* Complete writeback. */
    code_word(cleanup_pc + 2, 0x4e73);
    code_word(fpu_handler, 0xf311); /* FSAVE (A1). */
    code_word(fpu_handler + 2, 0x4e73);
    for (unsigned i = 0; i < 4; ++i)
        ram[physical(operand + i)] = 0xa5;
    memset(ram + physical(output), 0xa5, 100);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    Syn68kMappedDelivery delivery;
    unsigned fault_address = operand + partial;
    unsigned descriptor = (physical(fault_address) & ~(page_size - 1)) | 1;
    memory.aligned_transfers = partial;
    if (fault == MOVE_BUS_FAULT)
        fail_physical = physical(fault_address);
    else if (fault == MOVE_ATC_FAULT)
        put32(pte(fault_address), descriptor | 4);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    if (fault != MOVE_OK) {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && run.step.fpu_vector == vector);
        assert(run.step.fpu_ea == operand && run.step.access.value == (integer & (UINT32_MAX >> (32 - width))));
        assert(run.step.access.bus_error == (fault == MOVE_BUS_FAULT) && run.step.access.completed == partial);
        if (partial)
            assert(run.step.access.logical == fault_address && ram[physical(operand)] == 0x81 &&
                   ram[physical(fault_address)] == 0xa5);
        assert(run.step.access.translation.fault == (fault == MOVE_ATC_FAULT ? MMU040_WRITE_PROTECTED : MMU040_OK));
        fail_physical = UINT32_MAX;
        if (fault == MOVE_ATC_FAULT)
            put32(pte(fault_address), descriptor);
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == access_handler && EM_A7 == stack - 60);
        assert(ram[physical(EM_A7 + 12)] & 0x80); /* CP */
        if (partial && fault == MOVE_ATC_FAULT)
            assert((ram[physical(EM_A7 + 12)] & 0x0c) == 0x0c); /* MA and ATC */
        unsigned slot = fault == MOVE_BUS_FAULT ? 18 : 16;
        assert(ram[physical(EM_A7 + slot + 1)] == (0x85 | (width == 8 ? 0x20 : width == 16 ? 0x40 : 0)));
        if (nested) {
            /* Fault once on the handler's WB1 store and use the same handler to drain the nested frame. */
            fail_physical = physical(operand);
            assert(syn68k_mapped_cpu_run(&cpu, 4, &run));
            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && run.step.format == 7 &&
                   run.step.store_state == 2 && run.step.exception_pc == access_handler + 12 && !run.step.fpu_vector &&
                   cpu_state.fpu.pending_vector == vector && EM_A7 == stack - 60);
            fail_physical = UINT32_MAX;
            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == access_handler && EM_A7 == stack - 120);
            assert(!(ram[physical(EM_A7 + 12)] & 0xf0));
            assert(ram[physical(EM_A7 + 66)] == 0x70 && (ram[physical(EM_A7 + 72)] & 0x80));
            assert(syn68k_mapped_cpu_run(&cpu, 5, &run));
            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == access_handler + 12 && EM_A7 == stack - 60 &&
                   cpu_state.fpu.pending_vector == vector);
        }
        assert(syn68k_mapped_cpu_run(&cpu, nested ? 1 : cleanup_steps, &run));
    }
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == vector && run.step.format == 3 &&
           cpu.pc == next && run.step.exception_pc == next && run.step.fault_address == operand);
    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == fpu_handler && EM_A7 == stack - 12);
    assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 2 && cpu.pc == next && EM_A7 == stack);
    assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    for (unsigned i = 0; i < width / 8; ++i)
        assert(ram[physical(operand + i)] == (uint8)(integer >> (width - (i + 1) * 8)));
    for (unsigned i = width / 8; i < 4; ++i)
        assert(ram[physical(operand + i)] == 0xa5);

    const unsigned frame = physical(output);
    assert(ram[frame] == 0x41 && ram[frame + 1] == 0x60);
    assert(ram[frame + 0x58] == (source_exp >> 8) && ram[frame + 0x59] == (source_exp & 0xff));
    for (unsigned i = 0; i < 8; ++i)
        assert(ram[frame + 0x5c + i] == (uint8)(etemp >> (56 - i * 8)));
    assert(cpu_state.fpu.regs[0].exponent == source_exp && cpu_state.fpu.regs[0].significand == source);
    const unsigned offsets[] = {0x18, 0x4c}; /* WBTEMP and FPTEMP */
    for (unsigned i = 0; i < sizeof offsets / sizeof *offsets; ++i) {
        unsigned field = frame + offsets[i];
        uint64_t significand = 0;
        for (unsigned byte = 0; byte < 8; ++byte)
            significand = significand << 8 | ram[field + 4 + byte];
        int special = ram[field] == 0xc0 && !ram[field + 1] && significand == mantissa;
        assert(special == (int)endpoint);
    }
    memory.native = NULL;
}

int main(int argc, char** argv)
{
    assert(argc == 1 || argc == 3);
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc == 3 ? argv[1] : ""));
    uint64_t compiled = syn68k_native_compile_count(), hits = syn68k_aot_hit_count();
    unsigned count = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned width = 8; width <= 32; width *= 2)
                for (enum IntegerMoveFault fault = MOVE_OK; fault <= MOVE_ATC_FAULT; ++fault)
                    for (unsigned kind = 0; kind < 4; ++kind) {
                        integer_moveout_exception(config, page, width, fault, kind, 0, 0);
                        ++count;
                    }
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned width = 8; width <= 32; width *= 2) {
                integer_moveout_exception(config, page, width, MOVE_BUS_FAULT, 2, 1, 0);
                ++count;
                if (width != 8) {
                    integer_moveout_exception(config, page, width, MOVE_BUS_FAULT, 2, 0, 1);
                    integer_moveout_exception(config, page, width, MOVE_ATC_FAULT, 2, 0, 1);
                    count += 2;
                }
            }
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned busy = 0; busy < 6; ++busy)
                for (unsigned post = 0; post < 2; ++post)
                    for (unsigned precision = 0; precision < 3; ++precision)
                        for (unsigned rounding = 0; rounding < 4; ++rounding)
                            for (unsigned mask = 0; mask < 5; ++mask)
                                for (unsigned command = 0; command < 3; ++command)
                                    for (unsigned flags = 0; flags < 4; ++flags)
                                        for (unsigned oldstate = 0; oldstate < 3; ++oldstate) {
                                            if (busy == 3 && (mask != 3 || flags != 3))
                                                continue; /* A pending E3 needs no arithmetic writeback. */
                                            completion_case(config, page, busy, post, precision, rounding, mask,
                                                            command, flags, oldstate);
                                            ++count;
                                        }
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned precision = 0; precision < 3; ++precision)
                    for (unsigned valid = 0; valid < 2; ++valid) {
                        software_writeback_case(config, page, post, precision, valid);
                        ++count;
                    }
    uint64_t emitted = syn68k_native_compile_count() - compiled, loaded = syn68k_aot_hit_count() - hits;
    if (argc == 3)
        assert(atoi(argv[2]) ? !emitted && loaded : emitted);
    printf("%u FPSP-completed E1/mask/flags/idle/next-instruction/save/integer exceptions cases passed; emitted=%llu hits=%llu\n", count,
           (unsigned long long)emitted, (unsigned long long)loaded);
    return 0;
}
