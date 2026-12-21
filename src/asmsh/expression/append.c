// The terms the assembler appends to an operand of its own: the location,
// a constant and the operators that make a displacement.
#include "asmsh_expression.h"

short SHC_CDECL append_location(asmsh_expression *out)
{
    asmsh_term entry;

    ensure_current_section();
    entry.type = TERM_VALUE;
    entry.subtype = EXPRESSION_PLAIN;
    if ((g_section->flags & SECTION_LOCATED) ||
        (g_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
        entry.flags = 0;
    } else {
        entry.flags = VALUE_LOCATION;
    }
    entry.kind = ATOM_LOCATION;
    entry.mode = 0;
    entry.width = 4;
    entry.value.high = g_location.high;
    entry.value.low = g_location.low;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    if (!out->count) {
        out->first = g_current_term;
    }
    out->count++;
    return 0;
}

short SHC_CDECL append_subtract(asmsh_expression *out)
{
    asmsh_term entry;

    entry.type = TERM_OPERATOR;
    entry.subtype = EXPRESSION_PLAIN;
    entry.flags = 0;
    entry.kind = 0;
    entry.mode = 0;
    entry.width = 1;
    entry.value.high = 0;
    entry.value.low = OP_SUBTRACT;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    if (!out->count) {
        out->first = g_current_term;
    }
    out->count++;
    return 0;
}

short SHC_CDECL append_shift_right_2(asmsh_expression *out)
{
    asmsh_term entry;

    entry.type = TERM_OPERATOR;
    entry.subtype = EXPRESSION_PLAIN;
    entry.flags = 0;
    entry.kind = 0;
    entry.mode = 0;
    entry.width = 1;
    entry.value.high = 0;
    entry.value.low = OP_SHIFT_RIGHT_2;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    out->count++;
    return 0;
}

short SHC_CDECL append_shift_left_2(asmsh_expression *out)
{
    asmsh_term entry;

    entry.type = TERM_OPERATOR;
    entry.subtype = EXPRESSION_PLAIN;
    entry.flags = 0;
    entry.kind = 0;
    entry.mode = 0;
    entry.width = 1;
    entry.value.high = 0;
    entry.value.low = OP_SHIFT_LEFT_2;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    out->count++;
    return 0;
}

short SHC_CDECL append_constant(asmsh_expression *out, unsigned int value)
{
    asmsh_term entry;

    entry.type = TERM_VALUE;
    entry.subtype = EXPRESSION_PLAIN;
    entry.flags = 0;
    entry.kind = ATOM_BINARY;
    entry.mode = 0;
    entry.width = 4;
    entry.value.high = 0;
    entry.value.low = value;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    out->count++;
    return 0;
}

short SHC_CDECL append_add(asmsh_expression *out)
{
    asmsh_term entry;

    entry.type = TERM_OPERATOR;
    entry.subtype = EXPRESSION_PLAIN;
    entry.flags = 0;
    entry.kind = 0;
    entry.mode = 0;
    entry.width = 1;
    entry.value.high = 0;
    entry.value.low = OP_ADD;
    entry.tail.status = 0;
    if (append_term(&entry)) {
        out->status |= STATUS_NO_MEMORY;
        return STATUS_NO_MEMORY;
    }
    out->count++;
    return 0;
}
