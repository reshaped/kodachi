// These records load a symbol address. Each PIC load gets a fresh
// long literal and no table entry. The second pass enters other
// literals here, except for JUMP which already closed the span.
case SHC_OP_CALL:
#ifndef COMMIT_LITERALS
case SHC_OP_JUMP:
#endif
case SHC_OP_JUMPT:
case SHC_OP_JUMPF:
case SHC_OP_MOVA_FC:
label = alloc_zeroed(sizeof(*label));
label->lab0 = rec->u1.ea1->labels->lab0;
if (g_driver_info_dup->pic == 0) {
    if (!label_uses_abs16(label->lab0)) {
        if (!HAS_LONG(0, label)) {
            new_bytes = 4;
#ifdef COMMIT_LITERALS
            ADD_LONG(0, label);
#endif
        }
    } else if (!HAS_WORD(0, label)) {
#ifdef COMMIT_LITERALS
        new_bytes = 2;
        ADD_WORD(0, label);
#else
        COUNT_WORD();
#endif
    }
} else {
    COUNT_PIC_LITERAL((rec->op == SHC_OP_MOVA_FC) ? 0 : -4);
}
pool_free(label, sizeof(*label));
break;
