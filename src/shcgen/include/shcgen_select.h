// Choose a template by CPU, type and operand class, or the runtime routine
// that does its work. shcgen_template_plan.h gives what is chosen its
// registers.
#ifndef SHCGEN_SELECT_H
#define SHCGEN_SELECT_H

#include "shcgen_state.h"

// A switch's cases, at the one place where VC6 needs them and at the other
// where the other compilers do. Each lays its cases out in order, and the
// originals of R04 and later have them
// in another order than the earlier ones.
#if SHC_VC6
#define SHCGEN_VC6_CASES(cases) cases
#define SHCGEN_OTHER_CASES(cases)
#else
#define SHCGEN_VC6_CASES(cases)
#define SHCGEN_OTHER_CASES(cases) cases
#endif

// Operators by how they use their left operand, op an IL operator. ++ and --,
// either way round, and the compound assignments are updates. They read the
// left operand and write it, where = only writes it.
#define SHCGEN_IS_COMPARISON(op)                                               \
    ((signed char)(op) >= SHCGEN_IL_EQ && (signed char)(op) <= SHCGEN_IL_GE)
#define SHCGEN_IS_UPDATE(op)                                                   \
    (((signed char)(op) >= SHCGEN_IL_PRI &&                                    \
      (signed char)(op) <= SHCGEN_IL_POD) ||                                   \
     ((signed char)(op) >= SHCGEN_IL_A_ADD &&                                  \
      (signed char)(op) <= SHCGEN_IL_A_OR))
#define SHCGEN_WRITES_LEFT(op)                                                 \
    (((signed char)(op) >= SHCGEN_IL_PRI &&                                    \
      (signed char)(op) <= SHCGEN_IL_POD) ||                                   \
     ((signed char)(op) >= SHCGEN_IL_A_ADD &&                                  \
      (signed char)(op) <= SHCGEN_IL_ASSIGN))

// Whether ea, an operand of mode, is a frame slot. SHCGEN_EA_IS_FRAME reads
// the mode from ea at each test.
#define SHCGEN_IS_FRAME_SLOT(mode, ea)                                         \
    (((mode) == SHC_EA_INDIRECT && (ea)->base == SHCGEN_FRAME_BASE) ||         \
     ((mode) == SHC_EA_DISP && (ea)->base == SHCGEN_FRAME_BASE))

// Whether MOV.B or MOV.W, for a value of type t, reaches displacement d from a
// register. Either moves only R0 there.
#define SHCGEN_FITS_NARROW_DISP(t, d)                                          \
    ((SHCGEN_ALIGN_IS_1(t) && (d) > 0 && (d) <= SHCGEN_MAX_DISP_BYTE) ||       \
     (SHCGEN_ALIGN_IS_2(t) && (d) > 0 && (d) <= SHCGEN_MAX_DISP_WORD))

// AND, OR, XOR and TST take an unsigned eight-bit immediate.
#define SHCGEN_MAX_LOGIC_IMMEDIATE 0xff

// Whether the symbol of ea's first label term is in $G0 or $G1, which GBR
// reaches. An ea with no labels tests symbol 0.
#define SHCGEN_IN_GBR_SECTION(ea)                                              \
    ((g_symbol_table[SHCGEN_ABS_INDEX(SHCGEN_EA_LAB0(ea))].attr &              \
      SHCGEN_ATTR_GBR_MASK) != 0)

// SHCGEN_KEPT(var, val): val, which the caller has put in var already. VC6
// builds the originals of R04 and later only where each use works val out
// afresh, and VC4 the earlier ones only where each reads var.
#if SHC_VC6
#define SHCGEN_KEPT(var, val) (val)
#else
#define SHCGEN_KEPT(var, val) (var)
#endif

// The selectors by type of four groups of operators: =, a cast, the comparisons
// and !. = has two, g_assign_big_endian_select for a big-endian request and
// g_assign_little_endian_select for a little-endian one. They differ only in a
// double's column without SH-4. A comparison has g_compare_eq_select for == and
// !=, and g_compare_rel_select for the others.
extern shcgen_type_select g_assign_big_endian_select;
extern shcgen_type_select g_assign_little_endian_select;
extern shcgen_pair_select g_cast_select;
extern shcgen_type_select g_compare_eq_select;
extern shcgen_type_select g_compare_rel_select;
extern shcgen_type_select g_not_select;

