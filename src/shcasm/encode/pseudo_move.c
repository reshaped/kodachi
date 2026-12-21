// The expanders of the moves: frame slots, addresses, constants and the FPU's
// register banks. The functions that fill an entry or an operand, and that
// build a constant in code, are here too.

#include "shcasm_iop.h"
#include "shcasm_queue.h"
#include "shcasm_relax.h"

// The size of rec's access.
#define ACCESS_SIZE(rec) ((rec)->flags & SHC_SIZE_MASK)

// End an entry with rec's own op2 as its destination, which leaves rec.
#define END_WITH_OP2(rec, source)                                              \
    do {                                                                       \
        NEXT_ENTRY.u1.op1 = (source);                                          \
        NEXT_ENTRY.u2.op2 = (rec)->u2.op2;                                     \
        (rec)->u2.op2 = 0;                                                     \
        g_expand_write_cnt++;                                                  \
    } while (0)

// Set in_slot to whether rec is in a branch's delay slot. MARK_SLOT then puts
// the last instruction queued there.
#define NOTE_SLOT(rec, in_slot)                                                \
    do {                                                                       \
        if ((rec)->flags & SHCASM_IN_DELAY_SLOT) {                             \
            (in_slot) = 1;                                                     \
        } else {                                                               \
            (in_slot) = 0;                                                     \
        }                                                                      \
    } while (0)
#define MARK_SLOT(in_slot)                                                     \
    do {                                                                       \
        if ((in_slot) == 1) {                                                  \
            LAST_ENTRY.flags |= SHCASM_IN_DELAY_SLOT;                          \
        }                                                                      \
    } while (0)

// What the IOP file says of a frame slot, from R03 on. SET_SLOT_BITS sets
// slot_bits, a local that only those releases have. A slot at a frame offset of
// 0 or more lies past the saved registers. With an IOP file, NOTE_SLOT_LITERAL
// notes that the literal offset bytes past the pool's label holds the slot's
// displacement.
#if SHC_RELEASE >= 5103
#define SET_SLOT_BITS(frame_offset)                                            \
    (slot_bits = (frame_offset) >= 0 ? SHCASM_IOP_POSITIVE_FRAME_LIT : 0)
#define NOTE_SLOT_LITERAL(offset)                                              \
    do {                                                                       \
        if (g_request->iop_enabled != 0) {                                     \
            append_iop_literal_use(                                            \
                g_iop_function_label,                                          \
                find_symbol_by_id(g_literal_pool_label)->addr.value +          \
                    (offset),                                                  \
                slot_bits);                                                    \
        }                                                                      \
    } while (0)
#else
#define SET_SLOT_BITS(frame_offset) ((void)0)
#define NOTE_SLOT_LITERAL(offset) ((void)0)
#endif

// MOV_LOC's instruction for the slot itself. float_move is a local.
#define MOVE_OP (float_move == 0 ? SHC_OP_MOV : SHC_OP_FMOV)
// The bits of an instruction that holds the slot's displacement.
#define SLOT_SITE ((char)(slot_bits | SHCASM_IOP_LITERAL_SITE))

// Queue the load of sp_disp into reg from the pool, whose table and entry size
// the caller has chosen. The names without parentheses are locals that both
// frame slot expanders have.
#define QUEUE_SLOT_LITERAL_LOAD(rec, reg)                                      \
    do {                                                                       \
        BEGIN_SITE(rec, SHC_OP_MOV, entry_width,                               \
                   SHCASM_IOP_POOL_REF | SHCASM_IOP_FRAME_POOL_REF);           \
        READ_POOL_LABEL(spooled_label);                                        \
        ENTER_LITERAL(pool, sp_disp, 0, slot_bits | SHCASM_LITERAL_FRAME);     \
        table_place = find_literal_pool_index(pool, sp_disp, 0);               \
        if (entry_width == SHC_SIZE_LONG) {                                    \
            offset = LONG_LITERAL_OFFSET(table_place);                         \
        } else {                                                               \
            offset = WORD_LITERAL_OFFSET(table_place);                         \
        }                                                                      \
        NOTE_SLOT_LITERAL(offset);                                             \
        END_POOL_LOAD(pc_ref, offset, reg);                                    \
    } while (0)

void SHC_CDECL expand_mv_loc_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *pc_ref;
    int sp_disp;
    char entry_width;
    int offset;
    char spooled_label[2];
    shcasm_literal_table *pool;
    char float_move;
    char branch_slot;
    int table_place;
#if SHC_RELEASE >= 5103
    char slot_bits;
