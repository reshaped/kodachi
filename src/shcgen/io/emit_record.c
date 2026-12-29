// emit_psd_record, which every PSD record goes through on its way to OFA, SUA
// and ASA.
#include "shcgen_addr.h"
#include "shcgen_asa_writer.h"
#include "shcgen_io.h"
#include "shcgen_literals.h"
#include "shcgen_memory.h"
#include "shcgen_ofa.h"
#include "shcgen_psd.h"
#include "shcgen_sua.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

void SHC_CDECL emit_psd_record(shcgen_psd *rec, int pool_size)
{
    unsigned char rec_op;
    signed char is_exit;
    signed char is_return;
    shcgen_psd branch_rec;
    int new_pool_size;
    int labno;
    short filno;
    unsigned short linno;
    short asa_kind;

#if defined(SHC_SF3)
    if (shcgen_or_index_hold(rec, pool_size)) {
        return;
    }
#endif

    is_return = (signed char)(rec->op == SHC_OP_RETURN);
    is_exit = (signed char)(rec->op == SHC_OP_EXIT);
    delete_unreachable_record(rec);
    if (rec->op != SHC_OP_DUMMY) {
        if (g_request->optimize == 0) {
            if (pool_size == 0) {
                // From R04 the pool's size comes unsigned, and VC6 builds
                // those originals only with it narrowed. Without the casts,
                // 875 of R04's 1000 bytes differ.
                new_pool_size =
                    (int)(short)decide_literal_pool_placement(rec, g_lit_file);
                if (new_pool_size != 0) {
                    // Control never passes one of these, so the pool can
                    // follow it. Any other record gets a BRA over the pool to
                    // a new label, both emitted before it.
                    rec_op = rec->op;
                    if (rec_op == SHC_OP_EXIT || rec_op == SHC_OP_RETURN ||
                        rec_op == SHC_OP_CASEJMP || rec_op == SHC_OP_JUMP ||
                        rec_op == SHC_OP_RTE || rec_op == SHC_OP_BRA ||
                        rec_op == SHC_OP_JMP || rec_op == SHC_OP_RTS) {
                        pool_size = new_pool_size;
                    } else {
                        shcgen_label_ref *ref;
                        // The BRA's own label. The ASA records below use the
                        // outer labno.
                        short labno;
                        shcgen_ea *operand;

                        ref = alloc_zeroed(sizeof(shcgen_label_ref));
                        if (ref == 0) {
                            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0,
                                                 0);
                        }
                        labno = make_new_label_number();
                        fill_label_ref(ref, labno, 0);
                        operand = alloc_zeroed(sizeof(shcgen_ea));
                        if (operand == 0) {
                            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0,
                                                 0);
                        }
                        fill_ea(operand, SHC_EA_IMMEDIATE, -1, -1, 0, 0, ref);
                        rec_op = rec->op;
                        if (rec_op == SHC_OP_CENT || rec_op == SHC_OP_CTBL ||
                            rec_op == SHC_OP_BBGN || rec_op == SHC_OP_BEND ||
                            rec_op == SHC_OP_CASEJMP) {
                            filno = 0;
                            linno = 0;
                        } else {
                            filno = rec->filno;
                            linno = rec->linno;
                        }
                        fill_psd_record(&branch_rec, SHC_OP_BRA, SHC_SIZE_LONG,
                                        0, rec->serial, filno, linno, operand,
                                        0, 0, -1);
                        // Passed new_pool_size, emit_psd_record places no
                        // pool for the BRA. It moves location past the BRA and
                        // those pool bytes, and the label follows them.
                        emit_psd_record(&branch_rec, new_pool_size);
#if SHC_RELEASE == 5010
                        fill_label_record(&branch_rec, SHC_OP_LABEL, labno,
                                          (short)g_sptravel);
#else
                        fill_label_record(&branch_rec, SHC_OP_LABEL, labno,
                                          (short)g_pool_label_sptravel);
#endif
                        emit_psd_record(&branch_rec, 0);
                    }
                }
#if SHC_RELEASE != 5010
                g_pool_label_sptravel = g_sptravel;
#endif
            }
            write_ofa_record(g_ofa_file, rec, g_current_section->location,
                             (int)(short)pool_size);
        }
        // rec_op is rec->op already, but both compilers build the originals
        // only with it read again here. Without the read, VC4.1's function has
        // 1032 bytes, not 1000, in R26. VC6's function has 1052, not 1000.
        rec_op = rec->op;
        if (rec_op == SHC_OP_MULS || rec_op == SHC_OP_MULU ||
            rec_op == SHC_OP_MUL) {
            g_mac_regs_used |= SHC_SAVE_MACL;
        }
        if (rec->op == SHC_OP_MAC || rec->op == SHC_OP_CLRMAC) {
            g_mac_regs_used |= SHC_SAVE_MACL | SHC_SAVE_MACH;
        }
