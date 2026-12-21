// Shifts by a constant count.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_psd.h"
#include "shcgen_tree.h"

void SHC_CDECL emit_constant_shift_steps(shcgen_ea *reg, char kind, int count)
{
    short i;
    shcgen_ea *reg_copy;
    unsigned char op;

    if (kind == SHCGEN_SHIFT_LOGICAL_RIGHT || kind == SHCGEN_SHIFT_LEFT) {
        for (i = 0; i < count / 16; i++) {
            reg_copy = copy_ea(reg);
            if (kind == SHCGEN_SHIFT_LEFT) {
                op = SHC_OP_SHLL16;
            } else {
                op = SHC_OP_SHLR16;
            }
            emit_psd_for_node(op, -1, 0, SHC_SIZE_LONG, reg_copy, 0, 0);
        }
        count %= 16;
        for (i = 0; i < count / 8; i++) {
            reg_copy = copy_ea(reg);
            if (kind == SHCGEN_SHIFT_LEFT) {
                op = SHC_OP_SHLL8;
            } else {
                op = SHC_OP_SHLR8;
            }
            emit_psd_for_node(op, -1, 0, SHC_SIZE_LONG, reg_copy, 0, 0);
        }
        count %= 8;
        for (i = 0; i < count / 2; i++) {
            reg_copy = copy_ea(reg);
            if (kind == SHCGEN_SHIFT_LEFT) {
                op = SHC_OP_SHLL2;
            } else {
                op = SHC_OP_SHLR2;
            }
            emit_psd_for_node(op, -1, 0, SHC_SIZE_LONG, reg_copy, 0, 0);
        }
        if ((count % 2) != 0) {
            reg_copy = copy_ea(reg);
            if (kind == SHCGEN_SHIFT_LEFT) {
                op = SHC_OP_SHLL;
            } else {
                op = SHC_OP_SHLR;
            }
            emit_psd_for_node(op, -1, 0, SHC_SIZE_LONG, reg_copy, 0, 0);
        }
    } else {
        for (i = 0; i < count; i++) {
            reg_copy = copy_ea(reg);
            emit_psd_for_node(SHC_OP_SHAR, -1, 0, SHC_SIZE_LONG, reg_copy, 0,
                              0);
        }
    }
}

void SHC_CDECL emit_right_shift_by_constant(shcgen_ea *reg, int count,
                                            signed char kind)
{
    short i;
    shcgen_ea *src;
    shcgen_ea *dst;

    if (kind == SHCGEN_SHIFT_LOGICAL_RIGHT) {
        if (count >= 0 && count <= 28) {
            emit_constant_shift_steps(reg, kind, count);
            return;
        }
        // The 32 - count bits that survive come to the bottom by ROTL. The AND
        // clears the bits above them.
        if (count > 28 && count <= 31) {
            for (i = 1; i <= 32 - count; i++) {
                src = copy_ea(reg);
                emit_psd_for_node(SHC_OP_ROTL, -1, 0, SHC_SIZE_LONG, src, 0, 0);
            }
            src = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1,
                                 (1 << (32 - count)) - 1, 0, 0);
            dst = copy_ea(reg);
            emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG, src, dst, 0);
        }
        return;
    }
    if (count >= 0 && count <= 15) {
        emit_constant_shift_steps(reg, kind, count);
        return;
    }
    // SHLR16 and SHLR8 shift in zeros, so the one-bit SHARs come first, and
    // EXTS copies the sign back from bit 15 or 7.
    if (count > 15 && count <= 23) {
        for (i = 1; i <= count - 16; i++) {
            src = copy_ea(reg);
            emit_psd_for_node(SHC_OP_SHAR, -1, 0, SHC_SIZE_LONG, src, 0, 0);
        }
        src = copy_ea(reg);
        emit_psd_for_node(SHC_OP_SHLR16, -1, 0, SHC_SIZE_LONG, src, 0, 0);
        src = copy_ea(reg);
        dst = copy_ea(reg);
        emit_psd_for_node(SHC_OP_EXTS, -1, 0, SHC_SIZE_WORD, src, dst, 0);
        return;
    }
    if (count > 23 && count <= 28) {
        for (i = 1; i <= count - 24; i++) {
            src = copy_ea(reg);
            emit_psd_for_node(SHC_OP_SHAR, -1, 0, SHC_SIZE_LONG, src, 0, 0);
        }
        src = copy_ea(reg);
        emit_psd_for_node(SHC_OP_SHLR16, -1, 0, SHC_SIZE_LONG, src, 0, 0);
        src = copy_ea(reg);
        emit_psd_for_node(SHC_OP_SHLR8, -1, 0, SHC_SIZE_LONG, src, 0, 0);
        src = copy_ea(reg);
        dst = copy_ea(reg);
        emit_psd_for_node(SHC_OP_EXTS, -1, 0, SHC_SIZE_BYTE, src, dst, 0);
        return;
    }
    // ROTL copies the sign to T, and SUBC Rn,Rn gives 0 - T, which is 0 or
    // -1.
    if (count == 31) {
        emit_psd_for_node(SHC_OP_ROTL, -1, 0, SHC_SIZE_LONG, copy_ea(reg), 0,
                          0);
        emit_psd_for_node(SHC_OP_SUBC, -1, 0, SHC_SIZE_LONG, copy_ea(reg),
                          copy_ea(reg), 0);
    }
}