#endif

    float_move = 0;
    NOTE_SLOT(rec, branch_slot);
    if ((rec->flags2 & SHCASM_MOV_LOC_STORE) != SHCASM_MOV_LOC_STORE) {
        sp_disp = frame_offset_to_sp_displacement_for_pass(
            rec->u1.op1->offset, rec->stack_adj, SHCASM_FINAL_PASS);
        SET_SLOT_BITS(rec->u1.op1->offset);
        if (rec->u2.op2->reg >= SHC_REG_FR0 &&
            rec->u2.op2->reg <= SHC_REG_FR15) {
            float_move = 1;
        }
        if (rec->scratch_reg == SHC_REG_R0) {
            if (sp_disp == 0) {
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            INDIRECT_EA(SHC_REG_SP), REG_EA(rec->u2.op2->reg));
            } else if (SHCASM_FITS_DISP4(sp_disp, ACCESS_SIZE(rec)) &&
                       float_move == 0) {
                // MOV.B and MOV.W from @(disp,Rn) load only R0.
                if (ACCESS_SIZE(rec) == SHC_SIZE_LONG ||
                    rec->u2.op2->reg == SHC_REG_R0) {
                    QUEUE_SITE(rec, SHC_OP_MOV, ACCESS_SIZE(rec), SLOT_SITE,
                               SP_DISP_EA(sp_disp), REG_EA(rec->u2.op2->reg));
                } else {
                    QUEUE_SITE(rec, SHC_OP_MOV, ACCESS_SIZE(rec), SLOT_SITE,
                               SP_DISP_EA(sp_disp), REG_EA(SHC_REG_R0));
                    QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_R0),
                          REG_EA(rec->u2.op2->reg));
                }
            } else if (SHCASM_FITS_BYTE(sp_disp)) {
                QUEUE_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SLOT_SITE,
                           CONSTANT_EA(sp_disp), REG_EA(SHC_REG_R0));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec), SP_R0_EA,
                            REG_EA(rec->u2.op2->reg));
            } else {
                if (SHCASM_FITS_WORD(sp_disp)) {
#if SHC_RELEASE >= 5101
                    if (g_request->extra_assembler &
                        SHCASM_SYNTHESIZE_IMMEDIATE) {
                        expand_signed_immediate(sp_disp, SHC_REG_R0,
                                                rec->stmt_id, rec->file_no,
                                                rec->line_no);
                        QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec), SP_R0_EA,
                                    REG_EA(rec->u2.op2->reg));
                        MARK_SLOT(branch_slot);
                        return;
                    }
#endif
                    entry_width = SHC_SIZE_WORD;
                    pool = &g_word_literal_table;
                } else {
                    entry_width = SHC_SIZE_LONG;
                    pool = &g_long_literal_table;
                }
                QUEUE_SLOT_LITERAL_LOAD(rec, SHC_REG_R0);
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec), SP_R0_EA,
                            REG_EA(rec->u2.op2->reg));
            }
        } else {
            if (sp_disp == 0) {
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            INDIRECT_EA(SHC_REG_SP), REG_EA(rec->u2.op2->reg));
            } else if (ACCESS_SIZE(rec) == SHC_SIZE_LONG &&
                       SHCASM_FITS_DISP4(sp_disp, ACCESS_SIZE(rec)) &&
                       float_move == 0) {
                QUEUE_SITE(rec, SHC_OP_MOV, ACCESS_SIZE(rec), SLOT_SITE,
                           SP_DISP_EA(sp_disp), REG_EA(rec->u2.op2->reg));
            } else if (SHCASM_FITS_BYTE(sp_disp)) {
                QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_SP),
                      REG_EA(rec->scratch_reg));
                QUEUE_SITE(rec, SHC_OP_ADD, SHC_SIZE_LONG, SLOT_SITE,
                           CONSTANT_EA(sp_disp), REG_EA(rec->scratch_reg));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            INDIRECT_EA(rec->scratch_reg),
                            REG_EA(rec->u2.op2->reg));
            } else {
                if (SHCASM_FITS_WORD(sp_disp)) {
#if SHC_RELEASE >= 5101
                    if (g_request->extra_assembler &
                        SHCASM_SYNTHESIZE_IMMEDIATE) {
                        expand_signed_immediate(sp_disp, rec->scratch_reg,
                                                rec->stmt_id, rec->file_no,
                                                rec->line_no);
                        QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_SP),
                              REG_EA(rec->scratch_reg));
                        QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                                    INDIRECT_EA(rec->scratch_reg),
                                    REG_EA(rec->u2.op2->reg));
                        MARK_SLOT(branch_slot);
                        return;
                    }
