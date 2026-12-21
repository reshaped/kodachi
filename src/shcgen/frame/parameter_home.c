#include "shcgen_frame.h"
#include "shcgen_reg_choice.h"

// Mark a parameter's move to a frame slot or a register. Both macros leave
// SHCGEN_PARAM_IN_REG, which says where the argument arrives. VC4 builds
// assign_parameter_home as the originals do only while each macro stores the
// state twice.
#define TRANSFER_TO_FRAME(state)                                               \
    ((state) |= SHCGEN_PARAM_TRANSFER,                                         \
     (state) &= (unsigned char)~SHCGEN_PARAM_REG_HOME)
#define TRANSFER_TO_REGISTER(state)                                            \
    ((state) |= SHCGEN_PARAM_TRANSFER, (state) |= SHCGEN_PARAM_REG_HOME)

// The parameter's symbol.
#define PARAM g_symbol_table[SHCGEN_ABS_INDEX((int)blk->symno[slot])]
// FIND_PARAM and READ_TYPE come before the uses of FOUND and TYPE. VC4.1 builds
// the releases up to R03 only with the symbol's index and type held in locals
// there. VC6 builds the later ones only with both read again at each use.
#if SHC_VC4
#define FIND_PARAM() (param = SHCGEN_ABS_INDEX((int)blk->symno[slot]))
#define FOUND g_symbol_table[param]
#define READ_TYPE(symbol) (type = (symbol).type)
#define TYPE type
#else
#define FIND_PARAM() ((void)0)
#define FOUND PARAM
#define READ_TYPE(symbol) ((void)0)
#define TYPE PARAM.type
#endif
#define TYPE_BASE (TYPE & SHCGEN_TY_BASE_MASK)
// Whether a GPR can hold the parameter and a callee-saved one is free.
#define CAN_USE_GPR_HOME()                                                     \
    (((TYPE & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||                     \
      TYPE_BASE == SHCGEN_TY_FLOAT || TYPE_BASE == SHCGEN_TY_POINTER) &&       \
     !(SHCGEN_FPU_LEVEL() != 0 && TYPE_BASE == SHCGEN_TY_FLOAT) &&             \
     ((short)g_used_gpr_mask & SHCGEN_CALLEE_GPR_MASK) !=                      \
         SHCGEN_CALLEE_GPR_MASK)

void SHC_CDECL assign_parameter_home(shcgen_param_block *blk, short slot,
                                     signed char release_reg, shcgen_node *func)
{
#if SHC_VC4
    int param;
    unsigned char type;
#endif
    unsigned int callee_fprs;

    if ((SHCGEN_NODE_SYMBOL(func).sym_flags & SHCGEN_SYMFLAG_INLINE_ASM) == 0) {
        if (g_request->optimize == 0 || g_no_reg_ranges != 0) {
            if ((blk->state[slot] & SHCGEN_PARAM_IN_REG) != 0) {
                if (blk->address_taken[slot] != 0 ||
                    (PARAM.type & SHCGEN_TY_VOLATILE) != 0) {
                    TRANSFER_TO_FRAME(blk->state[slot]);
                } else if (release_reg == 0) {
                    // R4..R7 and the argument FRs are kept for calls. An
                    // SHCGEN_SCLASS_REG_PARAM parameter moves to a free
                    // callee-saved register of its kind. Without one, and for
                    // any other parameter, the move is to the frame.
                    FIND_PARAM();
                    READ_TYPE(FOUND);
                    if (FOUND.sclass == SHCGEN_SCLASS_REG_PARAM) {
                        if (SHCGEN_LOAD_STORE_DOUBLE(TYPE)) {
                            if (has_free_register_pair(
                                    (short)g_used_fpr_mask,
                                    SHCGEN_CALLEE_FPR_MASK()) != 0) {
                                TRANSFER_TO_REGISTER(blk->state[slot]);
                            } else {
                                TRANSFER_TO_FRAME(blk->state[slot]);
                            }
                        } else if (SHCGEN_LOAD_STORE_FLOAT(TYPE)) {
                            callee_fprs =
                                (unsigned int)SHCGEN_CALLEE_FPR_MASK();
                            if (((unsigned int)(int)(short)g_used_fpr_mask &
                                 callee_fprs) != callee_fprs) {
                                TRANSFER_TO_REGISTER(blk->state[slot]);
                            } else {
                                TRANSFER_TO_FRAME(blk->state[slot]);
                            }
                        } else if (CAN_USE_GPR_HOME()) {
                            TRANSFER_TO_REGISTER(blk->state[slot]);
                        } else {
                            TRANSFER_TO_FRAME(blk->state[slot]);
                        }
                    } else {
                        TRANSFER_TO_FRAME(blk->state[slot]);
                    }
                } else if (PARAM.sclass != SHCGEN_SCLASS_REG_PARAM) {
                    TRANSFER_TO_FRAME(blk->state[slot]);
                }
            } else {
                // An SHCGEN_SCLASS_REG_PARAM parameter that arrives on the
                // stack moves to a free callee-saved register of its kind. It
                // stays if it is address-taken or volatile, or if no such
                // register is free.
                FIND_PARAM();
                if (FOUND.sclass == SHCGEN_SCLASS_REG_PARAM &&
                    blk->address_taken[slot] == 0 &&
                    (FOUND.type & SHCGEN_TY_VOLATILE) == 0) {
                    if (SHCGEN_LOAD_STORE_DOUBLE(FOUND.type) &&
                        has_free_register_pair((short)g_used_fpr_mask,
                                               SHCGEN_CALLEE_FPR_MASK()) != 0) {
                        TRANSFER_TO_REGISTER(blk->state[slot]);
                    } else if (SHCGEN_LOAD_STORE_FLOAT(PARAM.type) &&
                               (callee_fprs =
                                    (unsigned int)SHCGEN_CALLEE_FPR_MASK(),
                                ((unsigned int)(int)(short)g_used_fpr_mask &
                                 callee_fprs) != callee_fprs)) {
                        TRANSFER_TO_REGISTER(blk->state[slot]);
                    } else {
                        READ_TYPE(PARAM);
                        if (CAN_USE_GPR_HOME()) {
                            TRANSFER_TO_REGISTER(blk->state[slot]);
                        }
                    }
                }
            }
        } else {
            // When optimizing without g_no_reg_ranges, an address-taken or
            // volatile parameter that arrives in a register moves to the
            // frame. No other parameter moves.
            if ((blk->address_taken[slot] != 0 ||
                 (PARAM.type & SHCGEN_TY_VOLATILE) != 0) &&
                (blk->state[slot] & SHCGEN_PARAM_IN_REG) != 0) {
                TRANSFER_TO_FRAME(blk->state[slot]);
            }
        }
    }
    // A register home's sclass is SHCGEN_SCLASS_REG_PARAM and a frame slot's
    // SHCGEN_SCLASS_PARAM. Without a move, where the argument arrives decides,
    // in an inline_asm function too.
    if ((blk->state[slot] & SHCGEN_PARAM_TRANSFER) != 0) {
        if ((blk->state[slot] & SHCGEN_PARAM_REG_HOME) != 0) {
            // The register's number goes into byte 0 of blk->home[slot].
            if (SHCGEN_LOAD_STORE_DOUBLE(PARAM.type)) {
                *(signed char *)&blk->home[slot] =
                    (signed char)alloc_variable_fr_pair(g_request->extra_reg +
                                                        SHC_REG_DR4);
            } else if (SHCGEN_LOAD_STORE_FLOAT(PARAM.type)) {
                *(signed char *)&blk->home[slot] =
                    (signed char)alloc_variable_fr(g_request->extra_reg +
                                                   SHC_REG_FR4);
            } else {
                *(signed char *)&blk->home[slot] =
                    (signed char)alloc_variable_gpr(SHC_REG_R8);
            }
            PARAM.sclass = SHCGEN_SCLASS_REG_PARAM;
        } else {
            g_frame_end =
                allocate_local_frame_offset((int)blk->symno[slot], g_frame_end);
            blk->home[slot] = g_frame_end;
            PARAM.sclass = SHCGEN_SCLASS_PARAM;
        }
        // The incoming register is free once the prologue has moved the
        // argument out. assign_function_storage puts back any bit that REG
        // gives a logical register.
        if (release_reg != 0) {
            FIND_PARAM();
            if ((FOUND.storage.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
                if (SHCGEN_LOAD_STORE_DOUBLE(FOUND.type)) {
                    // VC4.1 builds the originals of R26 to R03 only with the
                    // pair's bits in the short pair_bits. Without that local,
                    // 29 to 31 of their bytes differ. No count of names above
                    // the function makes it match. VC6 builds the later ones
                    // from either.
                    short pair_bits;

                    pair_bits =
                        (short)((1 << (FOUND.storage.base - SHC_REG_DR0)) |
                                (1
                                 << (FOUND.storage.base - (SHC_REG_DR0 - 1))));
                    g_used_fpr_mask &= ~pair_bits;
                } else if (SHCGEN_LOAD_STORE_FLOAT(FOUND.type)) {
                    g_used_fpr_mask &=
                        (short)(~(1 << (FOUND.storage.base - SHC_REG_FR0)));
                } else {
                    g_used_gpr_mask &=
                        (unsigned short)(~(1 << FOUND.storage.base));
                }
            }
        }
    } else {
        FIND_PARAM();
        if ((FOUND.storage.type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
            FOUND.sclass = SHCGEN_SCLASS_REG_PARAM;
        } else {
            FOUND.sclass = SHCGEN_SCLASS_PARAM;
        }
    }
}
