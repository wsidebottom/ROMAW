/*+===================================================================
  File:      mapped-fpu-restore-capture-test.c

  Summary:   Verify captured 68040 FRESTORE images, resumed operations, bus faults, and guest recovery.
  Classes:   This C source declares no classes.
  Functions: CAPTURE_TEST_ENTRY runs the grouped restore fixture; __wrap_syn68k_fpu_finish_frame verifies native exits.
  Origin:    ROMAW mapped FPU fixtures and the bundled Motorola FPSP continuation layout.
  Copyright and Legal notices: See the original SPDX notice below.
===================================================================+*/
/* SPDX-License-Identifier: MIT */
/* FRESTORE consumes a captured frame image; resumption must not sample it again. */
#define main unused_mmu_fpu_fixture
#include "mmu040-fpu-test.c"
#undef main
#include "mapped-cpu.h"
#include "native040.h"
#include "jit-x64.h"
#include <stdlib.h>
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
#include "fpu-captured.h"

static unsigned complete_captures;
static int expect_direct_restore;
int __real_syn68k_fpu_finish_frame(const Syn68kFPUFrame*, Syn68kMMU040Memory*, Syn68kFPUStep*);

int __wrap_syn68k_fpu_finish_frame(const Syn68kFPUFrame* captured, Syn68kMMU040Memory* memory, Syn68kFPUStep* result)
{
    assert(!expect_direct_restore);
    unsigned format = captured->header >> 16;
    if ((captured->opcode & 0xffc0) == 0xf340 && (format == 0x4130 || format == 0x4160)) {
        unsigned expected = format == 0x4130 ? 52 : 100;
        assert(captured->image && captured->image_size == expected);
        ++complete_captures;
    }
    return __real_syn68k_fpu_finish_frame(captured, memory, result);
}
#endif

static unsigned visits[25], word_address[25], words, callback_mode, fail_word;
static unsigned source_attempts, duplicate_faults;
static Syn68kMMU040Native native_binding;

static int captured_read(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                         unsigned fc)
{
    for (unsigned word = 0; word < words; ++word)
        if (address == word_address[word]) {
            assert(size == 4 && fc == 5);
            ++source_attempts;
            unsigned visit = ++visits[word];
            if (word == fail_word || (visit > 1 && (callback_mode == 2 || (callback_mode == 3 && word >= 4)))) {
                if (visit > 1)
                    ++duplicate_faults;
                memset(bytes, 0xee, size);
                return 0;
            }
            if (visit > 1 && callback_mode == 1) {
                memset(bytes, 0, size);
                return 1;
            }
            break;
        }
    return operand_read(opaque, address, bytes, size, attributes, fc);
}

static void image_long(unsigned char* image, unsigned offset, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i)
        image[offset + i] = value >> (24 - i * 8);
}

/* Null, idle, software/unimplemented, E1 short, E3 busy, E1 busy,
   simultaneous E1/E3 and the restored busy conversion marker. */
static unsigned make_image(unsigned kind, unsigned char image[100])
{
    memset(image, 0, 100);
    if (kind < 2) {
        image_long(image, 0, kind ? 0x41000000 : 0);
        return 4;
    }
    unsigned size = kind < 4 ? 52 : 100;
    image_long(image, 0, size == 52 ? 0x41300000 : 0x41600000);
    image_long(image, size - 36, (kind == 2 ? 0x5c00u : 0x0022u) << 16);
    image_long(image, size - 28, (kind == 2 ? 0 : kind == 4 || kind == 7 ? 2 : kind == 6 ? 6 : 4) << 24);
    image_long(image, size - 24, 0x40000000);
    image_long(image, size - 20, 0x80000000); /* FPTEMP = 2. */
    image_long(image, size - 12, 0x3fff0000);
    image_long(image, size - 8, 0x80000000); /* ETEMP = 1. */
    if (size == 100) {
        image_long(image, 0x18, 0x3fff0000);
        image_long(image, 0x1c, 0x80000000); /* WBTEMP = 1. */
        image_long(image, 0x28, 0x13572468);
        image_long(image, 0x34, 0x00120000); /* FADD writeback operation, FP0. */
        if (kind == 7)
            image[8] = 0xfe;
    }
    return size;
}

static Syn68kMappedCPU setup(unsigned config, unsigned page, unsigned kind, unsigned frame, unsigned postincrement,
                             unsigned old_busy, unsigned fpcr)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    memory.read = captured_read;
    for (unsigned reg = 0; reg < 16; ++reg)
        EM_DREG(reg) = 0x11220000u + reg * 0x101;
    EM_A0 = frame;
    EM_A7 = cpu_state.isp = 0x201c0;
    cpu_state.vbr = 0x20000;
    cpu_state.fpu.fpcr = fpcr;
    cpu_state.fpu.fpsr = 0;
    cpu_state.fpu.fpiar = 0x11223344;
    cpu_state.fpu.regs[0].exponent = 0x4002;
    cpu_state.fpu.regs[0].significand = UINT64_C(0x9000000000000000); /* Old FP0 = 9. */
    if (old_busy) {
        cpu_state.fpu.null_state = 0;
        cpu_state.fpu.frame_size = 100;
        cpu_state.fpu.pending_vector = 49;
        memset(cpu_state.fpu.frame, 0x6d, sizeof cpu_state.fpu.frame);
        cpu_state.fpu.frame[0] = 0x41;
        cpu_state.fpu.frame[1] = 0x60;
    }
    unsigned char image[100];
    unsigned size = make_image(kind, image);
    words = size / 4;
    for (unsigned i = 0; i < size; ++i)
        ram[physical(frame + i)] = image[i];
    for (unsigned i = 0; i < words; ++i)
        word_address[i] = physical(frame + i * 4);
    memset(visits, 0, sizeof visits);
    source_attempts = duplicate_faults = callback_mode = 0;
    fail_word = UINT32_MAX;
    code_word(0x10000, postincrement ? 0xf358 : 0xf350);
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native_binding, (Syn68kNative040RAM){0}));
    return (Syn68kMappedCPU){.pc = 0x10000, .memory = &memory, .native = config & 1};
}

static void expect_registers(const CPUState* before, unsigned frame, unsigned size, unsigned postincrement)
{
    for (unsigned reg = 0; reg < 16; ++reg)
        assert(EM_DREG(reg) == (reg == 8 ? frame + (postincrement ? size : 0) : before->regs[reg].ul.n));
    assert(cpu_state.sr == before->sr && cpu_state.ccc == before->ccc && cpu_state.ccv == before->ccv &&
           cpu_state.ccnz == before->ccnz && cpu_state.ccn == before->ccn && cpu_state.ccx == before->ccx);
}