#endif
                    entry_width = SHC_SIZE_WORD;
                    pool = &g_word_literal_table;
                } else {
                    entry_width = SHC_SIZE_LONG;
                    pool = &g_long_literal_table;
                }
                QUEUE_SLOT_LITERAL_LOAD(rec, rec->scratch_reg);
                QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_SP),
                      REG_EA(rec->scratch_reg));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            INDIRECT_EA(rec->scratch_reg),
                            REG_EA(rec->u2.op2->reg));
            }
        }
    } else {
        sp_disp = frame_offset_to_sp_displacement_for_pass(
            rec->u2.op2->offset, rec->stack_adj, SHCASM_FINAL_PASS);
        SET_SLOT_BITS(rec->u2.op2->offset);
        if (rec->u1.op1->reg >= SHC_REG_FR0 &&
            rec->u1.op1->reg <= SHC_REG_FR15) {
            float_move = 1;
        }
        if (rec->scratch_reg == SHC_REG_R0) {
            if (sp_disp == 0) {
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg), INDIRECT_EA(SHC_REG_SP));
            } else if (SHCASM_FITS_DISP4(sp_disp, ACCESS_SIZE(rec)) &&
                       float_move == 0) {
                // MOV.B and MOV.W to @(disp,Rn) store only R0.
                if (ACCESS_SIZE(rec) == SHC_SIZE_LONG) {
                    QUEUE_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SLOT_SITE,
                               REG_EA(rec->u1.op1->reg), SP_DISP_EA(sp_disp));
                } else {
                    BEGIN_ENTRY(rec, SHC_OP_MOV, SHC_SIZE_LONG);
                    NEXT_ENTRY.u1.op1 = REG_EA(rec->u1.op1->reg);
                    NEXT_ENTRY.u2.op2 = REG_EA(SHC_REG_R0);
                    if ((g_request->extra_assembler &
                         SHCASM_NOP_AFTER_R0_MOVE) &&
                        branch_slot == 0) {
                        FOLLOW_WITH_NOP(rec);
                    }
                    g_expand_write_cnt++;
                    QUEUE_SITE(rec, SHC_OP_MOV, ACCESS_SIZE(rec), SLOT_SITE,
                               REG_EA(SHC_REG_R0), SP_DISP_EA(sp_disp));
                }
            } else if (SHCASM_FITS_BYTE(sp_disp)) {
                QUEUE_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SLOT_SITE,
                           CONSTANT_EA(sp_disp), REG_EA(SHC_REG_R0));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg), SP_R0_EA);
            } else {
                if (SHCASM_FITS_WORD(sp_disp)) {
#if SHC_RELEASE >= 5101
                    if (g_request->extra_assembler &
                        SHCASM_SYNTHESIZE_IMMEDIATE) {
                        expand_signed_immediate(sp_disp, SHC_REG_R0,
                                                rec->stmt_id, rec->file_no,
                                                rec->line_no);
                        QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                                    REG_EA(rec->u1.op1->reg), SP_R0_EA);
                        MARK_SLOT(branch_slot);
                        return;
                    }
#endif
                    entry_width = SHC_SIZE_WORD;
                    pool = &g_word_literal_table;
                } else {
                    entry_width = SHC_SIZE_LONG;
                    pool = &g_long_literal_table;
                }
                QUEUE_SLOT_LITERAL_LOAD(rec, SHC_REG_R0);
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg), SP_R0_EA);
            }
        } else {
            if (sp_disp == 0) {
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg), INDIRECT_EA(SHC_REG_SP));
            } else if ((ACCESS_SIZE(rec) == SHC_SIZE_LONG ||
                        rec->u1.op1->reg == SHC_REG_R0) &&
                       SHCASM_FITS_DISP4(sp_disp, ACCESS_SIZE(rec)) &&
                       float_move == 0) {
                QUEUE_SITE(rec, SHC_OP_MOV, ACCESS_SIZE(rec), SLOT_SITE,
                           REG_EA(rec->u1.op1->reg), SP_DISP_EA(sp_disp));
            } else if (SHCASM_FITS_BYTE(sp_disp)) {
                QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_SP),
                      REG_EA(rec->scratch_reg));
                QUEUE_SITE(rec, SHC_OP_ADD, SHC_SIZE_LONG, SLOT_SITE,
                           CONSTANT_EA(sp_disp), REG_EA(rec->scratch_reg));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg),
                            INDIRECT_EA(rec->scratch_reg));
            } else {
                if (SHCASM_FITS_WORD(sp_disp)) {
#if SHC_RELEASE >= 5101
                    if (g_request->extra_assembler &
                        SHCASM_SYNTHESIZE_IMMEDIATE) {
                        expand_signed_immediate(sp_disp, rec->scratch_reg,
                                                rec->stmt_id, rec->file_no,
                                                rec->line_no);
                        QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_SP),
                              REG_EA(rec->scratch_reg));
                        QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                                    REG_EA(rec->u1.op1->reg),
                                    INDIRECT_EA(rec->scratch_reg));
                        MARK_SLOT(branch_slot);
                        return;
                    }
