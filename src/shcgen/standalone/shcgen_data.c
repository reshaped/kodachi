// SHCGEN's initialized tables and its global state, for every release. A
// global's header says what it holds.
#include "shcgen_data.h"
#include "shcgen_addr.h"
#include "shcgen_asa_writer.h"
#include "shcgen_builtin.h"
#include "shcgen_cache.h"
#include "shcgen_call.h"
#include "shcgen_db2.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_frame.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_ofa.h"
#include "shcgen_psd.h"
#include "shcgen_r0.h"
#include "shcgen_request.h"
#include "shcgen_select.h"
#include "shcgen_standalone_tables.h"
#include "shcgen_statement.h"
#include "shcgen_sua.h"
#include "shcgen_switch.h"
#include "shcgen_sym_io.h"

// The builtins lookup_builtin_function_id knows, by name less the
// "_builtin_" prefix. The SYM reader marks an external function it finds
// here SHCGEN_SYM_BUILTIN. ASA gives such a function no external record.
// Nothing reads a row's id but to test it against 0.
shcgen_builtin_entry g_builtin_table[] = {
#include "shcgen/builtin_table.inc"
};

// The builtins init_node_descriptors knows: a call of "_builtin_" and
// g_builtin_names[i] takes the call ID g_builtin_ids[i]. R10 has 47 names, and
// later releases 49.
const char *g_builtin_names[] = {
#include "shcgen/builtin_names.inc"
};

// Each name's call ID, which is i + 1 but for strcmp's 0. A call of strcmp
// stays an ordinary call. emit_call_node then picks _quick_strcmp1 or
// _slow_strcmp1 by its operands' alignment. The last 0 goes unread.
signed char g_builtin_ids[] = {
#include "shcgen/builtin_ids.inc"
};

// The builtins' templates, in runs. g_builtin_info[id].templates points at
// the first of builtin id's run, which other builtins can share.
// select_builtin_template picks by an offset into the run.
shcgen_tmpl_header *g_builtin_tmpl_pool[48] = {
#include "shcgen/builtin_tmpl_pool.inc"
};

// Each builtin's flags and templates, indexed by call ID.
shcgen_builtin_info_entry g_builtin_info[SHCGEN_BUILTIN_INFO_COUNT] = {
#include "shcgen/builtin_info.inc"
};

// Constant operands. An instruction takes copy_ea's copy of one, and a
// template's operand can point at one. g_ea_push and g_ea_predec_r15 are
// both @-R15, and g_ea_pop and g_ea_postinc_r15 both @R15+. Only
// emit_call_node uses g_ea_predec_r15 and g_ea_postinc_r15.
shcgen_ea g_ea_imm0 = {SHC_EA_IMMEDIATE, -1, -1, 0, 0, 0};
shcgen_ea g_ea_imm1 = {SHC_EA_IMMEDIATE, -1, -1, 0, 1, 0};
shcgen_ea g_ea_r0 = {SHC_EA_REG, 0, -1, 0, 0, 0};
shcgen_ea g_ea_imm8 = {SHC_EA_IMMEDIATE, -1, -1, 0, 8, 0};
shcgen_ea g_ea_r15 = {SHC_EA_REG, SHC_REG_SP, -1, 0, 0, 0};
shcgen_ea g_ea_imm_minus8 = {SHC_EA_IMMEDIATE, -1, -1, 0, -8, 0};
shcgen_ea g_ea_predec_r15 = {SHC_EA_PREDEC, SHC_REG_SP, -1, 0, 0, 0};
shcgen_ea g_ea_postinc_r15 = {SHC_EA_POSTINC, SHC_REG_SP, -1, 0, 0, 0};
shcgen_ea g_ea_pop = {SHC_EA_POSTINC, SHC_REG_SP, -1, 0, 0, 0};
shcgen_ea g_ea_push = {SHC_EA_PREDEC, SHC_REG_SP, -1, 0, 0, 0};

// The operands a FIXED operand word names, by the index in its low bits.
// The template emitter copies the one named.
shcgen_ea g_fixed_operands[] = {
#include "shcgen/fixed_operands.inc"
};

