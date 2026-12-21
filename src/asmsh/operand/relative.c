// The displacements of the instructions whose operand is a label the PC
// reaches: MOV and MOVA, and LDRS and LDRE.
#include "asmsh_diagnostic.h"
#include "asmsh_operand.h"

// An expression's value as the two ints the originals read it as, the
// high word first.
#define EXPRESSION_WORDS(expression) ((int *)&(expression)->value)

// Report a term that can't be appended.
#define APPEND(call)                                                           \
    do {                                                                       \
        if (call) {                                                            \
            report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);                     \
        }                                                                      \
    } while (0)

// The farthest a displacement reaches, in bytes: a load's 8 bits of words
// or of longs, and a repeat label's 8 signed bits of words either way.
#define WORD_REACH 511
#define LONG_REACH 1023
#define LABEL_REACH_BACK (-256)
#define LABEL_REACH 255

// Append the terms of the PC: the branch's target and DELAY_SLOT_BYTES in
// its delay slot, and else the location and PC_AHEAD_BYTES.
#define APPEND_PC_IN_SLOT()                                                    \
    do {                                                                       \
        APPEND(append_branch_target(expression));                              \
        APPEND(append_constant(expression, DELAY_SLOT_BYTES));                 \
    } while (0)
#define APPEND_PC()                                                            \
    do {                                                                       \
        APPEND(append_location(expression));                                   \
        APPEND(append_constant(expression, PC_AHEAD_BYTES));                   \
    } while (0)

// Lay the displacement's words out in data, each high byte first.
#define PACK_DISPLACEMENT()                                                    \
    do {                                                                       \
        for (i = 0; i < 2; i++) {                                              \
            for (j = 0; j < 4; j++) {                                          \
                data[i * 4 + j] =                                              \
                    (unsigned char)(EXPRESSION_WORDS(expression)[i] >>         \
                                    (24 - j * 8));                             \
            }                                                                  \
        }                                                                      \
    } while (0)

// Leave the displacement to the linker, which checks it by the
// expression's kind: a zero field and the instruction's relocation.
#define LEAVE_TO_LINKER()                                                      \
    do {                                                                       \
        for (i = 0; i < 2; i++) {                                              \
            for (j = 0; j < 4; j++) {                                          \
                data[i * 4 + j] = 0;                                           \
            }                                                                  \
        }                                                                      \
        g_relocation_offset = 0;                                               \
        if ((g_generated_flags & GENERATED_RELOCATION) ==                      \
            GENERATED_RELOCATION) {                                            \
            report_error(ASMSH_INTERNAL_ERROR_925, NULL);                      \
        }                                                                      \
        g_generated_flags =                                                    \
            (signed char)g_generated_flags | GENERATED_RELOCATION;             \
    } while (0)

int SHC_CDECL encode_absolute_load(asmsh_expression *expression,
                                   unsigned char *data)
{
    int misaligned;
    int target[2];
    int i, j;

    misaligned = 0;
    target[0] = expression->value.high;
    target[1] = expression->value.low;
    if (IN_DELAY_SLOT && g_section->branch_target) {
        APPEND_PC_IN_SLOT();
    } else {
        APPEND_PC();
    }
    APPEND(append_add(expression));
    if (g_precision == SIZE_LONG) {
        APPEND(append_shift_right_2(expression));
        APPEND(append_shift_left_2(expression));
    }
    APPEND(append_subtract(expression));
    evaluate_expression(expression, EVALUATE_FINAL);
    if (!(expression->flags & VALUE_RELATIVE)) {
        switch (g_precision) {
        case SIZE_WORD:
            if (target[1] & 1) {
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                misaligned = 1;
                break;
            }
            if (EXPRESSION_WORDS(expression)[1] < 0) {
                report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, NULL);
            } else if (EXPRESSION_WORDS(expression)[1] > WORD_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 1;
            break;
        case SIZE_LONG:
            if (target[1] & 3) {
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                misaligned = 1;
                break;
            }
            if (EXPRESSION_WORDS(expression)[1] < 0) {
                report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, NULL);
            } else if (EXPRESSION_WORDS(expression)[1] > LONG_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 2;
            break;
        }
        PACK_DISPLACEMENT();
    } else {
        switch (g_precision) {
        case SIZE_WORD:
            if (target[1] & 1) {
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                misaligned = 1;
            } else {
                report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
            }
            expression->kind = EXPR_UNSIGNED_HALVED;
            break;
        case SIZE_LONG:
            if (target[1] & 3) {
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                misaligned = 1;
            } else {
                report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
            }
            expression->kind = EXPR_UNSIGNED_QUARTERED;
            break;
        }
        LEAVE_TO_LINKER();
    }
    return misaligned;
}