#endif
                    entry_width = SHC_SIZE_WORD;
                    pool = &g_word_literal_table;
                } else {
                    entry_width = SHC_SIZE_LONG;
                    pool = &g_long_literal_table;
                }
                QUEUE_SLOT_LITERAL_LOAD(rec, rec->scratch_reg);
                QUEUE(rec, SHC_OP_ADD, REG_EA(SHC_REG_SP),
                      REG_EA(rec->scratch_reg));
                QUEUE_SIZED(rec, MOVE_OP, ACCESS_SIZE(rec),
                            REG_EA(rec->u1.op1->reg),
                            INDIRECT_EA(rec->scratch_reg));
            }
        }
    }
    MARK_SLOT(branch_slot);
}

void SHC_CDECL expand_mva_lc_pseudo(shcasm_inst_record *rec)
{
#if SHC_RELEASE >= 5103
    char slot_bits;
#endif
    shcasm_label_ref *pc_ref;
    int sp_disp;
    char entry_width;
    int offset;
    char spooled_label[2];
    shcasm_literal_table *pool;
    char branch_slot;
    int table_place;

    NOTE_SLOT(rec, branch_slot);
    sp_disp = frame_offset_to_sp_displacement_for_pass(
        rec->u1.op1->offset, rec->stack_adj, SHCASM_FINAL_PASS);
    SET_SLOT_BITS(rec->u1.op1->offset);
    if (sp_disp >= 128 || sp_disp < -128) {
        if (SHCASM_FITS_WORD(sp_disp)) {
#if SHC_RELEASE >= 5101
            if (g_request->extra_assembler & SHCASM_SYNTHESIZE_IMMEDIATE) {
                expand_signed_immediate(sp_disp, rec->u2.op2->reg, rec->stmt_id,
                                        rec->file_no, rec->line_no);
                BEGIN_ENTRY(rec, SHC_OP_ADD, SHC_SIZE_LONG);
                END_WITH_OP2(rec, REG_EA(SHC_REG_SP));
                MARK_SLOT(branch_slot);
                return;
            }
#endif
            entry_width = SHC_SIZE_WORD;
            pool = &g_word_literal_table;
        } else {
            entry_width = SHC_SIZE_LONG;
            pool = &g_long_literal_table;
        }
        QUEUE_SLOT_LITERAL_LOAD(rec, rec->u2.op2->reg);
        BEGIN_ENTRY(rec, SHC_OP_ADD, SHC_SIZE_LONG);
        END_WITH_OP2(rec, REG_EA(SHC_REG_SP));
    } else if (sp_disp != 0) {
        // Even for R0, no NOP comes between these two.
        QUEUE(rec, SHC_OP_MOV, REG_EA(SHC_REG_SP), REG_EA(rec->u2.op2->reg));
        BEGIN_SITE(rec, SHC_OP_ADD, SHC_SIZE_LONG,
                   slot_bits | SHCASM_IOP_LITERAL_SITE);
        END_WITH_OP2(rec, CONSTANT_EA(sp_disp));
    } else {
        BEGIN_ENTRY(rec, SHC_OP_MOV, SHC_SIZE_LONG);
        NEXT_ENTRY.u1.op1 = REG_EA(SHC_REG_SP);
        NEXT_ENTRY.u2.op2 = rec->u2.op2;
        rec->u2.op2 = 0;
        if ((g_request->extra_assembler & SHCASM_NOP_AFTER_R0_MOVE) &&
            branch_slot == 0 && NEXT_ENTRY.u2.op2->reg == SHC_REG_R0) {
            FOLLOW_WITH_NOP(rec);
        }
        g_expand_write_cnt++;
    }
    MARK_SLOT(branch_slot);
}

// Queue the load of rec's op1 into its op2 from the pool, as
// QUEUE_SLOT_LITERAL_LOAD does for a slot.
#define QUEUE_VALUE_LOAD(rec)                                                  \
    do {                                                                       \
        BEGIN_SITE(rec, SHC_OP_MOV, entry_width, SHCASM_IOP_POOL_REF);         \
        READ_POOL_LABEL(spooled_label);                                        \
        ENTER_LITERAL(pool, (rec)->u1.op1->offset, (rec)->u1.op1->labels,      \
                      SHCASM_LITERAL_VALUE);                                   \
        table_place = find_literal_pool_index(pool, (rec)->u1.op1->offset,     \
                                              (rec)->u1.op1->labels);          \
        if (entry_width == SHC_SIZE_LONG) {                                    \
            offset = LONG_LITERAL_OFFSET(table_place);                         \
        } else {                                                               \
            offset = WORD_LITERAL_OFFSET(table_place);                         \
        }                                                                      \
        END_POOL_LOAD(pc_ref, offset, (rec)->u2.op2->reg);                     \
    } while (0)

