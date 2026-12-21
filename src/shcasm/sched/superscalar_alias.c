// The SH-4 scheduler's order of memory accesses, and the resolution of their
// addresses.
#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_sched.h"
#include "shcasm_state.h"
#include "shcasm_superscalar.h"

#if SHC_RELEASE >= 5026

#define DISJOINT 0xff

#if SHC_RELEASE >= 5031
void SHC_CDECL add_superscalar_mem_store_deps(void)
{
    shcasm_inst_record *rec;
    signed char other;
    signed char writer;
    signed char is_store;
    signed char is_access;
    const char *expr;
    signed char i;

    for (writer = (char)g_pipeline_window_last_index; writer >= 0; writer--) {
        is_store = 0;
        rec = &g_ss_entries[writer].rec;
        switch (g_pipeline_op_written_operand[(unsigned char)rec->opcode]) {
        case 1:
            if (SHCASM_IN_MEMORY(rec->u1.op1)) {
                is_store = 1;
            }
            break;
        case 2:
            if (SHCASM_IN_MEMORY(rec->u2.op2)) {
                is_store = 1;
            }
            break;
        }
        if (SHCASM_SS_IS_STORE(writer) || is_store == 1) {
            if (!g_ss_entries[writer].alias_done) {
                resolve_superscalar_mem_expr(writer);
            }
            for (other = 0; other <= g_pipeline_window_last_index; other++) {
                is_access = 0;
                rec = &g_ss_entries[other].rec;
                if ((rec->u1.op1 && SHCASM_IN_MEMORY(rec->u1.op1)) ||
                    (rec->u2.op2 && SHCASM_IN_MEMORY(rec->u2.op2))) {
                    is_access = 1;
                }
                // expr is never null, but the originals test it. Without the
                // test, R32 to R03 are 4 bytes shorter and VC6's code
                // differs.
                expr = g_ss_entries[other].mem_expr;
                if (expr && find_substring(expr, g_str_ss_dep_pc)) {
                    continue;
                }
                if ((g_ss_entries[other].exec_group < SHCASM_SS_GROUP_LOAD ||
                     g_ss_entries[other].exec_group >
                         SHCASM_SS_GROUP_LAST_STORE) &&
                    is_access == 0) {
                    continue;
                }
                if (writer == other) {
                    continue;
                }
                if (!g_ss_entries[other].alias_done) {
                    resolve_superscalar_mem_expr(other);
                }
                // The result is 0 or DISJOINT, and the originals test its low
                // byte. Without the cast, 1 byte differs from R31 on.
                if ((unsigned char)check_superscalar_mem_disjoint(writer,
                                                                  other)) {
                    continue;
                }
                if (writer > other) {
                    SHCASM_SS_ADD_EDGE(out, other, writer);
                } else {
                    SHCASM_SS_ADD_EDGE(out, writer, other);
                }
            }
        }
    }
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        dump_superscalar_schedule_table(SHCASM_SS_DUMP_MEMORY);
    }
    // The last entry's text is never freed.
    for (i = 0; i < g_pipeline_window_last_index; i++) {
        if (g_ss_entries[i].alias_done == 1 &&
            SHCASM_SS_HAS_CHAR(g_ss_entries[i].mem_expr[0])) {
            stock_free(g_ss_entries[i].resolved_mem_expr);
        }
    }
}

