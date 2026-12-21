// The template macros for floating point. Each jump's scratch register is read
// from a copy of the scratch operand, which the original never frees.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"

void SHC_CDECL emit_float_arith_op(shcgen_node *node, shcgen_ea *src,
                                   shcgen_ea *dst, int reverse)
{
    unsigned char op;

    op = node->op;
    if (op == SHCGEN_IL_ADD || op == SHCGEN_IL_A_ADD || op == SHCGEN_IL_PRI ||
        op == SHCGEN_IL_POI) {
        if (reverse == 0) {
            emit_psd_for_node(SHC_OP_FADD, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                              copy_ea(dst), node);
        } else {
            emit_psd_for_node(SHC_OP_FSUB, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                              copy_ea(dst), node);
        }
    } else if (op == SHCGEN_IL_SUB || op == SHCGEN_IL_A_SUB ||
               op == SHCGEN_IL_PRD || op == SHCGEN_IL_POD) {
        if (reverse == 0) {
            emit_psd_for_node(SHC_OP_FSUB, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                              copy_ea(dst), node);
        } else {
            emit_psd_for_node(SHC_OP_FADD, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                              copy_ea(dst), node);
        }
    } else if (op == SHCGEN_IL_MUL || op == SHCGEN_IL_A_MUL) {
        emit_psd_for_node(SHC_OP_FMUL, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          copy_ea(dst), node);
    } else {
        emit_psd_for_node(SHC_OP_FDIV, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          copy_ea(dst), node);
    }
}

void SHC_CDECL emit_float_compare(shcgen_node *node, shcgen_ea *left,
                                  shcgen_ea *right)
{
    if (node->op == SHCGEN_IL_GT || node->op == SHCGEN_IL_LE) {
        emit_psd_for_node(SHC_OP_FCMP_GT, -1, 0, SHC_SIZE_LONG, copy_ea(left),
                          copy_ea(right), node);
    } else {
        emit_psd_for_node(SHC_OP_FCMP_GT, -1, 0, SHC_SIZE_LONG, copy_ea(right),
                          copy_ea(left), node);
    }
}

int SHC_CDECL emit_unsigned_to_float(shcgen_node *node,
                                     shcgen_tmpl_entry *entry,
                                     shcgen_ea **operands, shcgen_ea *src,
                                     shcgen_ea *dst)
{
    shcgen_ea *list[2];
    int entries_used;
    short labno;
    shcgen_ea *fpul_ea;
    shcgen_ea *bias_ea;
    shcgen_ea *lbl_ea;

    entries_used = collect_macro_operand_list(node, entry + 1, list, operands);
    fpul_ea = make_template_operand(node, SHCGEN_OPERAND_FPUL, operands);
    emit_psd_for_node(SHC_OP_LDS, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_FLOAT, -1, 0, SHC_SIZE_LONG, copy_ea(fpul_ea),
                      copy_ea(dst), node);
    emit_psd_for_node(SHC_OP_CMP_PZ, -1, 0, SHC_SIZE_LONG, copy_ea(src), 0,
                      node);
    labno = make_new_label_number();
    lbl_ea = new_label_operand(labno);
    emit_psd_for_node(SHC_OP_JUMPT, copy_ea(list[0])->base, 0, SHC_SIZE_LONG,
                      lbl_ea, 0, 0);
    bias_ea = make_template_operand(node, SHCGEN_OPERAND_UINT_TO_FLOAT_BIAS,
                                    operands);
    emit_psd_for_node(SHC_OP_FMOV_IMM, copy_ea(list[0])->base, 0, SHC_SIZE_LONG,
                      bias_ea, copy_ea(list[1]), node);
    emit_psd_for_node(SHC_OP_FADD, -1, 0, SHC_SIZE_LONG, copy_ea(list[1]),
                      copy_ea(dst), node);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, labno, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    free_macro_operand_list(list);
    free_ea(fpul_ea);
    return entries_used;
}

