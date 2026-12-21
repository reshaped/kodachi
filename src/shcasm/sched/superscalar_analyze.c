// The SH-4 scheduler's analysis of one instruction: the registers it reads
// and writes, its latency and execution group, and its effect as text.
#include "shcasm_crt.h"
#include "shcasm_sched.h"
#include "shcasm_superscalar.h"

#if SHC_RELEASE >= 5026

void SHC_CDECL reset_superscalar_entries(void)
{
    signed char i;
    signed char entry;
    int k;

    (void)k; // R26's and R28's frames have room for it too.
    for (entry = 0; entry <= g_pipeline_window_last_index; entry++) {
        g_ss_entries[entry].issue_order = -1;
        g_ss_entries[entry].scheduled = 0;
        g_ss_entries[entry].src_count = 0;
        g_ss_entries[entry].dst_count = 0;
        for (i = 0; i < SHCASM_SS_REGISTER_SLOTS; i++) {
            g_ss_entries[entry].src_regs[i] = 0;
            g_ss_entries[entry].dst_regs[i] = 0;
        }
        g_ss_entries[entry].latency = 0;
        g_ss_entries[entry].exec_group = 0;
        g_ss_entries[entry].alias_done = 0;
#if SHC_RELEASE >= 5031
        g_ss_entries[entry].alias_unknown = 0;
        g_ss_entries[entry].displacement = 0;
        g_ss_entries[entry].height = 0;
        for (k = 0; k < SHCASM_SS_TEXT_BYTES; k++) {
            g_ss_entries[entry].expr_def[k] = 0;
        }
        for (k = 0; k < SHCASM_SS_MEM_BYTES; k++) {
            g_ss_entries[entry].mem_expr[k] = 0;
        }
#else
        g_ss_entries[entry].height = 0;
        // This clears the edge fields after mem_expr too, as far as
        // out_succ_mask.
        for (i = 0; i < SHCASM_SS_TEXT_BYTES; i++) {
            g_ss_entries[entry].expr_def[i] = 0;
            ((char *)&g_ss_entries[entry])[SHC_OFFSETOF(shcasm_ss_entry,
                                                        mem_expr) +
                                           i] = 0;
        }
#endif
        g_ss_entries[entry].true_succ_cnt = 0;
        g_ss_entries[entry].true_pred_cnt = 0;
        g_ss_entries[entry].true_succ_mask = 0;
        g_ss_entries[entry].true_pred_mask = 0;
        g_ss_entries[entry].anti_succ_cnt = 0;
        g_ss_entries[entry].anti_pred_cnt = 0;
        g_ss_entries[entry].anti_succ_mask = 0;
        g_ss_entries[entry].anti_pred_mask = 0;
        g_ss_entries[entry].out_succ_cnt = 0;
        g_ss_entries[entry].out_pred_cnt = 0;
        g_ss_entries[entry].out_succ_mask = 0;
        g_ss_entries[entry].out_pred_mask = 0;
    }
}

#define IS_IN_BANK(reg, first, last) ((reg) >= (first) && (reg) <= (last))
#define IS_FR(reg) IS_IN_BANK(reg, SHC_REG_FR0, SHC_REG_FR15)

// What a MOV adds to SHCASM_SS_GROUP_LOAD or SHCASM_SS_GROUP_STORE for the
// group of its size.
#define MOVE_BYTE 1
#define MOVE_WORD 2
#define MOVE_LONG 3

// Two bytes and one have the same number as index and as size. VC6 stores the
// index first in R04 and later, and VC4 the size first. In the other order
// VC6 writes the constant twice, 2 bytes longer.
#if SHC_VC6
#define SET_SMALL_MOVE(n) access_bytes = move_size_index = (n)
#else
#define SET_SMALL_MOVE(n) move_size_index = access_bytes = (n)
#endif

// FIPR writes the last FR of its target.
#define FV_TO_LAST_FR (SHC_REG_FV0 - SHC_REG_FR3)

#define SET_ENTRY_INFO(latency, group, pipe)                                   \
    set_superscalar_entry_info(latency, group, pipe, paired_defs, def_buf)
#define SET_MOV_INFO(latency, group, pipe)                                     \
    exec_group_index = (unsigned char)(move_size_index + (group));             \
    SET_ENTRY_INFO(latency, exec_group_index, pipe)

// A branch waits for the rest of the window.
#define FOLLOW_EVERY_OTHER_ENTRY()                                             \
    for (entry_index = 0; entry_index <= g_pipeline_window_last_index;         \
         entry_index++) {                                                      \
        if (g_ss_cur_index != entry_index) {                                   \
            SHCASM_SS_ADD_EDGE(true, entry_index, g_ss_cur_index);             \
        }                                                                      \
    }

// Each macro below writes one kind of effect as target=value, and a colon
// separates two of them. The comment above it shows the text. From R31 a
// register stands in angle brackets, and a number is eight hexadecimal digits.
// Before R31 a displacement is only DISP and an immediate IMM, and each place
// has literals of its own, which a and b pick. A sum goes in SUM_TEXT, which
// before R31 is the buffer meant for two effects.
//
// The buffers start cleared. A memcpy of a literal leaves out its NUL, and one
// of a name takes enough bytes for FR15 and its NUL.
#define REG_NAME(reg) g_ss_reg_names[reg]

#if SHC_RELEASE >= 5031
#define SUM_TEXT def_buf

#define TEXT_START(text, reg)                                                  \
    (text)[0] = '<';                                                           \
    strcat(text, REG_NAME(reg))