// Set scale to the bytes that rec's access moves.
#define SET_SCALE(scale, rec)                                                  \
    do {                                                                       \
        if (((rec)->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {                 \
            (scale) = 4;                                                       \
        } else if (((rec)->flags & SHC_SIZE_MASK) == SHC_SIZE_WORD) {          \
            (scale) = 2;                                                       \
        } else if (((rec)->flags & SHC_SIZE_MASK) == SHC_SIZE_BYTE) {          \
            (scale) = 1;                                                       \
        } else if (((rec)->flags & SHC_SIZE_MASK) == SHCASM_SIZE_QUAD) {       \
            (scale) = 8;                                                       \
        } else {                                                               \
            report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_SIZE_KIND,  \
                                          0, 0);                               \
        }                                                                      \
    } while (0)

// An expr_def splits at ':' into two texts of SHCASM_SS_MEM_BYTES. A text's
// name and value each have the same room, but only TOKEN_BYTES of them are
// cleared. The original runs a longer one on into stale bytes, and a third text
// past defs. The native build gives up there and sets alias_unknown.
#define DEF_COUNT 2
#define TOKEN_BYTES 24

void SHC_CDECL resolve_superscalar_mem_expr(signed char entry)
{
    char value[SHCASM_SS_MEM_BYTES];
    char *text;
    signed char past_equals;
    char name[SHCASM_SS_MEM_BYTES];
    signed char pos;
    signed char prior;
    signed char part;
    // VC4.1 keeps R03's i in a register only if it comes last. R32 and R01
    // need it here, or the function is 2 bytes longer.
#if !(SHC_VC4 && SHC_RELEASE == 5103)
    signed char i;
#endif
    signed char last_def;
    char defs[DEF_COUNT][SHCASM_SS_MEM_BYTES];
    signed char length;
    shcasm_inst_record *rec;
    int scale;
#if SHC_VC4 && SHC_RELEASE == 5103
    signed char i;
#endif

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    scale = 0;
#endif
    g_ss_entries[entry].alias_done = 1;
#if !defined(_MSC_VER)
    // The original runs on past a text without a NUL. After one without '=' it
    // goes on with resolved_mem_expr as it was.
    if (!memchr(g_ss_entries[entry].mem_expr, 0,
                sizeof(g_ss_entries[entry].mem_expr)) ||
        !strchr(g_ss_entries[entry].mem_expr, '=')) {
        g_ss_entries[entry].alias_unknown = 1;
        return;
    }
#endif
    if (SHCASM_SS_HAS_CHAR(g_ss_entries[entry].mem_expr[0])) {
        for (i = 0; i < SHCASM_SS_MEM_BYTES; i++) {
            if (g_ss_entries[entry].mem_expr[i] == '=') {
                text = (char *)stock_malloc(
                    strlen(&g_ss_entries[entry].mem_expr[i + 1]) + 1);
                if (text == 0) {
                    report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW,
                                                  0, 0);
#if !defined(_MSC_VER)
                    // The message exits, but a compiler can't see that.
                    g_ss_entries[entry].alias_unknown = 1;
                    return;
#endif
                }
                g_ss_entries[entry].resolved_mem_expr = text;
                strcpy(text, &g_ss_entries[entry].mem_expr[i + 1]);
                break;
            }
        }
        rec = &g_ss_entries[entry].rec;
        if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_IMMEDIATE) {
            g_ss_entries[entry].displacement = rec->u1.op1->offset;
        } else if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_DISP) {
            SET_SCALE(scale, rec);
            g_ss_entries[entry].displacement = rec->u1.op1->offset * scale;
        } else if (SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_IMMEDIATE) {
            g_ss_entries[entry].displacement = rec->u2.op2->offset;
        } else if (SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_DISP) {
            SET_SCALE(scale, rec);
            g_ss_entries[entry].displacement = rec->u2.op2->offset * scale;
        }
        for (prior = (char)(entry - 1); prior >= 0; prior--) {
            last_def = 0;
            for (i = 0; i < SHCASM_SS_MEM_BYTES; i++) {
                defs[0][i] = 0;
                defs[1][i] = 0;
            }
            if (SHCASM_SS_HAS_CHAR(g_ss_entries[prior].expr_def[0])) {
                // The original clears this again here. Without it VC4.1's code
                // is 5 bytes shorter, and VC6 gives the registers other
                // uses.
                last_def = 0;
                length = 0;
                for (part = 0; part < SHCASM_SS_TEXT_BYTES; part++) {
                    if (!SHCASM_SS_HAS_CHAR(
                            g_ss_entries[prior].expr_def[part])) {
                        break;
                    }
#if !defined(_MSC_VER)
                    if (last_def >= DEF_COUNT ||
                        length >= SHCASM_SS_MEM_BYTES - 1 ||
                        (last_def == 1 &&
                         g_ss_entries[prior].expr_def[part] == ':')) {
                        g_ss_entries[entry].alias_unknown = 1;
                        return;
                    }
#endif
                    if (g_ss_entries[prior].expr_def[part] != ':') {
                        defs[last_def][length] =
                            g_ss_entries[prior].expr_def[part];
                        length++;
                    } else {
                        length = 0;
                        last_def++;
                    }
                }
            } else if (SHCASM_SS_HAS_CHAR(g_ss_entries[prior].mem_expr[0])) {
                memcpy(defs[0], g_ss_entries[prior].mem_expr,
                       SHCASM_SS_MEM_BYTES);
            } else {
                if (g_ss_entries[prior].dst_count != 0) {
                    for (part = 0; part < g_ss_entries[prior].dst_count;
                         part++) {
                        if (find_substring(
                                g_ss_entries[entry].resolved_mem_expr,
                                g_ss_reg_names[(int)g_ss_entries[prior]
                                                   .dst_regs[part]])) {
                            g_ss_entries[entry].alias_unknown = 1;
                            return;
                        }
                    }
                }
                continue;
            }
            for (part = 0; part <= last_def; part++) {
                length = 0;
                past_equals = 0;
                memset(value, 0, TOKEN_BYTES);
                memset(name, 0, TOKEN_BYTES);
#if !defined(_MSC_VER)
                value[TOKEN_BYTES] = name[TOKEN_BYTES] = 0;
#endif
                for (pos = 0; pos < SHCASM_SS_MEM_BYTES; pos++) {
                    if (!SHCASM_SS_HAS_CHAR(defs[part][pos])) {
                        break;
                    }
#if !defined(_MSC_VER)
                    if (length >= TOKEN_BYTES) {
                        g_ss_entries[entry].alias_unknown = 1;
                        return;
                    }
#endif
                    if (defs[part][pos] != '=') {
                        if (past_equals == 0) {
                            name[length] = defs[part][pos];
                        } else {
                            value[length] = defs[part][pos];
                        }
                        length++;
                    } else {
                        past_equals = 1;
                        length = 0;
                    }
                }
                if (SHCASM_SS_HAS_CHAR(name[0]) &&
                    SHCASM_SS_HAS_CHAR(value[0])) {
                    text = replace_substring_alloc(
                        g_ss_entries[entry].resolved_mem_expr, name, value);
                    if (text != 0) {
                        g_ss_entries[entry].resolved_mem_expr = text;
                        rec = &g_ss_entries[prior].rec;
                        if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_IMMEDIATE) {
                            g_ss_entries[entry].displacement +=
                                rec->u1.op1->offset;
                        } else if (SHCASM_EA_MODE(rec->u1.op1) ==
                                       SHC_EA_POSTINC ||
                                   SHCASM_EA_MODE(rec->u2.op2) ==
                                       SHC_EA_PREDEC) {
                            // Only the text that steps the register has a value
                            // that starts with a digit. The other text's starts
                            // with '<' or '@'.
                            if ((value[0] >= '0' && value[0] <= '9') ||
                                (value[0] >= 'A' && value[0] <= 'F')) {
                                SET_SCALE(scale, rec);
                                if (SHCASM_EA_MODE(rec->u1.op1) ==
                                    SHC_EA_POSTINC) {
                                    g_ss_entries[entry].displacement += scale;
                                } else {
                                    g_ss_entries[entry].displacement -= scale;
                                }
                            }
                        }
                    }
                }
            }
        }
    } else {
        g_ss_entries[entry].alias_unknown = 1;
    }
}