static void expect_value(unsigned kind)
{
    if (kind == 0) {
        assert(cpu_state.fpu.null_state && !cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
        return;
    }
    assert(!cpu_state.fpu.null_state);
    if (kind == 2) {
        assert(cpu_state.fpu.frame_size == 52 && cpu_state.fpu.pending_vector == 11);
    }
    else {
        assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    }
    unsigned exponent = kind == 1 || kind == 2 ? 0x4002 : kind == 4 ? 0x3fff : 0x4000;
    uint64_t significand = kind == 1 || kind == 2 ? UINT64_C(0x9000000000000000)
                           : kind == 4            ? UINT64_C(0x8000000000000000)
                                                  : UINT64_C(0xc000000000000000);
    assert(cpu_state.fpu.regs[0].exponent == exponent && cpu_state.fpu.regs[0].significand == significand);
}

static void expect_once(unsigned consumed)
{
    assert(source_attempts == consumed && !duplicate_faults);
    for (unsigned i = 0; i < words; ++i)
        assert(visits[i] == (i < consumed));
}

static void capture_matrix(void)
{
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned old = 0; old < 2; ++old)
                    for (unsigned kind = 0; kind < 8; ++kind)
                        for (unsigned precision = 0; precision < 3; ++precision)
                            for (unsigned rounding = 0; rounding < 4; ++rounding)
                                for (unsigned placement = 0; placement < 3; ++placement) {
                                    unsigned char image[100];
                                    unsigned size = make_image(kind, image), page_bytes = page ? 8192 : 4096;
                                    unsigned boundary = 0x20000 + page_bytes;
                                    unsigned frame = placement == 0   ? 0x20040
                                                     : placement == 1 ? boundary - 4
                                                                      : boundary - size + 4;
                                    unsigned fpcr = precision * 0x40 + rounding * 0x10;
                                    Syn68kMappedCPU cpu = setup(0, page, kind, frame, post, old, fpcr);
                                    CPUState before = cpu_state;
                                    Syn68kMappedRun run;
                                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
                                    expect_value(kind);
                                    Syn68kFPUState expected = cpu_state.fpu;
                                    expect_registers(&before, frame, size, post);
                                    for (unsigned variation = 0; variation < 4; ++variation) {
                                        cpu = setup(config, page, kind, frame, post, old, fpcr);
                                        before = cpu_state;
                                        callback_mode = variation == 3 ? 0 : variation + 1;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                                        expect_direct_restore = config & 1;
#endif
                                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                                        expect_direct_restore = 0;
#endif
                                        if (run.reason != SYN68K_MAPPED_BUDGET ||
                                            memcmp(&cpu_state.fpu, &expected, sizeof expected))
                                            fprintf(
                                                stderr,
                                                "capture config=%u page=%u post=%u old=%u kind=%u fpcr=%x place=%u mode=%u reason=%u vector=%u reads=%u\n",
                                                config, page, post, old, kind, fpcr, placement, callback_mode,
                                                run.reason, run.step.vector, source_attempts);
                                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 &&
                                               !memcmp(&cpu_state.fpu, &expected, sizeof expected));
                                        expect_value(kind);
                                        expect_registers(&before, frame, size, post);
                                        expect_once(size / 4);
                                        ++cases;
                                    }
                                }
}

static void fault_matrix(void)
{
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned old = 0; old < 2; ++old)
                    for (unsigned kind = 0; kind < 8; ++kind) {
                        unsigned char image[100];
                        unsigned size = make_image(kind, image), count = size / 4;
                        unsigned boundary = 0x20000 + (page ? 8192 : 4096);
                        for (unsigned split = 0; split <= count; ++split)
                            for (unsigned bad = 0; bad < count; ++bad) {
                                unsigned frame = boundary - split * 4;
                                Syn68kMappedCPU cpu = setup(config, page, kind, frame, post, old, 0xa0);
                                CPUState before = cpu_state;
                                fail_word = bad;
                                Syn68kMappedRun run;
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(
                                    run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 &&
                                    cpu.pc == 0x10000 && !run.completed && run.step.access.request == frame + bad * 4 &&
                                    run.step.access.logical == frame + bad * 4 && run.step.access.size == 4 &&
                                    run.step.access.fc == 5 && !run.step.access.completed && run.step.access.bus_error);
                                assert(!memcmp(&cpu_state.fpu, &before.fpu, sizeof before.fpu));
                                expect_registers(&before, frame, size, 0);
                                expect_once(bad + 1);
                                ++cases;
                            }
                        for (unsigned split = 0; split < count; ++split) {
                            unsigned frame = boundary - split * 4;
                            Syn68kMappedCPU cpu = setup(config, page, kind, frame, post, old, 0xa0);
                            CPUState before = cpu_state;
                            put32(pte(boundary), 0);
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && cpu.pc == 0x10000 &&
                                   !run.completed && run.step.access.request == boundary &&
                                   run.step.access.logical == boundary && run.step.access.size == 4 &&
                                   run.step.access.fc == 5 && !run.step.access.completed &&
                                   !run.step.access.bus_error && run.step.access.translation.fault == MMU040_INVALID);
                            assert(!memcmp(&cpu_state.fpu, &before.fpu, sizeof before.fpu));
                            expect_registers(&before, frame, size, 0);
                            expect_once(split);
                            ++cases;
                        }
                    }
}

static void guest_roundtrips(void)
{
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned old = 0; old < 2; ++old)
                    for (unsigned kind = 2; kind < 8; ++kind)
                        for (unsigned atc = 0; atc < 2; ++atc)
                            for (unsigned position = 0; position < 3; ++position) {
                                unsigned char image[100];
                                unsigned size = make_image(kind, image), count = size / 4;
                                unsigned boundary = 0x20000 + (page ? 8192 : 4096);
                                unsigned bad = position == 0 ? 1 : position == 1 ? count / 2 : count - 1;
                                unsigned frame = boundary - bad * 4;
                                Syn68kMappedCPU cpu = setup(0, page, kind, frame, post, old, 0x90);
                                Syn68kMappedRun run;
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_BUDGET);
                                Syn68kFPUState expected = cpu_state.fpu;
                                cpu = setup(config, page, kind, frame, post, old, 0x90);
                                unsigned source_pte = pte(boundary);
                                if (atc)
                                    put32(source_pte, 0);
                                else
                                    fail_word = bad;
                                CPUState before = cpu_state;
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 &&
                                       run.step.restartable_read &&
                                       !memcmp(&cpu_state.fpu, &before.fpu, sizeof before.fpu));
                                fail_word = UINT32_MAX;
                                put32(physical(cpu_state.vbr + 8), 0x10080);
                                unsigned steps = 1;
                                if (atc) {
                                    unsigned table_page = source_pte & ~((page ? 8192 : 4096) - 1u);
                                    put32(pte(0x30000), table_page | 1);
                                    unsigned target = 0x30000 + source_pte - table_page;
                                    const unsigned repair[] = {0x23fc,         1,      0xc001, target >> 16,
                                                               target & 65535, 0xf518, 0x4e73};
                                    for (unsigned i = 0; i < sizeof repair / sizeof *repair; ++i)
                                        code_word(0x10080 + 2 * i, repair[i]);
                                    steps = 3;
                                }
                                else
                                    code_word(0x10080, 0x4e73);
                                Syn68kMappedDelivery delivery;
                                assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x10080);
                                assert(syn68k_mapped_cpu_run(&cpu, steps, &run));
                                assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10000 &&
                                       !memcmp(&cpu_state.fpu, &before.fpu, sizeof before.fpu));
                                memset(visits, 0, sizeof visits);
                                source_attempts = duplicate_faults = 0;
                                callback_mode = 3; /* A second frame sample would fault during retry. */
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 &&
                                       !memcmp(&cpu_state.fpu, &expected, sizeof expected));
                                expect_registers(&before, frame, size, post);
                                expect_value(kind);
                                expect_once(count);
                                ++cases;
                            }
}

