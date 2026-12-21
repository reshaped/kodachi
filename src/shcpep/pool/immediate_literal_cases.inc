// A MOVI with a signed byte immediate or a marked symbol of kind 1
// takes no literal. The second pass leaves the other MOVI and MOVA_PC
// operands in pending when their table needs a new entry.
case SHC_OP_MOVA_PC:
case SHC_OP_MOVI:
if (rec->op == SHC_OP_MOVI) {
    if (rec->u1.ea1->labels == 0 && rec->u1.ea1->disp >= -128 &&
        rec->u1.ea1->disp <= 127) {
        break;
    }
    if (get_marked_symbol_kind(rec->u1.ea1->labels) == 1) {
        break;
    }
}
if (rec->op == SHC_OP_MOVI && rec->u1.ea1->labels == 0 &&
    rec->u1.ea1->disp >= -32768 && rec->u1.ea1->disp <= 32767) {
    if (!BUILD_WORD && !HAS_WORD(rec->u1.ea1->disp, rec->u1.ea1->labels)) {
#ifdef COMMIT_LITERALS
        new_bytes = 2;
        pending = rec->u1.ea1;
#else
        COUNT_WORD();
#endif
    }
} else if (is_word_symbol_literal(rec->u1.ea1->disp, rec->u1.ea1->labels) ||
           get_marked_symbol_kind(rec->u1.ea1->labels)) {
    if (!HAS_WORD(rec->u1.ea1->disp, rec->u1.ea1->labels)) {
#ifdef COMMIT_LITERALS
        new_bytes = 2;
        pending = rec->u1.ea1;
#else
        COUNT_WORD();
#endif
    }
} else if (!HAS_LONG(rec->u1.ea1->disp, rec->u1.ea1->labels)) {
    new_bytes = 4;
#ifdef COMMIT_LITERALS
    pending = rec->u1.ea1;
#endif
}
break;
