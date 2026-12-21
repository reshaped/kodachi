// The literals of MOV #imm and MOVA #imm, and the pool of each section
// that holds them until it is written.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_literal.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_symbol.h"

// Return OPERAND_REPORTED for a literal in a delay slot, or in a section
// aligned to less than size bytes.
#define RETURN_IF_MISPLACED(size)                                              \
    do {                                                                       \
        if (IN_DELAY_SLOT) {                                                   \
            CURRENT_POOL.state = POOL_WAITING;                                 \
            report_error(ASMSH_ILLEGAL_EXTENDED_INSTRUCTION_POSITION, NULL);   \
            return OPERAND_REPORTED;                                           \
        }                                                                      \
        if (g_section->alignment.low < (size)) {                               \
            report_error(ASMSH_ILLEGAL_BOUNDARY_ALIGNMENT_VALUE, NULL);        \
            return OPERAND_REPORTED;                                           \
        }                                                                      \
    } while (0)

// The codes of a MOV's size, which pick its opcode: MOV #imm,Rn, MOV.W
// @(disp,PC),Rn and MOV.L @(disp,PC),Rn. fill_literal_size's record, two
// nodes before out by address, holds the code.
#define SIZE_CODE_IMMEDIATE 6
#define SIZE_CODE_WORD_LITERAL 1
#define SIZE_CODE_LONG_LITERAL 5
#define SIZE_CODE(out) ((out) - 2)->record.data.low

int SHC_CDECL fill_literal(const asmsh_operand_field *field,
                           asmsh_expression *expression,
                           asmsh_operand_node *out, int count)
{
    int status;

    if (!g_precision) {
        if (!(expression->flags & ~KNOWN_FLAGS)) {
            if ((int)expression->value.low >= -128 &&
                (int)expression->value.low <= 127) {
                g_precision = SIZE_BYTE;
                SIZE_CODE(out) = SIZE_CODE_IMMEDIATE;
                out->record.high = expression->value.high;
                out->record.data.low = expression->value.low;
                out->record.type |= INSERT_IMMEDIATE;
                out->record.flags |= OPERAND_KNOWN;
                return 0;
            } else if ((int)expression->value.low >= -32768 &&
                       (int)expression->value.low <= 32767) {
                g_precision = SIZE_WORD;
                SIZE_CODE(out) = SIZE_CODE_WORD_LITERAL;
            } else {
                g_precision = SIZE_LONG;
                SIZE_CODE(out) = SIZE_CODE_LONG_LITERAL;
            }
        } else {
            g_precision = SIZE_LONG;
            SIZE_CODE(out) = SIZE_CODE_LONG_LITERAL;
        }
    }
#if !defined(_MSC_VER)
    // The originals return status unset for any other size.
    status = OPERAND_REFUSED;
#endif
    switch (g_precision) {
    case SIZE_BYTE:
        fill_immediate(field, expression, out, count);
        status = 0;
        break;
    case SIZE_WORD:
        RETURN_IF_MISPLACED(SIZE_WORD);
        status = queue_literal(field, expression, out, count);
        break;
    case SIZE_LONG:
        RETURN_IF_MISPLACED(SIZE_LONG);
        status = queue_literal(field, expression, out, count);
        break;
    }
    return status;
}

int SHC_CDECL fill_long_literal(const asmsh_operand_field *field,
                                asmsh_expression *expression,
                                asmsh_operand_node *out, int count)
{
    int status;

    RETURN_IF_MISPLACED(SIZE_LONG);
    status = queue_literal(field, expression, out, count);
    return status;
}

// The flags that a name's definition or declaration sets: all those below
// SYMBOL_LITERAL.
#define DECLARED_FLAGS (SYMBOL_LITERAL - 1)

// The number of the next literal, which the totals hold.
#define SEQUENCE g_pool_slots[0].totals.sequence

// Chain literal behind the last literal that shares earlier's number, and
// name it by that number.
#define SHARE_NUMBER(literal, earlier)                                         \
    do {                                                                       \
        while (earlier->next) {                                                \
            earlier = earlier->next;                                           \
        }                                                                      \
        earlier->next = literal;                                               \
        literal->number = earlier->number;                                     \
        literal->shared = 1;                                                   \
        sprintf(g_queued_literal_name + 3, LITERAL_FORMAT,                     \
                (long)literal->number);                                        \
    } while (0)

// Fill literal from expression and the statement, with known as its
// value.
#define SET_LITERAL(literal, expression, known)                                \
    do {                                                                       \
        literal->value = (known);                                              \
        literal->flags = expression->flags;                                    \
        literal->width = expression->width;                                    \
        if (g_precision == SIZE_WORD) {                                        \
            literal->is_long = 0;                                              \
        } else {                                                               \
            literal->is_long = 1;                                              \
        }                                                                      \
        literal->line = g_statement_line;                                      \
        literal->source = g_statement_source;                                  \
    } while (0)

