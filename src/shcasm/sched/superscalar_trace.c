// The SH-4 scheduler's trace, under SHCASM_TRACE_SCHEDULER.
#include "shcasm_crt.h"
#include "shcasm_literals.h"
#include "shcasm_sched.h"
#include "shcasm_superscalar.h"

#if SHC_RELEASE >= 5026

// A column of registers lists three, and then ".." for any others. One of
// entries lists four, and then ".." even where they are all, unless the fourth
// is the window's last slot.
#define MOST_REGISTERS 3
#define MOST_EDGES 4
#define MORE_WIDTH 2

// What each column is padded to, and the spaces before the second line of an
// entry, which starts under Write.
#define REGISTERS_WIDTH 22
#define EDGES_WIDTH 15
#define GROUP_WIDTH 7
#define WRITE_INDENT 34
#define OPERANDS_WIDTH 18
#define MOST_OPERAND_CHARS 32

// Before R31, each place that prints one of these texts has a copy of its
// own, which n picks.
#if SHC_RELEASE >= 5031
#define SPACE_TEXT(n) g_str_pool_sp
#define MORE_TEXT(n) g_str_ss_dots0
#define REGISTER_FORMAT(n) g_str_ss_reg0
#define ENTRY_FORMAT(n) g_str_ss_num1
#else
#define SPACE_TEXT(n) g_str_ss_sp##n
#define MORE_TEXT(n) g_str_ss_dots##n
#define REGISTER_FORMAT(n) g_str_ss_reg##n
#define ENTRY_FORMAT(n) g_str_ss_num##n
#endif

#define PUT_TEXT() stock_fputs(g_ss_fmt_buf, g_ss_trace_fp)

#define PUT_SPACES(left, n)                                                    \
    while (left != 0) {                                                        \
        stock_sprintf(g_ss_fmt_buf, SPACE_TEXT(n));                            \
        PUT_TEXT();                                                            \
        left--;                                                                \
    }

#define MEASURE_TEXT()                                                         \
    for (chars = 0; chars < SHCASM_SS_FMT_BYTES; chars++) {                    \
        if (!SHCASM_SS_HAS_CHAR(g_ss_fmt_buf[chars])) {                        \
            break;                                                             \
        }                                                                      \
    }

#define PUT_MORE(n)                                                            \
    stock_sprintf(g_ss_fmt_buf, MORE_TEXT(n));                                 \
    PUT_TEXT();                                                                \
    col_so_far = (char)(col_so_far + MORE_WIDTH)

// VC4.1 folds the two tests into one. Without the second, or without the flat
// test in PUT_NAME, two registers trade places in R32 to R03, 13 to 63 bytes
// at every order of the locals we tried.
#if SHC_VC4 && SHC_RELEASE >= 5031
#define IS_FULL(listed, most) ((listed) == (most) && (listed) == (most))
#else
#define IS_FULL(listed, most) ((listed) == (most))
#endif

#define PUT_REGISTERS(regs, count, n, more, spaces)                            \
    for (k = 0, col_so_far = 0; k < g_ss_entries[i].count; k++) {              \
        if (IS_FULL(k, MOST_REGISTERS)) {                                      \
            PUT_MORE(more);                                                    \
            break;                                                             \
        }                                                                      \
        printed_reg = g_ss_entries[i].regs[k];                                 \
        stock_sprintf(g_ss_fmt_buf, REGISTER_FORMAT(n),                        \
                      g_ss_reg_names[printed_reg]);                            \
        PUT_TEXT();                                                            \
        MEASURE_TEXT();                                                        \
        col_so_far = (char)(col_so_far + chars);                               \
    }                                                                          \
    col_so_far = (char)(REGISTERS_WIDTH - col_so_far);                         \
    PUT_SPACES(col_so_far, spaces)