#define TEXT_MOV_STEP(text, sign)                                              \
    if (move_size_index == MOVE_LONG) {                                        \
        strcat(text, g_str_ss_dep_##sign##4);                                  \
    } else if (move_size_index == MOVE_WORD) {                                 \
        strcat(text, g_str_ss_dep_##sign##2);                                  \
    } else {                                                                   \
        strcat(text, g_str_ss_dep_##sign##1);                                  \
    }

#define TEXT_FMOV_STEP(text, sign)                                             \
    if (move_size_index == MOVE_LONG) {                                        \
        strcat(text, g_str_ss_dep_##sign##4);                                  \
    } else {                                                                   \
        strcat(text, g_str_ss_dep_##sign##8);                                  \
    }

#define TEXT_STEPPED_LOAD(text, to, base)                                      \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_separator_reg);                                  \
    strcat(text, REG_NAME(to));                                                \
    strcat(text, g_str_ss_dep_load_reg);                                       \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_end_addr)

#define TEXT_STEPPED_STORE(text, base, from)                                   \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_update);                                         \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_store);                                          \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)

// <R1>=@(<R2>)
#define TEXT_LOAD(text, to, base, a, b)                                        \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_load_reg);                                       \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_end_addr)

// <R1>=@(<R0>+<R2>)
#define TEXT_LOAD_INDEXED(text, to, base, a, b)                                \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_load_index_r0);                                  \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_end_addr)

// <R1>=@(00000004+<R2>)
#define TEXT_LOAD_DISP(text, to, base)                                         \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_load);                                           \
    strcat(text, digits);                                                      \
    strcat(text, g_str_ss_dep_plus);                                           \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_end_addr)

// <R0>=@(00000004+<GBR>)
#define TEXT_LOAD_GBR(text)                                                    \
    memcpy(text, g_str_ss_dep_load_r0, 7);                                     \
    strcat(text, digits);                                                      \
    strcat(text, g_str_ss_dep_gbr)

// <R1>=@(<PC>)
#define TEXT_LOAD_PC(text, to)                                                 \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_load_pc)

// <R0>=@(<PC>), for MOVA
#define TEXT_MOVA(text) memcpy(text, g_str_ss_dep_load_pc_r0, 12)

// @(<R1>)=<R2>
#define TEXT_STORE(text, base, from, a, b)                                     \
    memcpy(text, g_str_ss_dep_index, 3);                                       \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_store);                                          \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)

// @(<R0>+<R1>)=<R2>
#define TEXT_STORE_INDEXED(text, base, from, a, b)                             \
    memcpy(text, g_str_ss_dep_index_r0, 8);                                    \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_store);                                          \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)

// @(00000004+<R1>)=<R2>
#define TEXT_STORE_DISP(text, base, from)                                      \
    memcpy(text, g_str_ss_dep_indirect, 2);                                    \
    strcat(text, digits);                                                      \
    strcat(text, g_str_ss_dep_plus);                                           \
    strcat(text, REG_NAME(base));                                              \
    strcat(text, g_str_ss_dep_store);                                          \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)

// @(00000004+<GBR>)=<R0>
#define TEXT_STORE_GBR(text)                                                   \
    memcpy(text, g_str_ss_dep_indirect, 2);                                    \
    strcat(text, digits);                                                      \
    strcat(text, g_str_ss_dep_store_gbr_r0)

// <R2>=00000004+<R2>:<R1>=@(<R2>)
#define TEXT_MOV_POSTINC(text, to, base)                                       \
    TEXT_START(text, base);                                                    \
    TEXT_MOV_STEP(text, add);                                                  \
    TEXT_STEPPED_LOAD(text, to, base)

#define TEXT_FMOV_POSTINC(text, to, base)                                      \
    TEXT_START(text, base);                                                    \
    TEXT_FMOV_STEP(text, add);                                                 \
    TEXT_STEPPED_LOAD(text, to, base)

// <R1>=FFFFFFFC+<R1>:@(<R1>)=<R2>
#define TEXT_MOV_PREDEC(text, base, from)                                      \
    TEXT_START(text, base);                                                    \
    TEXT_MOV_STEP(text, sub);                                                  \
    TEXT_STEPPED_STORE(text, base, from)

#define TEXT_FMOV_PREDEC(text, base, from)                                     \
    TEXT_START(text, base);                                                    \
    TEXT_FMOV_STEP(text, sub);                                                 \
    TEXT_STEPPED_STORE(text, base, from)

// <R1>=<R2>
#define TEXT_COPY(text, to, from, a)                                           \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_move);                                           \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)

// <R1>=00000004
#define TEXT_IMMEDIATE(text, to)                                               \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_assign);                                         \
    strcat(text, digits)

// <R1>=<R2>+<R1>
#define TEXT_ADD(text, to, from, a, b)                                         \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_move);                                           \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_add);                                            \
    strcat(text, REG_NAME(to));                                                \
    strcat(text, g_str_ss_dep_end_reg)

// <R1>=00000004+<R1>
#define TEXT_ADD_IMMEDIATE(text, to)                                           \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_assign);                                         \
    strcat(text, digits);                                                      \
    strcat(text, g_str_ss_dep_plus);                                           \
    strcat(text, REG_NAME(to));                                                \
    strcat(text, g_str_ss_dep_end_reg)

