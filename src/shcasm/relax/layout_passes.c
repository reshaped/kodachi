// Walk the layout stream's labels and records in two passes, and settle each
// label's address and each section's size.

#include "shcasm_crt.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

#define READ_OFB_BYTES(buf, bytes) SHCASM_READ_BYTES(g_ofb_input, buf, bytes)

// The symbols that take an address from layout have these kinds. A masked kind
// can't be below 0, but every original tests it. Without that test both callers
// differ in every release.
#define IS_LAYOUT_LABEL(symbol)                                                \
    (((symbol)->kind & SHC_AS_TAG_MASK) >= 0 &&                                \
     ((symbol)->kind & SHC_AS_TAG_MASK) <= SHC_AS_NAMED_LABEL)

// Keep what pass one has saved in the section it leaves, and take up what it
// has saved in its label's.
#define CHANGE_PASS1_SECTION()                                                 \
    (SHCASM_SECTION_OBJ(g_layout_section_pass1)->shrink_pass1 =                \
         g_layout_shrink_pass1,                                                \
     g_layout_section_pass1 =                                                  \
         find_section_by_id(g_request, g_layout_symbol_pass1->section.id),     \
     g_layout_shrink_pass1 =                                                   \
         SHCASM_SECTION_OBJ(g_layout_section_pass1)->shrink_pass1)

// Record pass one's new label, which an FLABEL makes its function too.
#define REACH_PASS1_LABEL()                                                    \
    do {                                                                       \
        g_layout_symbol_labno_pass1 = g_layout_symbol_pass1->sym_id.id;        \
        if (g_layout_symbol_pass1->kind == SHC_AS_FUNCTION_LABEL) {            \
            g_function_label_pass1 = g_layout_symbol_labno_pass1;              \
        }                                                                      \
    } while (0)

void SHC_CDECL run_layout_passes(void)
{
    shc_cmn_section *section;
    unsigned char tag;

    for (section = g_request->section_list; section != 0;
         section = section->next) {
        section->aux =
            (shcasm_section_obj *)pool_alloc(sizeof(shcasm_section_obj));
    }
    init_layout_passes();
    if (g_ofb_eof == 0) {
        while (IS_LAYOUT_LABEL(g_layout_symbol_pass0)) {
            g_layout_symbol_pass0->u24.record_list = 0;
            if ((g_layout_symbol_pass0->kind & SHC_AS_TAG_MASK) != 0) {
                if (g_layout_symbol_pass0->section.id !=
                    g_layout_section_pass0->kind) {
                    SHCASM_SECTION_OBJ(g_layout_section_pass0)->shrink_pass0 =
                        g_layout_shrink_pass0;
                    g_layout_section_pass0 = find_section_by_id(
                        g_request, g_layout_symbol_pass0->section.id);
                    g_layout_shrink_pass0 =
                        SHCASM_SECTION_OBJ(g_layout_section_pass0)
                            ->shrink_pass0;
                }
                g_layout_symbol_pass0->addr.value -= g_layout_shrink_pass0;
                if (g_ofb_eof == 0 &&
                    g_ofb_current_label == g_layout_symbol_pass0->sym_id.id) {
                    g_layout_record_tail = 0;
                    while (g_ofb_eof == 0 &&
                           (tag = process_ofb_layout_record_pass0()) !=
                               SHC_OP_LABEL &&
                           tag != SHC_OP_CLABEL && tag != SHC_OP_DLABEL &&
                           tag != SHC_OP_FLABEL) {
                    }
                }
            }
            g_layout_symbol_pass0++;
        }
        while (g_leading_inline_asm_head != 0) {
            advance_layout_pass1();
        }
        for (g_layout_symbol_pass0--;
             g_layout_symbol_pass1 <= g_layout_symbol_pass0;
             advance_layout_pass1()) {
        }
    }
    while (g_leading_inline_asm_head != 0) {
        advance_layout_pass1();
    }
    SHCASM_SECTION_OBJ(g_layout_section_pass0)->shrink_pass0 =
        g_layout_shrink_pass0;
    SHCASM_SECTION_OBJ(g_layout_section_pass1)->shrink_pass1 =
        g_layout_shrink_pass1;
    finish_layout_passes();
}

