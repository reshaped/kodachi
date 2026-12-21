// TST #imm,R0 sets T directly from the masked bits.
#include "shcpep_copy.h"
#include "shcpep_debug.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"

// The originals repeat this replacement in both arms below. One shared arm
// makes the function 51 bytes shorter under VC4.1 and 35 under VC6. VC4.1 in
// R10 to R03 keeps test_rec in EDI. Making replacement unsigned moves that
// pointer to EDX.
#define REPLACE_TEST()                                                         \
    do {                                                                       \
        delete_psd_record(test_rec);                                           \
        replacement = (signed char)SHC_OP_TST;                                 \
        and_rec->op = (unsigned char)replacement;                              \
        if (g_stage_flags & SHCPEP_TRACE_SCAN) {                               \
            dump_memory_hex(and_rec, g_title_tst_record,                       \
                            SHCPEP_PSD_TRACE_BYTES);                           \
        }                                                                      \
    } while (0)

void SHC_CDECL fuse_and_imm_with_zero_test(shcpep_psd *test_rec,
                                           shcpep_psd *and_rec)
{
#if SHC_VC4
    // VC4.1 in R10 to R03 stores the opcode in a stack byte and reads it back.
    // An ordinary byte folds into the final store.
    volatile signed char replacement;
#else
    signed char replacement;
#endif

    if (SHC_EA_MODE(and_rec->u1.ea1) == SHC_EA_IMMEDIATE &&
        SHC_EA_MODE(and_rec->u2.ea2) == SHC_EA_REG &&
        and_rec->u2.ea2->base == SHC_REG_R0) {
        if (test_rec->op == SHC_OP_TST &&
            SHC_EA_MODE(test_rec->u1.ea1) == SHC_EA_REG &&
            test_rec->u1.ea1->base == SHC_REG_R0 &&
            SHC_EA_MODE(test_rec->u2.ea2) == SHC_EA_REG &&
            test_rec->u2.ea2->base == SHC_REG_R0) {
            REPLACE_TEST();
        } else if (test_rec->op == SHC_OP_CMP_EQ &&
                   SHC_EA_MODE(test_rec->u1.ea1) == SHC_EA_IMMEDIATE &&
                   test_rec->u1.ea1->disp == 0 &&
                   SHC_EA_MODE(test_rec->u2.ea2) == SHC_EA_REG &&
                   test_rec->u2.ea2->base == SHC_REG_R0) {
            REPLACE_TEST();
        }
    }
}