static void quiescent_frame_matrix(void)
{
    for (unsigned page = 0; page < 2; ++page)
        for (unsigned post = 0; post < 2; ++post)
            for (unsigned old = 0; old < 2; ++old)
                for (unsigned split = 0; split <= 25; ++split) {
                    unsigned frame = 0x20000 + (page ? 8192 : 4096) - split * 4;
                    for (unsigned count = 0; count <= 25; ++count) {
                        Syn68kMappedCPU cpu = setup(0, page, 4, frame, post, old, 0xa0);
                        ram[physical(frame + 0x48)] = 0;
                        fail_word = count;
                        Syn68kMappedRun expected;
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &expected));
                        Syn68kFPUState expected_fpu = cpu_state.fpu;
                        for (unsigned config = 1; config < 4; config += 2) {
                            cpu = setup(config, page, 4, frame, post, old, 0xa0);
                            ram[physical(frame + 0x48)] = 0;
                            CPUState before = cpu_state;
                            fail_word = count;
                            callback_mode = 2;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = count == 25;
#endif
                            Syn68kMappedRun actual;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &actual));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = 0;
#endif
                            assert(actual.reason == expected.reason && actual.completed == expected.completed);
                            assert(!memcmp(&cpu_state.fpu, &expected_fpu, sizeof expected_fpu));
                            expect_registers(&before, frame, 100, post && count == 25);
                            expect_once(count == 25 ? 25 : count + 1);
                            if (count < 25)
                                assert(actual.step.vector == 2 && cpu.pc == 0x10000 &&
                                       actual.step.access.logical == frame + count * 4);
                            else
                                assert(actual.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
                            ++cases;
                        }
                    }
                }
}

static Syn68kMappedCPU short_frame(unsigned config, unsigned command, unsigned flags, unsigned frame)
{
    unsigned page = command & 1, post = !!(command & 2), old = !!(command & 4);
    Syn68kMappedCPU cpu = setup(config, page, 2, frame, post, old, 0xa0);
    ram[physical(frame + 16)] = command >> 8;
    ram[physical(frame + 17)] = command & 255;
    ram[physical(frame + 24)] = flags & 1;
    ram[physical(frame + 25)] = (flags & 2) << 6;
    return cpu;
}

static void short_frame_command_matrix(void)
{
    for (unsigned flags = 0; flags < 4; ++flags)
        for (unsigned command = 0; command < 65536; ++command) {
            unsigned boundary = 0x20000 + ((command & 1) ? 8192 : 4096);
            unsigned frame = boundary - 4 * ((command >> 3) % 14);
            Syn68kMappedCPU cpu = short_frame(0, command, flags, frame);
            Syn68kMappedRun run;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
            Syn68kFPUState expected = cpu_state.fpu;
            cpu = short_frame(command & 8 ? 3 : 1, command, flags, frame);
            CPUState before = cpu_state;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            unsigned captures = complete_captures;
            expect_direct_restore = 1;
#endif
            callback_mode = 2;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            expect_direct_restore = 0;
            assert(complete_captures == captures);
#endif
            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
            assert(!memcmp(&cpu_state.fpu, &expected, sizeof expected));
            expect_registers(&before, frame, 52, !!(command & 2));
            expect_once(13);
            ++cases;
        }
}

#ifndef CAPTURE_TEST_ENTRY
#define CAPTURE_TEST_ENTRY main
#endif
static void pending_arithmetic_frames(void)
{
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned shape = 0; shape < 5; ++shape) {
            unsigned size = shape ? 100 : 52, stages = shape == 2 || shape == 4 ? 6 : 4;
            unsigned frame = 0x20040;
            Syn68kMappedCPU cpu = setup(config, 0, shape ? 4 : 2, frame, 1, 1, shape == 1 ? 0 : 0x4000);
            ram[physical(frame + size - 36)] = 0;
            ram[physical(frame + size - 35)] = shape >= 3 ? 0x7e : 0x22;
            if (shape >= 3)
                ram[physical(frame + 0x3c)] = 0x80; /* Unsupported ETEMP. */
            ram[physical(frame + size - 28)] = stages;
            cpu_state.fpu.fpsr = shape >= 3 ? 0 : shape ? 0x5000 : 0x4000;
            Syn68kFP80 before = cpu_state.fpu.regs[0];
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            expect_direct_restore = config & 1;
#endif
            Syn68kMappedRun run;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            expect_direct_restore = 0;
#endif
            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
            assert(EM_A0 == frame + size && cpu_state.fpu.frame_size == size);
            assert(cpu_state.fpu.pending_vector == (shape >= 3 ? 55 : shape ? 53 : 54));
            assert(cpu_state.fpu.frame[size - 28] == (shape == 4 ? 4 : stages));
            if (shape == 4)
                before = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
            assert(cpu_state.fpu.regs[0].exponent == before.exponent &&
                   cpu_state.fpu.regs[0].significand == before.significand);
            ++cases;
        }
}