void SHC_CDECL init_layout_passes(void)
{
    shcasm_relax_record *last;
    char stream_byte;
    char *path;
    shcasm_relax_record *inline_asm;
    int read_count;

    g_ofb_eof = 0;
    g_layout_symbol_pass0 = g_symbol_base;
    while (!IS_LAYOUT_LABEL(g_layout_symbol_pass0)) {
        g_layout_symbol_pass0++;
    }
    g_layout_symbol_pass1 = g_layout_symbol_pass0;
    g_layout_section_pass0 = find_section_by_id(g_request, SHC_SECTION_DEFAULT);
    g_layout_shrink_pass0 =
        SHCASM_SECTION_OBJ(g_layout_section_pass0)->shrink_pass0;
    g_layout_section_pass1 = find_section_by_id(g_request, SHC_SECTION_DEFAULT);
    g_layout_shrink_pass1 =
        SHCASM_SECTION_OBJ(g_layout_section_pass1)->shrink_pass1;
    REACH_PASS1_LABEL();
    g_layout_record_pass1 = 0;
    if (g_request->optimize == 0) {
        path = g_request->ofa_path;
    } else {
        path = g_request->ofb_path;
    }
    SHCASM_OPEN_STREAM(g_ofb_input, stock_fopen(path, g_str_mode_rb_ofb));
    // After an inline block, control returns here for the next item.
    // A for loop in place of the goto adds 10 bytes in R26 and R28.
next_item:
    read_count = read_file_bytes(g_ofb_input, &stream_byte, 1);
    if (read_count == -1) {
        report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    } else if (read_count == 0) {
        g_ofb_eof = 1;
    } else if (stream_byte == SHC_OP_ASM) {
        inline_asm = alloc_layout_record();
        inline_asm->opcode = stream_byte;
        READ_OFB_BYTES(&inline_asm->pc, 4);
        READ_OFB_BYTES(&inline_asm->value, 4);
        relax_inline_asm_record(inline_asm, 0);
        if (g_leading_inline_asm_head == 0) {
            g_leading_inline_asm_head = inline_asm;
        } else {
            for (last = g_leading_inline_asm_head; last->next != 0;
                 last = last->next) {
            }
            last->next = inline_asm;
        }
        goto next_item;
    }
    if (g_ofb_eof == 0) {
        READ_OFB_BYTES(&g_ofb_current_label, 2);
        if (find_symbol_by_id(g_ofb_current_label)->kind ==
            SHC_AS_FUNCTION_LABEL) {
            g_function_label_pass0 = g_ofb_current_label;
            g_current_aux_index =
                find_symbol_by_id(g_function_label_pass0)->aux_index;
        }
    }
    allocate_spool_buffer();
    SHCASM_OPEN_STREAM(g_lit_input,
                       stock_fopen(g_request->lit_path, g_str_mode_rb_lit));
    // A .lit byte says whether the pool before its record stays. The first has
    // no such pool.
    read_count = read_file_bytes(g_lit_input, &stream_byte, 1);
    if (read_count == -1) {
        report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    }
}

void SHC_CDECL finish_layout_passes(void)
{
    int section_kind;
    shc_cmn_section *each_sec;
    int overflowed;

    g_program_size = 0;
    rewind_size_decision_stream();
    SHCASM_CLOSE_STREAM(g_ofb_input);
    SHCASM_CLOSE_STREAM(g_lit_input);
    overflowed = 0;
    // R26's and R28's unoptimized originals read the sizes through an unsigned
    // pointer. A cast of each value is 2 bytes longer there.
    for (each_sec = g_request->section_list; each_sec != 0;
         each_sec = each_sec->next) {
        ((unsigned int *)each_sec->sizes)[SHCASM_CODE] -=
            (SHCASM_SECTION_OBJ(each_sec)->shrink_pass1 +
             SHCASM_SECTION_OBJ(each_sec)->shrink_pass0);
        for (section_kind = 0; section_kind <= SHCASM_BSS; section_kind++) {
            if (0xffffffffU - g_program_size >=
                    ((unsigned int *)each_sec->sizes)[section_kind] &&
                overflowed == 0) {
                g_program_size =
                    (int)(((unsigned int *)each_sec->sizes)[section_kind] +
                          g_program_size);
            } else {
                g_program_size = 1;
                overflowed = 1;
            }
        }
    }
    if (g_request->code_mode == SHCASM_OUTPUT_OBJECT) {
        if (overflowed != 0) {
            report_message_at_source_line(0, 0, SHCASM_MSG_SECTION_OVERFLOW, 0,
                                          0);
        }
    } else if (overflowed != 0) {
        for (each_sec = g_request->section_list; each_sec != 0;
             each_sec = each_sec->next) {
            each_sec->sizes[SHCASM_CODE] = each_sec->sizes[SHCASM_CONST] =
                each_sec->sizes[SHCASM_DATA] = each_sec->sizes[SHCASM_BSS] = 1;
        }
    } else {
        g_program_size = g_program_size != 0 ? 1 : 0;
        for (each_sec = g_request->section_list; each_sec != 0;
             each_sec = each_sec->next) {
            each_sec->sizes[SHCASM_CODE] =
                each_sec->sizes[SHCASM_CODE] != 0 ? 1 : 0;
            each_sec->sizes[SHCASM_CONST] =
                each_sec->sizes[SHCASM_CONST] != 0 ? 1 : 0;
            each_sec->sizes[SHCASM_DATA] =
                each_sec->sizes[SHCASM_DATA] != 0 ? 1 : 0;
            each_sec->sizes[SHCASM_BSS] =
                each_sec->sizes[SHCASM_BSS] != 0 ? 1 : 0;
        }
    }
}