#if SHC_RELEASE == 5010
        if (g_request->macsave == 0 && rec->op == SHC_OP_CALL) {
#else
        if (g_request->macsave == 0 &&
            (rec->op == SHC_OP_CALL || rec->op == SHC_OP_JSR)) {
#endif
            g_mac_regs_used |= SHC_SAVE_MACL | SHC_SAVE_MACH;
        }
        if (rec->op == SHC_OP_FLDS || rec->op == SHC_OP_FTRC) {
            g_saved_sys_mask |= SHC_SAVE_FPUL;
        }
        if (rec->op == SHC_OP_LDS) {
            if ((rec->second.operand->type & SHC_EA_MODE_MASK) == SHC_EA_FPUL) {
                g_saved_sys_mask |= SHC_SAVE_FPUL;
            } else if ((rec->second.operand->type & SHC_EA_MODE_MASK) ==
                       SHC_EA_FPSCR) {
                g_saved_sys_mask |= SHC_SAVE_FPSCR;
            }
        }
#if SHC_RELEASE >= 5031
        if (rec->op == SHC_OP_FCNVDS) {
            g_saved_sys_mask |= SHC_SAVE_FPUL;
        }
        if (rec->op == SHC_OP_FPRSET) {
            g_saved_sys_mask |= SHC_SAVE_FPSCR;
        }
#endif
        if (rec->op == SHC_OP_FMOV_IMM && rec->tmp != SHC_REG_R0) {
            g_saved_sys_mask |= SHC_SAVE_FPUL;
        }
        if (SHCGEN_FPU_LEVEL() != 0 && rec->op == SHC_OP_CALL) {
            g_saved_sys_mask |= SHC_SAVE_FPUL | SHC_SAVE_FPSCR;
        }
        rec_op = rec->op;
        if (rec_op == SHC_OP_FABS || rec_op == SHC_OP_FADD ||
            rec_op == SHC_OP_FCMP_EQ || rec_op == SHC_OP_FCMP_GT ||
            rec_op == SHC_OP_FDIV || rec_op == SHC_OP_FLOAT ||
            rec_op == SHC_OP_FMAC || rec_op == SHC_OP_FMUL ||
            rec_op == SHC_OP_FNEG || rec_op == SHC_OP_FSQRT ||
            rec_op == SHC_OP_FSUB || rec_op == SHC_OP_FTRC ||
            rec_op == SHC_OP_FTST_NAN) {
            g_saved_sys_mask |= SHC_SAVE_FPSCR;
        }
        write_sua_record(g_sua_file, rec);
        // make_new_label_number numbers generated labels past the symbols. A
        // LABEL numbered among them is a label the source names.
        switch (rec->op) {
        case SHC_OP_FLABEL:
            labno = rec->first.label;
            write_asa_record(SHC_AS_FUNCTION_LABEL, labno);
            break;
        case SHC_OP_CLABEL:
            labno = rec->first.label;
            write_asa_record(SHC_AS_CASE_LABEL, labno);
            break;
        case SHC_OP_DLABEL:
            labno = rec->first.label;
            write_asa_record(SHC_AS_DEFAULT_LABEL, labno);
            break;
        case SHC_OP_LABEL:
            labno = rec->first.label;
            if (labno > g_request->symbol_count + SHCGEN_SYMBOL_BIAS) {
                asa_kind = SHC_AS_LABEL;
            } else {
                asa_kind = SHC_AS_NAMED_LABEL;
            }
            write_asa_record(asa_kind, labno);
            break;
        }
        // VC4.1 builds the originals of R10 to R01 only with the size narrowed
        // to a short. Without the casts, 131 of R26's 1000 bytes differ. VC4.1
        // builds R03's original from either. VC6 builds the later ones from
        // either.
        g_current_section->location +=
            (int)(short)compute_record_code_size(rec) + pool_size;
        // The case table records, the label records, LINE and ASM hold
        // numbers in first and second, not operands.
        rec_op = rec->op;
        if (rec_op != SHC_OP_CASEJMP && rec_op != SHC_OP_CTBL &&
            rec_op != SHC_OP_CENT && rec_op != SHC_OP_LABEL &&
            rec_op != SHC_OP_FLABEL && rec_op != SHC_OP_CLABEL &&
            rec_op != SHC_OP_DLABEL && rec_op != SHC_OP_LINE &&
            rec_op != SHC_OP_ASM) {
            if (rec->first.operand != 0) {
                free_ea(rec->first.operand);
            }
            if (rec->second.operand != 0) {
                free_ea(rec->second.operand);
            }
        }
    } else if (is_exit != 0) {
        g_exit_record_dropped = 1;
    } else if (is_return != 0) {
        g_return_record_dropped = 1;
    }
}