static void arithmetic_replay_operations(void)
{
    const unsigned operations[] = {0,    4,    5,    0x18, 0x1a, 0x20, 0x22, 0x23, 0x24, 0x27,
                                   0x28, 0x38, 0x3a, 0x40, 0x44, 0x41, 0x45, 0x58, 0x5c, 0x5a,
                                   0x5e, 0x60, 0x64, 0x62, 0x66, 0x63, 0x67, 0x68, 0x6c};
    for (unsigned i = 0; i < sizeof operations / sizeof *operations; ++i)
        for (unsigned variant = 0; variant < 16; ++variant) {
            unsigned frame = 0x20040;
            int divide_inexact = (variant == 2 || variant == 4) && (operations[i] == 0x20 || operations[i] == 0x24);
            int negative_sqrt =
                variant == 15 && (operations[i] == 4 || operations[i] == 5 || (operations[i] & ~4u) == 0x41);
            int divide = operations[i] == 0x20 || operations[i] == 0x24 || (operations[i] & ~4u) == 0x60;
            unsigned pending = negative_sqrt ? 52 : variant == 13 ? 54 : variant == 14 && divide ? 50 : 0;
            Syn68kFPUState expected;
            for (unsigned config = 0; config < 2; ++config) {
                unsigned fpcr = variant == 4    ? 0x0200
                                : variant == 13 ? 0x4000
                                : variant == 14 ? 0x0400
                                : variant == 15 ? 0x2000
                                                : 0;
                Syn68kMappedCPU cpu = setup(config, 0, 6, frame, 1, 0, fpcr);
                ram[physical(frame + 0x41)] = operations[i] | 0x80; /* FP1 differs from the older E3 FP0. */
                if (variant == 1 || variant == 15)
                    ram[physical(frame + 0x58)] |= 0x80;
                if (variant == 3)
                    ram[physical(frame + 0x3d)] = 0x80; /* Older E3 rounding sets INEX. */
                if (variant == 5 || variant == 7 || variant == 14) {
                    ram[physical(frame + 0x58)] = 0x80;
                    ram[physical(frame + 0x59)] = 0;
                    ram[physical(frame + 0x5c)] = 0; /* ETEMP = -0. */
                }
                if (variant == 6 || variant == 7) {
                    ram[physical(frame + 0x4c)] = 0;
                    ram[physical(frame + 0x50)] = 0; /* FPTEMP = +0. */
                }
                if (variant >= 8 && variant <= 10) {
                    ram[physical(frame + 0x58)] = 0x7f;
                    ram[physical(frame + 0x59)] = 0xff;
                    ram[physical(frame + 0x5c)] = variant == 8 ? 0x80 : variant == 9 ? 0xc0 : 0;
                    ram[physical(frame + 0x63)] = variant == 9 ? 0xa5 : 0;
                }
                if (variant == 11) {
                    ram[physical(frame + 0x58)] = 0x7f;
                    ram[physical(frame + 0x59)] = 0xff;
                    ram[physical(frame + 0x5c)] = 0xc0;
                    ram[physical(frame + 0x63)] = 0xa5;
                    ram[physical(frame + 0x4c)] = 0xff;
                    ram[physical(frame + 0x4d)] = 0xff;
                    ram[physical(frame + 0x50)] = 0xc0;
                    ram[physical(frame + 0x57)] = 0x5a;
                }
                if (variant == 12 || variant == 13) {
                    ram[physical(frame + 0x58)] = 0x7f;
                    ram[physical(frame + 0x59)] = 0xff;
                    ram[physical(frame + 0x5c)] = 0x80;
                    ram[physical(frame + 0x63)] = 0x32;
                }
                if (divide_inexact) {
                    ram[physical(frame + 0x58)] = 0x40;
                    ram[physical(frame + 0x59)] = 0;
                    ram[physical(frame + 0x5c)] = 0xc0; /* ETEMP = 3. */
                }
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                expect_direct_restore = config;
#endif
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                expect_direct_restore = 0;
#endif
                assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
                assert(EM_A0 == frame + 100);
                if (pending) {
                    assert(cpu_state.fpu.pending_vector == pending && cpu_state.fpu.frame_size == 52);
                    assert(cpu_state.fpu.frame[0] == 0x41 && cpu_state.fpu.frame[1] == 0x30 &&
                           cpu_state.fpu.frame[24] == 4 && cpu_state.fpu.fpiar == 0x13572468);
                }
                if (divide_inexact || variant == 3) {
                    assert((cpu_state.fpu.fpsr & 0x0208) == 0x0208);
                    assert(cpu_state.fpu.pending_vector == (variant == 4 ? 49 : 0));
                }
                if (!config)
                    expected = cpu_state.fpu;
                else
                    assert(!memcmp(&cpu_state.fpu, &expected, sizeof expected));
                ++cases;
            }
        }
}

static void combined_stage_rounding(void)
{
    for (unsigned page = 0; page < 2; ++page)
        for (unsigned precision = 0; precision < 3; ++precision)
            for (unsigned rounding = 0; rounding < 4; ++rounding)
                for (unsigned destination = 0; destination < 2; ++destination) {
                    Syn68kFPUState expected;
                    for (unsigned config = 0; config < 4; ++config) {
                        unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                        unsigned fpcr = precision << 6 | rounding << 4;
                        Syn68kMappedCPU cpu = setup(config, page, 6, frame, 1, 0, fpcr);
                        ram[physical(frame + 0x41)] = destination << 7 | 0x20; /* E1 FDIV. */
                        ram[physical(frame + 0x3d)] = 0x80;                    /* E3 has a sticky rounding bit. */
                        ram[physical(frame + 0x58)] = 0x40;
                        ram[physical(frame + 0x59)] = 0;
                        ram[physical(frame + 0x5c)] = 0xc0; /* ETEMP = 3, FPTEMP = 2. */
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                        expect_direct_restore = config & 1;
#endif
                        Syn68kMappedRun run;
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                        expect_direct_restore = 0;
#endif
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                        assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                        assert((cpu_state.fpu.fpsr & 0x208) == 0x208);
                        assert(cpu_state.fpu.fpiar == 0x13572468);
                        expect_once(25);
                        if (!config)
                            expected = cpu_state.fpu;
                        else
                            assert(!memcmp(&cpu_state.fpu, &expected, sizeof expected));
                        ++cases;
                    }
                }
}

static void tagged_exponent_replay(void)
{
    const unsigned operations[] = {0x20, 0x38, 0x3a};
    for (unsigned i = 0; i < sizeof operations / sizeof *operations; ++i)
        for (unsigned negative = 0; negative < 2; ++negative) {
            Syn68kFPUState expected;
            for (unsigned config = 0; config < 2; ++config) {
                unsigned frame = 0x20040;
                Syn68kMappedCPU cpu = setup(config, 0, 5, frame, 1, 0, 0);
                ram[physical(frame + 0x41)] = operations[i];
                ram[physical(frame + 0x3c)] = 0x10;
                ram[physical(frame + 0x58)] = negative ? 0xff : 0x7f;
                ram[physical(frame + 0x59)] = 0xff; /* ETEMP exponent -1. */
                if (operations[i] == 0x20) {
                    ram[physical(frame + 0x44)] = 0x10;
                    ram[physical(frame + 0x4c)] = 0x7f;
                    ram[physical(frame + 0x4d)] = 0xff; /* FPTEMP exponent -1. */
                }
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                expect_direct_restore = config;
#endif
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                expect_direct_restore = 0;
#endif
                assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                if (!config)
                    expected = cpu_state.fpu;
                else
                    assert(!memcmp(&cpu_state.fpu, &expected, sizeof expected));
                ++cases;
            }
        }
}