int SHC_CDECL check_superscalar_mem_disjoint(signed char first,
                                             signed char second)
{
    signed char second_count;
    char first_names[64][12];
    char second_names[64][12];

    if (!SHCASM_SS_HAS_CHAR(g_ss_entries[first].mem_expr[0]) ||
        !SHCASM_SS_HAS_CHAR(g_ss_entries[second].mem_expr[0]) ||
        g_ss_entries[first].alias_unknown == 1 ||
        g_ss_entries[second].alias_unknown == 1) {
        return 0;
    }
    // From here first holds the first entry's count of registers.
    first = scan_superscalar_registers(g_ss_entries[first].resolved_mem_expr,
                                       first_names);
    if (first == 0) {
        return 0;
    }
    second_count = scan_superscalar_registers(
        g_ss_entries[second].resolved_mem_expr, second_names);
    if (second_count == 0) {
        return 0;
    }
    if (first != second_count) {
        return 0;
    }
    if (find_substring(g_ss_entries[second].mem_expr, g_str_ss_dep_pc) != 0) {
        return DISJOINT;
    }
    return 0;
}
#else
#define USES_MEMORY_UNIT(entry)                                                \
    (g_ss_entries[entry].exec_group >= SHCASM_SS_GROUP_LS &&                   \
     g_ss_entries[entry].exec_group <= SHCASM_SS_GROUP_LAST_STORE)