// <R1>=<R1>+<-R2>, with the minus inside the brackets
#define TEXT_SUBTRACT(text, to, from, a, b)                                    \
    TEXT_START(text, to);                                                      \
    strcat(text, g_str_ss_dep_move);                                           \
    strcat(text, REG_NAME(to));                                                \
    strcat(text, g_str_ss_dep_add_neg);                                        \
    strcat(text, REG_NAME(from));                                              \
    strcat(text, g_str_ss_dep_end_reg)
#else
#define SUM_TEXT paired_defs

#define TEXT_START(text, reg) stock_memcpy(text, REG_NAME(reg), 5)

#define TEXT_MOV_STEP(text, by_long, by_word, by_byte)                         \
    if (move_size_index == MOVE_LONG) {                                        \
        stock_strcat(text, g_str_ssa_##by_long);                               \
    } else if (move_size_index == MOVE_WORD) {                                 \
        stock_strcat(text, g_str_ssa_##by_word);                               \
    } else {                                                                   \
        stock_strcat(text, g_str_ssa_##by_byte);                               \
    }

// R1=@(R2)
#define TEXT_LOAD(text, to, base, a, b)                                        \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_##a);                                         \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_##b)

// R1=@(R0+R2)
#define TEXT_LOAD_INDEXED(text, to, base, a, b)                                \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_##a);                                         \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_##b)

// R1=@(DISP+R2)
#define TEXT_LOAD_DISP(text, to, base)                                         \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_29);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_30)

// R0=@(DISP+GBR):
#define TEXT_LOAD_GBR(text) stock_memcpy(text, g_str_ssa_28, 15)

// R1=@(disp+PC)
#define TEXT_LOAD_PC(text, to)                                                 \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_31)

// MOVA has no text
#define TEXT_MOVA(text)

// @(R1)=R2
#define TEXT_STORE(text, base, from, a, b)                                     \
    stock_memcpy(text, g_str_ssa_##a, 2);                                      \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_##b);                                         \
    stock_strcat(text, REG_NAME(from))

// @(R0+R1)=R2
#define TEXT_STORE_INDEXED(text, base, from, a, b)                             \
    stock_memcpy(text, g_str_ssa_##a, 5);                                      \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_##b);                                         \
    stock_strcat(text, REG_NAME(from))

// @(DISP+R1)=R0, whatever the source
#define TEXT_STORE_DISP(text, base, from)                                      \
    stock_memcpy(text, g_str_ssa_42, 7);                                       \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_43)

// @(DISP+GBR)=R0
#define TEXT_STORE_GBR(text) stock_memcpy(text, g_str_ssa_41, 14)

// R1=@(R2):R2=4+R2:
#define TEXT_MOV_POSTINC(text, to, base)                                       \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_18);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_19);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    TEXT_MOV_STEP(text, 20, 21, 22);                                           \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_23)

// R1=@(R2):R2=R2+8, even for a 4-byte FMOV
#define TEXT_FMOV_POSTINC(text, to, base)                                      \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_00);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_01);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_02);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_03)

// R1=R1-4+:@(R1)=R2
#define TEXT_MOV_PREDEC(text, base, from)                                      \
    TEXT_START(text, base);                                                    \
    stock_strcat(text, g_str_ssa_32);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    TEXT_MOV_STEP(text, 33, 34, 35);                                           \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_36);                                          \
    stock_strcat(text, REG_NAME(from))

// R1=R1-8:@(R1)=R2, even for a 4-byte FMOV
#define TEXT_FMOV_PREDEC(text, base, from)                                     \
    TEXT_START(text, base);                                                    \
    stock_strcat(text, g_str_ssa_08);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_09);                                          \
    stock_strcat(text, REG_NAME(base));                                        \
    stock_strcat(text, g_str_ssa_10);                                          \
    stock_strcat(text, REG_NAME(from))

// R1=R2
#define TEXT_COPY(text, to, from, a)                                           \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_##a);                                         \
    stock_strcat(text, REG_NAME(from))

// R1=IMM
#define TEXT_IMMEDIATE(text, to)                                               \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_16)

// R1=R2+R1
#define TEXT_ADD(text, to, from, a, b)                                         \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_##a);                                         \
    stock_strcat(text, REG_NAME(from));                                        \
    stock_strcat(text, g_str_ssa_##b);                                         \
    stock_strcat(text, REG_NAME(to))

// R1=IMM+R1
#define TEXT_ADD_IMMEDIATE(text, to)                                           \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_48);                                          \
    stock_strcat(text, REG_NAME(to))

// R1=R1-R2
#define TEXT_SUBTRACT(text, to, from, a, b)                                    \
    TEXT_START(text, to);                                                      \
    stock_strcat(text, g_str_ssa_##a);                                         \
    stock_strcat(text, REG_NAME(to));                                          \
    stock_strcat(text, g_str_ssa_##b);                                         \
    stock_strcat(text, REG_NAME(from))
#endif

#define DIGITS 8

void SHC_CDECL analyze_superscalar_instruction(void)
{
    // paired_defs becomes the entry's expr_def, and def_buf its mem_expr.
    unsigned char move_size_index;
    unsigned char result_regno;
    unsigned char target_mode;
    unsigned char exec_group_index;
    unsigned char from_ea_mode;
    char def_buf[SHCASM_SS_TEXT_BYTES];
    char paired_defs[SHCASM_SS_TEXT_BYTES];
    short opcode;
    shcasm_inst_record *this_record;
    int shown_offset;
    unsigned char target_reg;
    unsigned char from_reg;
    unsigned char access_bytes;
    signed char entry_index;
#if SHC_RELEASE >= 5031
    signed char shift;
    signed char digit;
    char digits[DIGITS + 4];

    memset(digits, '0', DIGITS);
    digits[DIGITS] = 0;
    memset(def_buf, 0, SHCASM_SS_TEXT_BYTES);
    memset(paired_defs, 0, SHCASM_SS_TEXT_BYTES);
#else
    // Nothing before R31 reads these two.
    (void)shown_offset;
    (void)access_bytes;
    for (entry_index = 0; entry_index < SHCASM_SS_TEXT_BYTES; entry_index++) {
        paired_defs[entry_index] = 0;
        def_buf[entry_index] = 0;
    }
#endif
    this_record = &g_ss_entries[g_ss_cur_index].rec;
    opcode = (short)(this_record->opcode & 0xff);
    from_reg = (unsigned char)g_ss_entries[g_ss_cur_index].op1_reg;
    from_ea_mode = (unsigned char)g_ss_entries[g_ss_cur_index].op1_mode;
    target_reg = (unsigned char)g_ss_entries[g_ss_cur_index].op2_reg;
    target_mode = (unsigned char)g_ss_entries[g_ss_cur_index].op2_mode;
    if ((this_record->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {
        move_size_index = MOVE_LONG;
        access_bytes = 4;
    } else if ((this_record->flags & SHC_SIZE_MASK) == SHC_SIZE_WORD) {
        SET_SMALL_MOVE(MOVE_WORD);
    } else {
        SET_SMALL_MOVE(MOVE_BYTE);
    }
#if SHC_RELEASE >= 5031
#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    shown_offset = 0;
#endif
    // The digits spell the constant of these four opcodes, and stay 0 for any
    // other. An @(disp,Rn) offset is in bytes already, and shows access_bytes
    // times too large.
    if (opcode == SHC_OP_MOV || opcode == SHC_OP_ADD || opcode == SHC_OP_ADDC ||
        opcode == SHC_OP_ADDV) {
        if (this_record->u1.op1->offset || this_record->u2.op2->offset) {
            memset(digits, 0, sizeof(digits));
            if (this_record->u1.op1->offset) {
                shown_offset = this_record->u1.op1->offset;
            } else if (this_record->u2.op2->offset) {
                shown_offset = this_record->u2.op2->offset;
            }
            if (SHCASM_EA_MODE(this_record->u1.op1) == SHC_EA_DISP ||
                SHCASM_EA_MODE(this_record->u2.op2) == SHC_EA_DISP) {
                shown_offset = (int)((unsigned int)shown_offset * access_bytes);
            }
            for (entry_index = 0, shift = 4 * (DIGITS - 1);
                 entry_index < DIGITS - 1; entry_index++, shift -= 4) {
                digit = (signed char)((shown_offset >> shift) & 15);
                digits[entry_index] = g_dbg_hex_digits[digit];
            }
            digit = (signed char)(shown_offset & 15);
            digits[entry_index] = g_dbg_hex_digits[digit];
        }
    }
#endif
    if (opcode == SHC_OP_FLDI0 || opcode == SHC_OP_FLDI1) {
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_FMOV) {
        if (from_ea_mode == SHC_EA_POSTINC) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_dst_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_FMOV_POSTINC(paired_defs, target_reg, from_reg);
            SET_ENTRY_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_INDIRECT) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD(def_buf, target_reg, from_reg, 04, 05);
            SET_ENTRY_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_INDEXED) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD_INDEXED(def_buf, target_reg, from_reg, 06, 07);
            SET_ENTRY_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (target_mode == SHC_EA_PREDEC) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_dst_reg(target_reg);
            TEXT_FMOV_PREDEC(paired_defs, target_reg, from_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EAS);
        } else if (target_mode == SHC_EA_INDIRECT) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            TEXT_STORE(def_buf, target_reg, from_reg, 11, 12);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        } else if (target_mode == SHC_EA_INDEXED) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_src_reg(target_reg);
            TEXT_STORE_INDEXED(def_buf, target_reg, from_reg, 13, 14);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_FPSCR);
            add_superscalar_dst_reg(target_reg);
            TEXT_COPY(def_buf, target_reg, from_reg, 15);
            SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_EAS);
        }
    } else if (opcode == SHC_OP_FLDS) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(SHC_REG_FPUL);
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_EAS);
    } else if (opcode == SHC_OP_FSTS) {
        add_superscalar_src_reg(SHC_REG_FPUL);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_EAS);
    } else if (opcode == SHC_OP_FABS) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_FADD) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        } else {
            SET_ENTRY_INFO(9, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        }
    } else if (opcode == SHC_OP_FCMP_EQ || opcode == SHC_OP_FCMP_GT) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_FS);
        } else {
            SET_ENTRY_INFO(5, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        }
    } else if (opcode == SHC_OP_FCNVDS || opcode == SHC_OP_FCNVSD) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(5, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_FS);
    } else if (opcode == SHC_OP_FDIV) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(13, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F10S);
        } else {
            SET_ENTRY_INFO(26, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F23S);
        }
    } else if (opcode == SHC_OP_FLOAT) {
        // op1 is always FPUL and the precision shows in the target. So a
        // single-precision FLOAT takes the latency of a double one.
        add_superscalar_src_reg(SHC_REG_FPUL);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        } else {
            SET_ENTRY_INFO(5, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        }
    } else if (opcode == SHC_OP_FMAC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FR0);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
    } else if (opcode == SHC_OP_FMUL) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        } else {
            SET_ENTRY_INFO(9, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F6S);
        }
    } else if (opcode == SHC_OP_FNEG) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_FSQRT) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(from_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(12, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F9S);
        } else {
            SET_ENTRY_INFO(25, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F22S);
        }
    } else if (opcode == SHC_OP_FSUB) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        } else {
            SET_ENTRY_INFO(9, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F7S);
        }
    } else if (opcode == SHC_OP_FTRC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(SHC_REG_FPUL);
        if (IS_FR(from_reg)) {
            SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F2S);
        } else {
            SET_ENTRY_INFO(5, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F3S);
        }
    } else if (opcode == SHC_OP_FIPR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        result_regno = (unsigned char)(target_reg - FV_TO_LAST_FR);
        add_superscalar_dst_reg(result_regno);
        SET_ENTRY_INFO(5, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F3S);
    } else if (opcode == SHC_OP_FRCHG) {
        add_superscalar_dst_reg(SHC_REG_FPSCR);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_FS);
    } else if (opcode == SHC_OP_FTRV) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(8, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F6S);
    } else if (opcode == SHC_OP_FSRRA) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F6S);
    } else if (opcode == SHC_OP_FSCA) {
        add_superscalar_src_reg(SHC_REG_FPUL);
        add_superscalar_src_reg(SHC_REG_FPSCR);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_FE, SHCASM_SS_PIPE_F6S);
    } else if (opcode == SHC_OP_MOV) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_dst_reg(target_reg);
            TEXT_IMMEDIATE(def_buf, target_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        } else if (from_ea_mode == SHC_EA_REG && target_mode == SHC_EA_REG) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_COPY(def_buf, target_reg, from_reg, 17);
            SET_ENTRY_INFO(0, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
        } else if (from_ea_mode == SHC_EA_POSTINC &&
                   target_mode == SHC_EA_REG) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            add_superscalar_dst_reg(from_reg);
            TEXT_MOV_POSTINC(paired_defs, target_reg, from_reg);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_INDIRECT &&
                   target_mode == SHC_EA_REG) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD(def_buf, target_reg, from_reg, 24, 25);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_INDEXED &&
                   target_mode == SHC_EA_REG) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD_INDEXED(def_buf, target_reg, from_reg, 26, 27);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_GBR_REL) {
            add_superscalar_src_reg(SHC_REG_GBR);
            add_superscalar_dst_reg(SHC_REG_R0);
            TEXT_LOAD_GBR(def_buf);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_DISP) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD_DISP(def_buf, target_reg, from_reg);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_PC_REL) {
            add_superscalar_src_reg(SHC_REG_PC);
            add_superscalar_dst_reg(target_reg);
            TEXT_LOAD_PC(def_buf, target_reg);
            SET_MOV_INFO(2, SHCASM_SS_GROUP_LOAD, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_REG && target_mode == SHC_EA_PREDEC) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_MOV_PREDEC(paired_defs, target_reg, from_reg);
            SET_MOV_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EAS);
        } else if (from_ea_mode == SHC_EA_REG &&
                   target_mode == SHC_EA_INDIRECT) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            TEXT_STORE(def_buf, target_reg, from_reg, 37, 38);
            SET_MOV_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        } else if (from_ea_mode == SHC_EA_REG &&
                   target_mode == SHC_EA_INDEXED) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_src_reg(target_reg);
            TEXT_STORE_INDEXED(def_buf, target_reg, from_reg, 39, 40);
            SET_MOV_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        } else if (from_ea_mode == SHC_EA_REG &&
                   target_mode == SHC_EA_GBR_REL) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_src_reg(SHC_REG_GBR);
            TEXT_STORE_GBR(def_buf);
            SET_MOV_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        } else if (from_ea_mode == SHC_EA_REG && target_mode == SHC_EA_DISP) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            TEXT_STORE_DISP(def_buf, target_reg, from_reg);
            SET_MOV_INFO(1, SHCASM_SS_GROUP_STORE, SHCASM_SS_PIPE_EA);
        }
    } else if (opcode == SHC_OP_MOVA) {
        add_superscalar_src_reg(SHC_REG_PC);
        add_superscalar_dst_reg(SHC_REG_R0);
        TEXT_MOVA(def_buf);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_MOVT) {
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_PREF) {
        add_superscalar_src_reg(from_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SWAP) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_XTRCT) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_ADDC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        TEXT_ADD(SUM_TEXT, target_reg, from_reg, 44, 45);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_ADDV) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        TEXT_ADD(SUM_TEXT, target_reg, from_reg, 46, 47);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_ADD) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_ADD_IMMEDIATE(SUM_TEXT, target_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            TEXT_ADD(SUM_TEXT, target_reg, from_reg, 49, 50);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_CMP_PZ || opcode == SHC_OP_CMP_PL) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
    } else if (opcode >= SHC_OP_CMP_EQ && opcode <= SHC_OP_CMP_STR) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_dst_reg(SHCASM_REG_TBIT);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(SHCASM_REG_TBIT);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_DIV1) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHCASM_OP_DIV0S) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHCASM_OP_DIV0U) {
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_DT) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_EXTS || opcode == SHC_OP_EXTU) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_MAC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHC_REG_MACH);
        add_superscalar_src_reg(SHC_REG_MACL);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHC_REG_MACH);
        add_superscalar_dst_reg(SHC_REG_MACL);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_AF_S);
    } else if (opcode == SHC_OP_MULS || opcode == SHC_OP_MULU) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(SHC_REG_MACL);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_AF_S);
    } else if (opcode == SHC_OP_MUL && move_size_index == MOVE_LONG) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(SHC_REG_MACL);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_AF_S);
    } else if (opcode == SHC_OP_NEG) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_NEGC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SUB) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        TEXT_SUBTRACT(def_buf, target_reg, from_reg, 51, 52);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SUBC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        TEXT_SUBTRACT(def_buf, target_reg, from_reg, 53, 54);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SUBV) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        TEXT_SUBTRACT(def_buf, target_reg, from_reg, 55, 56);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_AND && move_size_index == MOVE_BYTE) {
        add_superscalar_src_reg(SHC_REG_GBR);
        add_superscalar_src_reg(SHC_REG_R0);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_A);
    } else if (opcode == SHC_OP_AND && move_size_index != MOVE_BYTE) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_dst_reg(SHC_REG_R0);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_TST && move_size_index == MOVE_BYTE) {
        add_superscalar_src_reg(SHC_REG_GBR);
        add_superscalar_src_reg(SHC_REG_R0);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_A);
    } else if (opcode == SHC_OP_TST && move_size_index != MOVE_BYTE) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_dst_reg(SHCASM_REG_TBIT);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(SHCASM_REG_TBIT);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_NOT) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_OR && move_size_index == MOVE_BYTE) {
        add_superscalar_src_reg(SHC_REG_GBR);
        add_superscalar_src_reg(SHC_REG_R0);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_A);
    } else if (opcode == SHC_OP_OR && move_size_index != MOVE_BYTE) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_dst_reg(SHC_REG_R0);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_TAS && move_size_index == MOVE_BYTE) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(5, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_A);
    } else if (opcode == SHC_OP_XOR && move_size_index == MOVE_BYTE) {
        add_superscalar_src_reg(SHC_REG_GBR);
        add_superscalar_src_reg(SHC_REG_R0);
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E_A);
    } else if (opcode == SHC_OP_XOR && move_size_index != MOVE_BYTE) {
        if (from_ea_mode == SHC_EA_IMMEDIATE) {
            add_superscalar_src_reg(SHC_REG_R0);
            add_superscalar_dst_reg(SHC_REG_R0);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_E_A);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_ROTCL || opcode == SHC_OP_ROTCR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_ROTL || opcode == SHC_OP_ROTR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHAD) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHAL) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHAR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHLD) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(target_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHLL) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode >= SHC_OP_SHLL2 && opcode <= SHC_OP_SHLL16) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SHLR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode >= SHC_OP_SHLR2 && opcode <= SHC_OP_SHLR16) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_EX, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_BF || opcode == SHC_OP_BT ||
               opcode == SHC_OP_BF_S || opcode == SHC_OP_BT_S) {
        // No branch, call or return reaches this function, nor does TAS, PREF,
        // SLEEP or TRAPA. Each ends the window before it and passes on alone,
        // so its case never runs.
        add_superscalar_src_reg(SHCASM_REG_TBIT);
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_BR, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_BRA || opcode == SHC_OP_BSR) {
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(2, SHCASM_SS_GROUP_BR, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_BRAF || opcode == SHC_OP_BSRF) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_PC);
        add_superscalar_dst_reg(SHC_REG_PC);
        if (opcode == SHC_OP_BSRF) {
            add_superscalar_dst_reg(SHC_REG_PR);
        }
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_JMP) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(SHC_REG_PC);
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CB, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_JSR) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_src_reg(SHC_REG_PC);
        add_superscalar_dst_reg(SHC_REG_PC);
        add_superscalar_dst_reg(SHC_REG_PR);
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CB, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_RTS) {
        add_superscalar_src_reg(SHC_REG_PR);
        add_superscalar_dst_reg(SHC_REG_PC);
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CB, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_CLRMAC) {
        add_superscalar_dst_reg(SHC_REG_MACH);
        add_superscalar_dst_reg(SHC_REG_MACL);
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_EAFS);
    } else if (opcode == SHC_OP_CLRT) {
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_LDC && from_ea_mode == SHC_EA_POSTINC) {
        // This case and the next test the address register where the target was
        // meant, so the pipeline is always EAS.
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        if (from_reg == SHC_REG_FPUL) {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
        } else if (from_reg == SHC_REG_PR) {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_EAFS);
        } else {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_EAS);
        }
    } else if (opcode == SHC_OP_LDS && from_ea_mode == SHC_EA_POSTINC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        if (from_reg == SHC_REG_FPSCR) {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
        } else if (from_reg == SHC_REG_PR) {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_EAFS);
        } else {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_EAS);
        }
    } else if (opcode == SHC_OP_LDC) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_LDS) {
        add_superscalar_src_reg(from_reg);
        add_superscalar_dst_reg(target_reg);
        if (target_reg == SHC_REG_FPUL) {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_ES);
        } else {
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
        }
    } else if (opcode == SHC_OP_NOP) {
        SET_ENTRY_INFO(0, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_RTE) {
        add_superscalar_src_reg(SHCASM_REG_SSR);
        add_superscalar_src_reg(SHCASM_REG_SPC);
        add_superscalar_dst_reg(SHC_REG_SR);
        add_superscalar_dst_reg(SHC_REG_PC);
        FOLLOW_EVERY_OTHER_ENTRY();
        SET_ENTRY_INFO(5, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E5);
    } else if (opcode == SHC_OP_SETT) {
        add_superscalar_dst_reg(SHCASM_REG_TBIT);
        SET_ENTRY_INFO(1, SHCASM_SS_GROUP_MT, SHCASM_SS_PIPE_ES);
    } else if (opcode == SHC_OP_SLEEP) {
        SET_ENTRY_INFO(4, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E);
    } else if (opcode == SHC_OP_STC) {
        if (target_mode == SHC_EA_PREDEC) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E);
        }
    } else if (opcode == SHC_OP_STS) {
        if (target_mode == SHC_EA_PREDEC) {
            add_superscalar_src_reg(from_reg);
            add_superscalar_src_reg(target_reg);
            add_superscalar_dst_reg(target_reg);
            SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_ES);
        } else {
            add_superscalar_src_reg(from_reg);
            add_superscalar_dst_reg(target_reg);
            if (from_reg != SHC_REG_FPUL) {
                SET_ENTRY_INFO(3, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E);
            } else {
                SET_ENTRY_INFO(3, SHCASM_SS_GROUP_LS, SHCASM_SS_PIPE_E);
            }
        }
    } else if (opcode == SHC_OP_TRAPA) {
        add_superscalar_src_reg(SHC_REG_PC);
        add_superscalar_src_reg(SHC_REG_SR);
        add_superscalar_dst_reg(SHCASM_REG_SPC);
        add_superscalar_dst_reg(SHCASM_REG_SSR);
        add_superscalar_dst_reg(SHCASM_REG_TRA);
        SET_ENTRY_INFO(7, SHCASM_SS_GROUP_CO, SHCASM_SS_PIPE_E5);
    }
    return; // R26's and R28's originals have the jump that this makes.
}