static void tagged_zero_compare_replay(void)
{
    const unsigned images[] = {3, 5, 7};
    const unsigned exponents[] = {0x7fff, 0x7fc2}; /* Normalized internal exponents -1 and -62. */
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned image = 0; image < sizeof images / sizeof *images; ++image)
                for (unsigned exponent = 0; exponent < sizeof exponents / sizeof *exponents; ++exponent)
                    for (unsigned signs = 0; signs < 4; ++signs)
                        for (unsigned tiny_target = 0; tiny_target < 2; ++tiny_target) {
                            unsigned kind = images[image], size = kind == 3 ? 52 : 100;
                            unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                            unsigned tiny = frame + size - (tiny_target ? 24 : 12);
                            unsigned zero = frame + size - (tiny_target ? 12 : 24);
                            unsigned tiny_sign = signs & 1 ? 0x8000 : 0;
                            unsigned zero_sign = signs & 2 ? 0x8000 : 0;
                            int less = tiny_target ? !!tiny_sign : !tiny_sign;
                            Syn68kMappedCPU cpu = setup(config, page, kind, frame, 1, 0, 0);
                            if (kind == 7)
                                ram[physical(frame + size - 28)] = 0; /* Stage-free FPSP continuation. */
                            ram[physical(frame + size - 40)] = tiny_target ? 0x30 : 0x10;
                            ram[physical(frame + size - 32)] = tiny_target ? 0x10 : 0x30;
                            put32(physical(frame + size - 36), 0x00380000); /* FCMP. */
                            put32(physical(tiny), (tiny_sign | exponents[exponent]) << 16);
                            put32(physical(tiny + 4), 0x80000000);
                            put32(physical(tiny + 8), 0);
                            put32(physical(zero), zero_sign << 16);
                            put32(physical(zero + 4), 0);
                            put32(physical(zero + 8), 0);
                            code_word(0x10002, 0xf284); /* FBOLT.W. */
                            code_word(0x10004, 8);
                            code_word(0x10006, 0x4e71);
                            code_word(0x1000c, 0x4e71);
                            CPUState before = cpu_state;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = config & 1;
#endif
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = 0;
#endif
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
                            assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                            assert(!memcmp(cpu_state.fpu.regs, before.fpu.regs, sizeof before.fpu.regs));
                            assert((cpu_state.fpu.fpsr & 0x0f000000) == (less ? 0x08000000u : 0));
                            expect_registers(&before, frame, size, 1);
                            expect_once(size / 4);
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == (less ? 0x1000cu : 0x10006u));
                            ++cases;
                        }
}

/* FPSP res_func marks a continuation with CU_SAVEPC=$fe and clears E1.
   FPSR can still report the instruction that preceded this frame. */
static void stage_free_conversion_replay(void)
{
    static const unsigned status[] = {0x4000, 0x2000, 0x0400, 0x1000, 0x0800, 0x0200};
    static const unsigned vectors[] = {54, 52, 50, 53, 51, 49};
    for (unsigned page = 0; page < 2; ++page)
        for (unsigned stage = 0; stage <= 4; stage += 2)
            for (unsigned i = 0; i < sizeof status / sizeof *status; ++i)
                for (unsigned config = 0; config < 4; ++config) {
                    unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                    Syn68kMappedCPU cpu = setup(config, page, 7, frame, 1, 0, status[i]);
                    ram[physical(frame + 0x48)] = stage;
                    cpu_state.fpu.fpsr = status[i] | 0x00000008;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = config & 1;
#endif
                    Syn68kMappedRun run;
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = 0;
#endif
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                    if (stage == 4 || (stage == 2 && (status[i] & 0x1a00))) {
                        assert(cpu_state.fpu.frame_size == 100 && cpu_state.fpu.pending_vector == vectors[i]);
                        assert(cpu_state.fpu.fpsr == (status[i] | 8));
                    }
                    else {
                        assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                        assert(cpu_state.fpu.regs[0].exponent == 0x4000);
                        assert(cpu_state.fpu.regs[0].significand == UINT64_C(0xc000000000000000)); /* 2 + 1. */
                        assert(cpu_state.fpu.fpsr == 8 && cpu_state.fpu.fpiar == 0x13572468);
                    }
                    expect_once(25);
                    ++cases;
                }
}

