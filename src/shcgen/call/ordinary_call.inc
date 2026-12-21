// The body of prepare_ordinary_call, which prepare_call_node has in itself in
// R10. The includer declares call, callee, args, desc, type_bits, ea_kind and
// type_class, and sets callee and args.
//
// A struct result whose value is used, with no destination and no push, gets a
// frame slot here. So does a ?: arm's bound for a register.
// prepare_argument_list_node makes room for a discarded or pushed struct.

// The originals keep the dest's mode in ea_kind and test it against 0 before
// SHC_EA_REG. With the second test alone, VC4.1's prepare_ordinary_call has
// 771 bytes, not 804, in R26. VC6's function has 816, not 817.
if ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT) {
    if ((call->parent != 0 && call->parent->op == SHCGEN_IL_COND &&
         (ea_kind =
              (unsigned char)(call->desc->dest.type & SHC_EA_MODE_MASK)) != 0 &&
         ea_kind == SHC_EA_REG) ||
        (call->desc->usage != SHCGEN_USE_DISCARD &&
         (call->desc->eval_flags & SHCGEN_PUSH_RESULT) == 0 &&
         (call->desc->dest.type & SHC_EA_MODE_MASK) == 0)) {
        allocate_temp_frame_slot(call, call->val, &call->desc->value);
    }
}
// desc is callee->desc here, and args->desc below. The originals still store
// each fpref_regs through the node. Through desc, VC4.1's
// prepare_ordinary_call has 767 bytes, not 804, in R26. VC6's function has
// 816, not 817.
SHCGEN_BEGIN_OPERAND(callee->desc, call->desc);
desc = callee->desc;
if (desc->pref_regs == 0 && desc->fpref_regs == 0) {
    desc->pref_regs = call->desc->pref_regs;
    callee->desc->fpref_regs = call->desc->fpref_regs;
}
prepare_node(callee);
SHCGEN_BEGIN_OPERAND(args->desc, callee->desc);
desc = args->desc;
if (desc->pref_regs == 0 && desc->fpref_regs == 0) {
    desc->pref_regs = call->desc->pref_regs;
    args->desc->fpref_regs = call->desc->fpref_regs;
}
prepare_node(args);
type_bits = (unsigned char)(call->type & SHCGEN_TY_BASE_MASK);
if (type_bits != SHCGEN_TY_VOID) {
    // From R26 on, an SH-4 returns a double in DR0. Any other double comes
    // back through the result's address. A float comes back in R0 without an
    // FPU.
    if (SHCGEN_DOUBLE_IN_REGS(g_request) && type_bits == SHCGEN_TY_DOUBLE) {
        fill_ea(&call->desc->value, SHC_EA_REG, SHC_REG_DR0, -1, 0, 0, 0);
        call->desc->fbusy_regs |= SHCGEN_DR_PAIR_BITS(SHC_REG_DR0);
        g_used_fpr_mask |= call->desc->fbusy_regs;
        call->desc->ftemp_regs |= SHCGEN_DR_PAIR_BITS(SHC_REG_DR0);
        call->desc->opnd_class = SHCGEN_OPND_TEMP;
    } else if (SHCGEN_FPU_LEVEL() != 0 && type_bits == SHCGEN_TY_FLOAT) {
        fill_ea(&call->desc->value, SHC_EA_REG, SHC_REG_FR0, -1, 0, 0, 0);
        call->desc->fbusy_regs |= SHCGEN_FR0_MASK;
        g_used_fpr_mask |= call->desc->fbusy_regs;
        call->desc->ftemp_regs |= SHCGEN_FR0_MASK;
        call->desc->opnd_class = SHCGEN_OPND_TEMP;
    } else {
        type_class = (unsigned char)(call->type & SHCGEN_TY_KIND_MASK);
        if (type_class != SHCGEN_TY_INTEGER &&
            type_class != SHCGEN_TY_POINTER && type_bits != SHCGEN_TY_FLOAT) {
            call->desc->opnd_class = SHCGEN_OPND_OTHER;
        } else {
            fill_ea(&call->desc->value, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
            call->desc->busy_regs |= SHCGEN_R0_MASK;
            g_used_gpr_mask |= call->desc->busy_regs;
            call->desc->temp_regs |= SHCGEN_R0_MASK;
            call->desc->opnd_class = SHCGEN_OPND_TEMP;
        }
    }
}
// The registers the call clobbers become its temporaries. A discarded
// assignment of the call's struct, or of a double it returns through
// memory, takes them instead.
if (call->parent != 0 && call->parent->op == SHCGEN_IL_ASSIGN &&
    call->parent->desc->usage == SHCGEN_USE_DISCARD &&
    ((call->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
     SHCGEN_INDIRECT_DOUBLE(call))) {
    call->parent->desc->temp_regs |= SHCGEN_CALL_GPRS;
    SHCGEN_CALL_FPR_MASK(call->parent->desc->ftemp_regs) |=
        (unsigned short)SHCGEN_CALL_FPRS(g_request->extra_reg);
} else {
    call->desc->temp_regs |= SHCGEN_CALL_GPRS;
    SHCGEN_CALL_FPR_MASK(call->desc->ftemp_regs) |=
        (unsigned short)SHCGEN_CALL_FPRS(g_request->extra_reg);
}
g_used_gpr_mask |= SHCGEN_CALL_GPRS;
SHCGEN_CALL_FPR_MASK(g_used_fpr_mask) |=
    (unsigned short)SHCGEN_CALL_FPRS(g_request->extra_reg);
invalidate_register_contents(SHCGEN_CALL_CACHE_MASK);
g_r0_used = 1;