// A bank's register less its first one gives its first FR. XMTRX and the XDs
// count as the FRs of the other bank.
#define DR_TO_FR (SHC_REG_DR0 - SHC_REG_FR0)
#define FV_TO_FR (SHC_REG_FV0 - SHC_REG_FR0)
#define XD_TO_FR (SHC_REG_XD0 - SHC_REG_FR0)
#define FV_REGISTERS 4
#define XMTRX_REGISTERS 16

// Append reg to the entry's list regs, whose length is total.
#define ADD_PAIR(regs, total, offset)                                          \
    fr = (char)(reg - (offset));                                               \
    g_ss_entries[g_ss_cur_index].regs[count] = fr;                             \
    fr++;                                                                      \
    g_ss_entries[g_ss_cur_index].regs[count + 1] = fr;                         \
    g_ss_entries[g_ss_cur_index].total =                                       \
        (char)(g_ss_entries[g_ss_cur_index].total + 2)
#define ADD_FRS(regs, total, n)                                                \
    for (i = 0; i < (n); i++) {                                                \
        g_ss_entries[g_ss_cur_index].regs[count + i] = fr;                     \
        g_ss_entries[g_ss_cur_index].total++;                                  \
        fr++;                                                                  \
    }
#define ADD_REGISTER(regs, total)                                              \
    count = g_ss_entries[g_ss_cur_index].total;                                \
    if (IS_FR(reg)) {                                                          \
        g_ss_entries[g_ss_cur_index].regs[count] = (char)reg;                  \
        g_ss_entries[g_ss_cur_index].total++;                                  \
    } else if (IS_IN_BANK(reg, SHC_REG_DR0, SHC_REG_DR14)) {                   \
        ADD_PAIR(regs, total, DR_TO_FR);                                       \
    } else if (IS_IN_BANK(reg, SHC_REG_XD0, SHCASM_REG_XD14)) {                \
        ADD_PAIR(regs, total, XD_TO_FR);                                       \
    } else if (IS_IN_BANK(reg, SHC_REG_FV0, SHC_REG_FV12)) {                   \
        fr = (char)(reg - FV_TO_FR);                                           \
        ADD_FRS(regs, total, FV_REGISTERS);                                    \
    } else if (reg == SHC_REG_XMTRX) {                                         \
        fr = SHC_REG_FR0;                                                      \
        ADD_FRS(regs, total, XMTRX_REGISTERS);                                 \
    } else {                                                                   \
        g_ss_entries[g_ss_cur_index].regs[count] = (char)reg;                  \
        g_ss_entries[g_ss_cur_index].total++;                                  \
    }