static void reposted_numeric_guest_roundtrips(void)
{
    const struct {
        unsigned vector, command, fpcr, status, posted_size;
        uint32_t source_header, source_hi, source_lo, target_header;
        uint64_t rounded_significand;
        unsigned writeback_exponent, writeback_exponent15;
    } faults[] = {
        {50, 0x20, 0x0400, 0x0400, 52, 0x80000000, 0, 0, 0x40000000, 0, 0, 0},
        {52, 0x04, 0x2000, 0x2000, 52, 0xbfff0000, 0x80000000, 0, 0x40000000, 0, 0, 0},
        {54, 0x22, 0x4000, 0x4000, 52, 0x7fff0000, 0x80000000, 1, 0x40000000, 0, 0, 0},
        {49, 0x20, 0x0200, 0x0200, 100, 0x40000000, 0xc0000000, 0, 0x40000000, UINT64_C(0xaaaaaaaaaaaaaaab), 0x3ffe, 0},
        {49, 0x24, 0x0200, 0x0200, 100, 0x40000000, 0xc0000000, 0, 0x40000000, UINT64_C(0xaaaaab0000000000), 0x3ffe, 0},
        {53, 0x20, 0x0040, 0x1000, 100, 0x3f800000, 0x80000000, 0, 0x40000000, 0, 0x407f, 0},
        {51, 0x20, 0x0040, 0x0800, 100, 0x40800000, 0x80000000, 0, 0x3fff0000, 0, 0x3f7e, 0},
        {51, 0x41, 0x0000, 0x0a00, 100, 0x3f000000, 0x80000000, 0, 0x3fff0000, 0, 0x3f7f, 0},
        {53, 0x40, 0x0000, 0x1000, 52, 0x40800000, 0x80000000, 0, 0x3fff0000, 0, 0, 0},
        {51, 0x40, 0x0000, 0x0800, 52, 0x3f800000, 0x80000000, 0, 0x3fff0000, 0, 0, 0},
        {53, 0x20, 0x0000, 0x1000, 100, 0x00010000, 0x80000000, 0, 0x7ffe0000, 0, 0x3ffc, 1},
        {51, 0x20, 0x0000, 0x0800, 100, 0x7ffe0000, 0x80000000, 0, 0x00010000, 0, 0x4002, 1},
    };

    const unsigned images[] = {3, 5, 6, 7};
    for (unsigned n = 0; n < sizeof faults / sizeof *faults; ++n)
        for (unsigned image = 0; image < sizeof images / sizeof *images; ++image)
            for (unsigned page = 0; page < 2; ++page)
                for (unsigned post = 0; post < 2; ++post) {
                    Syn68kFPUState checked;
                    for (unsigned config = 0; config < 4; ++config) {
                        const unsigned kind = images[image], size = kind == 3 ? 52 : 100;
                        const unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                        const unsigned output = 0x20240, handler = 0x10100, vector = faults[n].vector;
                        Syn68kMappedCPU cpu = setup(config, page, kind, frame, post, 1, faults[n].fpcr);
                        const unsigned sp = EM_A7;
                        cpu_state.ccc = cpu_state.ccx = 1;
                        cpu_state.ccv = cpu_state.ccn = cpu_state.ccnz = 0;
                        const unsigned fpiar = size == 52 ? cpu_state.fpu.fpiar : 0x13572468;
                        const uint64_t old_fp1 = UINT64_C(0xf000000000000000);
                        cpu_state.fpu.regs[1] = (Syn68kFP80){0x4002, old_fp1};
                        put32(physical(frame + size - 36), (0x0080 | faults[n].command) << 16);
                        put32(physical(frame + size - 24), faults[n].target_header);
                        put32(physical(frame + size - 12), faults[n].source_header);
                        put32(physical(frame + size - 8), faults[n].source_hi);
                        put32(physical(frame + size - 4), faults[n].source_lo);
                        put32(physical(cpu_state.vbr + 4 * vector), handler);
                        code_word(0x10002, 0xf280); /* FBF, reached again after RTE. */
                        code_word(0x10004, 0);
                        code_word(handler, 0xf311); /* FSAVE (A1). */
                        code_word(handler + 2, 0x4e73);
                        EM_A1 = output;
                        CPUState entry = cpu_state;
                        memset(ram + physical(output), 0xa5, 100);

                        Syn68kMappedRun run;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                        expect_direct_restore = config & 1;
#endif
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                        expect_direct_restore = 0;
#endif
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && run.completed == 1);
                        expect_registers(&entry, frame, size, post);
                        unsigned posted_size = faults[n].posted_size;
                        assert(cpu_state.fpu.pending_vector == vector && cpu_state.fpu.frame_size == posted_size);
                        assert(cpu_state.fpu.fpiar == fpiar && (cpu_state.fpu.fpsr & 0xff00) == faults[n].status);
                        assert(cpu_state.fpu.regs[0].exponent == (kind >= 6 ? 0x3fffu : 0x4002u));
                        assert(cpu_state.fpu.regs[1].exponent == (vector == 49 ? 0x3ffeu : 0x4002u));
                        assert(cpu_state.fpu.regs[1].significand ==
                               (vector == 49 ? faults[n].rounded_significand : old_fp1));
                        expect_once(size / 4);
                        Syn68kFPUState posted = cpu_state.fpu;
                        if (!config)
                            checked = posted;
                        else
                            assert(!memcmp(&checked, &posted, sizeof posted));
                        assert(posted.frame[0] == 0x41 && posted.frame[1] == posted_size - 4);
                        assert(posted.frame[posted_size - 28] == (posted_size == 100 ? 2 : 4));
                        assert(posted.frame[posted_size - 35] == (0x80 | (vector == 52 ? 5u : faults[n].command)));
                        if (posted_size == 100) {
                            unsigned exponent = posted.frame[0x18] << 8 | posted.frame[0x19];
                            assert(exponent == faults[n].writeback_exponent);
                            assert((posted.frame[0x45] >> 4) == faults[n].writeback_exponent15);
                        }
                        if (vector == 49)
                            assert((posted.frame[0x3c] & 3) == 2 && posted.frame[0x3d] == 0x80);

                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == vector &&
                               run.step.format == 0 && run.step.exception_pc == 0x10002 && !run.completed);
                        assert(!memcmp(&posted, &cpu_state.fpu, sizeof posted));
                        Syn68kMappedDelivery delivery;
                        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler && EM_A7 == sp - 8);
                        const unsigned char stacked[] = {0x20, 0x15, 0, 1, 0, 2, 0, vector * 4};
                        assert(!memcmp(ram + physical(sp - 8), stacked, sizeof stacked));

                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == handler + 2);
                        assert(!cpu_state.fpu.pending_vector && !cpu_state.fpu.frame_size);
                        assert(cpu_state.fpu.fpiar == posted.fpiar && cpu_state.fpu.fpsr == posted.fpsr);
                        assert(!memcmp(ram + physical(output), posted.frame, posted_size));
                        for (unsigned i = posted_size; i < 100; ++i)
                            assert(ram[physical(output) + i] == 0xa5);

                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A7 == sp);
                        assert(EM_A0 == frame + post * size && EM_A1 == output);
                        assert(cpu_state.sr == entry.sr && cpu_state.ccc && cpu_state.ccx && !cpu_state.ccv &&
                               !cpu_state.ccn && !cpu_state.ccnz);
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10006);
                        ++cases;
                    }
                }
}

static void writeback_overflow_bit(void)
{
    const uint64_t integer_bit = UINT64_C(0x8000000000000000);
    const uint64_t increments[] = {1, UINT64_C(1) << 40, UINT64_C(1) << 11};
    for (unsigned page = 0; page < 2; ++page)
        for (unsigned precision = 0; precision < 3; ++precision)
            for (unsigned rounding = 0; rounding < 4; ++rounding)
                for (unsigned negative = 0; negative < 2; ++negative)
                    for (unsigned variant = 0; variant < 7; ++variant) {
                        uint64_t step = increments[precision];
                        const uint64_t mantissas[] = {0, step - 1, step, step, step * 3, UINT64_MAX, integer_bit};
                        /* Exact powers and 3, just below the tie, both tie parities,
                           just above the tie, and a carry after rounding. */
                        uint64_t lower = variant == 4   ? integer_bit + step
                                         : variant == 5 ? UINT64_MAX & ~(step - 1)
                                         : variant == 6 ? UINT64_C(0xc000000000000000)
                                                        : integer_bit;
                        int inexact = variant != 0 && variant != 6;
                        int increment = inexact && (rounding == 0   ? variant >= 3
                                                    : rounding == 2 ? negative
                                                    : rounding == 3 ? !negative
                                                                    : 0);
                        uint64_t rounded = lower + (increment ? step : 0);
                        unsigned exponent = (negative << 15) | (rounded ? 0x4000 : 0x4001);
                        if (!rounded)
                            rounded = integer_bit;
                        for (unsigned config = 0; config < 4; ++config) {
                            unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                            Syn68kMappedCPU cpu = setup(config, page, 4, frame, 1, 0, precision << 6 | rounding << 4);
                            put32(physical(frame + 0x18), (0x3fffU | negative << 15) << 16);
                            put32(physical(frame + 0x1c), mantissas[variant] >> 32);
                            put32(physical(frame + 0x20), mantissas[variant]);
                            ram[physical(frame + 0x3c)] = 4 | (variant == 1 ? 2 : 0);
                            ram[physical(frame + 0x3d)] = variant == 3 ? 0x80 : 0;
                            Syn68kFPUState before = cpu_state.fpu;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = config & 1;
#endif
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = 0;
#endif
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                            if (cpu_state.fpu.regs[0].exponent != exponent ||
                                cpu_state.fpu.regs[0].significand != rounded)
                                fprintf(
                                    stderr,
                                    "WBTEMP carry config=%u page=%u precision=%u rounding=%u negative=%u variant=%u "
                                    "FP0=%04x:%016llx expected=%04x:%016llx\n",
                                    config, page, precision, rounding, negative, variant,
                                    cpu_state.fpu.regs[0].exponent,
                                    (unsigned long long)cpu_state.fpu.regs[0].significand, exponent,
                                    (unsigned long long)rounded);
                            assert(cpu_state.fpu.regs[0].exponent == exponent &&
                                   cpu_state.fpu.regs[0].significand == rounded);
                            assert(!cpu_state.fpu.pending_vector && !cpu_state.fpu.frame_size &&
                                   !cpu_state.fpu.null_state);
                            assert(!memcmp(cpu_state.fpu.regs + 1, before.regs + 1, 7 * sizeof before.regs[0]));
                            assert(cpu_state.fpu.fpsr == before.fpsr && cpu_state.fpu.fpiar == before.fpiar &&
                                   cpu_state.fpu.fpcr == before.fpcr);
                            expect_once(25);
                            ++cases;
                        }
                    }
}