// The templates that copy a block when optimizing for speed. An operand's index
// is 1 where its address must be loaded first, else 0. A push has its source's,
// and a move its destination's and then its source's. An assignment's is
// 2 * destination + source.
extern shcgen_tmpl_header *g_move_short_copy_templates[2][2];
extern shcgen_tmpl_header *g_move_long_copy_templates[2][2];
extern shcgen_tmpl_header *g_assign_long_copy_templates[4];
extern shcgen_tmpl_header *g_push_long_copy_templates[2];
extern shcgen_tmpl_header *g_push_short_copy_templates[2];
extern shcgen_tmpl_header *g_assign_short_copy_templates[4];

// The bits of the floats that template choice compares an immediate with.
extern int g_float_minus_one_bits;
extern int g_float_one_bits;
extern int g_float_two_bits;
extern int g_float_zero_bits;

// The labels of the bit-field routines, by the field's type: its size code 0
// to 3, for char, short, int and long, times 2, plus 1 for an unsigned one.
#define SHCGEN_BIT_FIELD_TYPE_COUNT 8
extern int g_bit_field_extract_routines[SHCGEN_BIT_FIELD_TYPE_COUNT];
extern int g_bit_field_store_routines[SHCGEN_BIT_FIELD_TYPE_COUNT];

// Choose node's template from table, and put it in *out. layout is
// SHCGEN_SELECT_TYPE where table is a shcgen_type_select, and
// SHCGEN_SELECT_PAIR where it is a shcgen_pair_select. With by_constness 1, a
// matrix gives its cell by which operands are IL constants. The result is then
// 1: once the operands have classes, the caller chooses again with by_constness
// 0. Any other choice gives 0. A matrix cell can be empty, which leaves *out
// null. A type with no template, or a matrix axis with no index, reports
// SHCGEN_MSG_BAD_TEMPLATE_CHOICE, which ends the run.
short SHC_CDECL select_node_template(shcgen_node *node, const void *table,
                                     signed char layout,
                                     signed char by_constness,
                                     shcgen_tmpl_header **out);

// Choose node's template again, by its handler's kind, and apply it. An
// assignment calls this for its right operand after replacing or clearing that
// operand's dest. A call chooses its registers again instead. node must be a
// double, struct or array with a handler. A handler that is a function must be
// ASSIGN's, CAST's or CALL's. Otherwise this reports
// SHCGEN_MSG_BAD_PREPARE_HANDLER, which ends the run.
void SHC_CDECL reselect_value_template(shcgen_node *node);

// Find the first row of variants, a CPU variant table, whose flags the request
// passes. A row of layout SHCGEN_SELECT_TYPE puts its target in *type_out and
// gives 1. A pair's row puts it in *pair_out and gives 0. The other output is
// left as it was. The caller then chooses from the target by the operands.
short SHC_CDECL select_cpu_variant(shcgen_cpu_variant_row *variants,
                                   void **type_out,
                                   void **pair_out);

// select_arithmetic_routine returns its label in EAX from R04 on, and in AX
// before.
#if SHC_VC6
#define SHCGEN_ARITHMETIC_RESULT int
#else
#define SHCGEN_ARITHMETIC_RESULT short
#endif

// The label of the runtime routine for node's operation, by its right operand's
// type. A >> or >>= goes by node's own type instead, and a <<= by none.
// node->desc->false_label chooses between the == and != routines. For <, <=, >
// and >=, the evaluation order chooses between a relation and its reverse for
// doubles. The operands' registers choose for floats. An operation or type with
// no routine reports SHCGEN_MSG_BAD_ROUTINE, which ends the run.
SHCGEN_ARITHMETIC_RESULT
SHC_CDECL select_arithmetic_routine(shcgen_node *node);

// The label operand of the runtime routine that opnd_code names for node.
// opnd_code is a CALL entry's operand code, whose low 16 bits count. It names a
// fixed routine or is one of the eight SHCGEN_ROUTINE_ codes, which pick a
// routine for node's operands. A fixed routine's label is its descriptor word's
// low 16 bits, and in R10 the code's low 13. The caller owns the operand.
#if SHC_RELEASE == 5010
shcgen_ea *SHC_CDECL make_call_routine_operand(unsigned short opnd_code,
                                               shcgen_node *node);