void SHC_CDECL expand_mva_pc_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *pc_ref;
    char entry_width;
    int offset;
    char spooled_label[2];
    shcasm_literal_table *pool;
    int table_place;

    switch (read_spool_byte()) {
    case SHCASM_FORM_MOVA:
        BEGIN_ENTRY(rec, SHC_OP_MOVA, SHC_SIZE_LONG);
        END_WITH_OP2(rec, PC_EA(rec->u1.op1->offset, rec->u1.op1->labels));
        break;
    case SHCASM_FORM_UNQUEUED:
        break;
    case SHCASM_FORM_LITERAL:
        if (rec->u1.op1->labels == 0 && SHCASM_FITS_WORD(rec->u1.op1->offset)) {
            entry_width = SHC_SIZE_WORD;
            pool = &g_word_literal_table;
        } else {
            entry_width = SHC_SIZE_LONG;
            pool = &g_long_literal_table;
        }
        QUEUE_VALUE_LOAD(rec);
        break;
    }
}

void SHC_CDECL expand_movi_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *pc_ref;
    char entry_width;
    int offset;
    char spooled_label[2];
    shcasm_literal_table *pool;
    char branch_slot;
    int table_place;

    NOTE_SLOT(rec, branch_slot);
    if ((rec->u1.op1->labels == 0 && SHCASM_FITS_BYTE(rec->u1.op1->offset)) ||
        get_gbr_symbol_attribute_bits(rec->u1.op1->labels) ==
            SHCASM_SYM_ATTR_G0) {
        QUEUE(rec, SHC_OP_MOV, rec->u1.op1, REG_EA(rec->u2.op2->reg));
        if ((rec->flags2 & SHCASM_ZERO_EXTEND) &&
            ACCESS_SIZE(rec) != SHC_SIZE_LONG) {
            BEGIN_ENTRY(rec, SHC_OP_EXTU, ACCESS_SIZE(rec));
            END_WITH_OP2(rec, REG_EA(rec->u2.op2->reg));
        }
    } else {
        if ((rec->u1.op1->labels == 0 &&
             SHCASM_FITS_WORD(rec->u1.op1->offset)) ||
            is_word_symbol_literal(rec->u1.op1->offset, rec->u1.op1->labels) ==
                1 ||
            get_gbr_symbol_attribute_bits(rec->u1.op1->labels) ==
                SHCASM_SYM_ATTR_G1) {
#if SHC_RELEASE >= 5101
            // A symbol's word needs a relocation, so it stays in the pool.
            if ((g_request->extra_assembler & SHCASM_SYNTHESIZE_IMMEDIATE) &&
                is_word_symbol_literal(rec->u1.op1->offset,
                                       rec->u1.op1->labels) != 1 &&
                get_gbr_symbol_attribute_bits(rec->u1.op1->labels) !=
                    SHCASM_SYM_ATTR_G1) {
                expand_signed_immediate(rec->u1.op1->offset, rec->u2.op2->reg,
                                        rec->stmt_id, rec->file_no,
                                        rec->line_no);
                MARK_SLOT(branch_slot);
                return;
            }
#endif
            entry_width = SHC_SIZE_WORD;
            pool = &g_word_literal_table;
        } else {
            entry_width = SHC_SIZE_LONG;
            pool = &g_long_literal_table;
        }
        QUEUE_VALUE_LOAD(rec);
        if ((rec->flags2 & SHCASM_ZERO_EXTEND) &&
            ACCESS_SIZE(rec) != SHC_SIZE_LONG) {
            QUEUE_SIZED(rec, SHC_OP_EXTU, ACCESS_SIZE(rec),
                        REG_EA(rec->u2.op2->reg), REG_EA(rec->u2.op2->reg));
        }
    }
    MARK_SLOT(branch_slot);
}

void SHC_CDECL expand_movif_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *pc_ref;
    int offset;
    char branch_slot;
    char spooled_label[2];
    int table_place;

    NOTE_SLOT(rec, branch_slot);
    BEGIN_SITE(rec, rec->scratch_reg == SHC_REG_R0 ? SHC_OP_MOVA : SHC_OP_MOV,
               SHC_SIZE_LONG, SHCASM_IOP_POOL_REF);
    READ_POOL_LABEL(spooled_label);
    ENTER_LITERAL(&g_long_literal_table, rec->u1.op1->offset, 0,
                  SHCASM_LITERAL_VALUE);
    table_place =
        find_literal_pool_index(&g_long_literal_table, rec->u1.op1->offset, 0);
    offset = LONG_LITERAL_OFFSET(table_place);
    END_POOL_LOAD(pc_ref, offset, rec->scratch_reg);
    if (rec->scratch_reg == SHC_REG_R0) {
        QUEUE(rec, SHC_OP_FMOV, INDIRECT_EA(SHC_REG_R0),
              REG_EA(rec->u2.op2->reg));
    } else {
#if SHC_RELEASE >= 5103
        // On SH-3E the schedulers move nothing across the LDS, as with an LDS
        // to FPUL from the stream.
        if (SHCASM_IS_SH3E(g_request)) {
            BEGIN_ENTRY(rec, SHC_OP_LDS,
                        SHCASM_SCHEDULE_BARRIER | SHC_SIZE_LONG);
        } else
#endif
        {
            BEGIN_ENTRY(rec, SHC_OP_LDS, SHC_SIZE_LONG);
        }
        END_ENTRY(REG_EA(rec->scratch_reg), MODE_EA(SHC_EA_FPUL, SHC_REG_FPUL));
        QUEUE(rec, SHC_OP_FSTS, MODE_EA(SHC_EA_FPUL, SHC_REG_FPUL),
              REG_EA(rec->u2.op2->reg));
    }
    MARK_SLOT(branch_slot);
}

