#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_call.h"
#include "shcgen_crt.h"
#include "shcgen_expr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"

// The longest string, its NUL counted, that strcpy copies inline by bytes.
#define STRCPY_BYTE_LIMIT 32

// Indexes into the run of templates that a builtin's g_builtin_info entry
// points to in g_builtin_tmpl_pool. ARG_IN_REGISTER takes an argument
// already in a register, and LOAD_ARGUMENT loads it. set_imask has a
// constant form between the two, so its load form is IMASK_LOAD.
#define ARG_IN_REGISTER 0
#define LOAD_ARGUMENT 1
#define IMASK_CONSTANT 1
#define IMASK_LOAD 2

// strcpy's forms. STRCPY_CALL calls the routine, and the others copy
// inline. STRCPY_DISCARD drops the copy's result. STRCPY_SAVE_DEST saves a
// copy of the destination before the stores, and STRCPY_RETURN_DEST returns
// the destination operand itself.
#define STRCPY_CALL 0
#define STRCPY_DISCARD 1
#define STRCPY_SAVE_DEST 2
#define STRCPY_RETURN_DEST 3

// The originals index the table by the ID as a signed char. By the unsigned ID,
// VC4.1's select_builtin_template has 1503 bytes, not 1563, in R26. VC6's
// function has 1568, not 1591.
#define BUILTIN_TEMPLATES g_builtin_info[(signed char)builtin_id].templates
// The mode of the operand that strcpy copies to. VC4.1 builds the releases up
// to R03 only with it kept in ea_type. VC6 builds the later ones only with it
// read again at each use.
#if SHC_VC4
#define COPY_MODE ea_type
#else
#define COPY_MODE SHCGEN_EA_MODE(operand)
#endif

// These repeat their null check and their lookup at each use, as the originals
// do. NEXT_ARGUMENT(first_arg) does both twice in the GBR byte case. With
// second_arg in its place, VC4.1's select_builtin_template has 1543 bytes, not
// 1563, in R26. VC6's function has 1584, not 1591. With dest_symbol for each
// later COPY_SYMBOL(lab), VC4.1's function has 1431 bytes. VC6's function has
// 1599.
#define NEXT_ARGUMENT(arg) ((arg) != 0 ? (arg)->next : 0)
#define COPY_SYMBOL(label) ((label) != 0 ? (int)(label)->lab0 : 0)
#define COPY_SECOND_SYMBOL(label) ((label) != 0 ? (int)(label)->lab1 : 0)

