// The start of .REG's and .FREG's handlers, whose contracts are in
// asmsh_directive.h: check the label, clear reg_mask, read the operand, a
// name alone or in parentheses, and look the name up into lookup and dest.
// A refusal returns from the handler.
#define REFUSE_OPERAND()                                                       \
    {                                                                          \
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);           \
        return;                                                                \
    }

g_row_flags = 0;
if (!g_has_label) {
    report_error(ASMSH_SYMBOL_NOT_FOUND, NULL);
    return;
} else if (g_label_local == 1) {
    report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
    return;
}
reg_mask.high = 0;
reg_mask.low = 0;
read_operand_field(1);
if (g_field_status || !g_field_length) {
    REFUSE_OPERAND()
}
source = g_field_text;
remaining = g_field_length;
if (*source != '(') {
    need_close = 0;
} else {
    need_close = 1;
    source++;
    if (!--remaining) {
        REFUSE_OPERAND()
    }
}
for (;;) {
    if (*source != ' ' && *source != '\t') {
        operand_name = source;
        length = 0;
        break;
    } else {
        source++;
        if (!--remaining) {
            REFUSE_OPERAND()
        }
    }
}
for (;;) {
    if (*source == ')' || *source == ' ' || *source == '\t') {
        if (!length) {
            REFUSE_OPERAND()
        }
        if (*source == ')' && !need_close) {
            REFUSE_OPERAND()
        }
        break;
    } else {
        length++;
        source++;
        if (!--remaining) {
            if (!need_close) {
                break;
            } else {
                REFUSE_OPERAND()
            }
        }
    }
}
if (remaining > 0) {
    for (;;) {
        if (*source != ' ' && *source != '\t') {
            if (*source == ')') {
                if (!need_close) {
                    REFUSE_OPERAND()
                }
                if (remaining - 1) {
                    REFUSE_OPERAND()
                }
                break;
            } else {
                REFUSE_OPERAND()
            }
        } else {
            source++;
            if (!--remaining) {
                if (!need_close) {
                    break;
                } else {
                    REFUSE_OPERAND()
                }
            }
        }
    }
}
flags = read_symbol_name(operand_name, length, &given_name);
if (flags & NAME_BAD) {
    report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202, operand_name);
    return;
} else if (flags & NAME_LOCAL) {
    report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
    return;
} else if (flags & NAME_TRUNCATED) {
    report_error(ASMSH_SYMBOL_NAME_TOO_LONG, operand_name);
}
lookup = lookup_symbol(LOOKUP_REFER, &given_name, &dest);
#undef REFUSE_OPERAND