unsigned char SHC_CDECL process_ofb_layout_record_pass0(void)
{
    unsigned char layout_tag;
    shcasm_relax_record *record;
    int read_count;

    read_count = read_file_bytes(g_ofb_input, &layout_tag, 1);
    if (read_count == -1) {
        report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    } else if (read_count == 0) {
        g_ofb_eof = 1;
        return 0;
    }
    // R26's and R28's unoptimized originals mask the unsigned tag. Without the
    // masks they are 20 bytes longer.
    if ((layout_tag & 0xff) == SHC_OP_LABEL ||
        (layout_tag & 0xff) == SHC_OP_CLABEL ||
        (layout_tag & 0xff) == SHC_OP_DLABEL ||
        (layout_tag & 0xff) == SHC_OP_FLABEL) {
        READ_OFB_BYTES(&g_ofb_current_label, 2);
        if ((layout_tag & 0xff) == SHC_OP_FLABEL) {
            g_function_label_pass0 = g_ofb_current_label;
            g_current_aux_index =
                find_symbol_by_id(g_function_label_pass0)->aux_index;
        }
    } else {
        record = read_ofb_layout_record(layout_tag);
        switch (layout_tag) {
#define RELAX(handler) handler(record, 0)
#include "relax_cases.inc"
#undef RELAX
        }
    }
    return layout_tag;
}

// Read a label sum into rec: 4 bytes of count, then that many label numbers of
// 2 bytes. They go two to a node, so an odd count leaves the last sym2 0.
#define READ_LABEL_SUM(rec)                                                    \
    do {                                                                       \
        READ_OFB_BYTES(&label_count, 4);                                       \
        if (label_count != 0) {                                                \
            last_term =                                                        \
                (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));      \
            (rec)->operand.labels = last_term;                                 \
            READ_OFB_BYTES(&last_term->sym1, 2);                               \
            half_full = 1;                                                     \
            while (--label_count != 0) {                                       \
                if (half_full == 1) {                                          \
                    READ_OFB_BYTES(&last_term->sym2, 2);                       \
                    half_full = 0;                                             \
                } else {                                                       \
                    last_term->next = (shcasm_label_ref *)pool_alloc(          \
                        sizeof(shcasm_label_ref));                             \
                    last_term = last_term->next;                               \
                    READ_OFB_BYTES(&last_term->sym1, 2);                       \
                    half_full = 1;                                             \
                }                                                              \
            }                                                                  \
        }                                                                      \
    } while (0)

shcasm_relax_record *SHC_CDECL read_ofb_layout_record(char tag)
{
    shcasm_label_ref *last_term;
    int half_full;
    int label_count;
    shcasm_relax_record *layout_rec;

    layout_rec = alloc_layout_record();
    layout_rec->opcode = tag;
    switch (tag & 0xff) {
    case SHC_OP_ENTER:
        READ_OFB_BYTES(&layout_rec->size, 1);
        break;
    case SHC_OP_CASEJMP:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->switch_or_pool_size, 2);
        READ_OFB_BYTES(&layout_rec->default_label, 2);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_OFB_BYTES(&layout_rec->operand.case_count, 4);
        break;
    case SHC_OP_CTBL:
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        break;
    case SHC_OP_EXIT:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->switch_or_pool_size, 2);
        break;
    case SHC_OP_RETURN:
    case SHC_OP_JUMP:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_LABEL_SUM(layout_rec);
        READ_OFB_BYTES(&layout_rec->switch_or_pool_size, 2);
        break;
    case SHC_OP_CALL:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
    case SHC_OP_MOVA_PC:
    case SHC_OP_MOVA_FC:
        READ_OFB_BYTES(&layout_rec->size, 1);
        if ((tag & 0xff) == SHC_OP_JUMPF || (tag & 0xff) == SHC_OP_JUMPT) {
            READ_OFB_BYTES(&layout_rec->flags, 1);
        }
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_LABEL_SUM(layout_rec);
        break;
    case SHC_OP_MOV_LOC:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->flags2, 1);
        READ_OFB_BYTES(&layout_rec->flags, 1);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_OFB_BYTES(&layout_rec->operand.stack_adj, 4);
        break;
    case SHC_OP_MOVA_LC:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->flags2, 1);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_OFB_BYTES(&layout_rec->operand.stack_adj, 4);
        break;
    case SHC_OP_MOVI:
    case SHC_OP_FMOV_IMM:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->flags2, 1);
        READ_OFB_BYTES(&layout_rec->value, 4);
        READ_LABEL_SUM(layout_rec);
        break;
    case SHC_OP_ASM:
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->value, 4);
        break;
    case SHC_OP_RTE:
    case SHC_OP_BRA:
    case SHC_OP_JMP:
    case SHC_OP_RTS:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        READ_OFB_BYTES(&layout_rec->switch_or_pool_size, 2);
        READ_OFB_BYTES(&layout_rec->flags, 1);
        break;
