/*+===================================================================
  File:      exception040.h

  Summary:   Shared 68040 operand exception records.
  Classes:   None.
  Functions: integer_exception.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

static uint32 integer_exception(Syn68kIntegerStep* step, const Syn68kEAContext* context, unsigned vector, uint32 pc,
                                uint32 address, unsigned format)
{
#ifndef SYN68K_NATIVE040_TEMPLATE
    if (!step)
        return vector == 5 ? trap_direct(vector, pc, address) : trap_exception(vector, pc, address, format);
#endif
    Syn68kMMU040Access prefetch;
    const Syn68kMMU040Prefetch* boundary = context->memory ? context->memory->prefetch : NULL;
    if (boundary && boundary->page_fault && format == 2 && vector == 6 &&
        boundary->page_fault(boundary->opaque, context->pc, &prefetch)) {
        step->vector = 2;
        step->format = 7;
        step->exception_pc = boundary->pc;
        step->fault_address = prefetch.logical;
        step->access = prefetch;
        return boundary->pc;
    }
    step->vector = vector;
    step->exception_pc = pc;
    step->fault_address = address;
    step->format = format;
    step->access = context->access;
    return pc;
}
