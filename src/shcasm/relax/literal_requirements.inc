// The cases of a switch on the opcode of rec, for the literals its code loads.
// A literal that its table already holds costs nothing.
//
// decide_literal_pool_placement includes this twice. The first time adds the
// new literals' bytes to literal_length and sets g_lit_curr_has_word for a
// word. With COMMIT_LITERALS defined, literal_length is counted afresh and the
// literals join their tables. An operand's literal waits in new_operand, for
// the caller to add.
#ifdef COMMIT_LITERALS
#define COUNT_BYTES(bytes) (literal_length = (bytes))
#define NEW_WORD(value, labels)                                                \
    (literal_length = 2,                                                       \
     add_pool_literal(&g_word_literal_table, (value), (labels)))
#define NEW_LONG(value, labels)                                                \
    (literal_length = 4,                                                       \
     add_pool_literal(&g_long_literal_table, (value), (labels)))
#define NEW_OPERAND_WORD(operand) (literal_length = 2, new_operand = (operand))
#define NEW_OPERAND_LONG(operand) (literal_length = 4, new_operand = (operand))
#else
#define COUNT_BYTES(bytes) (literal_length += (bytes))
#define NEW_WORD(value, labels) (literal_length += 2, g_lit_curr_has_word = 1)
#define NEW_LONG(value, labels) (literal_length += 4)
#define NEW_OPERAND_WORD(operand) NEW_WORD(0, 0)
#define NEW_OPERAND_LONG(operand) NEW_LONG(0, 0)
#endif

// A displacement takes a word where it fits 16 bits. One of 32768 or 32769
// shortens the span as a word does, though it takes a longword.
#define COUNT_DISPLACEMENT()                                                   \
    do {                                                                       \
        if (frame_distance <= 32767 && frame_distance >= -32768) {             \
            COUNT_BYTES(2);                                                    \
        } else {                                                               \
            COUNT_BYTES(4);                                                    \
        }                                                                      \
        if (frame_distance <= 32769 && frame_distance >= -32768) {             \
            g_lit_curr_has_word = 1;                                           \
        }                                                                      \
    } while (0)

// Under pic a literal subtracts a label of its own, so no table can hold it
// yet, and none keeps it.
#define COUNT_PIC_LITERAL(addend)                                              \
    do {                                                                       \
        address->sym2 = (short)(-g_literal_label_serial);                      \
        g_literal_label_serial++;                                              \
        if (find_pool_literal(&g_long_literal_table, (addend), address) ==     \
            0) {                                                               \
            COUNT_BYTES(4);                                                    \
        } else {                                                               \
            report_message_at_source_line(0, 0, SHCASM_MSG_SHARED_PIC_LITERAL, \
                                          0, 0);                               \
        }                                                                      \
    } while (0)

// An exit frees its frame with ADD #imm,R15 or a literal.
#define COUNT_EXIT_ADJUSTMENT()                                                \
    do {                                                                       \
        frame_distance = SHCASM_SIZED_FUNCTION.exit_sp_adjust +                \
                         SHCASM_SIZED_FUNCTION.frame_size;                     \
        if (frame_distance <= 127 && frame_distance >= -128) {                 \
        } else if (SHCASM_FITS_WORD(frame_distance)) {                         \
            if (find_pool_literal(&g_word_literal_table, frame_distance, 0) == \
                0) {                                                           \
                NEW_WORD(frame_distance, 0);                                   \
            }                                                                  \
        } else {                                                               \
            if (find_pool_literal(&g_long_literal_table, frame_distance, 0) == \
                0) {                                                           \
                NEW_LONG(frame_distance, 0);                                   \
            }                                                                  \
        }                                                                      \
    } while (0)