#define PUT_EDGES(mask, n, more, spaces)                                       \
    for (k = 0, col_so_far = 0, items_printed = 0;                             \
         k < SHCASM_SS_WINDOW_ENTRIES; k++) {                                  \
        if (IS_FULL(items_printed, MOST_EDGES)) {                              \
            PUT_MORE(more);                                                    \
            break;                                                             \
        }                                                                      \
        if (g_ss_entries[i].mask & g_ss_bit_mask[k]) {                         \
            stock_sprintf(g_ss_fmt_buf, ENTRY_FORMAT(n), k);                   \
            PUT_TEXT();                                                        \
            MEASURE_TEXT();                                                    \
            col_so_far = (char)(col_so_far + chars);                           \
            items_printed++;                                                   \
        }                                                                      \
    }                                                                          \
    col_so_far = (char)(EDGES_WIDTH - col_so_far);                             \
    PUT_SPACES(col_so_far, spaces)

// From R31 a MOV that loads or stores prints its size. VC6 has R04's calls for
// any other MOV apart from those for the other opcodes, so its arm says them
// twice. From the flat test it shares them, 24 bytes shorter.
#define IS_SIZED(entry)                                                        \
    ((g_ss_entries[entry].op1_mode != SHC_EA_REG ||                            \
      g_ss_entries[entry].op2_mode != SHC_EA_REG) &&                           \
     g_ss_entries[entry].op1_mode != SHC_EA_IMMEDIATE)
#define HAS_NO_SIZE(entry)                                                     \
    ((g_ss_entries[entry].op1_mode == SHC_EA_REG &&                            \
      g_ss_entries[entry].op2_mode == SHC_EA_REG) ||                           \
     g_ss_entries[entry].op1_mode == SHC_EA_IMMEDIATE)
#if SHC_VC6
#define PUT_NAME(entry, sized, unsized)                                        \
    if (opcode == SHC_OP_MOV) {                                                \
        if (HAS_NO_SIZE(entry)) {                                              \
            unsized;                                                           \
        } else {                                                               \
            sized;                                                             \
        }                                                                      \
    } else {                                                                   \
        unsized;                                                               \
    }
#else
#define PUT_NAME(entry, sized, unsized)                                        \
    if (opcode == SHC_OP_MOV && IS_SIZED(entry)) {                             \
        sized;                                                                 \
    } else {                                                                   \
        unsized;                                                               \
    }