struct shcgen_sua_static g_sua_static_ea = {{SHC_EA_IMMEDIATE, -1, -1, 0, 0, 0},
                                            0};

// Bit patterns: floats that template choice compares an immediate with,
// and 1.0 as a double's two words.
#if SHC_RELEASE >= 5101
int g_float_two_bits = 0x40000000;             // 2.0f
int g_float_minus_one_bits = (int)0xbf800000U; // -1.0f
#endif
int g_float_one_bits = 0x3f800000;  // 1.0f
int g_float_zero_bits = 0x00000000; // 0.0f
int g_double_one_hi = 0x3ff00000;   // 1.0's high word
int g_double_one_lo = 0x00000000;   // 1.0's low word
// A label list of the one term SHC_LABEL_GBR_BASE. Merged into a
// symbol's labels, it makes the symbol's offset from GBR.
shcgen_label_ref g_gbr_base_label_ref = {0, SHC_LABEL_GBR_BASE, 0};
// 0 as an int, a float or a double, which constant_condition_is_zero
// compares a constant condition with.
int g_zero_constant[2] = {0, 0};

// emit_node_code's handlers, by IL opcode, as shcgen_emit.h describes
// them. Each entry's comment names its operator.
SHCGEN_PEDANTIC_EXT shcgen_emit_handler
    g_emit_handler_by_op[SHCGEN_EMIT_HANDLER_COUNT] = {
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        0,
        emit_node_operands_and_template, // SHCGEN_IL_CAST
        0,                               // 0x21
        0,                               // 0x22
        0,                               // 0x23
        emit_node_operands_and_template, // SHCGEN_IL_PLUS
        emit_node_operands_and_template, // SHCGEN_IL_MINUS
        0,                               // 0x26
        0,                               // 0x27
        emit_node_operands_and_template, // SHCGEN_IL_ASTER
        emit_node_operands_and_template, // SHCGEN_IL_AMPER
        0,                               // 0x2a
        0,                               // 0x2b
        emit_logical_not_node,           // SHCGEN_IL_NOT
        emit_node_operands_and_template, // SHCGEN_IL_CMPL
        0,                               // 0x2e
        0,                               // 0x2f
        emit_node_operands_and_template, // SHCGEN_IL_CALL
        0,                               // 0x31
        0,                               // 0x32
        0,                               // 0x33
        emit_node_operands_and_template, // SHCGEN_IL_QUALIFY
        emit_node_operands_and_template, // SHCGEN_IL_B_QUALIFY
        0,                               // 0x36
        0,                               // 0x37
        emit_node_operands_and_template, // SHCGEN_IL_PRI
        emit_node_operands_and_template, // SHCGEN_IL_PRD
        0,                               // 0x3a
        0,                               // 0x3b
        emit_node_operands_and_template, // SHCGEN_IL_POI
        emit_node_operands_and_template, // SHCGEN_IL_POD
        0,                               // 0x3e
        0,                               // 0x3f
        emit_node_operands_and_template, // SHCGEN_IL_ADD
        emit_node_operands_and_template, // SHCGEN_IL_SUB
        0,                               // 0x42
        0,                               // 0x43
        emit_node_operands_and_template, // SHCGEN_IL_MUL
        0,                               // 0x45
        emit_node_operands_and_template, // SHCGEN_IL_DIV
        emit_node_operands_and_template, // SHCGEN_IL_MOD
        emit_node_operands_and_template, // SHCGEN_IL_SL
        emit_node_operands_and_template, // SHCGEN_IL_SR
        0,                               // 0x4a
        0,                               // 0x4b
        emit_node_operands_and_template, // SHCGEN_IL_B_AND
        emit_node_operands_and_template, // SHCGEN_IL_B_XOR
        emit_node_operands_and_template, // SHCGEN_IL_B_OR
        0,                               // 0x4f
        emit_node_operands_and_template, // SHCGEN_IL_A_ADD
        emit_node_operands_and_template, // SHCGEN_IL_A_SUB
        0,                               // 0x52
        0,                               // 0x53
        emit_node_operands_and_template, // SHCGEN_IL_A_MUL
        0,                               // 0x55
        emit_node_operands_and_template, // SHCGEN_IL_A_DIV
        emit_node_operands_and_template, // SHCGEN_IL_A_MOD
        emit_node_operands_and_template, // SHCGEN_IL_A_SL
        emit_node_operands_and_template, // SHCGEN_IL_A_SR
        0,                               // 0x5a
        0,                               // 0x5b
        emit_node_operands_and_template, // SHCGEN_IL_A_AND
        emit_node_operands_and_template, // SHCGEN_IL_A_XOR
        emit_node_operands_and_template, // SHCGEN_IL_A_OR
        emit_node_operands_and_template, // SHCGEN_IL_ASSIGN
        emit_comparison_node,            // SHCGEN_IL_EQ
        emit_comparison_node,            // SHCGEN_IL_NE
        0,                               // 0x62
        0,                               // 0x63
        emit_comparison_node,            // SHCGEN_IL_LT
        emit_comparison_node,            // SHCGEN_IL_LE
        emit_comparison_node,            // SHCGEN_IL_GT
        emit_comparison_node,            // SHCGEN_IL_GE
        emit_logical_and_or_node,        // SHCGEN_IL_AND
        emit_logical_and_or_node,        // SHCGEN_IL_OR
        0,                               // 0x6a
        0,                               // 0x6b
        emit_comma_node,                 // SHCGEN_IL_COMMA
        0,                               // 0x6d
        0,                               // 0x6e
        SHCGEN_SKIP_OPERATOR_HANDLER,    // SHCGEN_IL_NULL
        emit_node_operands_and_template, // SHCGEN_IL_ID
        emit_node_operands_and_template, // SHCGEN_IL_CONST
        0,                               // 0x72
        0,                               // 0x73
        0,                               // 0x74
        0,                               // 0x75
        0,                               // 0x76
        0,                               // 0x77
        emit_call_node,                  // SHCGEN_IL_ARG
        0,                               // SHCGEN_IL_E_ARG
        0,                               // 0x7a
        0,                               // 0x7b
        0,                               // 0x7c
        0,                               // 0x7d
        0,                               // 0x7e
        emit_conditional_node,           // SHCGEN_IL_COND
};