#else
shcgen_ea *SHC_CDECL make_call_routine_operand(int opnd_code,
                                               shcgen_node *node);
#endif

// The label of the runtime routine that stores a bit field of type. With
// selector SHCGEN_ROUTINE_BIT_FIELD_EXTRACT, the routine extracts one instead.
// Only type's size and signedness choose the routine, and int and long share
// theirs.
short SHC_CDECL select_bit_field_routine(short selector, unsigned char type);

// Plan node, an operator of one operand or two, by a template from select, a
// selector laid out as layout says. A node->desc->tmpl not yet set is chosen
// first, a matrix's cell by which operands are IL constants. The left operand
// is planned, then the right. Constant operands fold, and some casts and
// address sums need no template of their own. Otherwise operands may move or
// change class for R0, an update's address or node's target register. The
// template is chosen again after any such change, and apply_template_to_node
// gives node its registers. An & used as a condition takes TST, and gets
// SHCGEN_CONDITION_READY and SHCGEN_USE_TST. An update can find its symbol's
// address in the register cache. That register is then marked
// SHCGEN_CACHE_IN_USE, and g_content_hit is set.
void SHC_CDECL prepare_operator_by_template(shcgen_node *node,
                                            const void *select,
                                            signed char layout);

// The template that loads src, a value of IL type type, into dst. temp is the
// scratch register's operand. A GPR load through @(disp,Rn) also takes a null
// temp, or one with base -1, for none. A GPR load of a symbol in one of GBR's
// sections through R0 makes src itself GBR-relative: src gets a new label list,
// and its old one is freed. A mode no load takes reports
// SHCGEN_MSG_BAD_LOAD_MODE, which ends the run.
shcgen_tmpl_header *SHC_CDECL select_load_template(shcgen_ea *src,
                                                   shcgen_ea *dst,
                                                   shcgen_ea *temp,
                                                   signed char type);

