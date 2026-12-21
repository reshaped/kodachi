// The handlers that fill an instruction's fields from its operands: the
// registers, the displacements, the labels the second pass makes relative
// to the PC, the immediates, the delayed branch, the sizes and the
// qualifier.
#include "asmsh_diagnostic.h"
#include "asmsh_literal.h"
#include "asmsh_option.h"

// An else that follows a return builds the jump over it that R10's
// originals make: VC4.0 at /Od makes that jump only for the else.

// Set out to the register in expression, as a known value.
#define SET_REGISTER(out, expression)                                          \
    do {                                                                       \
        (out)->record.high = 0;                                                \
        (out)->record.data.low = (expression)->value.low;                      \
        (out)->record.flags = OPERAND_KNOWN;                                   \
    } while (0)

// The operand that names the register an instruction loads. An LDC may not
// load SR in a delay slot, and nothing may load SGR.
#define LOADED_OPERAND 2

int SHC_CDECL fill_register(const asmsh_operand_field *field,
                            asmsh_expression *expression,
                            asmsh_operand_node *out, int count)
{
    asmsh_expression *operand;
    int i;

    (void)field;
    operand = expression;
    for (i = 0; i < count; i++) {
        if (operand->kind == EXPR_REGISTER) {
            SET_REGISTER(out, operand);
            return 0;
        }
        operand = operand->next;
    }
    return OPERAND_REFUSED;
}

