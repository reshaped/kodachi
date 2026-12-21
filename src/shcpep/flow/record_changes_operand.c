// A memory operand can change through its address or its contents.
#include "shcpep_crt.h"
#include "shcpep_flow.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

char SHC_CDECL record_changes_operand(shcpep_ea *ea, shcpep_psd *rec)
{
    char changed;
    int op;

    changed = 0;
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_memchgchk_start);
    }
    op = rec->op;
    if ((op == SHC_OP_MOV || op == SHC_OP_AND || op == SHC_OP_OR ||
         op == SHC_OP_XOR || op == SHC_OP_FMOV) &&
        rec->u2.ea2 != 0) {
        changed = operands_equal(ea, rec->u2.ea2);
    }
    if (!changed && ea != 0) {
        switch (SHC_EA_MODE(ea)) {
        case SHC_EA_REG:
        case SHC_EA_INDIRECT:
        case SHC_EA_CONTROL:
        case SHC_EA_SYSTEM:
        case SHC_EA_FPUL:
        case SHC_EA_FPSCR:
            changed = record_changes_register(rec, ea->base);
            break;
        // VC4.1 in R10 to R03 reloads the signed base into EAX for
        // displacements. Merging the cases loses this load.
        case SHC_EA_DISP:
        case SHC_EA_PC_REL:
        case SHC_EA_GBR_REL:
            changed = record_changes_register(rec, ea->base);
            break;
        // Only the indexed forms need a second test. Updating
        // addresses skip both, so a write of R4 misses @-R4.
        case SHC_EA_INDEXED:
        case SHC_EA_GBR_INDEXED:
            changed = record_changes_register(rec, ea->base);
            if (!changed) {
                changed = record_changes_register(rec, ea->index);
            }
            break;
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_memchgchk_end, (long)changed);
    }
    return changed;
}