// The tests of a matrix's rules, each by what it asks of the operand. parent
// is the operand's parent. A constant is an integer or a pointer whose value
// is known. The shift rules test a constant right operand of parent, which is
// >> or >>=. LOGICAL ones need a shift that can fill with zeros: parent is
// unsigned, or shifts a cast of an unsigned char or short. ARITHMETIC ones
// need a signed parent. No table tests a rule marked unused.
#define SHCGEN_RULE_PARENT_HAS_DEST 0x01 // parent's dest is chosen.
#define SHCGEN_RULE_BIT_FIELD 0x02
// A constant, or a pointer's stride under ++ or --, up to 127 or 128. Neither
// has a lower bound. ADD #imm can subtract 128.
#define SHCGEN_RULE_STEP_TO_127 0x03
#define SHCGEN_RULE_STEP_TO_128 0x04
#define SHCGEN_RULE_ADD_IMMEDIATE 0x05        // From -128 to 127.
#define SHCGEN_RULE_ADD_OR_SUB_IMMEDIATE 0x06 // From -127 to 127.
#define SHCGEN_RULE_POWER_OF_2 0x07
#define SHCGEN_RULE_POWER_OF_2_PLUS_1 0x08
#define SHCGEN_RULE_POWER_OF_2_MINUS_1 0x09
#define SHCGEN_RULE_TWO_BITS 0x0a // Exactly two bits set.
// A shift's count: one that is_short_constant_shift accepts, up to 29, or 30
// or 31 alone.
#define SHCGEN_RULE_SHORT_SHIFT 0x0b
#define SHCGEN_RULE_COUNT_30 0x0c
#define SHCGEN_RULE_COUNT_31 0x0d
// A bit field whose saved value is in a register.
#define SHCGEN_RULE_SAVED_FIELD_IN_REG 0x0e
#define SHCGEN_RULE_ARITHMETIC_0_TO_4 0x0f   // Unused.
#define SHCGEN_RULE_LOGICAL_SHORT_SHIFT 0x10 // Unused.
#define SHCGEN_RULE_IN_R0 0x11               // In R0, as a register.
#define SHCGEN_RULE_LOGIC_IMMEDIATE 0x12     // An eight-bit immediate.
#define SHCGEN_RULE_CLEAR_OF_R0 0x13         // No register of it is R0.
#define SHCGEN_RULE_LOGICAL_30 0x14          // Unused.
#define SHCGEN_RULE_LOGICAL_31 0x15          // Unused.
#define SHCGEN_RULE_ZERO 0x16
#define SHCGEN_RULE_SYMBOL 0x17      // In memory at a symbol.
#define SHCGEN_RULE_FRAME 0x18       // In a frame slot.
#define SHCGEN_RULE_AT_REGISTER 0x19 // @Rn, or @(0,Rn).
// A displacement without labels: one from which MOV.L reaches both words of a
// double, or one from -127 to 127.
#define SHCGEN_RULE_DOUBLE_DISP 0x1a
#define SHCGEN_RULE_ADD_OR_SUB_DISP 0x1b
#define SHCGEN_RULE_PUSHED_DOUBLE 0x1c
#define SHCGEN_RULE_SIGNED_ZERO 0x1d
#define SHCGEN_RULE_COUNT_0_TO_31 0x1e
#define SHCGEN_RULE_COUNT_0_TO_28 0x1f
#define SHCGEN_RULE_COUNT_29 0x20
#define SHCGEN_RULE_LOGICAL_29_TO_31 0x21
#define SHCGEN_RULE_ARITHMETIC_29_OR_30 0x22 // Either can rotate by T.
#define SHCGEN_RULE_ARITHMETIC_31 0x23       // Leaves the sign bit.
// A multiplier that expand_multiply_by_constant does within its budget.
#define SHCGEN_RULE_MULTIPLY_EXPANDS 0x24
#define SHCGEN_RULE_SIGNED_2 0x25
// A count that takes at most three instructions as a logical shift, as either
// shift, or, by an arithmetic shift alone, at most six.
#define SHCGEN_RULE_THREE_SHIFTS 0x26
#define SHCGEN_RULE_THREE_RIGHT_SHIFTS 0x27
#define SHCGEN_RULE_SIX_ARITHMETIC_SHIFTS 0x28
// A multiplier of two set bits, 1, 2, 8 or 16, each one shift instruction.
#define SHCGEN_RULE_TWO_SINGLE_SHIFTS 0x29
#define SHCGEN_RULE_LOGICAL_0_TO_28 0x2a
// A char in one of GBR's sections, under an & whose value is a condition, or
// anywhere.
#define SHCGEN_RULE_GBR_BYTE_TEST 0x2b
#define SHCGEN_RULE_GBR_BYTE 0x2c
#define SHCGEN_RULE_LOGICAL_30_OR_31 0x2d
// A signed divisor, a power of two by its exponent. Every table tests 2 first,
// by SHCGEN_RULE_SIGNED_2. The first takes 2, 3, 16, 17 and 24, whose
// arithmetic shift needs at most three instructions, and a table puts it
// before the second.
#define SHCGEN_RULE_SIGNED_POWER_SHORT 0x2e
#define SHCGEN_RULE_SIGNED_POWER_4_TO_30 0x2f
#define SHCGEN_RULE_SIGNED_POWER_2_TO_28 0x30
#define SHCGEN_RULE_SIGNED_POWER_29_OR_30 0x31
// A pointer, or an unsigned int or long: the operand, or what a cast makes of
// a float or a double. 0x34 takes only a bit field.
#define SHCGEN_RULE_UNSIGNED_LONG 0x32
#define SHCGEN_RULE_FLOAT_TO_UNSIGNED 0x33
#define SHCGEN_RULE_UNSIGNED_LONG_FIELD 0x34
#if SHC_RELEASE != 5010
#define SHCGEN_RULE_DOUBLE_TO_UNSIGNED 0x35 // Only an SH-4's cast asks.
#endif
#if SHC_RELEASE >= 5103
// A signed power of two that a remainder divides by. ADD #imm holds the first
// ones.
#define SHCGEN_RULE_SIGNED_2_TO_64 0x36
#define SHCGEN_RULE_SIGNED_POWER_FROM_128 0x37
#endif
#define SHCGEN_RULE_DEFAULT 0xff // Every operand passes.

// operand's row or column of a matrix. rules holds the matrix's rules for both
// axes, each a test byte and an index byte. The scan starts at pair number
// first. The result is the index of the first pair whose test operand passes. A
// test that the release has no case for never passes, and
// SHCGEN_RULE_DEFAULT always does, so each run of pairs that a scan starts must
// end with it. operand must not be null, and must have a parent for any rule
// that reads one.
short SHC_CDECL scan_matrix_rules(shcgen_node *operand, unsigned char *rules,
                                  signed char first);