// The prepare handlers' kinds, by the index g_prepare_handler_index_by_op gives
// an operator. g_prepare_handler_table holds each one's function or selector at
// the same index. prepare_node runs them, and reselect_value_template reads
// their selectors again.
signed char g_prepare_handler_kind[SHCGEN_PREPARE_HANDLER_COUNT] = {
#include "shcgen/prepare_handler_kind.inc"
};

// Each entry's comment gives its index and its operator.
SHCGEN_PEDANTIC_EXT void
    *g_prepare_handler_table[SHCGEN_PREPARE_HANDLER_COUNT] = {
        (void *)prepare_cast_node,          // [ 0] SHCGEN_IL_CAST
        (void *)prepare_unary_plus_node,    // [ 1] SHCGEN_IL_PLUS
        (void *)&g_select_minus_cmpl,       // [ 2] SHCGEN_IL_MINUS
        (void *)prepare_dereference_node,   // [ 3] SHCGEN_IL_ASTER
        (void *)prepare_address_of_node,    // [ 4] SHCGEN_IL_AMPER
        (void *)prepare_logical_not_node,   // [ 5] SHCGEN_IL_NOT
        (void *)&g_select_minus_cmpl,       // [ 6] SHCGEN_IL_CMPL
        (void *)prepare_call_node,          // [ 7] SHCGEN_IL_CALL
        (void *)prepare_member_node,        // [ 8] SHCGEN_IL_QUALIFY
        (void *)prepare_bit_field_node,     // [ 9] SHCGEN_IL_B_QUALIFY
        (void *)&g_select_pre_inc,          // [10] SHCGEN_IL_PRI
        (void *)&g_select_pre_dec,          // [11] SHCGEN_IL_PRD
        (void *)&g_select_post_inc,         // [12] SHCGEN_IL_POI
        (void *)&g_select_post_dec,         // [13] SHCGEN_IL_POD
        (void *)&g_select_add,              // [14] SHCGEN_IL_ADD
        (void *)&g_select_sub,              // [15] SHCGEN_IL_SUB
        (void *)g_variant_mul,              // [16] SHCGEN_IL_MUL
        (void *)g_variant_div,              // [17] SHCGEN_IL_DIV
        (void *)&g_select_mod,              // [18] SHCGEN_IL_MOD
        (void *)g_variant_shl,              // [19] SHCGEN_IL_SL
        (void *)g_variant_shr,              // [20] SHCGEN_IL_SR
        (void *)&g_select_bitop,            // [21] SHCGEN_IL_B_AND
        (void *)&g_select_bitop,            // [22] SHCGEN_IL_B_XOR
        (void *)&g_select_bitop,            // [23] SHCGEN_IL_B_OR
        (void *)&g_select_add_assign,       // [24] SHCGEN_IL_A_ADD
        (void *)&g_select_sub_assign,       // [25] SHCGEN_IL_A_SUB
        (void *)g_variant_mul_assign,       // [26] SHCGEN_IL_A_MUL
        (void *)g_variant_div_assign,       // [27] SHCGEN_IL_A_DIV
        (void *)&g_select_mod_assign,       // [28] SHCGEN_IL_A_MOD
        (void *)g_variant_shl_assign,       // [29] SHCGEN_IL_A_SL
        (void *)g_variant_shr_assign,       // [30] SHCGEN_IL_A_SR
        (void *)&g_select_bitop_assign,     // [31] SHCGEN_IL_A_AND
        (void *)&g_select_bitop_assign,     // [32] SHCGEN_IL_A_XOR
        (void *)&g_select_bitop_assign,     // [33] SHCGEN_IL_A_OR
        (void *)prepare_assign_node,        // [34] SHCGEN_IL_ASSIGN
        (void *)prepare_comparison_node,    // [35] SHCGEN_IL_EQ
        (void *)prepare_comparison_node,    // [36] SHCGEN_IL_NE
        (void *)prepare_comparison_node,    // [37] SHCGEN_IL_LT
        (void *)prepare_comparison_node,    // [38] SHCGEN_IL_LE
        (void *)prepare_comparison_node,    // [39] SHCGEN_IL_GT
        (void *)prepare_comparison_node,    // [40] SHCGEN_IL_GE
        (void *)prepare_logical_and_node,   // [41] SHCGEN_IL_AND
        (void *)prepare_logical_or_node,    // [42] SHCGEN_IL_OR
        (void *)prepare_comma_node,         // [43] SHCGEN_IL_COMMA
        (void *)prepare_identifier_node,    // [44] SHCGEN_IL_ID
        (void *)prepare_constant_node,      // [45] SHCGEN_IL_CONST
        (void *)prepare_argument_list_node, // [46] SHCGEN_IL_ARG
        (void *)prepare_conditional_node,   // [47] SHCGEN_IL_COND
};