static void guest_writeback_recovery(void)
{
    for (unsigned page = 0; page < 2; ++page)
        for (unsigned config = 0; config < 4; ++config)
            for (unsigned negative = 0; negative < 2; ++negative)
                for (unsigned variant = 0; variant < 4; ++variant) {
                    int younger = variant & 1, decimal = variant >= 2;
                    int notification = decimal && !younger, younger_snan = decimal && younger;
                    unsigned control = younger_snan ? 0x4100 : decimal ? 0x0100 : 0x0200;
                    const unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                    const unsigned output = 0x20240, handler = 0x10100, snan_handler = 0x10120;
                    Syn68kMappedCPU cpu = setup(config, page, younger ? 6 : 4, frame, 1, 0, control);
                    const unsigned sp = EM_A7;
                    cpu_state.fpu.fpsr = control | 8;
                    if (notification)
                        cpu_state.fpu.regs[0] = (Syn68kFP80){0x3ffe | negative << 15, UINT64_C(0xb333333333333333)};
                    cpu_state.fpu.regs[1] = (Syn68kFP80){0x4002, UINT64_C(0xe000000000000000)};
                    Syn68kFPUState before = cpu_state.fpu;
                    put32(physical(frame + 0x18), notification ? 0 : (0x3fffU | negative << 15) << 16);
                    put32(physical(frame + 0x1c), notification ? 0 : 0x80000000);
                    ram[physical(frame + 0x3c)] = notification ? 0 : 4; /* WBTM66 makes the magnitude 3. */
                    put32(physical(frame + 0x40), notification ? 0x48000000 : 0x00a20000);
                    if (notification)
                        put32(physical(frame + 0x34), 0);
                    if (decimal) {
                        put32(physical(frame + 0x24), cpu_state.fpu.fpsr);
                        ram[physical(frame + 0x48)] |= 1;
                        ram[physical(frame + 0x49)] |= 0x80;
                    }
                    unsigned char saved[100];
                    for (unsigned i = 0; i < sizeof saved; ++i)
                        saved[i] = ram[physical(frame + i)];
                    put32(physical(cpu_state.vbr + 4 * 49), handler);
                    code_word(0x10002, 0xf280); /* FBF: reports the pending E3 before executing. */
                    code_word(0x10004, 0);
                    code_word(handler, 0xf311);     /* FSAVE (A1). */
                    code_word(handler + 2, 0xf200); /* FMOVE.L D0,FPSR. */
                    code_word(handler + 4, 0x8800);
                    code_word(handler + 6, 0xf351); /* FRESTORE (A1). */
                    code_word(handler + 8, 0x4e73);
                    put32(physical(cpu_state.vbr + 4 * 54), snan_handler);
                    code_word(snan_handler, 0xf312); /* FSAVE (A2). */
                    code_word(snan_handler + 2, 0x4e73);
                    EM_D0 = younger_snan ? 0x4008 : 8; /* Acknowledge inexact. */
                    EM_A2 = output + 0x100;
                    memset(ram + physical(EM_A2), 0xa5, 100);
                    EM_A1 = output;
                    memset(ram + physical(output), 0xa5, sizeof saved);

                    Syn68kMappedRun run;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = config & 1;
#endif
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = 0;
#endif
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                    assert(cpu_state.fpu.pending_vector == 49 && cpu_state.fpu.frame_size == 100);
                    assert(!memcmp(cpu_state.fpu.frame, saved, sizeof saved));
                    assert(!memcmp(cpu_state.fpu.regs, before.regs, sizeof before.regs));
                    expect_once(25);

                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 49 && !run.completed);
                    Syn68kMappedDelivery delivery;
                    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler && EM_A7 == sp - 8);
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == handler + 2);
                    assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                    assert(!memcmp(ram + physical(output), saved, sizeof saved));
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == handler + 6 && cpu_state.fpu.fpsr == EM_D0);
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = config & 1;
#endif
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                    expect_direct_restore = 0;
#endif
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == handler + 8 && EM_A1 == output);
                    assert(cpu_state.fpu.frame_size == (younger_snan ? 100u : 0) &&
                           cpu_state.fpu.pending_vector == (younger_snan ? 54u : 0));
                    assert(cpu_state.fpu.fpsr == EM_D0 && cpu_state.fpu.fpcr == control);
                    if (notification)
                        assert(!memcmp(cpu_state.fpu.regs, before.regs, sizeof before.regs));
                    else
                        assert(cpu_state.fpu.regs[0].exponent == (0x4000 | negative << 15) &&
                               cpu_state.fpu.regs[0].significand == UINT64_C(0xc000000000000000));
                    if (younger && !younger_snan) {
                        assert(cpu_state.fpu.regs[1].exponent == 0x4000 &&
                               cpu_state.fpu.regs[1].significand == UINT64_C(0xc000000000000000));
                        assert(cpu_state.fpu.fpiar == 0x13572468);
                    }
                    else
                        assert(!memcmp(cpu_state.fpu.regs + 1, before.regs + 1, sizeof before.regs[1]));
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A7 == sp);
                    if (younger_snan) {
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 54 && !run.completed);
                        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == snan_handler);
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == snan_handler + 2);
                        assert(!cpu_state.fpu.pending_vector && !cpu_state.fpu.frame_size);
                        assert(ram[physical(EM_A2)] == 0x41 && ram[physical(EM_A2 + 1)] == 0x30);
                        assert(ram[physical(EM_A2 + 52)] == 0xa5);
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A7 == sp);
                    }
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10006);
                    ++cases;
                }
}