case SHC_OP_ENTER:
// A new stack is a constant, or a variable's address unless GBR reaches it.
// Then the frame needs -frame_size, unless ADD #imm,R15 takes it.
#ifdef COMMIT_LITERALS
literal_length = 0;
#endif
if (SHCASM_SWITCHES_STACK(SHCASM_SIZED_FUNCTION)) {
    if ((SHCASM_SIZED_FUNCTION.flags & SHC_AUX_SP_MASK) == SHC_AUX_SP_INTEGER) {
        stack_address = SHCASM_SIZED_FUNCTION.u10.int_val;
        if (SHCASM_FITS_BYTE(stack_address)) {
        } else if (SHCASM_FITS_WORD(stack_address)) {
            if (find_pool_literal(&g_word_literal_table, stack_address, 0) ==
                0) {
                NEW_WORD(stack_address, 0);
            }
        } else {
            if (find_pool_literal(&g_long_literal_table, stack_address, 0) ==
                0) {
                NEW_LONG(stack_address, 0);
            }
        }
    } else {
        address = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
        address->sym1 = SHCASM_SIZED_FUNCTION.u10.sym_id;
        address->sym2 = 0;
        if (get_symbol_attribute_bits(address->sym1) == SHCASM_SYM_ATTR_G0 ||
            (get_symbol_attribute_bits(address->sym1) != 0 &&
             (SHCASM_SIZED_FUNCTION.flags & SHC_AUX_SP_MASK) ==
                 SHC_AUX_SP_SYMBOL)) {
        } else if (symbol_address_is_abs16(address->sym1) == 0) {
            if (find_pool_literal(&g_long_literal_table, 0, address) == 0) {
                NEW_LONG(0, address);
            }
        } else {
            if (find_pool_literal(&g_word_literal_table, 0, address) == 0) {
                NEW_WORD(0, address);
            }
        }
        pool_free(address, sizeof(shcasm_label_ref));
    }
}
frame_distance = SHCASM_SIZED_FUNCTION.frame_size;
if (frame_distance >= -127 && frame_distance <= 128) {
} else if (frame_distance <= 32768 && frame_distance >= -32767) {
    if (find_pool_literal(&g_word_literal_table, -frame_distance, 0) == 0) {
        literal_length += 2;
#ifdef COMMIT_LITERALS
        add_pool_literal(&g_word_literal_table, -frame_distance, 0);
#else
        g_lit_curr_has_word = 1;
#endif
    }
} else {
    if (find_pool_literal(&g_long_literal_table, -frame_distance, 0) == 0) {
        literal_length += 4;
#ifdef COMMIT_LITERALS
        add_pool_literal(&g_long_literal_table, -frame_distance, 0);
#endif
    }
}
break;

#ifndef COMMIT_LITERALS
case SHC_OP_EXIT:
COUNT_EXIT_ADJUSTMENT();
break;

case SHC_OP_RETURN:
// A jump to a shared exit takes its address as a longword, and never as a
// word.
if (count_saved_registers((short)g_current_aux_index) >=
    SHCASM_SHARED_EXIT_REGISTERS) {
    address = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
    address->sym1 = rec->u1.op1->labels->sym1;
    if (g_request_copy->pic == 0) {
        if (find_pool_literal(&g_long_literal_table, 0, address) == 0) {
            NEW_LONG(0, address);
        }
    } else {
        COUNT_PIC_LITERAL(-4);
    }
    pool_free(address, sizeof(shcasm_label_ref));
} else {
    COUNT_EXIT_ADJUSTMENT();
}
break;
#endif

case SHC_OP_MOVA_PC:
case SHC_OP_MOVI:
// A MOVI of a signed byte, or of a GBR offset in $G0, needs no literal.
if (SHCASM_OPCODE(rec) == SHC_OP_MOVI &&
    ((rec->u1.op1->labels == 0 && SHCASM_FITS_BYTE(rec->u1.op1->offset)) ||
     get_gbr_symbol_attribute_bits(rec->u1.op1->labels) ==
         SHCASM_SYM_ATTR_G0)) {
} else if (SHCASM_OPCODE(rec) == SHC_OP_MOVI && rec->u1.op1->labels == 0 &&
           SHCASM_FITS_WORD(rec->u1.op1->offset)) {
    if (find_pool_literal(&g_word_literal_table, rec->u1.op1->offset,
                          rec->u1.op1->labels) == 0) {
        NEW_OPERAND_WORD(rec->u1.op1);
    }
} else if (is_word_symbol_literal(rec->u1.op1->offset, rec->u1.op1->labels) ==
               0 &&
           get_gbr_symbol_attribute_bits(rec->u1.op1->labels) == 0) {
    if (find_pool_literal(&g_long_literal_table, rec->u1.op1->offset,
                          rec->u1.op1->labels) == 0) {
        NEW_OPERAND_LONG(rec->u1.op1);
    }
} else {
    if (find_pool_literal(&g_word_literal_table, rec->u1.op1->offset,
                          rec->u1.op1->labels) == 0) {
        NEW_OPERAND_WORD(rec->u1.op1);
    }
}
break;