// Each operator's prepare handler, by its opcode less SHCGEN_IL_CAST.
// prepare_handler_index reports a -1 entry as SHCGEN_MSG_BAD_PREPARE_HANDLER.
// SHCGEN_IL_NULL, which has no handler, never reaches this table.
signed char g_prepare_handler_index_by_op[SHCGEN_IL_COND - SHCGEN_IL_CAST + 1] = {
#include "shcgen/prepare_handler_index_by_op.inc"
};

// The operand words of shcgen_node.h, by operand code. From R26 on, a
// template entry holds the code in place of the word. R31 and later add
// four codes past R26's 264, and R03 and later eight more.
#if SHC_RELEASE >= 5026
unsigned int g_operand_desc_table[] = {
#include "shcgen/operand_desc_table.inc"
};
#endif

// g_add_fold_kind[left][right] is the rule fold_address_add folds a sum
// by, for operands of those SHCGEN_ADDR_ classes. A rule is one of
// address_add.c's ADD_ values, or 0xff for no fold. 0xff is
// SHCGEN_NO_ADDRESS_RULE read as a signed char. g_sub_fold_kind holds
// fold_address_sub's SUB_ rules alike.
unsigned char
    g_add_fold_kind[SHCGEN_ADDR_CLASS_COUNT][SHCGEN_ADDR_CLASS_COUNT] = {
#include "shcgen/add_fold_kind.inc"
};