shcgen_tmpl_header *SHC_CDECL
select_builtin_template(signed char before_operands, shcgen_node *args)
{
    // VC4.1 builds R03 only with operand declared first, and R10 only with it
    // after first_arg.
#if SHC_VC4 && SHC_RELEASE == 5103
    const shcgen_ea *operand;
    const shcgen_node *first_arg;
#else
    const shcgen_node *first_arg;
    const shcgen_ea *operand;
#endif
    const shcgen_node *second_arg;
    const shcgen_node_desc *desc;
    const shcgen_label_ref *lab;
    signed char first_class;
#if SHC_VC4
    unsigned char ea_type;
#endif
    int dest_symbol;
    unsigned char builtin_id;

    builtin_id = (unsigned char)args->desc->builtin;
    // VC6 builds R04 and later only with the switch on the node's own byte, and
    // VC4.1 the earlier releases only with it on the local.
#if SHC_VC4
    switch (builtin_id) {
#else
    switch ((unsigned char)args->desc->builtin) {
#endif
    case SHCGEN_BUILTIN_SET_IMASK:
        if (before_operands == 1) {
            if (args->child->op == SHCGEN_IL_CONST) {
                return BUILTIN_TEMPLATES[IMASK_CONSTANT];
            }
            return BUILTIN_TEMPLATES[IMASK_LOAD];
        }
        first_class = args->child->desc->opnd_class;
        if (first_class != SHCGEN_OPND_FIXED &&
            first_class != SHCGEN_OPND_TEMP) {
            if (first_class == SHCGEN_OPND_CONSTANT) {
                return BUILTIN_TEMPLATES[IMASK_CONSTANT];
            }
            return BUILTIN_TEMPLATES[IMASK_LOAD];
        }
        return BUILTIN_TEMPLATES[ARG_IN_REGISTER];
    case SHCGEN_BUILTIN_SET_CR:
    case SHCGEN_BUILTIN_SET_GBR:
    case SHCGEN_BUILTIN_GBR_WRITE_BYTE:
    case SHCGEN_BUILTIN_GBR_WRITE_WORD:
    case SHCGEN_BUILTIN_GBR_WRITE_LONG:
    case SHCGEN_BUILTIN_SET_VBR:
    case SHCGEN_BUILTIN_TAS:
        // Each of these needs args->child in a register. A GBR write's second
        // operand is the displacement, which the instruction encodes.
        if (before_operands == 1) {
            return BUILTIN_TEMPLATES[LOAD_ARGUMENT];
        }
        first_class = args->child->desc->opnd_class;
        if (first_class != SHCGEN_OPND_FIXED &&
            first_class != SHCGEN_OPND_TEMP) {
            return BUILTIN_TEMPLATES[LOAD_ARGUMENT];
        }
        return BUILTIN_TEMPLATES[ARG_IN_REGISTER];
    case SHCGEN_BUILTIN_GBR_AND_BYTE:
    case SHCGEN_BUILTIN_GBR_OR_BYTE:
    case SHCGEN_BUILTIN_GBR_XOR_BYTE:
    case SHCGEN_BUILTIN_GBR_TST_BYTE:
        // These encode the first operand as an immediate, and need the second
        // in R0 for the indexed address.
        if (before_operands == 1) {
            return BUILTIN_TEMPLATES[LOAD_ARGUMENT];
        }
        first_arg = args->child;
        second_arg = NEXT_ARGUMENT(first_arg);
        if (second_arg->desc->opnd_class != SHCGEN_OPND_FIXED &&
            NEXT_ARGUMENT(first_arg)->desc->opnd_class != SHCGEN_OPND_TEMP) {
            return BUILTIN_TEMPLATES[LOAD_ARGUMENT];
        }
        return BUILTIN_TEMPLATES[ARG_IN_REGISTER];
#include "builtin_counts.inc"
    case SHCGEN_BUILTIN_STRCPY:
        // string_length counts bytes through the NUL, as both limits do. When
        // optimizing for speed, the first choice takes STRCPY_DISCARD for a
        // string within SHCGEN_STRCPY_ALIGNED_LIMIT. The destination's address,
        // which decides the final form, isn't known before reselection.
        if (before_operands == 1) {
            if (g_request->speed != 0 && args->child->op == SHCGEN_IL_ID) {
                if (SHCGEN_NODE_SYMBOL(args->child).sclass ==
                        SHCGEN_SCLASS_STRING &&
                    SHCGEN_NODE_SYMBOL(args->child).detail.string_length <=
                        SHCGEN_STRCPY_ALIGNED_LIMIT) {
                    return BUILTIN_TEMPLATES[STRCPY_DISCARD];
                }
            }
            return BUILTIN_TEMPLATES[STRCPY_CALL];
        }
        first_arg = args->child;
        operand = SHCGEN_RESULT_EA(NEXT_ARGUMENT(first_arg)->desc);
        if (g_request->speed != 0 && first_arg->op == SHCGEN_IL_ID) {
            if (SHCGEN_NODE_SYMBOL(first_arg).sclass == SHCGEN_SCLASS_STRING) {
                // Take the aligned copy where emit_string_literal_copy takes
                // four-byte moves. A frame slot's or a numeric address needs an
                // aligned displacement. Of a symbol's address, both read only
                // the first label pair. Its one label must name a symbol with a
                // section offset, and that offset plus the displacement must be
                // aligned.
                if (SHCGEN_NODE_SYMBOL(first_arg).detail.string_length <=
                        SHCGEN_STRCPY_ALIGNED_LIMIT &&
                    ((operand->type & SHCGEN_EA_ADDRESS) != 0 ||
                     (operand->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE)) {
#if SHC_VC4
                    ea_type = (unsigned char)SHCGEN_EA_MODE(operand);
#endif
                    if (((COPY_MODE == SHC_EA_INDIRECT &&
                          operand->base == SHCGEN_FRAME_BASE) ||
                         (COPY_MODE == SHC_EA_DISP &&
                          operand->base == SHCGEN_FRAME_BASE)) &&
                        (operand->disp % 4) == 0) {
                        goto use_strcpy_inline;
                    }
                    if ((COPY_MODE == SHCGEN_EA_DIRECT_MEMORY ||
                         COPY_MODE == SHC_EA_IMMEDIATE) &&
                        operand->labels == 0 && (operand->disp % 4) == 0) {
                        goto use_strcpy_inline;
                    }
                    if ((COPY_MODE == SHCGEN_EA_DIRECT_MEMORY ||
                         COPY_MODE == SHC_EA_IMMEDIATE) &&
                        (lab = operand->labels) != 0 &&
                        COPY_SECOND_SYMBOL(lab) == 0) {
                        dest_symbol = COPY_SYMBOL(lab);
                        if (g_symbol_table[dest_symbol].sclass ==
                                SHCGEN_SCLASS_FILE_STATIC ||
                            g_symbol_table[COPY_SYMBOL(lab)].sclass ==
                                SHCGEN_SCLASS_GLOBAL ||
                            g_symbol_table[COPY_SYMBOL(lab)].sclass ==
                                SHCGEN_SCLASS_STRING ||
                            g_symbol_table[COPY_SYMBOL(lab)].sclass ==
                                SHCGEN_SCLASS_BLOCK_STATIC) {
                            if ((((unsigned int)g_symbol_table[COPY_SYMBOL(lab)]
                                      .section_offset +
                                  (unsigned int)operand->disp) &
                                 3U) == 0) {
                                // R10, and R03 and later, give an aligned copy
                                // STRCPY_RETURN_DEST, the template ainlin046.
                                // The other releases give it the short
                                // string's STRCPY_SAVE_DEST, ainlin027.
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5103
                            use_strcpy_inline:
                                if (args->parent->desc->usage ==
                                    SHCGEN_USE_DISCARD) {
                                    return BUILTIN_TEMPLATES[STRCPY_DISCARD];
                                }
                                return BUILTIN_TEMPLATES[STRCPY_RETURN_DEST];
#else
                                goto use_strcpy_inline;
#endif
                            }
                        }
                    }
                }
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5103
            }
        }
        if (g_request->speed != 0 && first_arg->op == SHCGEN_IL_ID) {
            if (SHCGEN_NODE_SYMBOL(first_arg).sclass == SHCGEN_SCLASS_STRING) {
#endif
                // Short strings can use byte moves at any alignment.
                if (SHCGEN_NODE_SYMBOL(first_arg).detail.string_length <=
                    STRCPY_BYTE_LIMIT) {
#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5103
                use_strcpy_inline:
#endif
                    if (args->parent->desc->usage == SHCGEN_USE_DISCARD) {
                        return BUILTIN_TEMPLATES[STRCPY_DISCARD];
                    }
                    return BUILTIN_TEMPLATES[STRCPY_SAVE_DEST];
                }
            }
        }
        return BUILTIN_TEMPLATES[STRCPY_CALL];
    default:
        return BUILTIN_TEMPLATES[0];
    }
}

#if SHC_RELEASE != 5010
void SHC_CDECL prepare_ordinary_call(shcgen_node *call)
{
    shcgen_node *callee;
    shcgen_node *args;
    shcgen_node_desc *desc;
    unsigned char type_bits;
    unsigned char ea_kind;
    unsigned char type_class;

    callee = call->child;
    args = SHCGEN_SECOND_CHILD(call);
#include "ordinary_call.inc"
}
#endif