#endif
#define FORMAT_SIZED_MOV()                                                     \
    if ((row_rec->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {                   \
        stock_sprintf(g_ss_fmt_buf, g_str_ss_mov_l);                           \
    } else if ((row_rec->flags & SHC_SIZE_MASK) == SHC_SIZE_WORD) {            \
        stock_sprintf(g_ss_fmt_buf, g_str_ss_mov_w);                           \
    } else {                                                                   \
        stock_sprintf(g_ss_fmt_buf, g_str_ss_mov_b);                           \
    }

#define PUT_SIZED_ROW()                                                        \
    stock_sprintf(g_ss_fmt_buf, g_str_ss_mov_row, i);                          \
    PUT_TEXT();                                                                \
    FORMAT_SIZED_MOV();                                                        \
    PUT_TEXT()
#define PUT_UNSIZED_ROW()                                                      \
    stock_sprintf(g_ss_fmt_buf, g_str_ss_row, i, g_ss_opcode_names[opcode]);   \
    PUT_TEXT()

void SHC_CDECL dump_superscalar_schedule_table(char mode)
{
    // i is the row. In the timed views, inst_no is the entry it prints.
    signed char items_printed;
    signed char inst_no;
    shcasm_inst_record *row_rec;
    signed char i;
    signed char k;
    signed char indent;
    short chars;
    signed char col_so_far;
    signed char pipeline_index;
    unsigned char opcode;
    signed char printed_reg;
#if SHC_RELEASE >= 5031
    signed char entry;
#endif

    if (mode == SHCASM_SS_DUMP_DEPENDENCIES) {
        stock_fputs(g_str_ss_hdr0, g_ss_trace_fp);
        stock_fputs(g_str_ss_hdr1, g_ss_trace_fp);
        stock_fputs(g_str_ss_hdr2, g_ss_trace_fp);
        stock_fputs(g_str_ss_hdr3, g_ss_trace_fp);
        stock_fputs(g_str_ss_hdr4, g_ss_trace_fp);
        stock_fputs(g_str_ss_sep1, g_ss_trace_fp);
        stock_fputs(g_str_ss_sep2, g_ss_trace_fp);
        for (i = 0; i <= g_pipeline_window_last_index; i++) {
            row_rec = &g_ss_entries[i].rec;
            opcode = (unsigned char)row_rec->opcode;
#if SHC_RELEASE >= 5031
            PUT_NAME(i, PUT_SIZED_ROW(), PUT_UNSIZED_ROW());
#else
            // R26 and R28 store this and never read it.
            printed_reg = g_ss_entries[i].op1_reg;
            PUT_UNSIZED_ROW();
#endif
            print_superscalar_entry_operands(i);
            PUT_REGISTERS(src_regs, src_count, 0, 0, 0);
            PUT_EDGES(true_succ_mask, 1, 1, 1);
            PUT_EDGES(anti_succ_mask, 2, 2, 2);
            PUT_EDGES(out_succ_mask, 3, 3, 3);
            k = g_ss_entries[i].exec_group;
            stock_sprintf(g_ss_fmt_buf, g_str_ss_grp, g_ss_group_names[k]);
            PUT_TEXT();
            MEASURE_TEXT();
            col_so_far = (char)(GROUP_WIDTH - chars);
            PUT_SPACES(col_so_far, 4);
            k = g_ss_entries[i].latency;
            stock_sprintf(g_ss_fmt_buf, g_str_ss_lat, k);
            PUT_TEXT();
            col_so_far = WRITE_INDENT;
            PUT_SPACES(col_so_far, 5);
            PUT_REGISTERS(dst_regs, dst_count, 1, 4, 6);
            PUT_EDGES(true_pred_mask, 5, 5, 7);
            PUT_EDGES(anti_pred_mask, 6, 6, 8);
            PUT_EDGES(out_pred_mask, 7, 7, 9);
            stock_sprintf(g_ss_fmt_buf, g_str_ss_path, g_ss_entries[i].height);
            PUT_TEXT();
#if SHC_RELEASE >= 5031
            if (g_ss_entries[i].alias_unknown == 1) {
                stock_sprintf(g_ss_fmt_buf, g_str_ss_on);
            } else {
                stock_sprintf(g_ss_fmt_buf, g_str_ss_off);
            }
            PUT_TEXT();
#endif
        }
        stock_sprintf(g_ss_fmt_buf, g_str_ss_nl2);
        PUT_TEXT();
        stock_fputs(g_str_ss_sep1, g_ss_trace_fp);
        stock_fputs(g_str_ss_sep2, g_ss_trace_fp);
    } else if (mode == SHCASM_SS_DUMP_UNSCHEDULED ||
               mode == SHCASM_SS_DUMP_SCHEDULED) {
        if (mode == SHCASM_SS_DUMP_UNSCHEDULED) {
            stock_fputs(g_str_ss_orig, g_ss_trace_fp);
        } else {
            stock_fputs(g_str_ss_sched, g_ss_trace_fp);
        }
        stock_fputs(g_str_ss_ev1, g_ss_trace_fp);
        stock_fputs(g_str_ss_ev2, g_ss_trace_fp);
        stock_fputs(g_str_ss_ev3, g_ss_trace_fp);
        stock_fputs(g_str_ss_ev4, g_ss_trace_fp);
        stock_fputs(g_str_ss_ev5, g_ss_trace_fp);
        stock_fputs(g_str_ss_ev6, g_ss_trace_fp);
        for (i = 0; i <= g_pipeline_window_last_index; i++) {
            if (mode == SHCASM_SS_DUMP_UNSCHEDULED) {
                inst_no = i;
            } else {
                sort_array(g_ss_orders, g_pipeline_window_last_index + 1,
                           sizeof(shcasm_ss_order),
                           compare_order_entries_by_index);
                k = 0;
                for (;;) {
#if SHC_VC6
                    // VC6 folds the two tests into one, but only with both does
                    // it leave the test at the top of the loop.
                    if (g_ss_entries[k].issue_order == i &&
                        g_ss_entries[k].issue_order == i) {
#else
                    if (g_ss_entries[k].issue_order == i) {
#endif
                        inst_no = k;
                        break;
                    }
                    k++;
                }
            }
            row_rec = &g_ss_entries[inst_no].rec;
            opcode = (unsigned char)row_rec->opcode;
#if SHC_RELEASE >= 5031
            stock_sprintf(g_ss_fmt_buf, g_str_ss_evrow, i,
                          g_ss_orders[inst_no].cycle, i);
            PUT_TEXT();
            PUT_NAME(inst_no, FORMAT_SIZED_MOV(),
                     stock_sprintf(g_ss_fmt_buf, g_str_ss_evname,
                                   g_ss_opcode_names[opcode]));
#else
            stock_sprintf(g_ss_fmt_buf, g_str_ss_evrow, i,
                          g_ss_orders[inst_no].cycle, i,
                          g_ss_opcode_names[opcode]);
#endif
            PUT_TEXT();
            print_superscalar_entry_operands(inst_no);
            indent = (char)g_ss_orders[inst_no].cycle;
            PUT_SPACES(indent, 10);
            pipeline_index = (char)g_ss_pipe_kinds[inst_no];
            stock_sprintf(g_ss_fmt_buf, g_str_ss_pipe,
                          g_ss_pipe_names[pipeline_index]);
            PUT_TEXT();
        }
#if SHC_RELEASE >= 5031
    } else if (mode == SHCASM_SS_DUMP_MEMORY) {
        stock_fputs(g_str_ss_dep_title, g_ss_trace_fp);
        stock_fputs(g_str_ss_dep_headings, g_ss_trace_fp);
        stock_fputs(g_str_ss_dep_separator, g_ss_trace_fp);
        for (entry = 0; entry <= g_pipeline_window_last_index; entry++) {
            if (g_ss_entries[entry].exec_group >= SHCASM_SS_GROUP_LOAD &&
                g_ss_entries[entry].exec_group <= SHCASM_SS_GROUP_LAST_STORE &&
                g_ss_entries[entry].alias_done == 1 &&
                SHCASM_SS_HAS_CHAR(g_ss_entries[entry].mem_expr[0])) {
                stock_sprintf(
                    g_ss_fmt_buf, g_str_ss_dep_row, entry,
                    g_ss_group_names[(int)g_ss_entries[entry].exec_group],
                    g_ss_entries[entry].displacement,
                    g_ss_entries[entry].resolved_mem_expr);
                PUT_TEXT();
            }
        }
        stock_sprintf(g_ss_fmt_buf, g_str_pipe_nl);
        PUT_TEXT();
#endif
    }
}

// From R31 a constant prints as its value, where earlier releases print
// "disp", "IMM" or nothing. A missing operand ends the list, where they print
// R0. From R04 a register prints through the same text as an unknown mode.
#define FORMAT_NAME(format)                                                    \
    stock_sprintf(g_ss_fmt_buf, format, g_ss_reg_names[register_index])
#if SHC_RELEASE >= 5104
#define OP1_REG_FORMAT g_str_ss_op1_9
#define OP2_REG_FORMAT g_str_ss_op2_9
#else
#define OP1_REG_FORMAT g_str_ss_op1_0
#define OP2_REG_FORMAT g_str_ss_op2_0
#endif
#if SHC_RELEASE >= 5031
#define FORMAT_DISP(format, value, old_format)                                 \
    stock_sprintf(g_ss_fmt_buf, format, value, g_ss_reg_names[register_index])
#define FORMAT_CONSTANT(format, value, old_format)                             \
    stock_sprintf(g_ss_fmt_buf, format, value)
#define FORMAT_GBR_INDEXED(format, old_format)                                 \
    stock_sprintf(g_ss_fmt_buf, format)
#define SKIP_MISSING(mode)                                                     \
    if (mode == SHC_EA_NONE) {                                                 \
        goto pad_operands;                                                     \
    }
#else
#define FORMAT_DISP(format, value, old_format) FORMAT_NAME(old_format)
#define FORMAT_CONSTANT(format, value, old_format)                             \
    stock_sprintf(g_ss_fmt_buf, old_format)
#define FORMAT_GBR_INDEXED(format, old_format) FORMAT_NAME(old_format)
#define SKIP_MISSING(mode)
#endif

#define PUT_OPERAND(length)                                                    \
    if (SHCASM_SS_HAS_CHAR(g_ss_fmt_buf[0])) {                                 \
        PUT_TEXT();                                                            \
    }                                                                          \
    for (length = 0; length < MOST_OPERAND_CHARS; length++) {                  \
        if (!SHCASM_SS_HAS_CHAR(g_ss_fmt_buf[length])) {                       \
            break;                                                             \
        }                                                                      \
    }

void SHC_CDECL print_superscalar_entry_operands(signed char entry)
{
    shcasm_inst_record *record;
    signed char register_index;
    signed char len1;
    signed char len2;
    signed char pad_columns;

#if SHC_RELEASE >= 5031
    len1 = 0;
    len2 = 0;
#endif
    record = &g_ss_entries[entry].rec;
#if SHC_RELEASE < 5031
    (void)record; // R26 and R28 set it and never read it.
#endif
    register_index = g_ss_entries[entry].op1_reg;
    switch (g_ss_entries[entry].op1_mode) {
    case SHC_EA_REG:
        FORMAT_NAME(OP1_REG_FORMAT);
        break;
    case SHC_EA_INDIRECT:
        FORMAT_NAME(g_str_ss_op1_1);
        break;
    case SHC_EA_PREDEC:
        FORMAT_NAME(g_str_ss_op1_2);
        break;
    case SHC_EA_POSTINC:
        FORMAT_NAME(g_str_ss_op1_3);
        break;
    case SHC_EA_DISP:
        FORMAT_DISP(g_str_ss_disp_op1_4, record->u1.op1->offset,
                    g_str_ss_op1_4);
        break;
    case SHC_EA_INDEXED:
        FORMAT_NAME(g_str_ss_op1_5);
        break;
    case SHC_EA_GBR_REL:
        FORMAT_CONSTANT(g_str_ss_disp_op1_6, record->u1.op1->offset,
                        g_str_ss_op1_6);
        break;
    case SHC_EA_GBR_INDEXED:
        FORMAT_GBR_INDEXED(g_str_ss_disp_op1_7, g_str_ss_op1_7);
        break;
    case SHC_EA_IMMEDIATE:
        FORMAT_CONSTANT(g_str_ss_imm_op1, record->u1.op1->offset,
                        g_str_ss_op1_8);
        break;
    default:
        SKIP_MISSING(g_ss_entries[entry].op1_mode);
        FORMAT_NAME(g_str_ss_op1_9);
        break;
    }
    PUT_OPERAND(len1);
    register_index = g_ss_entries[entry].op2_reg;
    if (register_index != -1) {
        switch (g_ss_entries[entry].op2_mode) {
        case SHC_EA_REG:
            FORMAT_NAME(OP2_REG_FORMAT);
            break;
        case SHC_EA_INDIRECT:
            FORMAT_NAME(g_str_ss_op2_1);
            break;
        case SHC_EA_PREDEC:
            FORMAT_NAME(g_str_ss_op2_2);
            break;
        case SHC_EA_POSTINC:
            FORMAT_NAME(g_str_ss_op2_3);
            break;
        case SHC_EA_DISP:
            FORMAT_DISP(g_str_ss_disp_op2_4, record->u2.op2->offset,
                        g_str_ss_op2_4);
            break;
        case SHC_EA_INDEXED:
            FORMAT_NAME(g_str_ss_op2_5);
            break;
        case SHC_EA_GBR_REL:
            FORMAT_CONSTANT(g_str_ss_disp_op2_6, record->u2.op2->offset,
                            g_str_ss_op2_6);
            break;
        case SHC_EA_GBR_INDEXED:
            FORMAT_GBR_INDEXED(g_str_ss_disp_op2_7, g_str_ss_op2_7);
            break;
        case SHC_EA_IMMEDIATE:
            stock_sprintf(g_ss_fmt_buf, g_str_ss_op2_8);
            break;
        default:
            SKIP_MISSING(g_ss_entries[entry].op2_mode);
            FORMAT_NAME(g_str_ss_op2_9);
            break;
        }
        PUT_OPERAND(len2);
    } else {
        len2 = 0;
    }
#if SHC_RELEASE >= 5031
pad_operands:
#endif
    // Where the operands are too long, pad_columns starts below 0 and wraps
    // around to it.
    pad_columns = (char)(OPERANDS_WIDTH - (len2 + len1));
    while (pad_columns != 0) {
        stock_sprintf(g_ss_fmt_buf, g_str_ss_sp11);
        PUT_TEXT();
        pad_columns--;
    }
}

#else
typedef int shcasm_superscalar_trace_unused;
#endif