case SHC_OP_MOV_LOC:
frame_distance =
    frame_offset_to_sp_displacement(SLOT_FIELD(rec, offset), rec->stack_adj);
if (frame_distance <= 127 && frame_distance >= -128) {
    break;
}
if (find_pool_literal(&g_disp_literal_table, SLOT_FIELD(rec, offset),
                      SLOT_FIELD(rec, labels)) == 0) {
    COUNT_DISPLACEMENT();
#ifdef COMMIT_LITERALS
    if (rec->flags2 & SHCASM_MOV_LOC_STORE) {
        new_operand = rec->u2.op2;
    } else {
        new_operand = rec->u1.op1;
    }
#endif
}
break;

case SHC_OP_MOVA_LC:
frame_distance =
    frame_offset_to_sp_displacement(rec->u1.op1->offset, rec->stack_adj);
if (frame_distance <= 127 && frame_distance >= -128) {
    break;
}
if (find_pool_literal(&g_disp_literal_table, rec->u1.op1->offset,
                      rec->u1.op1->labels) == 0) {
    COUNT_DISPLACEMENT();
#ifdef COMMIT_LITERALS
    new_operand = rec->u1.op1;
#endif
}
break;

case SHC_OP_CALL:
#ifndef COMMIT_LITERALS
case SHC_OP_JUMP:
#endif
case SHC_OP_JUMPT:
case SHC_OP_JUMPF:
case SHC_OP_MOVA_FC:
address = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
address->sym1 = rec->u1.op1->labels->sym1;
if (g_request_copy->pic == 0) {
    if (symbol_address_is_abs16(address->sym1) == 0) {
        if (find_pool_literal(&g_long_literal_table, 0, address) == 0) {
            NEW_LONG(0, address);
        }
    } else {
        if (find_pool_literal(&g_word_literal_table, 0, address) == 0) {
            NEW_WORD(0, address);
        }
    }
} else {
    COUNT_PIC_LITERAL((SHCASM_OPCODE(rec) == SHC_OP_MOVA_FC) ? 0 : -4);
}
pool_free(address, sizeof(shcasm_label_ref));
break;

case SHC_OP_FMOV_IMM:
if (find_pool_literal(&g_long_literal_table, rec->u1.op1->offset, 0) == 0) {
    NEW_OPERAND_LONG(rec->u1.op1);
}
break;

case SHC_OP_FPRSET:
if ((rec->flags & SHC_SIZE_MASK) != SHCASM_SIZE_QUAD) {
    precision_bits = (int)SHCASM_FPSCR_CLEAR_PR_SZ;
} else {
    precision_bits = SHCASM_FPSCR_PR;
}
if (find_pool_literal(&g_long_literal_table, precision_bits, 0) == 0) {
    // The second count adds to the first here, so a new mask counts as 8
    // bytes.
    literal_length += 4;
#ifdef COMMIT_LITERALS
    add_pool_literal(&g_long_literal_table, precision_bits, 0);
#endif
}
break;

#undef COUNT_BYTES
#undef NEW_WORD
#undef NEW_LONG
#undef NEW_OPERAND_WORD
#undef NEW_OPERAND_LONG
#undef COUNT_DISPLACEMENT
#undef COUNT_PIC_LITERAL
#undef COUNT_EXIT_ADJUSTMENT