void SHC_CDECL add_superscalar_mem_store_deps(void)
{
    int unused;
    signed char memory_entry;
    signed char store_entry;
    int unused_index;

    // R26's and R28's frames have room for these two.
    (void)unused;
    (void)unused_index;
    for (store_entry = (char)g_pipeline_window_last_index; store_entry >= 0;
         store_entry--) {
        if (SHCASM_SS_IS_STORE(store_entry)) {
            for (memory_entry = 0; memory_entry <= g_pipeline_window_last_index;
                 memory_entry++) {
                if (!USES_MEMORY_UNIT(memory_entry)) {
                    continue;
                }
                if (memory_entry == store_entry) {
                    continue;
                }
                if (memory_entry < store_entry) {
                    SHCASM_SS_ADD_EDGE(out, memory_entry, store_entry);
                } else {
                    SHCASM_SS_ADD_EDGE(out, store_entry, memory_entry);
                }
            }
        }
    }
}

#define TOKEN_BYTES 24

void SHC_CDECL resolve_superscalar_mem_expr(signed char entry)
{
    // defs holds the earlier entry's texts, one to a row, and assigned and rhs
    // the two sides of one. def_part indexes the bytes of expr_def and then the
    // rows.
    char rhs[TOKEN_BYTES];
    signed char clear_byte;
    signed char past_assign;
    char assigned[TOKEN_BYTES];
    signed char def_part;
    signed char prev_slot;
    signed char from;
    signed char last_row;
    char *rewritten_expr;
    signed char out_pos;
    char defs[2][SHCASM_SS_MEM_BYTES];

    g_ss_entries[entry].alias_done = 1;
    for (clear_byte = 0; clear_byte < TOKEN_BYTES; clear_byte++) {
        assigned[clear_byte] = 0;
        rhs[clear_byte] = 0;
    }
    if (g_ss_entries[entry].mem_expr[0] != 0) {
        g_ss_entries[entry].resolved_mem_expr = g_ss_entries[entry].mem_expr;
        for (prev_slot = (char)(entry - 1); prev_slot >= 0; prev_slot--) {
            for (clear_byte = 0; clear_byte < SHCASM_SS_MEM_BYTES;
                 clear_byte++) {
                defs[0][clear_byte] = 0;
                defs[1][clear_byte] = 0;
            }
            if (g_ss_entries[prev_slot].expr_def[0] != 0) {
                last_row = 0;
                out_pos = 0;
                for (def_part = 0; def_part < SHCASM_SS_TEXT_BYTES;
                     def_part++) {
                    if (g_ss_entries[prev_slot].expr_def[def_part] == 0) {
                        break;
                    }
                    if (g_ss_entries[prev_slot].expr_def[def_part] != ':') {
                        defs[last_row][SHCASM_SS_SLOT(out_pos)] =
                            g_ss_entries[prev_slot].expr_def[def_part];
                        out_pos++;
                    } else {
                        out_pos = 0;
                        last_row++;
                    }
                }
            } else if (g_ss_entries[prev_slot].mem_expr[0] != 0) {
                SHCASM_MEMCPY(defs[0], g_ss_entries[prev_slot].mem_expr,
                              SHCASM_SS_MEM_BYTES);
            } else {
                break;
            }
            def_part = 0;
            while (defs[def_part][0] != 0) {
                from = 0;
                out_pos = 0;
                past_assign = 0;
                for (clear_byte = 0; clear_byte < TOKEN_BYTES; clear_byte++) {
                    assigned[clear_byte] = 0;
                    rhs[clear_byte] = 0;
                }
                while (defs[def_part][from] != 0) {
                    if (defs[def_part][from] != '=') {
                        if (past_assign == 0) {
                            assigned[out_pos] = defs[def_part][from];
                        } else {
                            rhs[out_pos] = defs[def_part][from];
                        }
                        out_pos++;
                    } else {
                        past_assign = 1;
                        out_pos = 0;
                    }
                    from++;
                }
                def_part++;
                if (assigned[0] != 0 && rhs[0] != 0) {
                    rewritten_expr = replace_substring_alloc(
                        g_ss_entries[entry].resolved_mem_expr, assigned, rhs);
                    if (rewritten_expr != 0) {
                        g_ss_entries[entry].resolved_mem_expr = rewritten_expr;
                    }
                }
            }
        }
    }
}