int SHC_CDECL emit_unsigned_to_double(shcgen_node *node,
                                      shcgen_tmpl_entry *entry,
                                      shcgen_ea **operands, shcgen_ea *src,
                                      shcgen_ea *dst)
{
    shcgen_ea *scratch[2];
    int entries_used;
    shcgen_ea *fpul_ea;
    shcgen_ea *bias;
    shcgen_ea *lab_ea;
    int labno;

    entries_used =
        collect_macro_operand_list(node, entry + 1, scratch, operands);
    fpul_ea = make_template_operand(node, SHCGEN_OPERAND_FPUL, operands);
    emit_psd_for_node(SHC_OP_LDS, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_FLOAT, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(fpul_ea),
                      copy_ea(dst), node);
    emit_psd_for_node(SHC_OP_CMP_PZ, -1, 0, SHC_SIZE_LONG, copy_ea(src), 0,
                      node);
    labno = make_new_label_number();
    lab_ea = new_label_operand(labno);
    emit_psd_for_node(SHC_OP_JUMPT, (int)copy_ea(scratch[0])->base, 0,
                      SHC_SIZE_LONG, lab_ea, 0, 0);
    bias = make_template_operand(node, SHCGEN_OPERAND_UINT_TO_DOUBLE_BIAS,
                                 operands);
    emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, bias,
                      copy_ea(scratch[0]), node);
    emit_psd_for_node(SHC_OP_LDS, -1, 0, SHC_SIZE_LONG, copy_ea(scratch[0]),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_FCNVSD, -1, 0, SHCGEN_SIZE_DOUBLE,
                      copy_ea(fpul_ea), copy_ea(scratch[1]), node);
    emit_psd_for_node(SHC_OP_FADD, -1, 0, SHCGEN_SIZE_DOUBLE,
                      copy_ea(scratch[1]), copy_ea(dst), node);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, labno, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    free_macro_operand_list(scratch);
    free_ea(fpul_ea);
    return entries_used;
}

int SHC_CDECL emit_float_to_unsigned(shcgen_node *node,
                                     shcgen_tmpl_entry *entry,
                                     shcgen_ea **operands, shcgen_ea *src,
                                     shcgen_ea *dst)
{
    shcgen_ea *list[2];
    int entries_used;
    short labno;
    shcgen_ea *fpul_ea;
    shcgen_ea *bias_ea;
    shcgen_ea *lbl_ea;

    entries_used = collect_macro_operand_list(node, entry + 1, list, operands);
    fpul_ea = make_template_operand(node, SHCGEN_OPERAND_FPUL, operands);
    bias_ea = make_template_operand(node, SHCGEN_OPERAND_FLOAT_TO_UINT_BIAS,
                                    operands);
    emit_psd_for_node(SHC_OP_FMOV_IMM, copy_ea(list[0])->base, 0, SHC_SIZE_LONG,
                      bias_ea, copy_ea(list[1]), node);
    emit_psd_for_node(SHC_OP_FCMP_GT, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                      copy_ea(list[1]), node);
    labno = make_new_label_number();
    lbl_ea = new_label_operand(labno);
    emit_psd_for_node(SHC_OP_JUMPT, copy_ea(list[0])->base, 0, SHC_SIZE_LONG,
                      lbl_ea, 0, 0);
    emit_psd_for_node(SHC_OP_FADD, -1, 0, SHC_SIZE_LONG, copy_ea(list[1]),
                      copy_ea(list[1]), node);
    emit_psd_for_node(SHC_OP_FSUB, -1, 0, SHC_SIZE_LONG, copy_ea(list[1]),
                      copy_ea(src), node);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, labno, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    emit_psd_for_node(SHC_OP_FTRC, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_STS, -1, 0, SHC_SIZE_LONG, copy_ea(fpul_ea),
                      copy_ea(dst), node);
    free_macro_operand_list(list);
    free_ea(fpul_ea);
    return entries_used;
}

int SHC_CDECL emit_double_to_unsigned(shcgen_node *node,
                                      shcgen_tmpl_entry *entry,
                                      shcgen_ea **operands, shcgen_ea *src,
                                      shcgen_ea *dst)
{
    shcgen_ea *list[2];
    int entries_used;
    short labno;
    shcgen_ea *fpul_ea;
    shcgen_ea *bias_ea;
    shcgen_ea *lbl_ea;

    entries_used = collect_macro_operand_list(node, entry + 1, list, operands);
    bias_ea = make_template_operand(node, SHCGEN_OPERAND_DOUBLE_TO_UINT_BIAS,
                                    operands);
    emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, bias_ea,
                      copy_ea(list[0]), node);
    fpul_ea = make_template_operand(node, SHCGEN_OPERAND_FPUL, operands);
    emit_psd_for_node(SHC_OP_LDS, -1, 0, SHC_SIZE_LONG, copy_ea(list[0]),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_FCNVSD, -1, 0, SHCGEN_SIZE_DOUBLE,
                      copy_ea(fpul_ea), copy_ea(list[1]), node);
#if SHC_RELEASE >= 5031
    // FCMP/GT sets T where its second operand, the bias, is the greater. For a
    // src below 2^31, the JUMPT then skips the subtraction.
    emit_psd_for_node(SHC_OP_FCMP_GT, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(src),
                      copy_ea(list[1]), node);
#else
    // R26 and R28 ship the operands reversed. T is set, and the subtraction
    // skipped, where src is above 2^31. The subtraction then runs for the
    // values that didn't need it.
    emit_psd_for_node(SHC_OP_FCMP_GT, -1, 0, SHCGEN_SIZE_DOUBLE,
                      copy_ea(list[1]), copy_ea(src), node);