void SHC_CDECL add_superscalar_src_reg(char reg)
{
    signed char i;
    signed char fr;
    signed char count;

    ADD_REGISTER(src_regs, src_count);
    return; // R26's and R28's originals have the jump that this makes.
}

void SHC_CDECL add_superscalar_dst_reg(char reg)
{
    signed char i;
    signed char fr;
    signed char count;

    ADD_REGISTER(dst_regs, dst_count);
    return; // R26's and R28's originals have the jump that this makes.
}

void SHC_CDECL set_superscalar_entry_info(char latency, char exec_group,
                                          int pipe_kind, const char *expr_def,
                                          const char *mem_expr)
{
    g_ss_entries[g_ss_cur_index].latency = (char)latency;
    g_ss_entries[g_ss_cur_index].exec_group = (char)exec_group;
    SHCASM_MEMCPY(g_ss_entries[g_ss_cur_index].expr_def, expr_def,
                  SHCASM_SS_TEXT_BYTES);
    SHCASM_MEMCPY((char *)&g_ss_entries[g_ss_cur_index] +
                      SHC_OFFSETOF(shcasm_ss_entry, mem_expr),
                  mem_expr, SHCASM_SS_TEXT_BYTES);
    g_ss_pipe_kinds[g_ss_cur_index] = pipe_kind;
}