#define MOST_TERMS 64

#if defined(_MSC_VER)
#define CLEAR_UNTIL_SPLIT(pos)
#define REFUSE_LONG_TERM(pos)
#else
// The original leaves pos unset until the first mark, and runs past the row
// of a term that is too long.
#define CLEAR_UNTIL_SPLIT(pos) (pos) = 0
#define REFUSE_LONG_TERM(pos)                                                  \
    if ((pos) >= MOST_TERMS - 1) {                                             \
        return 0;                                                              \
    }
#endif

// Split entry's resolved text into rows of terms. last_term is the row of the
// last one.
#define SPLIT_TERMS(entry, terms, last_term, indirect)                         \
    char_index = 0;                                                            \
    CLEAR_UNTIL_SPLIT(out_pos);                                                \
    while (g_ss_entries[entry].resolved_mem_expr[char_index] != 0) {           \
        if (g_ss_entries[entry].resolved_mem_expr[char_index] == '+' ||        \
            g_ss_entries[entry].resolved_mem_expr[char_index] == '-' ||        \
            g_ss_entries[entry].resolved_mem_expr[char_index] == '=') {        \
            last_term++;                                                       \
            if (last_term == MOST_TERMS) {                                     \
                break;                                                         \
            }                                                                  \
            out_pos = 0;                                                       \
        } else if (g_ss_entries[entry].resolved_mem_expr[char_index] != '@' && \
                   g_ss_entries[entry].resolved_mem_expr[char_index] != '(' && \
                   g_ss_entries[entry].resolved_mem_expr[char_index] != ')') { \
            REFUSE_LONG_TERM(out_pos);                                         \
            terms[last_term][out_pos] =                                        \
                g_ss_entries[entry].resolved_mem_expr[char_index];             \
            out_pos++;                                                         \
            terms[last_term][out_pos] = 0;                                     \
        } else {                                                               \
            if (g_ss_entries[entry].resolved_mem_expr[char_index] == '@') {    \
                indirect = 1;                                                  \
            }                                                                  \
            out_pos = 0;                                                       \
        }                                                                      \
        char_index++;                                                          \
    }

#define SET_WIDTH(width, rec)                                                  \
    if (((rec)->flags & SHC_SIZE_MASK) == SHC_SIZE_LONG) {                     \
        width = 4;                                                             \
    } else if (((rec)->flags & SHC_SIZE_MASK) == SHC_SIZE_WORD) {              \
        width = 2;                                                             \
    } else {                                                                   \
        width = 1;                                                             \
    }

