// literal_record.inc's two passes share these cases. A case counts in
// literal_bytes the size of a literal rec needs that the tables lack. Under
// POOL_INSERT, the second pass, a case can also add the literal or leave it
// in pending_ea for literal_record.inc.

// RESERVE_WORD_LITERAL counts a word literal. The first pass also sets
// s_pool_segment_has_word, so the split test that follows uses a word
// load's reach. The second pass sets pending_ea for literal_record.inc to
// add.
#ifdef POOL_INSERT
#define RESERVE_WORD_LITERAL()                                                 \
    do {                                                                       \
        literal_bytes = 2;                                                     \
        pending_ea = rec->first.operand;                                       \
    } while (0)
#else
#define RESERVE_WORD_LITERAL()                                                 \
    do {                                                                       \
        literal_bytes = 2;                                                     \
        s_pool_segment_has_word = 1;                                           \
    } while (0)
#endif

// A MOVI of a symbol's displacement from the GBR base takes no literal when
// get_displacement_gbr_bits gives SHCGEN_ATTR_GBR_BASE, whatever its addend. A
// MOVA_PC of such a displacement takes a word literal, and so does a MOVI for
// which get_displacement_gbr_bits gives SHCGEN_ATTR_GBR_BASE1.
case SHC_OP_MOVA_PC:
case SHC_OP_MOVI:
// From R28, VC4's first pass tests opcode for a MOVI. R10's second pass tests
// op. decide_literal_pool_placement's locals say why.
#if SHC_VC4 && SHC_RELEASE >= 5028 && !defined(POOL_INSERT)
if (opcode == SHC_OP_MOVI) {
#elif SHC_RELEASE == 5010 && defined(POOL_INSERT)
if (op == SHC_OP_MOVI) {
#else
if (rec->op == SHC_OP_MOVI) {
#endif
    if ((rec->first.operand->labels == 0 && rec->first.operand->disp >= -128 &&
         rec->first.operand->disp <= 127) ||
        get_displacement_gbr_bits(rec->first.operand->labels) ==
            SHCGEN_ATTR_GBR_BASE) {
        break;
    }
}
if (rec->op == SHC_OP_MOVI && rec->first.operand->labels == 0 &&
    rec->first.operand->disp >= -32768 && rec->first.operand->disp <= 32767) {
#if SHC_RELEASE >= 5101
    // Under SHCGEN_ASM_BUILD_IMMEDIATE, SHCASM builds a 16-bit
    // number from immediates, and no literal holds it. A symbol's
    // word still needs a literal, for its relocation.
    if ((SHCGEN_ASM_FLAGS_HI(g_stage_request) & SHCGEN_ASM_BUILD_IMMEDIATE) !=
        0) {
        break;
    }
#endif
    if (FIND_LITERAL(&s_word_literal_table, rec->first.operand->disp,
                     rec->first.operand->labels) == 0) {
        RESERVE_WORD_LITERAL();
    }
} else {
    // is_word_symbol_literal reads no addend, so an ABS16 symbol
    // takes a word literal whatever its disp.
    if (is_word_symbol_literal(rec->first.operand->disp,
                               rec->first.operand->labels) == 0 &&
        get_displacement_gbr_bits(rec->first.operand->labels) == 0) {
        if (FIND_LITERAL(&s_long_literal_table, rec->first.operand->disp,
                         rec->first.operand->labels) == 0) {
            literal_bytes = 4;
#ifdef POOL_INSERT
            pending_ea = rec->first.operand;
#endif
        }
    } else {
        if (FIND_LITERAL(&s_word_literal_table, rec->first.operand->disp,
                         rec->first.operand->labels) == 0) {
            RESERVE_WORD_LITERAL();
        }
    }
}
break;
#undef RESERVE_WORD_LITERAL

// MOV_LOC's and MOVA_LC's literals are frame offsets, which SHCASM
// turns into SP displacements, and s_frame_offset_literal_table keeps
// them apart. A MOV_LOC store has its frame slot in the second operand,
// and a load in the first.
case SHC_OP_MOV_LOC:
if (FIND_LITERAL(&s_frame_offset_literal_table,
                 MOV_LOC_IS_STORE(rec) ? rec->second.operand->disp
                                       : rec->first.operand->disp,
                 MOV_LOC_IS_STORE(rec) ? rec->second.operand->labels
                                       : rec->first.operand->labels) == 0) {
    literal_bytes = 4;
#ifdef POOL_INSERT
    if (MOV_LOC_IS_STORE(rec)) {
        pending_ea = rec->second.operand;
    } else {
        pending_ea = rec->first.operand;
    }
#endif
}
break;
case SHC_OP_MOVA_LC:
if (FIND_LITERAL(&s_frame_offset_literal_table, rec->first.operand->disp,
                 rec->first.operand->labels) == 0) {
    literal_bytes = 4;
#ifdef POOL_INSERT
    pending_ea = rec->first.operand;
#endif
}
break;

// These cases take the records whose operand is a label: CALL, JUMP, JUMPT,
// JUMPF and MOVA_FC. Without PIC the literal is the label's address. The
// literal is then a word where label_uses_abs16 accepts the symbol, and a long
// elsewhere. Under PIC the literal is always a long. POOL_REF is the pass's own
// temporary node, probe_ref or insert_ref. Only the first pass has a JUMP case:
// JUMP ends the segment, so its literal belongs to the pool it closes, not to
// the next segment's tables.
#ifdef POOL_INSERT
#define POOL_REF insert_ref
#else
#define POOL_REF probe_ref
#endif
case SHC_OP_CALL:
#ifndef POOL_INSERT
case SHC_OP_JUMP:
#endif
case SHC_OP_JUMPT:
case SHC_OP_JUMPF:
case SHC_OP_MOVA_FC:
POOL_REF = (shcgen_label_ref *)alloc_zeroed((int)sizeof(*POOL_REF));
// Only the first pass has target_label, as VC4.1 needs for R26's original.
#ifdef POOL_INSERT
POOL_REF->lab0 = rec->first.operand->labels->lab0;
if (g_stage_request->pic == 0) {
    if (label_uses_abs16(POOL_REF->lab0) == 0) {
#else
target_label = rec->first.operand->labels->lab0;
POOL_REF->lab0 = target_label;
if (g_stage_request->pic == 0) {
    if (label_uses_abs16(target_label) == 0) {
#endif
        if (FIND_LITERAL(&s_long_literal_table, 0, POOL_REF) == 0) {
            literal_bytes = 4;
#ifdef POOL_INSERT
            ADD_LITERAL(&s_long_literal_table, 0, POOL_REF);
#endif
        }
    } else {
        if (FIND_LITERAL(&s_word_literal_table, 0, POOL_REF) == 0) {
            literal_bytes = 2;
#ifdef POOL_INSERT
            ADD_LITERAL(&s_word_literal_table, 0, POOL_REF);
#else
            s_pool_segment_has_word = 1;
#endif
        }
    }
} else {
    // Under PIC each lookup gives the literal the lab1
    // -s_literal_label_serial, which then advances. The first
    // lookup's lab1 is SHC_LABEL_GBR_BASE, a GBR displacement's.
    // Neither pass adds the literal. A lookup that finds a match
    // reports SHCGEN_MSG_SHARED_PIC_LITERAL, which ends the run.
    POOL_REF->lab1 = (short)(-s_literal_label_serial);
    s_literal_label_serial++;
    if (FIND_LITERAL(&s_long_literal_table,
                     (rec->op == SHC_OP_MOVA_FC) ? 0 : -4, POOL_REF) == 0) {
        literal_bytes = 4;
    } else {
        report_compiler_message(0, 0, SHCGEN_MSG_SHARED_PIC_LITERAL, 0, 0);
    }
}
pool_free(POOL_REF, (int)sizeof(*POOL_REF));
break;
#undef POOL_REF

case SHC_OP_FMOV_IMM:
if (FIND_LITERAL(&s_long_literal_table, rec->first.operand->disp, 0) == 0) {
    literal_bytes = 4;
#ifdef POOL_INSERT
    pending_ea = rec->first.operand;
#endif
}
break;
#if SHC_RELEASE == 5010
case SHC_OP_FMUL:
case SHC_OP_FDIV:
if ((SHCGEN_ASM_FLAGS_LO(g_stage_request) & SHCGEN_ASM_EXPAND_FLOAT_OPS) != 0 &&
    FIND_LITERAL(&s_long_literal_table, FLOAT_SIXTEEN, 0) == 0) {
    literal_bytes = 4;
#ifdef POOL_INSERT
    ADD_LITERAL(&s_long_literal_table, FLOAT_SIXTEEN, 0);
#endif
}
break;
#else
case SHC_OP_FPRSET:
lit_val = FPRSET_MASK(rec->flg);
if (FIND_LITERAL(&s_long_literal_table, lit_val, 0) == 0) {
#ifdef POOL_INSERT
    // The second pass adds 4 where the other cases set it. An
    // FPSCR mask new to the tables counts 8 bytes, 4 in each pass.
    // A mask the tables already hold counts 0, or 4 when a split
    // between the passes empties them.
    literal_bytes += 4;
    ADD_LITERAL(&s_long_literal_table, lit_val, 0);
#else
    literal_bytes = 4;
#endif
}
break;
#endif
