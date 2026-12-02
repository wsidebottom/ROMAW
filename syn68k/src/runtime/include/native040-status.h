/*+===================================================================
  File:      native040-status.h

  Summary:   Shared 68040 status-register and stack-bank operations.
  Classes:   None.
  Functions: rte_frame_load_status.
  Origin:    Extracted from the syn68k checked and generated integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

static void rte_frame_load_status(CPUState* cpu, uint16 sr)
{
    unsigned old_sr = cpu->sr, value = sr & 0xf71f;
    cpu->sr = value & ~31;
    cpu->ccc = value & 1;
    cpu->ccv = value & 2;
    cpu->ccnz = (~value) & 4;
    cpu->ccn = value & 8;
    cpu->ccx = value & 16;
    if ((old_sr ^ value) & (SR_SUPERVISOR_BIT | SR_MASTER_BIT)) {
        uint32* old_bank = USE_USP(old_sr) ? &cpu->usp : USE_MSP(old_sr) ? &cpu->msp : &cpu->isp;
        uint32* next_bank = USE_USP(value) ? &cpu->usp : USE_MSP(value) ? &cpu->msp : &cpu->isp;
        *old_bank = cpu->regs[15].ul.n;
        cpu->regs[15].ul.n = *next_bank;
    }
    for (unsigned i = 1; i <= 7; ++i)
        if (cpu->interrupt_pending[i]) {
            cpu->interrupt_status_changed = INTERRUPT_STATUS_CHANGED;
            break;
        }
}
