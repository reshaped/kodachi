#include "shcgen_addr.h"
#include "shcgen_call.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_tree.h"

// The largest immediate of each width: eight bits counting bytes, words or
// longs, as a GBR displacement does. ANDing an immediate with its width's
// limit brings it into range, aligned.
#define IMM8_MASK 0xff
#define GBR_WORD_MASK (IMM8_MASK << 1)
#define GBR_LONG_MASK (IMM8_MASK << 2)

void SHC_CDECL check_builtin_immediate_argument(shcgen_node *args)
{
    unsigned char flags;
    shcgen_node *arg;
    int immediate;

    flags = (unsigned char)g_builtin_info[args->parent->desc->builtin].flags;
    if ((flags & SHCGEN_BUILTIN_IMM_POS_MASK) != SHCGEN_BUILTIN_IMM_LAST) {
        arg = nth_operand(args, (int)(flags & SHCGEN_BUILTIN_IMM_POS_MASK));
    } else {
        // SHCGEN_BUILTIN_IMM_LAST is trapa_svc's. Its trap number is the last
        // operand before E_ARG, however many arguments the call has.
        arg = nth_operand(args, count_operands(args) - 1);
    }
    if (arg->desc->opnd_class != SHCGEN_OPND_CONSTANT) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_BUILTIN_ARG);
        arg->op = SHCGEN_IL_CONST;
        arg->val = 0;
        arg->desc->emit_flags |= SHCGEN_SKIP_TEMPLATE;
        arg->desc->opnd_class = SHCGEN_OPND_CONSTANT;
        fill_ea(&arg->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0, arg->val, 0);
    }
    // An immediate out of range draws SHCGEN_MSG_IMMEDIATE_RANGE alone, and
    // its mask aligns it too. Only one in range can draw
    // SHCGEN_MSG_IMMEDIATE_ALIGN.
    immediate = arg->desc->value.disp;
    if ((flags & SHCGEN_BUILTIN_IMM_BYTE) != 0) {
        if (immediate < 0 || immediate > IMM8_MASK) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_IMMEDIATE_RANGE);
            immediate &= IMM8_MASK;
        }
    } else if ((flags & SHCGEN_BUILTIN_IMM_WORD) != 0) {
        if (immediate < 0 || immediate > GBR_WORD_MASK) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_IMMEDIATE_RANGE);
            immediate &= GBR_WORD_MASK;
        } else if ((immediate & 1) != 0) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_IMMEDIATE_ALIGN);
            immediate &= ~1;
        }
    } else {
        if (immediate < 0 || immediate > GBR_LONG_MASK) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_IMMEDIATE_RANGE);
            immediate &= GBR_LONG_MASK;
        } else if ((immediate & 3) != 0) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_IMMEDIATE_ALIGN);
            immediate &= ~3;
        }
    }
    if (immediate != arg->desc->value.disp) {
        fill_ea(&arg->desc->value, SHC_EA_IMMEDIATE, -1, -1, 0, immediate, 0);
    }
}

// The trap number, the value for R0 and the arguments in R4..R7.
#define SVC_MAX_ARGS (SHCGEN_TRAPA_FIXED_ARGS + SHCGEN_ARG_GPR_COUNT)
// Empty every slot of regs, an array of a descriptor's register slots.
#define CLEAR_REG_SLOTS(regs, index)                                           \
    do {                                                                       \
        for ((index) = 0; (index) < sizeof(regs) / sizeof((regs)[0]);          \
             (index)++) {                                                      \
            (regs)[index] = -1;                                                \
        }                                                                      \
    } while (0)

void SHC_CDECL check_trapa_svc_arguments(shcgen_node *args)
{
    shcgen_node *arg;
    unsigned char arg_type;
    unsigned int slot;

    // VC4.1 builds R10 to R03 only from a switch. From an if, the function has
    // 596 bytes, not 599.
    switch (args->desc->builtin) {
    case SHCGEN_BUILTIN_TRAPA_SVC: {
        int position;

        position = count_operands(args) - 1;
        if (position < SHCGEN_TRAPA_FIXED_ARGS) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BUILTIN_ARG_COUNT);
            for (; position < SHCGEN_TRAPA_FIXED_ARGS; position++) {
                arg = alloc_node(SHCGEN_IL_CONST);
                arg->type = SHCGEN_TY_INT;
                // The node pool hands out cleared nodes, so the new constant
                // is 0 already. This store clears args->val, the ARG node's.
                args->val = 0;
                // The other nodes have their descriptors already. A register
                // slot of 0 would name R0, so each empty slot gets -1.
                arg->desc = alloc_zeroed((int)sizeof *arg->desc);
                CLEAR_REG_SLOTS(arg->desc->template_regs, slot);
                CLEAR_REG_SLOTS(arg->desc->template_move_regs, slot);
                CLEAR_REG_SLOTS(arg->desc->transfer_regs, slot);
                CLEAR_REG_SLOTS(arg->desc->transfer_move_regs, slot);
                CLEAR_REG_SLOTS(arg->desc->forced_push_regs, slot);
                CLEAR_REG_SLOTS(arg->desc->cond_regs, slot);
                arg->desc->addr_reg = -1;
                arg->desc->saved_move_reg = -1;
                arg->desc->usage = SHCGEN_USE_VALUE;
                prepend_operand(args, arg);
            }
        } else if (position > SVC_MAX_ARGS) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BUILTIN_ARG_COUNT);
        }
        arg = nth_operand(args, position);
        arg_type = arg->type;
        if ((arg_type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_INT ||
            !SHCGEN_SIGNED_OPERAND(arg_type)) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_BUILTIN_ARG);
            arg->type = SHCGEN_TY_INT;
        }
        position--;
        arg = nth_operand(args, position);
        arg_type = arg->type;
        if ((arg_type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_INT ||
            !SHCGEN_SIGNED_OPERAND(arg_type)) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_BUILTIN_ARG);
            arg->type = SHCGEN_TY_INT;
        }
        // A float passes this check. With an FPU, trapa_svc gives it neither
        // an FR nor an R, so it goes on the stack.
        for (position--; position > 0; position--) {
            arg = nth_operand(args, position);
            if ((arg->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_INTEGER &&
                (arg->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_FLOAT &&
                (arg->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_POINTER &&
                (arg->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY &&
                (arg->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_FUNCTION) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_BUILTIN_ARG);
                arg->type = SHCGEN_TY_INT;
            }
        }
        break;
    }
    }
}