static void software_inexact_writeback(void)
{
    const struct {
        unsigned command, writeback;
        unsigned first_flags;
    } forms[] = {
        {0x4820, 0x0010, 0}, /* FDIV.X after FPSP unpacked its decimal source. */
        {0x040e, 0x0026, 3}, /* FSIN completed by FPSP with a synthesized CMDREG3. */
    };

    for (unsigned page = 0; page < 2; ++page)
        for (unsigned form = 0; form < sizeof forms / sizeof *forms; ++form)
            for (unsigned flags = forms[form].first_flags; flags < 4; ++flags)
                for (unsigned enable = 0; enable < 4; ++enable)
                    for (unsigned inexact = 0; inexact < 4; ++inexact)
                        for (unsigned config = 0; config < 4; ++config) {
                            unsigned frame = 0x20000 + (page ? 8192 : 4096) - 48;
                            unsigned pending = (enable & inexact & (flags == 3 ? 3 : 2)) ? 49 : 0;
                            Syn68kMappedCPU cpu = setup(config, page, 4, frame, 1, 0, enable << 8);
                            cpu_state.fpu.fpsr = inexact << 8 | 8;
                            Syn68kFPUState before = cpu_state.fpu;
                            put32(physical(frame + 0x34), forms[form].writeback << 16);
                            put32(physical(frame + 0x40), forms[form].command << 16);
                            ram[physical(frame + 0x48)] = 2 | (flags & 1);
                            ram[physical(frame + 0x49)] = flags & 2 ? 0x80 : 0;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = config & 1;
#endif
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = 0;
#endif
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002 && EM_A0 == frame + 100);
                            if (cpu_state.fpu.pending_vector != pending)
                                fprintf(stderr,
                                        "E3 inexact page=%u form=%u S/X=%u enable=%u status=%u config=%u "
                                        "pending=%u expected=%u\n",
                                        page, form, flags, enable, inexact, config, cpu_state.fpu.pending_vector,
                                        pending);
                            assert(cpu_state.fpu.pending_vector == pending &&
                                   cpu_state.fpu.frame_size == (pending ? 100u : 0));
                            assert(cpu_state.fpu.fpsr == before.fpsr && cpu_state.fpu.fpiar == before.fpiar &&
                                   cpu_state.fpu.fpcr == before.fpcr && !cpu_state.fpu.null_state);
                            if (!pending)
                                before.regs[0] = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
                            assert(!memcmp(cpu_state.fpu.regs, before.regs, sizeof before.regs));
                            for (unsigned i = 0; i < 100; ++i) {
                                unsigned byte = ram[physical(frame + i)];
                                if (i == 0x48 && !pending)
                                    byte &= ~2u;
                                assert(cpu_state.fpu.frame[i] == byte);
                            }
                            expect_once(25);
                            ++cases;
                        }
}

static void format_word_matrix(void)
{
    const unsigned kinds[] = {1, 2, 4};
    const unsigned lengths[] = {4, 52, 100};
    const unsigned formats[] = {0x4100, 0x4130, 0x4160};
    const unsigned low_words[] = {1, 0xa55a, 0xffff};
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned cross = 0; cross < 2; ++cross)
                    for (unsigned type = 0; type < sizeof kinds / sizeof *kinds; ++type)
                        for (unsigned low = 0; low < sizeof low_words / sizeof *low_words; ++low) {
                            unsigned frame = cross ? 0x20000 + (page ? 8192 : 4096) - 4 : 0x20040;
                            unsigned header = formats[type] << 16 | low_words[low];
                            Syn68kMappedCPU cpu = setup(config, page, kinds[type], frame, post, 1, 0);
                            put32(physical(frame), header);
                            if (type == 1)
                                code_word(0x10002, 0xf311); /* FSAVE (A1) */
                            CPUState before = cpu_state;
                            callback_mode = 2;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = config & 1;
#endif
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
                            expect_direct_restore = 0;
#endif
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
                            expect_registers(&before, frame, lengths[type], post);
                            expect_value(kinds[type]);
                            expect_once(lengths[type] / 4);
                            if (type == 1) {
                                assert(cpu_state.fpu.frame[2] == (low_words[low] >> 8) &&
                                       cpu_state.fpu.frame[3] == (low_words[low] & 255));
                                EM_A1 = 0x200a0;
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                if (run.reason != SYN68K_MAPPED_BUDGET || cpu.pc != 0x10004)
                                    fprintf(stderr, "FSAVE after FRESTORE config=%u page=%u post=%u cross=%u opcode=%x "
                                                    "reason=%u vector=%u pc=%x access=%x/%u\n",
                                            config, page, post, cross, run.opcode, run.reason, run.step.vector, cpu.pc,
                                            run.step.access.logical, run.step.access.translation.fault);
                                assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10004);
                                for (unsigned byte = 0; byte < 4; ++byte)
                                    assert(ram[physical(0x200a0 + byte)] == (header >> (24 - byte * 8) & 255));
                                assert(!cpu_state.fpu.pending_vector);
                            }
                            ++cases;
                        }
}

static void malformed_frame_exits(void)
{
    const uint32_t headers[] = {0x40000000, 0x42000001, 0x41100000, 0x41300000};
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned i = 0; i < sizeof headers / sizeof *headers; ++i) {
            unsigned frame = 0x20040;
            Syn68kMappedCPU cpu = setup(config, 0, 2, frame, 1, 1, 0);
            put32(physical(frame), headers[i]);
            if (i == 3)
                ram[physical(frame + 24)] = 2; /* E3 needs the full frame. */
            CPUState before = cpu_state;
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            expect_direct_restore = config & 1;
#endif
            Syn68kMappedRun run;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
            expect_direct_restore = 0;
#endif
            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 14 && run.step.exception_pc == 0x10000 &&
                   run.step.format == 0 && !run.step.fault_address);
            assert(!memcmp(&cpu_state.fpu, &before.fpu, sizeof before.fpu));
            expect_registers(&before, frame, 0, 0);
            expect_once(i == 3 ? 13 : 1);
            ++cases;
        }
}

int CAPTURE_TEST_ENTRY(int argc, char** argv)
{
    assert(argc == 1 || argc == 3);
#ifdef CAPTURE_PROTOTYPE
    assert(argc == 1);
#endif
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc == 3 ? argv[1] : ""));
    uint64_t compiled = syn68k_native_compile_count(), hits = syn68k_aot_hit_count();
    capture_matrix();
    fault_matrix();
    guest_roundtrips();
    quiescent_frame_matrix();
    short_frame_command_matrix();
    pending_arithmetic_frames();
    arithmetic_replay_operations();
    combined_stage_rounding();
    tagged_exponent_replay();
    tagged_zero_compare_replay();
    stage_free_conversion_replay();
    reposted_numeric_guest_roundtrips();
    writeback_overflow_bit();
    guest_writeback_recovery();
    software_inexact_writeback();
    format_word_matrix();
    malformed_frame_exits();
    uint64_t emitted = syn68k_native_compile_count() - compiled, loaded = syn68k_aot_hit_count() - hits;
    if (argc == 3)
        assert(atoi(argv[2]) ? !emitted && loaded : emitted);
    printf("%u FRESTORE captured-frame/volatile-read/body-fault/ATC/state cases passed; emitted=%llu hits=%llu\n",
           cases, (unsigned long long)emitted, (unsigned long long)loaded);
#ifdef VERIFY_NATIVE_RESTORE_IMAGE
    printf("%u complete native FRESTORE images handed off\n", complete_captures);
#endif
    return 0;
}