int SHC_CDECL encode_absolute_branch(asmsh_expression *expression,
                                     unsigned char *data)
{
    int misaligned;
    int target[2];
    int i, j;

    misaligned = 0;
    target[0] = expression->value.high;
    target[1] = expression->value.low;
    if (IN_DELAY_SLOT && g_section->branch_target) {
        APPEND_PC_IN_SLOT();
    } else {
        APPEND_PC();
    }
    APPEND(append_add(expression));
    APPEND(append_subtract(expression));
    evaluate_expression(expression, EVALUATE_FINAL);
    if (!(expression->flags & VALUE_RELATIVE)) {
        if (target[1] & 1) {
            report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
            misaligned = 1;
        } else {
            if (EXPRESSION_WORDS(expression)[1] < LABEL_REACH_BACK ||
                EXPRESSION_WORDS(expression)[1] > LABEL_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 1;
        }
        PACK_DISPLACEMENT();
    } else {
        if (target[1] & 1) {
            report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
            misaligned = 1;
        } else {
            report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
        }
        expression->kind = EXPR_SIGNED_HALVED;
        LEAVE_TO_LINKER();
    }
    return misaligned;
}

// Take the alignment of the target's section: in a delay slot that of the
// section of the expression's first term, a symbol's or the location's,
// and else the current section's. A symbol without a section counts as
// aligned to 4. term never moves past the first term, which the originals
// test count times.
#define APPEND_PC_WITH_ALIGNMENT()                                             \
    do {                                                                       \
        if (IN_DELAY_SLOT && g_section->branch_target) {                       \
            APPEND_PC_IN_SLOT();                                               \
            term = expression->first;                                          \
            for (i = 0; i < expression->count; i++) {                          \
                if (term->type == TERM_VALUE &&                                \
                    (signed char)term->kind == ATOM_SYMBOL) {                  \
                    symbol = TERM_SYMBOL(term);                                \
                    if (!symbol->section) {                                    \
                        alignment = 4;                                         \
                    } else {                                                   \
                        alignment = symbol->section->alignment.low;            \
                    }                                                          \
                } else if (term->type == TERM_VALUE &&                         \
                           (signed char)term->kind == ATOM_LOCATION) {         \
                    alignment = g_section->alignment.low;                      \
                }                                                              \
            }                                                                  \
        } else {                                                               \
            APPEND_PC();                                                       \
            alignment = g_section->alignment.low;                              \
        }                                                                      \
    } while (0)

int SHC_CDECL encode_relocatable_load(asmsh_expression *expression,
                                      unsigned char *data)
{
    int misaligned;
    int target[2];
    int i, j;
    asmsh_term *term;
    unsigned int alignment;
    const asmsh_symbol *symbol;

    misaligned = 0;
    target[0] = expression->value.high;
    target[1] = expression->value.low;
#if !defined(_MSC_VER)
    // The originals leave alignment unset for a first term that is neither
    // a symbol nor the location.
    alignment = 0;
#endif
    APPEND_PC_WITH_ALIGNMENT();
    APPEND(append_add(expression));
    if (g_precision == SIZE_LONG) {
        APPEND(append_shift_right_2(expression));
        APPEND(append_shift_left_2(expression));
    }
    APPEND(append_subtract(expression));
    evaluate_expression(expression, EVALUATE_FINAL);
    if (!(expression->flags & VALUE_RELATIVE)) {
        switch (g_precision) {
        case SIZE_WORD:
            if (alignment == 1) {
                report_error(ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY, NULL);
            } else if (target[1] & 1) {
                report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                misaligned = 1;
                break;
            }
            if (EXPRESSION_WORDS(expression)[1] < 0) {
                report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, NULL);
            } else if (EXPRESSION_WORDS(expression)[1] > WORD_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 1;
            break;
        case SIZE_LONG:
            if (alignment <= 2) {
                report_error(ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY, NULL);
                report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
            } else {
                if (target[1] & 3) {
                    report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
                    misaligned = 1;
                    break;
                }
                if (EXPRESSION_WORDS(expression)[1] < 0) {
                    report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, NULL);
                } else if (EXPRESSION_WORDS(expression)[1] > LONG_REACH) {
                    report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
                }
            }
            EXPRESSION_WORDS(expression)[1] >>= 2;
            break;
        }
        PACK_DISPLACEMENT();
    } else {
        report_error(ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY, NULL);
        report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
        switch (g_precision) {
        case SIZE_WORD:
            expression->kind = EXPR_UNSIGNED_HALVED;
            break;
        case SIZE_LONG:
            expression->kind = EXPR_UNSIGNED_QUARTERED;
            break;
        }
        LEAVE_TO_LINKER();
    }
    return misaligned;
}

int SHC_CDECL encode_relocatable_branch(asmsh_expression *expression,
                                        unsigned char *data)
{
    int misaligned;
    int target[2];
    int i, j;
    asmsh_term *term;
    unsigned int alignment;
    const asmsh_symbol *symbol;

    misaligned = 0;
    target[0] = expression->value.high;
    target[1] = expression->value.low;
#if !defined(_MSC_VER)
    alignment = 0;
#endif
    APPEND_PC_WITH_ALIGNMENT();
    APPEND(append_add(expression));
    APPEND(append_subtract(expression));
    evaluate_expression(expression, EVALUATE_FINAL);
    if (!(expression->flags & VALUE_RELATIVE)) {
        if (alignment == 1) {
            report_error(ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY, NULL);
            if (EXPRESSION_WORDS(expression)[1] < LABEL_REACH_BACK ||
                EXPRESSION_WORDS(expression)[1] > LABEL_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 1;
        } else if (target[1] & 1) {
            report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452, NULL);
            misaligned = 1;
        } else {
            if (EXPRESSION_WORDS(expression)[1] < LABEL_REACH_BACK ||
                EXPRESSION_WORDS(expression)[1] > LABEL_REACH) {
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);
            }
            EXPRESSION_WORDS(expression)[1] >>= 1;
        }
        PACK_DISPLACEMENT();
    } else {
        report_error(ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY, NULL);
        report_error(ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE, NULL);
        expression->kind = EXPR_SIGNED_HALVED;
        LEAVE_TO_LINKER();
    }
    return misaligned;
}
