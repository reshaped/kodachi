// The division and remainder cases of is_immediate_operand's switch, which
// each compiler needs at a place of its own.
case IL_DIV:
case IL_A_DIV:
if ((parent->type & TY_UNSIGNED) == 0 && op_pos == 2 && val == 2) {
    immediate = 1;
}
break;

// A remainder by a power of two up to 64 stays inline.
case IL_MOD:
case IL_A_MOD:
// VC6 builds the originals of R04 and later only with the type read as a char
// here: without the cast, 10 of is_immediate_operand's 1017 bytes differ.
// VC4.1 builds from either.
nterms =
    count_shift_add_terms(terms, val, ((char)parent->type & TY_UNSIGNED) == 0);
if (nterms == 1 && val >= 0 && val <= 127 && op_pos == 2) {
    immediate = 1;
} else {
    immediate = 0;
}
break;