void SHC_CDECL emit_shar_r0_by_rotation(int count, shcgen_ea *jump_reg)
{
    short negative_label;
    short end_label;
    shcgen_ea *r0;
    shcgen_ea *src;
    shcgen_ea *end_target;
    shcgen_ea *dst;
    short i;
    int remaining_rotations;

    // Each path rotates 32 - count times in all, which brings the bits that
    // survive to the bottom. The first ROTL copies the sign into T, for the
    // branch.
    remaining_rotations = 31 - count;
    r0 = new_ea_operand(SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
    src = copy_ea(r0);
    emit_psd_for_node(SHC_OP_ROTL, -1, 0, SHC_SIZE_LONG, src, 0, 0);
    negative_label = make_new_label_number();
    src = new_label_operand(negative_label);
    end_label = make_new_label_number();
    end_target = new_label_operand(end_label);
    emit_psd_for_node(SHC_OP_JUMPT, jump_reg->base, 0, SHC_SIZE_LONG, src, 0,
                      0);
    for (i = 1; i <= remaining_rotations; i++) {
        src = copy_ea(r0);
        emit_psd_for_node(SHC_OP_ROTL, -1, 0, SHC_SIZE_LONG, src, 0, 0);
    }
    // Each mask takes a local in a block of its own. With the expressions
    // passed directly, 17 of VC4.1's 558 bytes differ. VC6 builds from
    // either.
    {
        int value_mask = (int)((1U << (32 - count)) - 1U);
        src = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, value_mask, 0, 0);
    }
    dst = copy_ea(r0);
    emit_psd_for_node(SHC_OP_AND, -1, 0, SHC_SIZE_LONG, src, dst, 0);
    // The original makes this copy, and never uses or frees it.
    copy_ea(end_target);
    emit_psd_for_node(SHC_OP_JUMP, jump_reg->base, 0, SHC_SIZE_LONG, end_target,
                      0, 0);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, negative_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    for (i = 1; i <= remaining_rotations; i++) {
        src = copy_ea(r0);
        emit_psd_for_node(SHC_OP_ROTL, -1, 0, SHC_SIZE_LONG, src, 0, 0);
    }
    {
        // The sign is now bit 2 or 1. The OR copies it up to bit 7, and EXTS.B
        // copies bit 7 into the upper three bytes.
        int sign_mask = (int)((~0U << (31 - count)) & 0xffU);
        src = new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, sign_mask, 0, 0);
    }
    dst = copy_ea(r0);
    emit_psd_for_node(SHC_OP_OR, -1, 0, SHC_SIZE_LONG, src, dst, 0);
    src = copy_ea(r0);
    dst = copy_ea(r0);
    emit_psd_for_node(SHC_OP_EXTS, -1, 0, SHC_SIZE_BYTE, src, dst, 0);
    fill_label_record(&g_psd_scratch, SHC_OP_LABEL, end_label,
                      (short)g_sptravel);
    emit_psd_record(&g_psd_scratch, 0);
    free_ea(r0);
}

void SHC_CDECL emit_shad_right_by_constant(shcgen_node *node, shcgen_ea *imm,
                                           shcgen_ea *dst, shcgen_ea **temps)
{
    shcgen_ea *imm_copy;

    (void)node;
    imm_copy = copy_ea(imm);
    imm_copy->disp = -imm_copy->disp;
    emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG, imm_copy,
                      copy_ea(temps[0]), 0);
    emit_psd_for_node(SHC_OP_SHAD, -1, 0, SHC_SIZE_LONG, copy_ea(temps[0]),
                      copy_ea(dst), 0);
}