// The template that pushes src, a value of type. A structure pushes node->val
// bytes. An array takes the scalar path, as a pointer does. Where doubles stay
// out of the DRs, usage SHCGEN_USE_LOCATION keeps a double's base register for
// the parent. Such a double in a mode no template takes reports
// SHCGEN_MSG_BAD_DOUBLE_PUSH, which ends the run.
shcgen_tmpl_header *SHC_CDECL select_push_template(signed char type,
                                                   shcgen_ea *src,
                                                   signed char usage,
                                                   shcgen_node *node);

// The template that moves a value of type from src to dst. A structure or
// array copies node->val bytes.
shcgen_tmpl_header *SHC_CDECL select_move_template(signed char type,
                                                   shcgen_ea *src,
                                                   shcgen_ea *dst,
                                                   shcgen_node *node);

// The template for node, an ASSIGN of a structure or array. node->child is
// the destination and its next the source, each with a descriptor. The
// first call, with after_operands 0, picks the template whose constraints
// the operands are evaluated under. An inline copy then loads both
// addresses. A second call, with after_operands 1, can pick a copy that uses
// either side's own base.
shcgen_tmpl_header *SHC_CDECL select_aggregate_assign_template(
    shcgen_node *node, int after_operands);

// The label of the runtime routine for node, a shift by the constant count in
// its right operand's value. A right shift is logical for an unsigned left
// operand, a pointer or an array, and arithmetic otherwise. The count must be
// from 0 to 31, which nothing here checks. Any other operator reports
// SHCGEN_MSG_BAD_ROUTINE, which ends the run.
short SHC_CDECL select_shift_routine(shcgen_node *node);

// The SHCGEN_CLASS_ of node's type, which indexes a selector's choices. const,
// volatile and the unsigned bit don't count. A type of no class reports
// SHCGEN_MSG_BAD_OPERAND_TYPE, which ends the run.
short SHC_CDECL operand_type_class(shcgen_node *node);

// The register that receives an operand's copy in node's template, by the slot
// that result_code names. Later entries may overwrite it, which the callers
// check. result_code is an SHCGEN_RESULT_ code: SLOT0, SLOT1, R0 or FR0. Any
// other result_code gives -1. So does a register that the register cache
// doesn't track, any but R0..R3 and FR0..FR3.
short SHC_CDECL template_copy_register(shcgen_node *node,
                                       unsigned char result_code);

// The template that pushes the address that src names. temp is the push's
// temporary register. An indexed address with temp as an addend takes apusha006
// or apusha007, which need no copy into temp. A mode no template takes reports
// SHCGEN_MSG_BAD_PUSH_ADDRESS, which ends the run.
shcgen_tmpl_header *SHC_CDECL
select_push_address_template(shcgen_ea *src, shcgen_ea *temp);

// The template that loads the address that src names into dst. A dst that isn't
// a register takes it as a store. A mode no template takes reports
// SHCGEN_MSG_BAD_LOAD_ADDRESS, which ends the run.
shcgen_tmpl_header *SHC_CDECL
select_load_address_template(shcgen_ea *src, shcgen_ea *dst);

// The template that stores src, a value of IL type type, into dst. temp is the
// scratch register's operand. A GPR store through @(disp,Rn) also takes a null
// temp, or one with base -1, for none. A GPR store from R0, or through it, to a
// symbol in one of GBR's sections makes dst itself GBR-relative: dst gets a new
// label list, and its old one is freed. A mode no template takes reports
// SHCGEN_MSG_BAD_STORE_MODE, which ends the run.
shcgen_tmpl_header *SHC_CDECL select_store_template(shcgen_ea *src,
                                                    shcgen_ea *dst,
                                                    shcgen_ea *temp,
                                                    signed char type);

// Take the first row of entries, a CPU condition list, whose predicate holds
// for node. A SHCGEN_CHOICE_DIRECT row's template goes to *tmpl_out, and the
// result is 0. Any other row's matrix goes to *matrix_out, and the result is
// reselect as passed. The other output is left as it was. entries must end with
// an SHCGEN_WHEN_DEFAULT row. A predicate that the release doesn't know reports
// SHCGEN_MSG_BAD_TEMPLATE_PREDICATE, which ends the run.
short SHC_CDECL select_by_predicate(shcgen_node *node,
                                    const shcgen_tmpl_cond *entries,
                                    shcgen_tmpl_header **tmpl_out,
                                    shcgen_tmpl_matrix **matrix_out,
                                    short reselect);