void SHC_CDECL expand_mva_fc_pseudo(shcasm_inst_record *rec)
{
    shcasm_label_ref *label_ref;
    int label_after_add;
    char packed_label[2];
    int into_pool;
    short relative_base;
    int pool_index;

#if SHC_RELEASE >= 5104
    if (g_request->iop_enabled != 0) {
        g_aux_record_table[find_symbol_by_id(g_function_label_pass2)->aux_index]
            .flags |= SHC_AUX_HAS_SWITCH;
    }
#endif
    BEGIN_SITE(rec, SHC_OP_MOV, SHC_SIZE_LONG, SHCASM_IOP_POOL_REF);
    label_ref = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
    READ_SPOOLED_LABEL(packed_label, &relative_base);
    label_after_add = read_spool_byte();
    READ_POOL_LABEL(packed_label);
    label_ref->sym1 = rec->u1.op1->labels->sym1;
    label_ref->sym2 = (short)(-relative_base);
    add_pool_literal(&g_long_literal_table, 0,
                     label_ref SHCASM_LITERAL_MODE(SHCASM_LITERAL_VALUE));
    pool_index = find_literal_pool_index(&g_long_literal_table, 0, label_ref);
    pool_free(label_ref, sizeof(shcasm_label_ref));
    into_pool = LONG_LITERAL_OFFSET(pool_index);
    END_POOL_LOAD(label_ref, into_pool, rec->u2.op2->reg);
    BEGIN_ENTRY(rec, SHC_OP_MOVA, SHC_SIZE_LONG);
    NEW_LABEL_REF(label_ref, relative_base);
    END_ENTRY(PC_EA(0, label_ref), REG_EA(rec->scratch_reg));
    if (label_after_add == 0) {
        NEXT_ENTRY.opcode = SHC_OP_LABEL;
        MARK_ADDED_LABEL(NEXT_ENTRY);
        END_LABEL(rec, relative_base);
    }
    QUEUE(rec, SHC_OP_ADD, REG_EA(rec->scratch_reg), REG_EA(rec->u2.op2->reg));
    if (label_after_add == 1) {
        NEXT_ENTRY.opcode = SHC_OP_LABEL;
        MARK_ADDED_LABEL(NEXT_ENTRY);
        END_LABEL(rec, relative_base);
    }
}

#if SHC_RELEASE != 5010
void SHC_CDECL expand_fprset_pseudo(shcasm_inst_record *rec)
{
    int unused_int;
    char in_slot;
    shcasm_inst_record movi;

    (void)unused_int; // R26's and R28's frames have room for it.
    NOTE_SLOT(rec, in_slot);
    QUEUE(rec, SHC_OP_STS, MODE_EA(SHC_EA_FPSCR, SHC_REG_FPSCR),
          REG_EA(rec->u1.op1->reg));
    if (ACCESS_SIZE(rec) != SHCASM_SIZE_QUAD) {
        init_expanded_record(&movi, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, rec->file_no, rec->line_no);
        movi.u1.op1 = CONSTANT_EA((int)SHCASM_FPSCR_CLEAR_PR_SZ);
        movi.u2.op2 = REG_EA(rec->u2.op2->reg);
        expand_movi_pseudo(&movi);
        QUEUE(rec, SHC_OP_AND, REG_EA(rec->u2.op2->reg),
              REG_EA(rec->u1.op1->reg));
    } else {
        init_expanded_record(&movi, SHC_OP_MOVI, SHC_SIZE_LONG, 0, 0, 0,
                             rec->stmt_id, rec->file_no, rec->line_no);
        movi.u1.op1 = CONSTANT_EA(SHCASM_FPSCR_PR);
        movi.u2.op2 = REG_EA(rec->u2.op2->reg);
        expand_movi_pseudo(&movi);
        QUEUE(rec, SHC_OP_OR, REG_EA(rec->u2.op2->reg),
              REG_EA(rec->u1.op1->reg));
    }
    QUEUE(rec, SHC_OP_LDS, REG_EA(rec->u1.op1->reg),
          MODE_EA(SHC_EA_FPSCR, SHC_REG_FPSCR));
    MARK_SLOT(in_slot);
}