int SHC_CDECL queue_literal(const asmsh_operand_field *field,
                            asmsh_expression *expression,
                            asmsh_operand_node *out, int count)
{
    asmsh_literal *new_literal, *compared;
    asmsh_term *copy, *term;
    int index;
    UNUSED_LOCAL(int unused_slot);
    asmsh_expression *label_expression;
    asmsh_symbol *reserved;
    asmsh_symbol_name spelling;

    (void)field;
    (void)count;
    if (!g_section->pool) {
        allocate_literal_pool();
        CURRENT_POOL.count = 0;
    }
    CURRENT_POOL.state = POOL_WAITING;
    if ((short)CURRENT_POOL.count >= POOL_LITERALS) {
        report_error(ASMSH_LITERAL_POOL_OVERFLOW_453, NULL);
        return OPERAND_REPORTED;
    }
    CURRENT_POOL.count++;
    new_literal = CURRENT_POOL.literals + (short)CURRENT_POOL.count - 1;
    if (!(expression->flags & ~KNOWN_FLAGS)) {
        SET_LITERAL(new_literal, expression, expression->value.low);
        new_literal->count = 0;
        new_literal->next = NULL;
    } else {
        copy = malloc((expression->count + 1) * sizeof(asmsh_term));
        if (!copy) {
            report_error(ASMSH_MEMORY_OVERFLOW_950, NULL);
        }
        term = expression->first;
        for (index = 0; expression->count > index; index++) {
            copy[index] = *term;
            copy[index].next = copy + index + 1;
            term = term->next;
        }
        copy[index].type = TERM_DROPPED;
        new_literal->terms = copy;
        SET_LITERAL(new_literal, expression, 0);
        new_literal->count = (signed char)expression->count;
        new_literal->next = NULL;
    }
    new_literal->shared = 0;
    compared = CURRENT_POOL.literals;
    for (index = 0; (short)CURRENT_POOL.count - 1 > index; index++) {
        if (!((signed char)new_literal->flags & VALUE_UNRESOLVED) &&
            !((signed char)compared->flags & VALUE_UNRESOLVED)) {
            if (compared->value == new_literal->value &&
                compared->is_long == new_literal->is_long) {
                SHARE_NUMBER(new_literal, compared);
                goto named;
            }
        } else if (((signed char)compared->flags & VALUE_UNRESOLVED) ==
                       ((signed char)new_literal->flags & VALUE_UNRESOLVED) &&
                   compared->count == new_literal->count &&
                   compared->is_long == new_literal->is_long &&
                   !terms_differ(new_literal->terms, compared->terms,
                                 new_literal->count)) {
            SHARE_NUMBER(new_literal, compared);
            goto named;
        }
        compared++;
    }
    for (;;) {
        if (SEQUENCE > LITERAL_NUMBER_LIMIT) {
            report_error(ASMSH_LITERAL_POOL_OVERFLOW_952, NULL);
        }
        sprintf(g_queued_literal_name + 3, LITERAL_FORMAT, (long)SEQUENCE);
        read_symbol_name(g_queued_literal_name, LITERAL_NAME_BYTES, &spelling);
        lookup_symbol(LOOKUP_USE, &spelling, &reserved);
        if (reserved->flags & DECLARED_FLAGS) {
            SEQUENCE++;
        } else {
            reserved->flags |= SYMBOL_LITERAL;
            new_literal->number = SEQUENCE;
            SEQUENCE++;
            break;
        }
    }
named:
    parse_expression(PARSE_FIELD, g_queued_literal_name, LITERAL_NAME_BYTES,
                     &label_expression, SIZE_LONG);
    out->record.data.expression = label_expression;
    out->record.type |= INSERT_STRICT;
    out->record.flags = OPERAND_CHECKED(CHECK_PC_LOAD);
    return 0;
}

int SHC_CDECL allocate_literal_pool(void)
{
    int i;
    asmsh_literal *literals;

    if (g_pool_slots[0].totals.pools >= POOL_LIMIT) {
        report_error(ASMSH_LITERAL_POOL_OVERFLOW_951, NULL);
    }
    literals = malloc(POOL_LITERALS * sizeof(asmsh_literal));
    if (!literals) {
        report_error(ASMSH_MEMORY_OVERFLOW_950, NULL);
    }
    g_pool_slots[0].totals.pools++;
    for (i = 0; i < POOL_LIMIT; i++) {
        if (!(g_pool_slots + 1)[i].pool.literals) {
            g_section->pool = (short)(i + 1);
            (g_pool_slots + 1)[i].pool.literals = literals;
            (g_pool_slots + 1)[i].pool.section = g_section;
            return 0;
        }
    }
    report_error(ASMSH_LITERAL_POOL_OVERFLOW_951, NULL);
#if !defined(_MSC_VER)
    // The report ends the run. The return is for a compiler that can't know
    // it.
    return OPERAND_REPORTED;
#endif
}

void SHC_CDECL advance_pool(void)
{
    int i;

    if (g_operation && g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_WAITING:
            if (INSTRUCTION_HAS(&g_operation->instruction,
                                INSTRUCTION_NO_RETURN)) {
                if (!(signed char)g_literal_selected) {
                    CURRENT_POOL.state = POOL_BRANCHED;
                } else {
                    for (i = 0;; i++) {
                        if (!g_literal_instructions[i].name[0]) {
                            break;
                        }
                        if (g_literal_instructions[i].name[0] ==
                                g_operation->instruction.name[0] &&
                            g_literal_instructions[i].name[1] ==
                                g_operation->instruction.name[1] &&
                            g_literal_instructions[i].name[2] ==
                                g_operation->instruction.name[2] &&
                            (g_literal_options_mask &
                             g_literal_instructions[i].mask)) {
                            CURRENT_POOL.state = POOL_BRANCHED;
                        }
                    }
                }
            }
            break;
        case POOL_BRANCHED:
            if (INSTRUCTION_HAS(&g_operation->instruction,
                                INSTRUCTION_BRANCH)) {
                CURRENT_POOL.state = POOL_WAITING;
                break;
            }
            if ((signed char)g_has_label) {
                CURRENT_POOL.state = POOL_WAITING;
            } else {
                CURRENT_POOL.state = POOL_DUE;
            }
            break;
        case POOL_DUE:
            WRITE_DUE_POOL();
            break;
        }
    }
}