// The template for a transfer of src to dst of kind, an SHCGEN_TRANSFER_ code.
// extra, type, usage and node go to the selector of that kind. A forced
// transfer takes kind as it stands. Otherwise src equal to dst, neither
// volatile, needs no template and gives null. A load or push of an address
// becomes LOAD_ADDRESS or PUSH_ADDRESS, and AUTO takes the kind from the
// operands. AUTO forced, or an unknown kind, ends the run: it reports
// SHCGEN_MSG_BAD_FORCED_TRANSFER where forced and SHCGEN_MSG_BAD_TRANSFER_KIND
// where not.
shcgen_tmpl_header *SHC_CDECL select_transfer_template(
    int forced, unsigned int kind, shcgen_ea *src, shcgen_ea *dst,
    shcgen_ea *extra, signed char type, signed char usage, shcgen_node *node);

// Tests that the two bit-field selectors below share. n is a bit-field node
// with its descriptor, and SHCGEN_FIELD_TYPE(n) is its base type.
#define SHCGEN_FIELD_TYPE(n) ((n)->type & SHCGEN_TY_BASE_MASK)

// Whether an access to n may use a width other than its own type's, which a
// volatile n's may not. From R03 on, SHCGEN_FIELD_WAS_VOLATILE counts as well:
// descriptor setup sets it on a volatile node, whose type a parent can rewrite
// without the qualifier.
#if SHC_RELEASE >= 5103
#define SHCGEN_FLEXIBLE_FIELD_WIDTH(n)                                         \
    (((n)->type & SHCGEN_TY_VOLATILE) == 0 &&                                  \
     ((n)->desc->mode_flags & SHCGEN_FIELD_WAS_VOLATILE) == 0)
#else
#define SHCGEN_FLEXIBLE_FIELD_WIDTH(n) (((n)->type & SHCGEN_TY_VOLATILE) == 0)
#endif

// Whether n may be accessed base wide: its type is base, or any width goes.
#define SHCGEN_FIELD_CAN_USE(n, base)                                          \
    (SHCGEN_FLEXIBLE_FIELD_WIDTH(n) || SHCGEN_FIELD_TYPE(n) == (base))

// The template that stores node's right operand into the bit field that its
// left child names. Only a constant right operand gets a template fitted to the
// field. Any other takes the fallback, aassgn019. prepare_assign_node first
// calls this with before_operands 1, before it evaluates the operands. A
// one-bit field outside GBR's sections then gets aassgn044. Its later calls,
// with 0, come once the address and any folded constant are known.
shcgen_tmpl_header *SHC_CDECL select_bit_field_assign_template(
    shcgen_node *node, signed char before_operands);

// The template that loads node, a bit field, from the operand that its child's
// result gives. A one-bit field outside GBR's sections that none of the byte,
// word and longword loads takes, used as a condition, also gets
// SHCGEN_CONDITION_READY in node->desc->eval_flags.
shcgen_tmpl_header *SHC_CDECL
select_bit_field_load_template(shcgen_node *node);

// The label of the runtime routine that copies for node. An SHCGEN_IL_ARG of
// builtin SHCGEN_BUILTIN_STRCPY or SHCGEN_BUILTIN_STRCMP gets a string routine,
// and any other node a block move of node->val bytes. SHCGEN_WIDE_COPY picks
// the quick routine of either. An ARG of another builtin reports
// SHCGEN_MSG_BAD_ROUTINE, which ends the run.
short SHC_CDECL select_copy_routine(shcgen_node *node);

// The label of the runtime routine that converts from's value to to's type.
// From float or double, _stoi to _dtou choose by to's signedness. To float or
// double, _itos to _utod choose by from's. A pointer or array counts as
// unsigned. An integer to integer conversion reports SHCGEN_MSG_BAD_ROUTINE,
// which ends the run.
short SHC_CDECL select_conversion_routine(shcgen_node *from,
                                          shcgen_node *to);

#endif // SHCGEN_SELECT_H