void SHC_CDECL expand_extld_pseudo(shcasm_inst_record *rec)
{
    char in_slot;
    int reg_no;

    NOTE_SLOT(rec, in_slot);
    QUEUE(rec, SHC_OP_FRCHG, 0, 0);
    for (reg_no = 0; reg_no < 16; reg_no++) {
        QUEUE_SITE(rec, SHC_OP_FMOV, SHC_SIZE_LONG, SHCASM_IOP_BANK_MOVE,
                   MODE_EA(SHC_EA_POSTINC, rec->u1.op1->reg),
                   REG_EA(reg_no + SHC_REG_FR0));
    }
    QUEUE(rec, SHC_OP_FRCHG, 0, 0);
    // R32's original stores the last FRCHG's null operands as immediates. VC4.1
    // does that only with a second test of in_slot. Without it, the stores take
    // a zero from ESI.
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
    if (in_slot != 1) {
        if (in_slot == 0) {
            return;
        }
    } else {
        LAST_ENTRY.flags |= SHCASM_IN_DELAY_SLOT;
    }
#else
    MARK_SLOT(in_slot);
#endif
}

void SHC_CDECL expand_extst_pseudo(shcasm_inst_record *rec)
{
    char in_slot;
    int reg_no;

    NOTE_SLOT(rec, in_slot);
    QUEUE(rec, SHC_OP_FRCHG, 0, 0);
    QUEUE_SITE(rec, SHC_OP_ADD, SHC_SIZE_LONG, SHCASM_IOP_BANK_MOVE,
               CONSTANT_EA(16 * 4), REG_EA(rec->u2.op2->reg));
    for (reg_no = 15; reg_no >= 0; reg_no--) {
        QUEUE_SITE(rec, SHC_OP_FMOV, SHC_SIZE_LONG, SHCASM_IOP_BANK_MOVE,
                   REG_EA(reg_no + SHC_REG_FR0),
                   MODE_EA(SHC_EA_PREDEC, rec->u2.op2->reg));
    }
    QUEUE(rec, SHC_OP_FRCHG, 0, 0);
    MARK_SLOT(in_slot);
}
#endif

void SHC_CDECL expand_mov_to_r0(shcasm_inst_record *rec)
{
    BEGIN_ENTRY(rec, SHCASM_OPCODE(rec), SHC_SIZE_LONG);
    NEXT_ENTRY.u1.op1 = REG_EA(rec->u1.op1->reg);
    NEXT_ENTRY.u2.op2 = REG_EA(rec->u2.op2->reg);
    FOLLOW_WITH_NOP(rec);
    g_expand_write_cnt++;
}

#if SHC_RELEASE >= 5111
// Whether rec, an FDIV or FSQRT, has reg as an operand.
#define NAMES_REG(rec, reg_no)                                                 \
    ((rec)->u1.op1->reg == (reg_no) ||                                         \
     (SHCASM_OPCODE(rec) == SHC_OP_FDIV && (rec)->u2.op2->reg == (reg_no)))

void SHC_CDECL expand_sh3e_fp_pseudo(const shcasm_inst_record *rec)
{
    int free_reg;

    BEGIN_ENTRY(rec, SHCASM_OPCODE(rec), SHC_SIZE_LONG);
    NEXT_ENTRY.u1.op1 = REG_EA(rec->u1.op1->reg);
    if (SHCASM_OPCODE(rec) == SHC_OP_FDIV) {
        NEXT_ENTRY.u2.op2 = REG_EA(rec->u2.op2->reg);
    } else {
        NEXT_ENTRY.u2.op2 = 0;
    }
    NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;
    g_expand_write_cnt++;
    BEGIN_ENTRY(rec, SHC_OP_FMOV, SHC_SIZE_LONG);
    if (!NAMES_REG(rec, SHC_REG_FR0)) {
        free_reg = SHC_REG_FR0;
    } else if (!NAMES_REG(rec, SHC_REG_FR1)) {
        free_reg = SHC_REG_FR1;
    } else {
        free_reg = SHC_REG_FR2;
    }
    NEXT_ENTRY.u1.op1 = REG_EA(free_reg);
    NEXT_ENTRY.u2.op2 = REG_EA(free_reg);
    NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;
    g_expand_write_cnt++;
}
#endif

void SHC_CDECL init_expanded_record(shcasm_inst_record *rec, char opcode,
                                    int flags, char flags2, char scratch_reg,
                                    int stack_adj, int stmt_id, short file_no,
                                    unsigned short line_no)
{
    rec->opcode = opcode;
    rec->flags = flags;
    rec->flags2 = flags2;
    rec->scratch_reg = scratch_reg;
    rec->stack_adj = stack_adj;
    rec->stmt_id = stmt_id;
    rec->file_no = file_no;
    rec->line_no = line_no;
}