unsigned char
    g_sub_fold_kind[SHCGEN_ADDR_CLASS_COUNT][SHCGEN_ADDR_CLASS_COUNT] = {
#include "shcgen/sub_fold_kind.inc"
};

// This release's banner, which a request's banner_title and
// banner_copyright must match. load_request_record_file exits with status
// 9 for another release's request, unless its C++ block excuses it.
#include "shcgen/strings.inc"

// How far a call of each runtime routine moves the stack, by the routine's
// label. update_stack_travel adds the entry to g_sptravel after the call. A
// negative entry leaves the stack that much shallower. From R26 on, a
// call for the SH-4 adds nothing. Label 0 is no routine.
int g_routine_stack_adjust[SHCGEN_SYMBOL_BIAS + 1] = {
#include "shcgen/routine_stack_adjust.inc"
};

// The bit-field routines. int and long share the 32-bit ones.
int g_bit_field_extract_routines[SHCGEN_BIT_FIELD_TYPE_COUNT] = {
    SHCGEN_RT_BFXBS, SHCGEN_RT_BFXBU, SHCGEN_RT_BFXWS, SHCGEN_RT_BFXWU,
    SHCGEN_RT_BFXLS, SHCGEN_RT_BFXLU, SHCGEN_RT_BFXLS, SHCGEN_RT_BFXLU};
int g_bit_field_store_routines[SHCGEN_BIT_FIELD_TYPE_COUNT] = {
    SHCGEN_RT_BFSBS, SHCGEN_RT_BFSBU, SHCGEN_RT_BFSWS, SHCGEN_RT_BFSWU,
    SHCGEN_RT_BFSLS, SHCGEN_RT_BFSLU, SHCGEN_RT_BFSLS, SHCGEN_RT_BFSLU};

// Each PSD opcode's SUA kind and operand count, a byte each: the same
// pairs as g_sua_op_table. invalidate_regs_written_by_entry reads only the
// kind. For a kind other than 8, SUA_PSEUDO, it finds the written operand
// in g_psd_op_written_operand.
unsigned char g_psd_op_sua_info[488] = {
#include "shcgen/psd_op_sua_info.inc"
};

// The operand each PSD opcode writes, 1 or 2, or 0 for neither. Where that
// operand is a register, the register cache forgets what it held.
signed char g_psd_op_written_operand[256] = {
#include "shcgen/psd_op_written_operand.inc"
};

// The operands each template macro writes. Entry n - 1 is the macro whose
// op is n << 8. Bits 0x80, 0x40 and 0x20 mark writes to its operands 1, 2
// and 3. The register cache forgets the registers those operands name.
unsigned char g_macro_written_operands[] = {
#include "shcgen/macro_written_operands.inc"
};

// The registers each runtime routine changes, by its label: bit n for Rn.
// The register cache forgets them after a CALL.
unsigned char g_routine_clobbers[184] = {
#include "shcgen/routine_clobbers.inc"
};

// Each PSD opcode's class for delete_unreachable_record. A 3, such as a jump
// or a return, ends reachable code until a 2, a label. While code is
// unreachable, a 1 is kept and any other record is dropped. A 0 is no opcode
// and reports SHCGEN_MSG_UNKNOWN_OPCODE, which ends the run.
signed char g_op_reachability_class[256] = {
#include "shcgen/op_reachability_class.inc"
};

// The runtime routines' names: label n is g_runtime_routine_names[n - 1].
// Their labels, 1 to SHCGEN_SYMBOL_BIAS, come before every symbol's. R10
// has no _u2d or _d2u, so its bias is 180, not 182.
const char *g_runtime_routine_names[SHCGEN_SYMBOL_BIAS] = {
#include "shcgen/runtime_routine_names.inc"
};