int SHC_CDECL check_superscalar_mem_disjoint(signed char first,
                                             signed char second)
{
    shcasm_inst_record *second_asm_rec;
    signed char access_width1;
    short second_has_indirect_flag;
    signed char i;
    signed char second_op_width;
    signed char term;
    unsigned char cur_term_1;
    unsigned char cur_term_2;
    int char_index;
    shcasm_inst_record *first_rec;
    char second_term_rows[MOST_TERMS][MOST_TERMS];
    char first_term_texts[MOST_TERMS][MOST_TERMS];
    int out_pos;
    short first_indirect_flag;

    cur_term_1 = 0;
    cur_term_2 = 0;
    first_indirect_flag = 0;
    second_has_indirect_flag = 0;
    // Nothing reads these two.
    (void)first_indirect_flag;
    (void)second_has_indirect_flag;
    if (g_ss_entries[first].mem_expr[0] == 0 ||
        g_ss_entries[second].mem_expr[0] == 0) {
        return 0;
    }
    for (term = 0; term < MOST_TERMS; term++) {
        for (i = 0; i < MOST_TERMS; i++) {
            first_term_texts[SHCASM_SS_SLOT(term)][i] = 0;
            second_term_rows[SHCASM_SS_SLOT(term)][i] = 0;
        }
    }
    SPLIT_TERMS(first, first_term_texts, cur_term_1, first_indirect_flag);
    SPLIT_TERMS(second, second_term_rows, cur_term_2, second_has_indirect_flag);
    if (cur_term_2 != cur_term_1) {
        return 0;
    }
    first_rec = &g_ss_entries[first].rec;
    second_asm_rec = &g_ss_entries[second].rec;
    SET_WIDTH(access_width1, first_rec);
    SET_WIDTH(second_op_width, second_asm_rec);
    if (first_rec->u1.op1->index_reg > 0 &&
        second_asm_rec->u1.op1->index_reg > 0) {
        if (first_rec->u1.op1->index_reg + access_width1 <=
                second_asm_rec->u1.op1->index_reg ||
            second_asm_rec->u1.op1->index_reg + second_op_width <=
                first_rec->u1.op1->index_reg) {
            return DISJOINT;
        }
    }
#if !defined(_MSC_VER)
    // After 64 marks the loop below could read past the last row.
    if (cur_term_1 == MOST_TERMS) {
        return 0;
    }
#endif
    // The first equal pair of terms ends the search, and nothing asks for
    // it.
    for (term = 0; term <= cur_term_1; term++) {
        if (stock_memcmp(first_term_texts[term], second_term_rows[term],
                         MOST_TERMS) == 0) {
            break;
        }
    }
    return 0;
}
#endif

// R04 and later write each character with its two steps in one statement. With
// a statement for each step, VC6 moves the source's ahead of the store.
#if SHC_VC6
#define COPY_CHAR(to, from) *(to)++ = *(from)++
#else
#define COPY_CHAR(to, from)                                                    \
    *(to) = *(from);                                                           \
    (from)++;                                                                  \
    (to)++
#endif

char *SHC_CDECL replace_substring_alloc(const char *src, const char *pat,
                                        const char *rep)
{
    char *to;
    int before;
    int text_length;
    char *out_text;
    int old_chars;
    const char *match_pos;
    int new_chars;

    text_length = (int)SHCASM_STRLEN(src);
    old_chars = (int)SHCASM_STRLEN(pat);
    if (text_length < old_chars) {
        return 0;
    }
    new_chars = (int)SHCASM_STRLEN(rep);
    match_pos = find_substring(src, pat);
    if (match_pos == 0) {
        return 0;
    }
    out_text = (char *)stock_malloc(text_length - old_chars + new_chars + 1);
    if (out_text == 0) {
#if SHC_RELEASE >= 5031
        report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0, 0);
#endif
#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
        return 0; // From R31 the message exits, which a compiler can't see.
#endif
    }
    before = (int)(match_pos - src);
    (void)before; // R26 and R28 set it and never read it.
    to = out_text;
    while (src < match_pos) {
        COPY_CHAR(to, src);
    }
    while (*rep != 0) {
        COPY_CHAR(to, rep);
    }
    src += old_chars;
    while (*src != 0) {
        COPY_CHAR(to, src);
    }
    *to = 0;
    return out_text;
}

#else
typedef int shcasm_superscalar_alias_unused;
#endif
