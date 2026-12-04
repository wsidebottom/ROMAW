/*+===================================================================
  File:      move16040.h

  Summary:   Shared 68040 MOVE16 instruction and fault record execution.
  Classes:   None.
  Functions: move16.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
static uint32 move16(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
#ifdef SYN68K_NATIVE040_TEMPLATE
    const int mapped = 1;
#else
    const int mapped = context->memory != NULL;
#endif
    unsigned mode = (opcode >> 3) & 7, reg = opcode & 7, other = 0;
    unsigned length = mode == 4 ? 4 : 6;
    if (mode > 4)
        return integer_exception(step, context, 11, pc, 0, 0);
    if (!mapped && !syn68k_memory_span(pc, length))
        return integer_exception(step, context, 2, pc, pc + 2, 7);
    uint32 source, destination;
    if (mode == 4) {
        unsigned extension = syn68k_ea_fetch_memory(context, pc + 2, 2);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        if ((extension & 0x8FFF) != 0x8000)
            return integer_exception(step, context, 11, pc, 0, 0);
        other = (extension >> 12) & 7;
        source = EM_AREG(reg);
        destination = EM_AREG(other);
    }
    else {
        uint32 absolute = syn68k_ea_fetch_memory(context, pc + 2, 4);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        uint32 indirect = EM_AREG(reg);
        source = mode & 1 ? absolute : indirect;
        destination = mode & 1 ? indirect : absolute;
    }
    uint32 source_line = source & ~15u, destination_line = destination & ~15u;
    if (!mapped) {
        if (!syn68k_memory_span(source_line, 16))
            return integer_exception(step, context, 2, pc, source_line, 7);
        if (!syn68k_memory_span(destination_line, 16))
            return integer_exception(step, context, 2, pc, destination_line, 7);
    }
    /* Each burst starts at the longword selected by its own EA and wraps
       within the line. Keep holding-register slots in memory-address order. */
    if (mapped) {
        unsigned char bytes[16];
        Syn68kMMU040Access read_access;
        unsigned fc = cpu_state.sr & SR_SUPERVISOR_BIT ? 5 : 1;
        context->access = syn68k_mmu040_move16_pair(context->memory, source, destination, fc, bytes, &read_access);
        if (context->access.translation.fault != MMU040_OK || context->access.bus_error) {
            int read_cached = read_access.cache.completed == 16 && !read_access.cache.cycle.burst;
            context->error = 2;
            context->fault_address = context->access.logical;
            /* UMAD item 6: a write-protected same-register MOVE16 loses its
               dirty cached source even though the write never reaches memory. */
            if (mode == 4 && reg == other && read_cached &&
                context->access.translation.fault == MMU040_WRITE_PROTECTED && context->memory->cache) {
                uint32 source_physical = read_access.translation.physical;
                Syn68kCache040* cache = context->memory->cache->state;
                if (!cache->active)
                    for (unsigned way = 0; way < 4; ++way) {
                        Syn68kCache040Line* entry = &cache->lines[0][(source_physical >> 4) & 63][way];
                        if (entry->valid && entry->dirty && entry->address == (source_physical & ~15u))
                            entry->valid = 0;
                    }
            }
            uint32 next = integer_exception(step, context, 2, pc, context->fault_address, 7);
            if (!step)
                return next;
            if (context->access.writing && !read_access.completed) {
                /* The descriptor push interrupted the instruction before its
                   source burst. PD belongs solely to the pushed cache line. */
                step->cache_restart = 1;
                return next;
            }
            unsigned fault_state =
                !context->access.writing                                                                           ? 5
                : read_cached && context->access.cache_table && context->access.cache.fault == CACHE040_PUSH_FAULT ? 7
                                                                                                                   : 1;
            step->move16 = (Syn68kMOVE16Writeback){.address = (context->access.writing ? destination : source) & ~3u,
                                                   .next = pc + length,
                                                   .source = source,
                                                   .destination = destination,
                                                   .command = (opcode & 63) | (other << 6),
                                                   .state = fault_state};
            if (context->access.writing)
                for (unsigned word = 0; word < 4; ++word)
                    step->move16.data[word] = (uint32)bytes[word * 4] << 24 | (uint32)bytes[word * 4 + 1] << 16 |
                                              (uint32)bytes[word * 4 + 2] << 8 | bytes[word * 4 + 3];
            return next;
        }
    }
    else {
        uint32 line[4];
        for (unsigned i = 0; i < 4; ++i) {
            unsigned word = ((source >> 2) + i) & 3;
            line[word] = syn68k_ea_read_memory(context, source_line + word * 4, 4);
            if (context->error)
                return integer_exception(step, context, 2, pc, context->fault_address, 7);
        }
        for (unsigned i = 0; i < 4; ++i) {
            unsigned word = ((destination >> 2) + i) & 3;
            syn68k_ea_write_memory(context, destination_line + word * 4, 4, line[word]);
            if (context->error)
                return integer_exception(step, context, 2, pc, context->fault_address, 7);
        }
        syn68k_invalidate_checked_write(destination_line, 16);
    }
    if (mode == 4) {
        EM_AREG(reg) = source + 16;
        EM_AREG(other) = destination + 16;
    }
    else if (mode < 2)
        EM_AREG(reg) += 16;
    return pc + length;
}