// The templates that copy a block when optimizing for speed. Each index is 1
// where its operand's address must be loaded first, else 0. A push's index is
// its source's. A move's or an assignment's is its destination's, then its
// source's. A four-entry table's index is 2 * destination + source. The _long_
// templates copy by longwords, and the _short_ ones by bytes or words.
shcgen_tmpl_header *g_push_long_copy_templates[2] = {
#include "shcgen/push_long_copy_templates.inc"
};
shcgen_tmpl_header *g_push_short_copy_templates[2] = {
#include "shcgen/push_short_copy_templates.inc"
};
shcgen_tmpl_header *g_move_long_copy_templates[2][2] = {
#include "shcgen/move_long_copy_templates.inc"
};
shcgen_tmpl_header *g_move_short_copy_templates[2][2] = {
#include "shcgen/move_short_copy_templates.inc"
};
shcgen_tmpl_header *g_assign_long_copy_templates[4] = {
#include "shcgen/assign_long_copy_templates.inc"
};
shcgen_tmpl_header *g_assign_short_copy_templates[4] = {
#include "shcgen/assign_short_copy_templates.inc"
};

// Each PSD opcode's size in bytes before relaxation, which
// compute_record_code_size starts from. It counts some opcodes itself, as
// CTBL by its table's entries. An ASM record counts as 4096 where its size
// is unknown.
short g_op_code_size_table[256] = {
#include "shcgen/op_code_size_table.inc"
};

shcgen_sua_op_info g_sua_op_table[244] = {
#include "shcgen/sua_op_table.inc"
};

// Each IL opcode's count of operands, for ilb_node_operands_full. A -1 is
// SHCGEN_ILB_VARIABLE_ARITY, and a -2 SHCGEN_ILB_INVALID_ARITY.
signed char g_il_op_arity[SHCGEN_IL_COND + 1] = {
#include "shcgen/il_op_arity.inc"
};

// The class of a sum, a product or a quotient, by its operands' classes,
// as shcgen_fold.h describes them. SHCGEN_FP_ADD_INFINITIES leaves the
// sum to the infinities' signs. SHCGEN_FP_DIV_BY_ZERO makes the quotient an
// infinity that reports division by zero.
short g_add_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES] = {
    {SHCGEN_FP_FINITE, SHCGEN_FP_USE_LEFT, SHCGEN_FP_INF, SHCGEN_FP_NAN},
    {SHCGEN_FP_USE_RIGHT, SHCGEN_FP_ZERO, SHCGEN_FP_INF, SHCGEN_FP_NAN},
    {SHCGEN_FP_INF, SHCGEN_FP_INF, SHCGEN_FP_ADD_INFINITIES, SHCGEN_FP_NAN},
    {SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN},
};

short g_mul_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES] = {
    {SHCGEN_FP_FINITE, SHCGEN_FP_ZERO, SHCGEN_FP_INF, SHCGEN_FP_NAN},
    {SHCGEN_FP_ZERO, SHCGEN_FP_ZERO, SHCGEN_FP_NAN, SHCGEN_FP_NAN},
    {SHCGEN_FP_INF, SHCGEN_FP_NAN, SHCGEN_FP_INF, SHCGEN_FP_NAN},
    {SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN},
};

short g_div_operand_class[SHCGEN_FP_CLASSES][SHCGEN_FP_CLASSES] = {
    {SHCGEN_FP_FINITE, SHCGEN_FP_DIV_BY_ZERO, SHCGEN_FP_ZERO, SHCGEN_FP_NAN},
    {SHCGEN_FP_ZERO, SHCGEN_FP_NAN, SHCGEN_FP_ZERO, SHCGEN_FP_NAN},
    {SHCGEN_FP_INF, SHCGEN_FP_INF, SHCGEN_FP_NAN, SHCGEN_FP_NAN},
    {SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN, SHCGEN_FP_NAN},
};

#if SHC_RELEASE < 5101
// Phase 5's title in g_phase_banners. R26 and R28 also take it
// for the temporary directory when the environment names none.
char g_empty_str[] = "";

// print_banner's titles, by phase ID. R01 and later have neither the table nor
// the function.
const char *g_phase_banners[] = {
#include "shcgen/phase_banners.inc"
};
#endif

// The texts of fatal messages, by code less 3000, which
// report_message_file_error_and_exit prints. Only codes 3300 to 3303 have
// one. The original's data holds only those four pointers.
const char *g_fatal_msg_table[SHCGEN_FATAL_MSG_COUNT] = {
#include "shcgen/fatal_msg_table.inc"
};