#define NEWEST_ENTRY g_ss_entries[g_pipeline_window_last_index]

// Turn @(0,Rn) into @Rn, and keep the mode's other bits.
#define DROP_ZERO_DISP(ea)                                                     \
    if ((ea) != 0 && SHCASM_EA_MODE(ea) == SHC_EA_DISP && (ea)->offset == 0 && \
        (ea)->labels == 0) {                                                   \
        (ea)->mode_flags =                                                     \
            (char)(((ea)->mode_flags & 0xf0) | SHC_EA_INDIRECT);               \
    }

// Set bank to the first register of the bank that holds ea's, or 0.
#define SET_BANK(bank, ea)                                                     \
    if (IS_IN_BANK(SHCASM_EA_REG(ea), SHC_REG_FR0, SHC_REG_FR15)) {            \
        bank = SHC_REG_FR0;                                                    \
    } else if (IS_IN_BANK(SHCASM_EA_REG(ea), SHC_REG_DR0, SHC_REG_DR14)) {     \
        bank = SHC_REG_DR0;                                                    \
    } else if (IS_IN_BANK(SHCASM_EA_REG(ea), SHC_REG_FV0, SHC_REG_FV12)) {     \
        bank = SHC_REG_FV0;                                                    \
    } else if (IS_IN_BANK(SHCASM_EA_REG(ea), SHC_REG_XF0, SHCASM_REG_XF15)) {  \
        bank = SHC_REG_XF0;                                                    \
    } else if (IS_IN_BANK(SHCASM_EA_REG(ea), SHC_REG_XD0, SHCASM_REG_XD14)) {  \
        bank = SHC_REG_XD0;                                                    \
    } else {                                                                   \
        bank = 0;                                                              \
    }