#if SHC_RELEASE == 5010
    case SHC_OP_FADD:
    case SHC_OP_FSUB:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->pc, 4);
        break;
#else
    case SHC_OP_FPRSET:
        READ_OFB_BYTES(&layout_rec->size, 1);
        READ_OFB_BYTES(&layout_rec->flags2, 1);
        break;
#endif
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_LAYOUT_TAG, 0,
                                      0);
        break;
    }
    if (g_layout_record_tail == 0) {
        g_layout_symbol_pass0->u24.record_list = layout_rec;
    } else {
        g_layout_record_tail->next = layout_rec;
    }
    g_layout_record_tail = layout_rec;
    return layout_rec;
}

shcasm_relax_record *SHC_CDECL alloc_layout_record(void)
{
    shcasm_relax_record *record;

    while ((record = (shcasm_relax_record *)stock_calloc(
                1, sizeof(shcasm_relax_record))) == 0) {
        if (!advance_layout_pass1()) {
            report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
        }
    }
    return record;
}

#define PASS1_HAS_LABEL (g_layout_symbol_pass1 <= g_layout_symbol_pass0)
#define PASS1_LEAVES_SECTION                                                   \
    (g_layout_section_pass1->kind != g_layout_symbol_pass1->section.id)

int SHC_CDECL advance_layout_pass1(void)
{
    int processed;

    processed = 0;
    if (g_leading_inline_asm_head != 0) {
        g_leading_inline_asm_head =
            process_layout_record_pass1(g_leading_inline_asm_head);
        return 1;
    }
    if (g_layout_record_pass1 == 0) {
        if (PASS1_HAS_LABEL && g_layout_symbol_pass1->section.id != 0 &&
            PASS1_LEAVES_SECTION) {
            CHANGE_PASS1_SECTION();
        }
        while (g_layout_symbol_pass1->u24.record_list == 0 && PASS1_HAS_LABEL) {
            g_layout_symbol_pass1->addr.value -= g_layout_shrink_pass1;
            g_layout_symbol_pass1++;
            if (PASS1_HAS_LABEL && PASS1_LEAVES_SECTION) {
                CHANGE_PASS1_SECTION();
            }
            REACH_PASS1_LABEL();
        }
        if (!PASS1_HAS_LABEL) {
            // Both are 0 here already. Every original stores them again, and
            // without the stores every release differs.
            g_layout_record_pass1 = 0;
            processed = 0;
        } else {
            g_layout_symbol_pass1->addr.value -= g_layout_shrink_pass1;
            g_layout_record_pass1 = g_layout_symbol_pass1->u24.record_list;
        }
    }
    if (g_layout_record_pass1 != 0) {
        g_layout_record_pass1 =
            process_layout_record_pass1(g_layout_record_pass1);
        processed = 1;
    }
    if (g_layout_record_pass1 == 0) {
        g_layout_symbol_pass1++;
        if (PASS1_HAS_LABEL && PASS1_LEAVES_SECTION) {
            CHANGE_PASS1_SECTION();
        }
        REACH_PASS1_LABEL();
    }
    return processed;
}

shcasm_relax_record *SHC_CDECL
process_layout_record_pass1(shcasm_relax_record *rec)
{
    shcasm_label_ref *node;
    shcasm_label_ref *next_term;
    shcasm_relax_record *successor;

    switch (SHCASM_OPCODE(rec)) {
#define RELAX(handler) handler(rec, 1)
#include "relax_cases.inc"
#undef RELAX
    }
    if ((g_request->extra_assembler & SHCASM_TRACE_LAYOUT) && rec->pc != 0) {
        stock_printf(g_str_code_offset_fmt, rec->opcode, rec->pc);
    }
    successor = rec->next;
    // These four keep a number in operand, not label terms.
    if (SHCASM_OPCODE(rec) != SHC_OP_MOV_LOC &&
        SHCASM_OPCODE(rec) != SHC_OP_MOVA_LC &&
        SHCASM_OPCODE(rec) != SHC_OP_CASEJMP &&
        SHCASM_OPCODE(rec) != SHC_OP_CTBL) {
        for (node = rec->operand.labels; node != 0; node = next_term) {
            next_term = node->next;
            pool_free(node, sizeof(shcasm_label_ref));
        }
    }
    stock_free(rec);
    return successor;
}