shcasm_ea_operand *SHC_CDECL alloc_ea_operand(char mode_flags, signed char reg,
                                              signed char index_reg, int offset,
                                              shcasm_label_ref *labels)
{
    shcasm_ea_operand *operand;

    operand = (shcasm_ea_operand *)pool_alloc(sizeof(shcasm_ea_operand));
    operand->mode_flags = mode_flags;
    operand->reg = reg;
    operand->index_reg = index_reg;
    operand->offset = offset;
    operand->labels = labels;
    return operand;
}

#if SHC_RELEASE >= 5101
// Queue opcode from source to destination, at the place that
// expand_signed_immediate's arguments give.
#define QUEUE_STEP(opcode, size, source, destination)                          \
    do {                                                                       \
        init_expanded_record(&NEXT_ENTRY, (opcode), (size), 0, 0, 0, stmt_id,  \
                             file_no, line_no);                                \
        END_ENTRY(source, destination);                                        \
    } while (0)
// Queue opcode with the constant value into reg. VC4.1 builds R01's and R03's
// registers only if value is computed before its operand is.
#define QUEUE_BYTE(opcode, value)                                              \
    do {                                                                       \
        int computed;                                                          \
        init_expanded_record(&NEXT_ENTRY, (opcode), SHC_SIZE_LONG, 0, 0, 0,    \
                             stmt_id, file_no, line_no);                       \
        computed = (value);                                                    \
        END_ENTRY(CONSTANT_EA(computed), REG_EA(reg));                         \
    } while (0)
#define SHIFT_BYTE() QUEUE_STEP(SHC_OP_SHLL8, SHC_SIZE_LONG, REG_EA(reg), 0)

void SHC_CDECL expand_signed_immediate(int value, int reg, int stmt_id,
                                       short file_no, unsigned short line_no)
{
    int low;

    // ADD takes -128 to 127, and low can lie outside that. The last two arms
    // then shift in one more, or one less, and add low less 256, or plus
    // 256.
    low = value % 256;
    if (value >= 128 && value <= 255) {
        QUEUE_STEP(SHC_OP_MOV, SHC_SIZE_LONG, CONSTANT_EA(value - 256),
                   REG_EA(reg));
        QUEUE_STEP(SHC_OP_EXTU, SHC_SIZE_BYTE, REG_EA(reg), REG_EA(reg));
    } else if (value >= 260 && value <= 508 && value % 4 == 0) {
        QUEUE_STEP(SHC_OP_MOV, SHC_SIZE_LONG, CONSTANT_EA(value >> 2),
                   REG_EA(reg));
        QUEUE_STEP(SHC_OP_SHLL2, SHC_SIZE_LONG, REG_EA(reg), 0);
    } else if (value >= 0x7f80 && value <= 0x7ffe) {
        // One more here would be 128, which MOV can't take.
        QUEUE_BYTE(SHC_OP_MOV, 127);
        SHIFT_BYTE();
        QUEUE_BYTE(SHC_OP_ADD, 127);
        QUEUE_BYTE(SHC_OP_ADD, value - 0x7f7f);
    } else if (value == 0x7fff) {
        QUEUE_BYTE(SHC_OP_MOV, -128);
        SHIFT_BYTE();
        QUEUE_STEP(SHC_OP_NOT, SHC_SIZE_LONG, REG_EA(reg), REG_EA(reg));
    } else if (SHCASM_FITS_BYTE(low)) {
        QUEUE_BYTE(SHC_OP_MOV, value / 256);
        SHIFT_BYTE();
        if (low != 0) {
            QUEUE_BYTE(SHC_OP_ADD, low);
        }
    } else if (value >= 1 && value <= 0x7f7f && low >= 128) {
        QUEUE_BYTE(SHC_OP_MOV, value / 256 + 1);
        SHIFT_BYTE();
        QUEUE_BYTE(SHC_OP_ADD, low - 256);
    } else if (low < -128) {
        QUEUE_BYTE(SHC_OP_MOV, value / 256 - 1);
        SHIFT_BYTE();
        QUEUE_BYTE(SHC_OP_ADD, low + 256);
    }
}
#endif

#if SHC_RELEASE >= 5103
void SHC_CDECL init_expanded_record_ext(shcasm_inst_record *rec, int opcode,
                                        int flags, int ext_flags,
                                        int scratch_reg, int stack_adj,
                                        int stmt_id, short file_no,
                                        unsigned short line_no)
{
    rec->opcode = (char)opcode;
    rec->flags = (char)flags;
    rec->flags2 = 0;
    rec->iop_flags[0] = (char)ext_flags;
    rec->scratch_reg = (char)scratch_reg;
    rec->stack_adj = stack_adj;
    rec->stmt_id = stmt_id;
    rec->file_no = file_no;
    rec->line_no = line_no;
}
#endif