void SHC_CDECL init_superscalar_operand_info(shcasm_inst_record *rec,
                                             char bank_mode)
{
    short opcode;

    opcode = (short)(rec->opcode & 0xff);
    switch (opcode) {
    case SHCASM_OP_DIV0U:
    case SHC_OP_NOP:
    case SHC_OP_CLRT:
    case SHC_OP_RTE:
    case SHC_OP_SETT:
    case SHC_OP_BF:
    case SHC_OP_BT:
    case SHC_OP_BRA:
    case SHC_OP_BSR:
    case SHC_OP_RTS:
    case SHC_OP_BT_S:
    case SHC_OP_BF_S:
    case SHC_OP_CLRMAC:
    case SHC_OP_TRAPA:
    case SHC_OP_SLEEP:
    case SHC_OP_FRCHG:
        if (bank_mode == 0) {
            NEWEST_ENTRY.op1_reg = 0;
            NEWEST_ENTRY.op1_mode = SHC_EA_NONE;
            NEWEST_ENTRY.op2_reg = 0;
            NEWEST_ENTRY.op2_mode = SHC_EA_NONE;
        } else {
            g_ss_op1_bank = 0;
            g_ss_op2_bank = 0;
        }
        break;
    case SHC_OP_MOVT:
    case SHC_OP_SHAL:
    case SHC_OP_SHLL:
    case SHC_OP_SHLL2:
    case SHC_OP_SHLL8:
    case SHC_OP_SHLL16:
    case SHC_OP_ROTL:
    case SHC_OP_ROTCL:
    case SHC_OP_CMP_PZ:
    case SHC_OP_CMP_PL:
    case SHC_OP_SHAR:
    case SHC_OP_SHLR:
    case SHC_OP_SHLR2:
    case SHC_OP_SHLR8:
    case SHC_OP_SHLR16:
    case SHC_OP_ROTR:
    case SHC_OP_ROTCR:
    case SHC_OP_TAS:
    case SHC_OP_DT:
    case SHC_OP_JMP:
    case SHC_OP_JSR:
    case SHC_OP_BSRF:
    case SHC_OP_BRAF:
    case SHC_OP_PREF:
    case SHC_OP_FLDI0:
    case SHC_OP_FLDI1:
    case SHC_OP_FNEG:
    case SHC_OP_FABS:
    case SHC_OP_FSQRT:
    case SHC_OP_FSRRA:
        if (bank_mode == 0) {
            DROP_ZERO_DISP(rec->u1.op1);
            NEWEST_ENTRY.op1_reg = rec->u1.op1->reg;
            NEWEST_ENTRY.op1_mode = (char)SHCASM_EA_MODE(rec->u1.op1);
            NEWEST_ENTRY.op2_reg = 0;
            NEWEST_ENTRY.op2_mode = SHC_EA_NONE;
        } else {
            SET_BANK(g_ss_op1_bank, rec->u1.op1);
            g_ss_op2_bank = 0;
        }
        break;
    default:
        if (bank_mode == 0) {
            DROP_ZERO_DISP(rec->u1.op1);
            DROP_ZERO_DISP(rec->u2.op2);
            NEWEST_ENTRY.op1_reg = rec->u1.op1->reg;
            NEWEST_ENTRY.op2_reg = rec->u2.op2->reg;
            NEWEST_ENTRY.op1_mode = (char)SHCASM_EA_MODE(rec->u1.op1);
            NEWEST_ENTRY.op2_mode = (char)SHCASM_EA_MODE(rec->u2.op2);
        } else {
            SET_BANK(g_ss_op1_bank, rec->u1.op1);
            SET_BANK(g_ss_op2_bank, rec->u2.op2);
        }
        break;
    }
}

#else
typedef int shcasm_superscalar_analyze_unused;
#endif