int SHC_CDECL fill_second_register(const asmsh_operand_field *field,
                                   asmsh_expression *expression,
                                   asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    if (expression->next->kind == EXPR_REGISTER) {
        SET_REGISTER(out, expression->next);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_control_register(const asmsh_operand_field *field,
                                    asmsh_expression *expression,
                                    asmsh_operand_node *out, int count)
{
    (void)count;
    if (expression->kind == EXPR_CONTROL_REGISTER ||
        expression->kind == EXPR_EXTRA_CONTROL) {
        if (INSTRUCTION_HAS(&g_operation->instruction, INSTRUCTION_LDC) &&
            IN_DELAY_SLOT && expression->value.low == REGISTER_SR) {
            report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
            return OPERAND_REPORTED;
        }
        if (expression->kind == EXPR_EXTRA_CONTROL &&
            field->operand == LOADED_OPERAND &&
            expression->value.low == REGISTER_SGR) {
            report_error(ASMSH_ILLEGAL_ADDRESSING_MODE_307, NULL);
            return OPERAND_REPORTED;
        }
        SET_REGISTER(out, expression);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_system_register(const asmsh_operand_field *field,
                                   asmsh_expression *expression,
                                   asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    if (expression->kind == EXPR_SYSTEM_REGISTER) {
        SET_REGISTER(out, expression);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

// Report a known displacement that is negative, or past a field of width
// bits in units of 1 << shift bytes.
#define CHECK_DISPLACEMENT(shift)                                              \
    do {                                                                       \
        if ((int)expression->value.low < 0) {                                  \
            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450, NULL);          \
        } else if ((int)((1U << (field->width + (shift))) - 1) <               \
                   (int)expression->value.low) {                               \
            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);            \
        }                                                                      \
    } while (0)

// Report a known displacement that 1 << shift doesn't divide, and divide
// it. The originals shift the word in memory with SAR, which VC4.0 builds
// only for an int object: a cast's result is shifted in a register.
#define SCALE_DISPLACEMENT(shift)                                              \
    do {                                                                       \
        if ((int)expression->value.low & ((1 << (shift)) - 1)) {               \
            report_error(ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870, NULL);          \
        }                                                                      \
        *(int *)&expression->value.low >>= (shift);                            \
    } while (0)

// Set out to expression's known value, checked as check.
#define SET_KNOWN(check)                                                       \
    do {                                                                       \
        out->record.high = expression->value.high;                             \
        out->record.data.low = expression->value.low;                          \
        out->record.type |= INSERT_STRICT;                                     \
        out->record.flags = OPERAND_KNOWN | OPERAND_CHECKED(check);            \
    } while (0)

int SHC_CDECL fill_displacement(const asmsh_operand_field *field,
                                asmsh_expression *expression,
                                asmsh_operand_node *out, int count)
{
    (void)count;
    if (!(expression->flags & ~KNOWN_FLAGS)) {
        switch (g_precision) {
        case SIZE_BYTE:
            CHECK_DISPLACEMENT(0);
            SET_KNOWN(CHECK_BYTE_DISPLACEMENT);
            break;
        case SIZE_WORD:
            CHECK_DISPLACEMENT(1);
            SCALE_DISPLACEMENT(1);
            SET_KNOWN(CHECK_WORD_DISPLACEMENT);
            break;
        case SIZE_LONG:
            CHECK_DISPLACEMENT(2);
            SCALE_DISPLACEMENT(2);
            SET_KNOWN(CHECK_LONG_DISPLACEMENT);
            break;
        }
    } else {
        switch (g_precision) {
        case SIZE_BYTE:
            out->record.flags = OPERAND_CHECKED(CHECK_BYTE_DISPLACEMENT);
            break;
        case SIZE_WORD:
            out->record.flags = OPERAND_CHECKED(CHECK_WORD_DISPLACEMENT);
            break;
        case SIZE_LONG:
            out->record.flags = OPERAND_CHECKED(CHECK_LONG_DISPLACEMENT);
            break;
        }
        out->record.data.expression = expression;
        out->record.type |= INSERT_STRICT;
    }
    return 0;
}

int SHC_CDECL fill_pc_displacement(const asmsh_operand_field *field,
                                   asmsh_expression *expression,
                                   asmsh_operand_node *out, int count)
{
    (void)count;
    if (IN_DELAY_SLOT) {
        if ((signed char)g_cpu == CPU_SH4) {
            report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
            return OPERAND_REPORTED;
        } else {
            report_error(ASMSH_PC_RELATIVE_IN_DELAY_SLOT, NULL);
        }
    }
    if (!(expression->flags & ~KNOWN_FLAGS)) {
        switch (g_precision) {
        case SIZE_WORD:
            CHECK_DISPLACEMENT(1);
            SCALE_DISPLACEMENT(1);
            SET_KNOWN(CHECK_WORD_DISPLACEMENT);
            break;
        case SIZE_LONG:
            CHECK_DISPLACEMENT(2);
            SCALE_DISPLACEMENT(2);
            SET_KNOWN(CHECK_LONG_DISPLACEMENT);
            break;
        }
    } else {
        switch (g_precision) {
        case SIZE_WORD:
            out->record.flags = OPERAND_CHECKED(CHECK_WORD_DISPLACEMENT);
            break;
        case SIZE_LONG:
            out->record.flags = OPERAND_CHECKED(CHECK_LONG_DISPLACEMENT);
            break;
        }
        out->record.data.expression = expression;
        out->record.type |= INSERT_STRICT;
    }
    return 0;
}

// Report a known displacement outside a signed field of width bits of
// bytes, or one that is odd, and halve it.
#define CHECK_HALVED()                                                         \
    do {                                                                       \
        if (-(int)(1U << field->width) > (int)expression->value.low ||         \
            (int)((1U << field->width) - 1) < (int)expression->value.low) {    \
            report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_402, NULL);            \
        }                                                                      \
        SCALE_DISPLACEMENT(1);                                                 \
    } while (0)

int SHC_CDECL fill_repeat_displacement(const asmsh_operand_field *field,
                                       asmsh_expression *expression,
                                       asmsh_operand_node *out, int count)
{
    (void)count;
    if (IN_DELAY_SLOT) {
        report_error(ASMSH_PC_RELATIVE_IN_DELAY_SLOT, NULL);
    }
    if (!(expression->flags & ~KNOWN_FLAGS)) {
        CHECK_HALVED();
        SET_KNOWN(CHECK_REPEAT_DISPLACEMENT);
    } else {
        out->record.flags = OPERAND_CHECKED(CHECK_REPEAT_DISPLACEMENT);
        out->record.data.expression = expression;
        out->record.type |= INSERT_STRICT;
    }
    return 0;
}

int SHC_CDECL fill_branch(const asmsh_operand_field *field,
                          asmsh_expression *expression, asmsh_operand_node *out,
                          int count)
{
    (void)count;
    if (!(expression->flags & ~KNOWN_FLAGS)) {
        CHECK_HALVED();
        SET_KNOWN(CHECK_BRANCH);
    } else {
        out->record.data.expression = expression;
        out->record.type |= INSERT_STRICT;
        out->record.flags = OPERAND_CHECKED(CHECK_BRANCH);
    }
    return 0;
}

// Leave out to the second pass with expression, checked as check.
#define SET_LABEL(check)                                                       \
    do {                                                                       \
        out->record.flags = OPERAND_CHECKED(check);                            \
        out->record.data.expression = expression;                              \
        out->record.type |= INSERT_STRICT;                                     \
    } while (0)

int SHC_CDECL fill_pc_label(const asmsh_operand_field *field,
                            asmsh_expression *expression,
                            asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    if (IN_DELAY_SLOT) {
        if (!g_section->branch_target) {
            if (g_section->pool && CURRENT_POOL.state == POOL_BRANCHED) {
                CURRENT_POOL.state = POOL_WAITING;
            }
            report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
            return OPERAND_REPORTED;
        }
        if ((signed char)g_cpu == CPU_SH4) {
            report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
            return OPERAND_REPORTED;
        } else {
            report_error(ASMSH_PC_RELATIVE_IN_DELAY_SLOT, NULL);
        }
    }
    SET_LABEL(CHECK_PC_LOAD);
    return 0;
}

int SHC_CDECL fill_repeat_label(const asmsh_operand_field *field,
                                asmsh_expression *expression,
                                asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    if (IN_DELAY_SLOT) {
        if (!g_section->branch_target) {
            report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
            return OPERAND_REPORTED;
        }
        report_error(ASMSH_PC_RELATIVE_IN_DELAY_SLOT, NULL);
    }
    SET_LABEL(CHECK_REPEAT_LABEL);
    return 0;
}

// Set out to an immediate from minimum to 255, checked as check, and
// report a known one outside that range.
#define SET_IMMEDIATE(minimum, check)                                          \
    do {                                                                       \
        if (!(expression->flags & ~KNOWN_FLAGS)) {                             \
            if ((int)expression->value.low < (minimum) ||                      \
                (int)expression->value.low > 255) {                            \
                report_error(ASMSH_ILLEGAL_VALUE_IN_OPERAND_835, NULL);        \
            }                                                                  \
            out->record.high = expression->value.high;                         \
            out->record.data.low = expression->value.low;                      \
            out->record.type |= INSERT_IMMEDIATE;                              \
            out->record.flags = OPERAND_KNOWN | OPERAND_CHECKED(check);        \
        } else {                                                               \
            out->record.data.expression = expression;                          \
            out->record.type |= INSERT_IMMEDIATE;                              \
            out->record.flags = OPERAND_CHECKED(check);                        \
        }                                                                      \
    } while (0)

int SHC_CDECL fill_immediate(const asmsh_operand_field *field,
                             asmsh_expression *expression,
                             asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    SET_IMMEDIATE(-128, CHECK_EITHER);
    return 0;
}

int SHC_CDECL fill_unsigned_immediate(const asmsh_operand_field *field,
                                      asmsh_expression *expression,
                                      asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    SET_IMMEDIATE(0, CHECK_UNSIGNED);
    return 0;
}

int SHC_CDECL fill_positive_immediate(const asmsh_operand_field *field,
                                      asmsh_expression *expression,
                                      asmsh_operand_node *out, int count)
{
    (void)field;
    (void)count;
    SET_IMMEDIATE(1, CHECK_POSITIVE);
    return 0;
}

int SHC_CDECL record_delayed_branch(const asmsh_operand_field *field,
                                    asmsh_expression *expression, int count)
{
    asmsh_term *copy, *entry;
    int i;

    (void)field;
    (void)count;
    g_section->branch_address = g_location.low;
    g_section->branch = 1;
    if (g_section->branch_target) {
        free(g_section->branch_target);
        g_section->branch_target = NULL;
    }
    if (!INSTRUCTION_HAS(&g_operation->instruction,
                         INSTRUCTION_REGISTER_TARGET)) {
        copy = malloc((g_operand_count + 1) * sizeof(asmsh_term));
        if (!copy) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, NULL);
            return OPERAND_REPORTED;
        }
        entry = expression->first;
        for (i = 0; i < g_operand_count; i++) {
            copy[i] = *entry;
            entry = entry->next;
        }
        copy[i].type = TERM_DROPPED;
        g_section->branch_target = copy;
    }
    return 0;
}

int SHC_CDECL reject_delay_slot(const asmsh_operand_field *field,
                                asmsh_expression *expression, int count)
{
    (void)field;
    (void)expression;
    (void)count;
    if (IN_DELAY_SLOT) {
        if (g_section->pool && CURRENT_POOL.state == POOL_BRANCHED) {
            CURRENT_POOL.state = POOL_WAITING;
        }
        report_error(ASMSH_INVALID_DELAY_SLOT_INSTRUCTION, NULL);
        return OPERAND_REPORTED;
    }
    return 0;
}

// Read the statement's size into size: its SIZE_ bytes, or 0 for none.
#define READ_SIZE()                                                            \
    do {                                                                       \
        if (g_suffix) {                                                        \
            if (g_suffix->letter == 'B') {                                     \
                size = SIZE_BYTE;                                              \
            } else if (g_suffix->letter == 'W') {                              \
                size = SIZE_WORD;                                              \
            } else if (g_suffix->letter == 'L') {                              \
                size = SIZE_LONG;                                              \
            } else {                                                           \
                size = 0;                                                      \
            }                                                                  \
        } else {                                                               \
            size = 0;                                                          \
        }                                                                      \
    } while (0)

// Take the letter of the widest size the field accepts, L, W or B, with
// long_letter standing for L.
#define WIDEST_LETTER(long_letter)                                             \
    do {                                                                       \
        letter = 0;                                                            \
        if (field->sizes & SIZE_LONG) {                                        \
            letter = (long_letter);                                            \
        } else if (field->sizes & SIZE_WORD) {                                 \
            letter = 'W';                                                      \
        } else if (field->sizes & SIZE_BYTE) {                                 \
            letter = 'B';                                                      \
        }                                                                      \
    } while (0)

// Take the size list of the operand the field reads: the instruction's for
// operand 0 or for an operand that no rule took, and else the one that the
// operand's rule gives, which may be NULL.
#define FIND_SIZE_LIST()                                                       \
    do {                                                                       \
        if (!field->operand) {                                                 \
            suffix = g_operation->instruction.sizes;                           \
        } else {                                                               \
            entry = g_first_operand;                                           \
            for (i = 1; i < field->operand; i++) {                             \
                entry = entry->next;                                           \
            }                                                                  \
            if (entry->rule) {                                                 \
                suffix = entry->rule->sizes;                                   \
            } else {                                                           \
                suffix = g_operation->instruction.sizes;                       \
            }                                                                  \
        }                                                                      \
    } while (0)

// Set size to the bytes of the size list's entry i.
#define SIZE_OF_ENTRY()                                                        \
    do {                                                                       \
        switch (suffix[i].letter) {                                            \
        case 'B':                                                              \
            size = SIZE_BYTE;                                                  \
            break;                                                             \
        case 'W':                                                              \
            size = SIZE_WORD;                                                  \
            break;                                                             \
        case 'L':                                                              \
            size = SIZE_LONG;                                                  \
            break;                                                             \
        }                                                                      \
    } while (0)

// Set out to the code of letter's entry in the size list, and size to its
// bytes, if the list has the letter.
#define SET_SIZE_CODE()                                                        \
    do {                                                                       \
        if (suffix) {                                                          \
            for (i = 0; suffix[i].letter != -1; i++) {                         \
                if (suffix[i].letter == letter) {                              \
                    out->record.data.low = (signed char)suffix[i].code;        \
                    SIZE_OF_ENTRY();                                           \
                    break;                                                     \
                }                                                              \
            }                                                                  \
        }                                                                      \
    } while (0)

int SHC_CDECL fill_size(const asmsh_operand_field *field,
                        asmsh_expression *expression, asmsh_operand_node *out,
                        int count)
{
    char size, letter;
    const asmsh_suffix *suffix;
    const asmsh_operand_context *entry;
    int i;

    (void)expression;
    (void)count;
    READ_SIZE();
    if (field->sizes & size) {
        letter = 0;
        if (g_suffix) {
            letter = g_suffix->letter;
        }
    } else {
        if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        WIDEST_LETTER('L');
    }
    FIND_SIZE_LIST();
    out->record.data.low = 0;
    size = SIZE_LONG;
    SET_SIZE_CODE();
    g_precision = size;
    out->record.flags = OPERAND_KNOWN;
    return 0;
}

int SHC_CDECL select_size(const asmsh_operand_field *field,
                          asmsh_expression *expression, int count)
{
    const asmsh_suffix *suffix;
    char size, letter;
    int i;

    (void)expression;
    (void)count;
    READ_SIZE();
    if (!(field->sizes & size)) {
        if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        WIDEST_LETTER('L');
        suffix = g_operation->instruction.sizes;
        size = SIZE_LONG;
        if (suffix) {
            for (i = 0; suffix[i].letter != -1; i++) {
                if (suffix[i].letter == letter) {
                    SIZE_OF_ENTRY();
                    break;
                }
            }
        }
    }
    g_precision = size;
    return 0;
}

int SHC_CDECL fill_qualifier_low(const asmsh_operand_field *field,
                                 asmsh_expression *expression,
                                 asmsh_operand_node *out, int count)
{
    (void)field;
    (void)expression;
    (void)count;
    out->record.data.low = g_qualifier->number;
    out->record.flags = OPERAND_KNOWN;
    return 0;
}

int SHC_CDECL fill_word_size(const asmsh_operand_field *field,
                             asmsh_expression *expression,
                             asmsh_operand_node *out, int count)
{
    char size, letter;
    const asmsh_suffix *suffix;
    const asmsh_operand_context *entry;
    int i;

    (void)expression;
    (void)count;
    READ_SIZE();
    if (field->sizes & size) {
        letter = 0;
        if (g_suffix) {
            letter = g_suffix->letter;
        }
    } else {
        if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        WIDEST_LETTER('W');
    }
    FIND_SIZE_LIST();
    out->record.data.low = 0;
    size = SIZE_LONG;
    SET_SIZE_CODE();
    g_precision = size;
    out->record.flags = OPERAND_KNOWN;
    return 0;
}

int SHC_CDECL fill_literal_size(const asmsh_operand_field *field,
                                asmsh_expression *expression,
                                asmsh_operand_node *out, int count)
{
    char size, letter;
    const asmsh_suffix *suffix;
    const asmsh_operand_context *entry;
    int i;

    (void)expression;
    (void)count;
    READ_SIZE();
    if (field->sizes & size) {
        letter = 0;
        if (g_suffix) {
            letter = g_suffix->letter;
        }
    } else {
        if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        letter = 0;
        if (!(signed char)g_auto_literal) {
            if (field->sizes & SIZE_BYTE) {
                letter = 'B';
            } else if (field->sizes & SIZE_WORD) {
                letter = 'W';
            } else if (field->sizes & SIZE_LONG) {
                letter = 'L';
            }
        }
    }
    FIND_SIZE_LIST();
    out->record.data.low = 0;
    SET_SIZE_CODE();
    g_precision = size;
    out->record.flags = OPERAND_KNOWN;
    return 0;
}

int SHC_CDECL select_long_size(const asmsh_operand_field *field,
                               asmsh_expression *expression, int count)
{
    char size;
    UNUSED_LOCAL(char unused);

    (void)field;
    (void)expression;
    (void)count;
    if (g_suffix) {
        if (g_suffix->letter == 'B') {
            size = SIZE_BYTE;
        } else if (g_suffix->letter == 'W') {
            size = SIZE_LONG;
        } else if (g_suffix->letter == 'L') {
            size = SIZE_LONG;
        } else {
            size = 0;
        }
    } else {
        size = 0;
    }
    if (!(size & SIZE_LONG)) {
        size = SIZE_LONG;
    }
    g_precision = size;
    return 0;
}

int SHC_CDECL fill_qualifier(const asmsh_operand_field *field,
                             asmsh_expression *expression,
                             asmsh_operand_node *out, int count)
{
    (void)field;
    (void)expression;
    (void)count;
    out->record.high = 0;
    out->record.data.low = g_qualifier->number;
    out->record.flags = OPERAND_KNOWN;
    return 0;
}

// The handlers from here on copy the expression's address to a local
// before they read it, as R10's originals do.

int SHC_CDECL fill_float_register(const asmsh_operand_field *field,
                                  asmsh_expression *expression,
                                  asmsh_operand_node *out, int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_FLOAT_REGISTER) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_fpul(const asmsh_operand_field *field,
                        asmsh_expression *expression, asmsh_operand_node *out,
                        int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_SYSTEM_REGISTER &&
        operand->value.low == REGISTER_FPUL) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

// Read the statement's precision into size: PRECISION_SINGLE,
// PRECISION_DOUBLE, or 0 for none.
#define READ_PRECISION()                                                       \
    do {                                                                       \
        if (g_suffix) {                                                        \
            if (g_suffix->letter == 'S') {                                     \
                size = PRECISION_SINGLE;                                       \
            } else if (g_suffix->letter == 'D') {                              \
                size = PRECISION_DOUBLE;                                       \
            } else {                                                           \
                size = 0;                                                      \
            }                                                                  \
        } else {                                                               \
            size = 0;                                                          \
        }                                                                      \
    } while (0)

// Set size to the precision the field accepts, single before double, if
// the instruction's size list has its letter.
#define FIELD_PRECISION()                                                      \
    do {                                                                       \
        letter = 0;                                                            \
        if (field->sizes & PRECISION_SINGLE) {                                 \
            letter = 'S';                                                      \
        } else if (field->sizes & PRECISION_DOUBLE) {                          \
            letter = 'D';                                                      \
        }                                                                      \
        suffix = g_operation->instruction.sizes;                               \
        if (suffix) {                                                          \
            for (i = 0; suffix[i].letter != -1; i++) {                         \
                if (suffix[i].letter == letter) {                              \
                    switch (suffix[i].letter) {                                \
                    case 'S':                                                  \
                        size = PRECISION_SINGLE;                               \
                        break;                                                 \
                    case 'D':                                                  \
                        size = PRECISION_DOUBLE;                               \
                        break;                                                 \
                    }                                                          \
                    break;                                                     \
                }                                                              \
            }                                                                  \
        }                                                                      \
    } while (0)

int SHC_CDECL select_precision(const asmsh_operand_field *field,
                               asmsh_expression *expression, int count)
{
    char size;
    char letter;
    const asmsh_suffix *suffix;
    int i;

    (void)expression;
    (void)count;
    READ_PRECISION();
    if (!(field->sizes & size)) {
        if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        FIELD_PRECISION();
    }
    g_precision = size;
    return 0;
}

int SHC_CDECL fill_double_register(const asmsh_operand_field *field,
                                   asmsh_expression *expression,
                                   asmsh_operand_node *out, int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_DOUBLE_REGISTER) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_pair_register(const asmsh_operand_field *field,
                                 asmsh_expression *expression,
                                 asmsh_operand_node *out, int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_PAIR_REGISTER) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_vector_register(const asmsh_operand_field *field,
                                   asmsh_expression *expression,
                                   asmsh_operand_node *out, int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_VECTOR_REGISTER) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL fill_matrix(const asmsh_operand_field *field,
                          asmsh_expression *expression, asmsh_operand_node *out,
                          int count)
{
    asmsh_expression *operand;

    (void)field;
    (void)count;
    operand = expression;
    if (operand->kind == EXPR_MATRIX) {
        SET_REGISTER(out, operand);
        return 0;
    } else {
        return OPERAND_REFUSED;
    }
}

int SHC_CDECL require_precision(const asmsh_operand_field *field,
                                asmsh_expression *expression, int count)
{
    char size;
    char letter;
    const asmsh_suffix *suffix;
    int i;

    (void)expression;
    (void)count;
    READ_PRECISION();
    if (!(field->sizes & size)) {
        // A size here is one of the two precisions, so the originals'
        // second report can't be made.
        if (size == PRECISION_SINGLE || size == PRECISION_DOUBLE) {
            report_error(ASMSH_FLOATING_POINT_REGISTER_MISMATCH, NULL);
            return OPERAND_REPORTED;
        } else if (size) {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        FIELD_PRECISION();
    }
    g_precision = size;
    return 0;
}