// The original has one "rb" and one "wb" where this file has two of each.
char g_mode_rb[] = "rb";
char g_open_mode_rb[] = "rb";
char g_open_mode_wb[] = "wb";
char g_str_mode_wb[] = "wb";
char g_mode_wbp[] = "wb+";
char g_ext_tmp[] = ".tmp";
#if SHC_RELEASE < 5104
#if SHC_RELEASE >= 5032
char g_fmt_tmp_name_suffix[] = "%s%d%s.%d";
#endif
char g_fmt_tmp_name[] = "%s%d.%d";
#endif
char g_str_mode_ab[] = "ab";
char g_str_space[] = " ";
char g_str_line0_sep[] = "(0) : ";
char g_str_nl_indent[] = "\n  ";
char g_fmt_pct_d[] = "%d";
char g_str_shcpp_tmp[] = "SHCPP_TMP";
char g_str_shcpp_lib[] = "SHCPP_LIB";
char g_str_shcpp_inc[] = "SHCPP_INC";
char g_str_shc_tmp[] = "SHC_TMP";
char g_str_shc_lib[] = "SHC_LIB";
char g_str_shc_inc[] = "SHC_INC";

shcgen_pool_dir *g_pool_dir_head = 0;

// apply_template_to_node and assign_template_slot_registers clear only the
// first SHCGEN_TRANSFER_REG_COUNT + 4 of these: 8 in R10 and from R03 on, and 7
// in the releases between.
shcgen_ea *g_template_extra_operands[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
int g_in_unreachable_code = 0;
int g_pool_label_sptravel = 0;

#if SHC_RELEASE < 5108
char *g_temp_name_buf = 0;
int g_temp_pid_digits = 0;
int g_temp_pid = 0;
#endif
int g_temp_seq = 0;

short g_asa_defined_count;
short g_asa_external_count;

char g_sud_hold_buffer[SHCGEN_SUD_BUFFER_BYTES];
signed char g_sud_dc_run_closed;
short g_sud_dc_elem_type;
char g_sud_string_buffer[SHCGEN_SUD_STRING_BYTES];
unsigned char g_sud_dc_header[SHCGEN_SUD_DC_HEADER_SIZE];
int g_sud_dc_unit;
// sud_writer.c defines these for VC6.
#if !SHC_VC6
short g_sud_const_section;
short g_sud_data_section;
short g_sud_symx;
#endif

shcgen_file *g_ofa_cur_fp;

// R04 and later size each record to fit.
#if SHC_VC6
unsigned char g_db2_lreg_record[SHCGEN_DB2_LREG_BYTES];
unsigned char g_db2_param_record[SHCGEN_DB2_PARAM_BYTES];
unsigned char g_db2_local_record[SHCGEN_DB2_LOCAL_BYTES];
#else
unsigned char g_db2_lreg_record[16];
unsigned char g_db2_param_record[16];
unsigned char g_db2_local_record[16];
#endif
short g_sua_err_filno;
#if SHC_RELEASE >= 5104
shcgen_sua_context g_sua_err_context;
#else
unsigned short g_sua_err_linno;
short g_sua_err_extra;
#endif

shcgen_node *g_node_free_tail;
shcgen_node *g_node_free_head;
int g_node_size;
unsigned char g_ilb_record_buffer[SHCGEN_ILB_BUFFER_BYTES];

shcgen_cmn_info *g_pending_cmn_info;
int g_temp_file_count;
shcgen_temp_slot g_temp_files[SHCGEN_TEMP_SLOTS];
char *g_cur_temp_path;
char g_fatal_code_buf[8];
// R04 and later size this to fit.
#if SHC_VC6
char g_env_dir_buf[SHCGEN_ENV_LIMIT + 1];
#else
char g_env_dir_buf[400];
#endif

shcgen_cmn_info *g_stage_request;
int g_switch_max_case;
int g_switch_min_case;
int g_frame_end;
short g_assigned_symbol_count;
short g_function_count;
short g_break_label;
shcgen_cmn_info *g_request;
int g_deref_total;
short g_current_function;
int g_sud_hold_length;
char g_sud_buffer[SHCGEN_SUD_BUFFER_BYTES];
signed char g_last_chosen_reg;
unsigned short g_avoid_reg_mask;
signed char g_no_reg_ranges;
signed char g_exit_record_dropped;
int g_sptravel;
short g_last_stmt_jumps;
int g_r0_index_handled;
shcgen_func_aux *g_current_aux_record;

unsigned int g_used_routine_bits[SHCGEN_USED_ROUTINE_WORDS];

shcgen_file *g_ilb_file;
shcgen_fpscr_save *g_fpscr_pr_stack;
shcgen_file *g_asa_file;
shcgen_file *g_int_file;
signed char g_return_label_used;
signed char g_case_restores_contents;
int g_sud_data_dc_count;
shcgen_reg_content_save *g_fpr_contents_stack;
shcgen_file *g_sym_file;
signed char g_chooser_extra_excluded;
int g_r0_used;
shcgen_deref_count *g_r0_candidate;
unsigned short g_used_fpr_mask;
shcgen_sym_entry *g_symbol_table;
signed char g_stmt_pushed_operand;
shcgen_cmn_section *g_current_section;
shcgen_func_aux *g_aux_records;
short g_switch_default_label;
int g_close_status;
shcgen_psd g_psd_scratch;
unsigned char g_mac_regs_used;
unsigned short g_msg_line;
shcgen_file *g_ofa_file;
shcgen_file *g_sud_file;
char *g_sud_buffer_cursor;
signed char g_fpscr_pr;
unsigned short g_var_gpr_mask;
int g_message_severity;
short g_return_label;
#if SHC_RELEASE >= 5111
short g_stmt_reused_regs;
#endif
unsigned short g_stmt_invalidate_mask;
short g_continue_label;
shcgen_file *g_lit_file;
signed char g_sud_buffer_holds_data;
shcgen_lreg_entry *g_lreg_table;
int g_local_frame_size;
shcgen_deref_count *g_deref_count_cursor;
char *g_sud_data_dc_count_field;
short g_msg_listno;
shcgen_file *g_db2_file;
signed char g_return_record_dropped;
shcgen_file *g_reg_file;
shcgen_file *g_sua_file;
unsigned int g_max_sptravel;
int g_stack_param_offset;
unsigned int g_max_temp_frame;
char *g_string_pool_block;
int g_sud_const_dc_count;
char *g_string_pool_cursor;
short g_last_goto_label;
short g_lreg_entry_count;
shcgen_deref_count g_deref_counts[128];
short g_last_case_label;
int g_content_hit;
char *g_sud_const_dc_count_field;
int g_template_value_unused;
unsigned char g_saved_sys_mask;
char *g_sud_buffer_start;
shcgen_reg_content g_fpr_contents[SHCGEN_CACHE_SLOTS];
unsigned short g_function_temp_regs;
int g_int_nesting_depth;
short g_switch_case_count;
unsigned int g_stmt_serial;
shcgen_switch_case *g_switch_cases;
#if SHC_RELEASE >= 5103
short *g_switch_case_order;
short g_lreg_fpr_mask;
shcgen_call_record *g_last_call_record;
short g_lreg_gpr_mask;
#endif
unsigned short g_var_fpr_mask;
signed char g_nested_operand_emit;
short g_msg_filn;
shcgen_file *g_swi_file;
shcgen_reg_content_save *g_gpr_contents_stack;
shcgen_reg_content g_gpr_contents[SHCGEN_CACHE_SLOTS];
unsigned short g_used_gpr_mask;

char *g_env_lib_name3;
char *g_env_lib_name4;
char *g_env_tmp_name;
char *g_env_lib_name;
char *g_env_lib_name2;
char *g_env_inc_name;
char *g_cmn_path;
shcgen_file *g_cmn_trailing_fp;
shcgen_cmn_info *g_installed_cmn_info;
short g_cmn_version_mismatch;
short g_cpp_info_size;
short g_cmn_info_size;

shcgen_node *g_ilb_cursor;
void(SHC_CDECL *g_node_exhausted_handler)(void);
int g_ilb_depth;
shcgen_node *g_unlink_parent;
int *g_ilb_operand_counts;