#endif
    labno = make_new_label_number();
    lbl_ea = new_label_operand(labno);
    emit_psd_for_node(SHC_OP_JUMPT, copy_ea(list[0])->base, 0, SHC_SIZE_LONG,
                      lbl_ea, 0, 0);
    emit_psd_for_node(SHC_OP_FADD, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(list[1]),
                      copy_ea(list[1]), node);
    emit_psd_for_node(SHC_OP_FSUB, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(list[1]),
                      copy_ea(src), node);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, labno, (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    emit_psd_for_node(SHC_OP_FTRC, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(src),
                      copy_ea(fpul_ea), node);
    emit_psd_for_node(SHC_OP_STS, -1, 0, SHC_SIZE_LONG, copy_ea(fpul_ea),
                      copy_ea(dst), node);
    free_macro_operand_list(list);
    free_ea(fpul_ea);
    return entries_used;
}

void SHC_CDECL emit_fabs_or_fsqrt(shcgen_node *node, shcgen_ea *operand)
{
    signed char builtin_no;

    builtin_no = node->desc->builtin;
#if SHC_RELEASE != 5010
    if (builtin_no == SHCGEN_BUILTIN_FABSF ||
        builtin_no == SHCGEN_BUILTIN_FABS) {
#else
    if (builtin_no == SHCGEN_BUILTIN_FABSF) {
#endif
        emit_psd_for_node(SHC_OP_FABS, -1, 0, SHC_SIZE_LONG, copy_ea(operand),
                          0, node);
    } else {
        emit_psd_for_node(SHC_OP_FSQRT, -1, 0, SHC_SIZE_LONG, copy_ea(operand),
                          0, node);
    }
}

#if SHC_RELEASE >= 5026
// The FRs of a DR pair, even for FRn and odd for FR(n+1), in the order that a
// big-endian store moves them. A load reverses it, as does a little-endian
// target.
#if SHC_RELEASE >= 5031
#define BIG_ENDIAN_FIRST odd
#define BIG_ENDIAN_SECOND even
#else
#define BIG_ENDIAN_FIRST even
#define BIG_ENDIAN_SECOND odd
#endif

void SHC_CDECL emit_dr_pair_store(shcgen_node *node, shcgen_ea *src,
                                  shcgen_ea *dst)
{
    shcgen_ea *even;
    shcgen_ea *odd;

    even = copy_ea(src);
    odd = copy_ea(src);
    even->base = SHCGEN_FR_IN_PAIR(even->base, 0);
    odd->base = SHCGEN_FR_IN_PAIR(odd->base, 1);
    if (g_request->little_endian == 0) {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, BIG_ENDIAN_FIRST,
                          copy_ea(dst), node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, BIG_ENDIAN_SECOND,
                          copy_ea(dst), node);
    } else {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, BIG_ENDIAN_SECOND,
                          copy_ea(dst), node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, BIG_ENDIAN_FIRST,
                          copy_ea(dst), node);
    }
}

void SHC_CDECL emit_dr_pair_load(shcgen_node *node, shcgen_ea *dst,
                                 shcgen_ea *src)
{
    shcgen_ea *even;
    shcgen_ea *odd;

    even = copy_ea(dst);
    odd = copy_ea(dst);
    even->base = SHCGEN_FR_IN_PAIR(even->base, 0);
    odd->base = SHCGEN_FR_IN_PAIR(odd->base, 1);
    if (g_request->little_endian == 0) {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          BIG_ENDIAN_SECOND, node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          BIG_ENDIAN_FIRST, node);
    } else {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          BIG_ENDIAN_FIRST, node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(src),
                          BIG_ENDIAN_SECOND, node);
    }
}
#else
void SHC_CDECL emit_dr_fmov(shcgen_node *node, shcgen_ea *src, shcgen_ea *dst,
                            int split)
{
    shcgen_ea *parts[2];

    if (!split) {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(src),
                          copy_ea(dst), node);
    } else {
        split_fmov_register_pair(copy_ea(src), parts);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(parts[0]),
                          copy_ea(dst), node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(parts[1]),
                          copy_ea(dst), node);
        free_ea(parts[0]);
        free_ea(parts[1]);
    }
}

void SHC_CDECL emit_xd_fmov(shcgen_node *node, shcgen_ea *src, shcgen_ea *dst,
                            int split)
{
    shcgen_ea *parts[2];

    if (!split) {
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHCGEN_SIZE_DOUBLE, copy_ea(src),
                          copy_ea(dst), node);
    } else {
        split_fmov_extended_pair(copy_ea(src), parts);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(parts[0]),
                          copy_ea(dst), node);
        emit_psd_for_node(SHC_OP_FMOV, -1, 0, SHC_SIZE_LONG, copy_ea(parts[1]),
                          copy_ea(dst), node);
        free_ea(parts[0]);
        free_ea(parts[1]);
    }
}
#endif
