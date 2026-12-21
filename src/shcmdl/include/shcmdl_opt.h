// The expression optimizer: the passes over each block's trees, the pattern
// rules that simplify one operator, reassociation, narrowing to char and
// short, constant propagation, and the special change of one comparison
// loop.
#ifndef SHCMDL_OPT_H
#define SHCMDL_OPT_H

#include "shcmdl_dag.h"
#include "shcmdl_fp.h"

// The rows of g_index_type_ranges.
#define INDEX_TYPE_COUNT 4

// A chain's kind tells collect_reassociation_terms which operators to
// flatten. A sum includes subtraction, and a unary minus belongs to a sum or
// a product.
#define REASSOC_NONE 0
#define REASSOC_ADD 1
#define REASSOC_MUL 2
#define REASSOC_AND 3
#define REASSOC_OR 4
#define REASSOC_XOR 5

// collect_reassociation_terms' results. A collection that succeeds can leave
// the list empty, where all the terms cancel.
#define REASSOC_COLLECTED 0
#define REASSOC_NO_MEMORY (-1)

// The bits of g_fold_warnings, which a binary fold's status sets and
// report_fold_warnings reports in this order.
#define FOLD_WARN_INVALID 0x02
#define FOLD_WARN_FLOAT_DIV_ZERO 0x04
#define FOLD_WARN_DIV_ZERO 0x08

// A pattern rule of g_pattern_rules, which simplifies one operator. It
// returns node, perhaps rewritten, or the tree now in node's place.
typedef il_node *(SHC_CDECL *shcmdl_pattern_rule)(il_node *node);

// A narrow integer type and the bytes, min_val to max_val, that a scaled
// array index of that type can span.
typedef struct index_type_range {
    int type;
    int max_val;
    int min_val;
} index_type_range;

// A term of a reassociated chain. op is the operator that joins it to the
// terms before it, IL_SUB for a subtracted term of a sum.
typedef struct reassoc_term reassoc_term;
struct reassoc_term {
    char op;
    char pad[3];
    il_node *node;
    reassoc_term *next;
};

// Each operator's pattern rule, or 0.
extern shcmdl_pattern_rule g_pattern_rules[IL_OP_CODES];
// char, unsigned char, short and unsigned short, in the order
// select_index_type_for_range tries them.
extern index_type_range g_index_type_ranges[INDEX_TYPE_COUNT];
// The terms of the chain being reassociated, and the nodes it no longer
// needs, linked through cmnexp. Each chain starts with both empty. Freeing
// either list leaves its head pointing at freed storage.
extern reassoc_term *g_term_list;
extern il_node *g_released_nodes;
// Nonzero when the chain has a side effect, which keeps its terms in order
// and uncancelled.
extern unsigned int g_reassoc_side_effect;
// The minus signs a product's terms gave up.
extern int g_negation_count;
// How many passes opt_exp_all_blocks has made over the function.
extern int g_opt_exp_pass;
// Nonzero while opt_exp's only rewrite is simplify_identical_operands.
extern int g_opt_exp_identical_only;
// The FOLD_WARN_ bits gathered since report_fold_warnings last ran.
extern short g_fold_warnings;
// Nonzero once the first pass is over: discard_unused_values then reports no
// statement without effect.
extern char g_suppress_no_effect_warning;
// The line of the last statement reported without effect.
extern unsigned short g_last_warned_line;
// The symbols the special change's matchers find: the two pointers p and q,
// and the index i.
extern short g_spec_sym1;
extern short g_spec_sym2;
extern short g_spec_index_sym;

// Optimize the expressions of every block after the entry, in reverse
// postorder, and count the pass in g_opt_exp_pass.
void SHC_CDECL opt_exp_all_blocks(void);

// Replace each statement of block with opt_exp's result. While
// g_opt_exp_pass is 0, report_fold_warnings reports each statement's fold
// warnings.
void SHC_CDECL opt_exp_block(bblock *block);

// Optimize the tree at node and return the tree that then stands in its
// place. While g_opt_exp_identical_only is set, the only rewrite is
// simplify_identical_operands. Otherwise optimize_array_index, in R03 only
// for the SH-1, and narrow_expression_size see node before its operands. The
// folds and pattern rules see it after them, only while node is still the
// result and its op is IL_CAST or above. When an operand's rewrite replaces
// node, the operand's tree is the result, and node's later operands stay as
// they were. The result's nodes counts its subtree modulo 256, and the
// result has IL_HAS_CALL when the subtree holds a call. node's
// IL_HAS_SIDE_EFFECT and IL_HAS_VOLATILE clear on entry, and
// discard_unused_values sets them again.
il_node *SHC_CDECL opt_exp(il_node *node);

// Fold node into a constant when it is a cast or an operator with a folder,
// and each operand is an IL_CONST. Return the new IL_CONST of node's
// unqualified type, which takes node's place and source position while node
// is freed, or node. A void node stays, and an array-typed node folds as
// TY_ULONG. A binary folder's status sets its FOLD_WARN_ bit in
// g_fold_warnings. An overflow or underflow sets none.
il_node *SHC_CDECL fold_constants(il_node *node);

// Convert the constant's value words at src, of type src_type, to dst_type
// at dst. A char or short result is extended to a full word by dst_type's
// signedness. Where g_convert_table holds no conversion between the types'
// classes, as from a class to itself, the words carry over, and src and dst
// may be one place.
void SHC_CDECL convert_constant(int dst_type, int src_type,
                                void *src, void *dst);

// Report at node each warning g_fold_warnings has gathered since the last
// report: SHCMDL_MSG_FLOAT_INVALID, SHCMDL_MSG_FLOAT_DIV_ZERO and
// SHCMDL_MSG_DIV_ZERO, in that order. Then clear g_fold_warnings.
void SHC_CDECL report_fold_warnings(il_node *node);

// Rewrite an IL_ASSIGN's conversion between float and unsigned int or long
// to pass through long, since the FPU converts only signed integers. A float
// store goes to expand_unsigned_to_float, and an unsigned one to
// expand_float_to_unsigned. Return node, which keeps its place.
il_node *SHC_CDECL expand_unsigned_float_assign(il_node *node);

// Rewrite the store x = (float)u, for an unsigned int or long u, as
//
//     x = (float)((t = (float)(long)u) < 0 ? t + 2^32 : t)
//
// with t a new float temporary. A u past LONG_MAX converts negative, and
// adding 2^32 brings it back. Any other store stays as it was. Return
// node.
il_node *SHC_CDECL expand_unsigned_to_float(il_node *node);

// Rewrite the store x = (unsigned)f, for a float f and an unsigned int or
// long x, as
//
//     x = (unsigned)(long)((t = f) > 2^31 ? t - 2^32 : t)
//
// with t a new float temporary. A value above 2^31 comes down by 2^32 into
// long's range. 2^31 itself does not, and (long) of it is out of range. Any
// other store stays as it was. Return node.
il_node *SHC_CDECL expand_float_to_unsigned(il_node *node);

// Run node's rule from g_pattern_rules, and return what it leaves in node's
// place, or node. The rule runs only where node is a cast or its tree holds
// no floating type. An assignment's rule also needs its left operand to have
// node's unqualified type, since a rule can replace an assignment with that
// operand. From R26 on, a floating x / c or x /= c whose operands both have
// node's unqualified type goes to float_div_by_const_to_mul instead, under
// SHCMDL_AGGRESSIVE_RECIPROCAL_DIV.
il_node *SHC_CDECL apply_pattern_rule(il_node *node);

// The pattern rules and their helpers. In a rule, x is node's first operand
// and y its second, and a variable is an IL_ID that isn't volatile. A rule
// returns node, perhaps rewritten, or the tree now in its place. A rule drops
// an operand's value or store only where the operand is a constant, a variable
// or clear of IL_HAS_VOLATILE. It repeats an operand only where the operand is
// a variable or clear of IL_HAS_SIDE_EFFECT.

// Drop TY_VOLATILE from cast node's type. Then node goes where its operand
// has that type already, and where both types are int or long of one
// signedness. There an operand other than an IL_ID takes the cast's type.
// Under another cast, node also goes where its tree has no floating type, and
// inner_cast_rank_ok and inner_cast_kind_ok accept the parent's, node's and
// the operand's types.
il_node *SHC_CDECL simplify_cast(il_node *node);

// Return 1 if the ranks of (outer_ty)(mid_ty)inner_ty let the middle cast go,
// else 0. mid_ty must rank at or above inner_ty or outer_ty under
// cast_type_rank with distinguish_float 0. Any two of the three that rank
// alike there must rank alike with it 1.
int SHC_CDECL inner_cast_rank_ok(char outer_ty, char mid_ty, char inner_ty);

// Return 1 if the kinds of (outer_ty)(mid_ty)inner_ty let the middle cast go,
// else 0. A floating or void inner_ty lets it go, and a struct, array or
// function one never does. Otherwise the cast stays in two cases, both with
// outer_ty ranked above mid_ty with float told apart: an unsigned or pointer
// inner_ty under a signed integer mid_ty of its rank, and a signed integer
// inner_ty under an unsigned or pointer mid_ty.
int SHC_CDECL inner_cast_kind_ok(char outer_ty, char mid_ty, char inner_ty);

// Return type's rank: 1 for void, 2 for char, 3 for short, 4 for int, long
// and pointers, 6 for double and 7 for long double. float ranks 4, or 5 where
// distinguish_float is nonzero. Signedness and qualifiers don't count. Any
// other type ranks 0.
int SHC_CDECL cast_type_rank(int distinguish_float, int type);

// -(-a) and ~(~a) become a, and -(a - b) becomes b - a.
il_node *SHC_CDECL simplify_negate(il_node *node);

// *&x becomes x, and &*p becomes p. For *&x, x first takes the dereference's
// type and val. Where x is a variable whose type or val differs, *&x
// stays.
il_node *SHC_CDECL simplify_deref_address(il_node *node);

// !(a op b) becomes the opposite comparison, where a and b are integers.
il_node *SHC_CDECL simplify_not(il_node *node);

// x++ and x-- become ++x and --x where IL_VALUE_USED is clear.
il_node *SHC_CDECL postfix_to_prefix_incdec(il_node *node);

// 0 + y becomes y, and x + 0 becomes x.
il_node *SHC_CDECL simplify_add(il_node *node);

// x - x becomes 0 for a variable x. 0 - y becomes -y, and x - 0 becomes x.
// The new constant or minus takes node's source position.
il_node *SHC_CDECL simplify_sub(il_node *node);

// Under SHCMDL_DEBUG_PRODUCTS, and under another product or a left shift by a
// constant, node stays. Otherwise a constant x first trades places with y.
// Then x * -1 becomes -x, x * 0 becomes the comma (x, 0), and x * 1 becomes
// x.
il_node *SHC_CDECL simplify_mul(il_node *node);

// x / x becomes 1 for a variable x. x / 1 becomes x, under a cast to node's
// type where x has another. A signed x / -1 becomes -x. An unsigned x / 2^k
// becomes x >> k, and so does (T)v / 2^k for an IL_ID v of unsigned char or
// short type, whose promotion is never negative.
il_node *SHC_CDECL simplify_div(il_node *node);

// x % x becomes 0 for a variable x. x % 1 and a signed x % -1 become (x, 0).
// An unsigned x % 2^k becomes x & (2^k - 1). Signedness is x's alone.
il_node *SHC_CDECL simplify_mod(il_node *node);

// x << 0 and x >> 0 become x. A signed -1 >> y becomes -1, and 0 << y and
// 0 >> y become 0, for a variable y.
il_node *SHC_CDECL simplify_shift(il_node *node);

// A constant x first trades places with y. For a variable v, v & v and v | v
// become v, and v | ~v and ~v | v become -1. x & 0 becomes (x, 0) and
// x | ~0 becomes (x, ~0). x & ~0 and x | 0 become x, or where node is a
// condition and x a cast of a bit-field, the bit-field. Under a cast to char
// or short, a mask with every bit of that width set goes: (char)(x & 0x1ff)
// becomes (char)x. x & 0xffff becomes (T)(unsigned short)x and x & 0xff
// becomes (T)(unsigned char)x, for T node's type, the mask perhaps under a
// cast.
il_node *SHC_CDECL simplify_bitand_bitor(il_node *node);

// A constant x first trades places with y. x ^ 0 becomes x, and x ^ -1
// becomes ~x. For a variable v, v ^ v becomes 0, and v ^ ~v and ~v ^ v
// become -1.
il_node *SHC_CDECL simplify_bitxor(il_node *node);

// x += 0 and x -= 0 become x. x += -y becomes x -= y, and x -= -y becomes
// x += y. Then x -= x becomes x = 0, for a variable x.
il_node *SHC_CDECL simplify_add_sub_assign(il_node *node);

// x *= 0 becomes x = 0, and x *= 1 becomes x. x *= 2 becomes x += x for a
// variable x. A signed x *= -1 becomes x = -x. Under SHCMDL_DEBUG_PRODUCTS node
// stays.
il_node *SHC_CDECL simplify_mul_assign(il_node *node);

// x /= x becomes x = 1 for a variable x, and x /= 1 becomes x. An unsigned
// x /= 2^k becomes x >>= k. A signed x /= -1 becomes x = -x.
il_node *SHC_CDECL simplify_div_assign(il_node *node);

// x %= x becomes x = 0 for a variable x, and so do x %= 1 and a signed
// x %= -1. x %= 2^k becomes x &= 2^k - 1, where x and the result are
// unsigned.
il_node *SHC_CDECL simplify_mod_assign(il_node *node);

// x <<= 0 and x >>= 0 become x.
il_node *SHC_CDECL simplify_shift_assign(il_node *node);

// x &= x and x |= x become x for a variable x. x &= 0 becomes x = 0, and
// x |= ~0 becomes x = ~0. x &= ~0 and x |= 0 become x. x &= 0xffff becomes
// x = (T)(unsigned short)x and x &= 0xff becomes x = (T)(unsigned char)x,
// for T node's type. Either mask may stand under a cast.
il_node *SHC_CDECL simplify_and_or_assign(il_node *node);

// x ^= x becomes x = 0 for a variable x, and x ^= 0 becomes x.
il_node *SHC_CDECL simplify_xor_assign(il_node *node);

// x = x becomes x, for a variable x.
il_node *SHC_CDECL simplify_self_assign(il_node *node);

// A constant x first trades places with y. v == v and v != v of one variable
// become 1 and 0. A char or short constant y out of its type's range makes
// node (x, 0) for == and (x, 1) for !=. x == 0 becomes !x and x != 0
// becomes !!x. Where node is a condition and x a cast of a bit-field, the
// cast goes for !=, and for == of an unsigned field.
il_node *SHC_CDECL simplify_equality(il_node *node);

// A constant x first trades places with y, and the comparison mirrors.
// Against an integer or pointer constant y out of its char or short type's
// range, the comparison becomes (x, 0) or (x, 1), the value it has for every
// x. So do x < MIN, x >= MIN, x > MAX and x <= MAX, for the limits of y's
// type.
il_node *SHC_CDECL simplify_relational(il_node *node);

// 0 && y becomes 0, and x || y with a nonzero constant x becomes 1. With any
// other constant x, x && y and x || y become !!y, or y's truth for a
// constant y. Any other || goes to merge_or_of_bit_tests. The result takes
// node's source position.
il_node *SHC_CDECL simplify_logical_and_or(il_node *node);

// x ? y : z with a constant x becomes y or z.
il_node *SHC_CDECL simplify_conditional(il_node *node);

// Fold x op x where same_common_expression finds the operands one value, and
// x's tree has no floating type. x - x, x % x, x != x and x ^ x become
// (x, 0), x / x and x == x become (x, 1), and x & x and x | x become x.
// x | ~x and x ^ ~x become (x, -1). 0 shifted by y, and a signed -1 shifted
// right by y, become (y, x) where y heads or joins a chain. x = x, x &= x and
// x |= x become x, and x -= x, x %= x, x ^= x and x /= x become x = 0 or
// x = 1. From R11 on those keep the right operand too, as (x, x) and
// (x, x = 0). Return the tree that replaces node, or node. A volatile node or
// operand stays, and so does an assignment whose left operand has another
// unqualified type.
il_node *SHC_CDECL simplify_identical_operands(il_node *node);

// Return 1 if a and b compute one value in the block DAG: a heads the chain
// b belongs to, or a lies below b on b's refchn chain. Return 0 otherwise,
// for a null operand, and where a and b are one node. When a is an
// assignment's operand, two member accesses at one byte offset compare by
// their bases, and so do two dereferences of non-arrays.
int SHC_CDECL same_common_expression(il_node *a, il_node *b);

// For a floating constant c, rewrite x / c as x * (1 / c) and x /= c as
// x *= (1 / c), and return node. The caller passes an IL_DIV or IL_A_DIV:
// the rewrite tests only that the right operand is a floating constant, then
// subtracts IL_DIV - IL_MUL from node->op. The reciprocal folds at the
// division's type, so a zero c sets FOLD_WARN_FLOAT_DIV_ZERO.
il_node *SHC_CDECL float_div_by_const_to_mul(il_node *node);

// (v | c1) || (v | c2) becomes v || (c1 | c2), and (v & c1) || (v & c2)
// becomes !!(v & (c1 | c2)), for one variable v and constants c1 and c2. The
// second form also matches with either operand under !!.
il_node *SHC_CDECL merge_or_of_bit_tests(il_node *node);

// Test constant node against the range of its char or short type. Return
// FOLD_OVERFLOW above it and FOLD_UNDERFLOW below it, or FOLD_OK within it
// and for any other type. An unsigned type counts any bit above its width as
// overflow.
int SHC_CDECL const_out_of_range(il_node *node);

// Return type's lowest value if is_min is nonzero, and its highest if not. A
// pointer's limits are unsigned int's, and the highest unsigned value
// returns as -1. Any other type code, a qualified one included, returns 0.
int SHC_CDECL type_limit(int is_min, int type);

// Return the comparison that op becomes when its operands trade places, or,
// with negate 1, its negation. Return -1 for an op that is no comparison, and
// for == and != unless negate is 1.
signed char SHC_CDECL mirror_or_negate_relop(int op, int negate);

// Return IL_B_AND if left and right are both &, IL_B_OR if both are |, and 0
// otherwise.
char SHC_CDECL common_bitop_pair(il_node *left, il_node *right);

// Return 1 if node is a constant equal to value in type, else 0. For integers
// and pointers both values convert to type first, so 0xff equals -1 in char.
// For a floating type, value converts as a signed integer.
unsigned int SHC_CDECL is_const_value(il_node *node,
                                      unsigned int value, int type);

// Return 1 if node or a node below it has a floating type, and 0 if not.
int SHC_CDECL tree_has_float(il_node *node);

// Write val's bits to terms[0] to terms[31] as 0 or 1, recode runs of 1 bits
// as differences of powers of two, and return how many of terms[0] to
// terms[limit] are then nonzero. limit is 30 with is_signed nonzero, where a
// negative val returns 0 and writes nothing, and 31 without. A run of 1 bits
// from bit l to bit h, with h below limit, becomes 2^(h + 1) - 2^l where it is
// three bits or more. A run of two does too where h + 2 is below limit, and
// bit h + 2 is 1 or bit h + 1 is -1.
int SHC_CDECL count_shift_add_terms(signed char *terms, int val,
                                    int is_signed);

// Reassociate the chain expr heads, a sum, a product or a chain of &, | or ^,
// at its outermost operator, which in a sum or product can be a unary minus.
// A product under a left shift by a constant stays, unless its right factor
// is zero. Return the rebuilt tree at expr's source position, a constant 0
// where every term cancelled, or expr where it heads no chain or a term cell
// can't be allocated. On that failure the operands stay in place, but cmnexp
// still links the nodes the collector put on g_released_nodes.
il_node *SHC_CDECL reassociate_expression(il_node *expr);

// (x << a) << b becomes x << (b + a), and likewise for >>. The innermost
// shift stays, with the summed count. Return it, or node for a single shift,
// a chain with side effects, a shift under the same shift, or a failed
// collection. Only g_term_list and g_released_nodes are reset: the collector
// still sees g_reassoc_side_effect and g_negation_count from the last
// reassociate_expression.
il_node *SHC_CDECL optimize_shift_chain(il_node *node);

// Add the terms of node's subtree to g_term_list, left to right. kind is the
// chain's REASSOC_ kind. An operator of another kind ends the walk, and its
// whole subtree is one term. Each operator walked goes on g_released_nodes.
// In a sum, neg flips the subtree's signs, and so does a unary minus, and
// each right operand of a subtraction flips them again. In a product, each
// unary minus and negative constant counts in g_negation_count. parent_op
// joins a term of an &, | or ^ chain, and pos goes unread. A constant term is
// a copy, and the original goes on g_released_nodes. The copy's val3.word is
// 0, which cuts a long double's third word. Without g_reassoc_side_effect,
// larger subtrees come first, by nodes read as a signed char, then variables
// by symbol number. Two reads of one variable cancel in x - x and x ^ x, and
// one goes in x & x and x | x. Constants fold together at the list's end.
// Return REASSOC_COLLECTED, or REASSOC_NO_MEMORY when pool_alloc fails.
int SHC_CDECL collect_reassociation_terms(il_node *node, short kind, short neg,
                                          char parent_op, int pos);

// Build the tree from g_term_list, left to right: +a, -b, +c becomes
// (a - b) + c. Each join takes its left operand's source position and its
// right term's unqualified type, but a sum onto an array keeps the array's.
// A subtracted first term gets a unary minus. An odd g_negation_count
// negates a root that is still an IL_MUL. The list must hold a term. Its
// cells are freed, and the caller resets g_term_list before using it
// again.
il_node *SHC_CDECL build_tree_from_terms(void);

// Move the first IL_ADD term after the head to the front of g_term_list, so
// that a sum starting with a subtraction needs no unary minus.
void SHC_CDECL move_positive_term_first(void);

// Free g_term_list's cells after a failed collection, with the constant
// copies they hold. The other terms still belong to the tree. g_term_list is
// left pointing at freed cells.
void SHC_CDECL free_term_list(void);

// Free the nodes on g_released_nodes: the chain's old operators, original
// constants and cancelled operands. g_released_nodes is left pointing at
// freed nodes.
void SHC_CDECL free_released_nodes(void);

// Narrow the multiply in root, an address base + i * stride. Where i is
// j + k for a constant k, the product splits: base + (j * stride +
// k * stride). select_index_type_for_range picks the product's type from the
// bytes the index can span. Without one, only an index k + j changes, to
// j + k. A multiply by a power of two is left for a shift, and from R04 on
// the multiply narrows only for the SH-1. A dereference of an array,
// *(base + k), becomes (*base) + k instead. Return the root of the
// result.
il_node *SHC_CDECL optimize_array_index(il_node *root);

// Return the type of the first g_index_type_ranges row that holds a scaled
// index of lo to hi bytes. A nonzero has_offset means offset is a nonzero
// element count. A row then counts only if a positive offset has offset *
// (stride + 1) <= max_val, or a negative one has stride > max_val / offset and
// offset * stride + max_val, wrapped to an int, above array_size. With no such
// row, the result is TY_ULONG if some row passed that test, else -1. TY_ULONG
// lets the displacement move outside the product without narrowing it, and -1
// forbids both.
signed char SHC_CDECL select_index_type_for_range(int hi, int lo,
                                                  int offset,
                                                  int stride,
                                                  int array_size,
                                                  int has_offset);

// Narrow node to the type its value is cut to, and return node or the node
// in its place. Under a cast to char or short, node computes in the cast's
// type: its operands are cast to it, and the cast goes. A char quotient or
// remainder of shorts narrows only to short, under the cast. A compound
// assignment drops or narrows its right operand's cast, or goes to
// narrow_compound_assignment. A & tested as a condition can go to
// narrow_bit_test_to_char. Any other shape comes back unchanged.
il_node *SHC_CDECL narrow_expression_size(il_node *node);

// Compute a compound assignment's right operand in the destination's char or
// short type where possible, and return node. /= and %= narrow only where
// the destination and the right operand agree in signedness. A unary
// operator over a cast then drops the cast, c /= -(int)d becoming c /= -d,
// unless the cast's operand is volatile. For +=, -=, *= and the bitwise
// assignments, a +, -, *, bitwise, unary - or ~ right operand runs in the
// destination's type, on operands cast to it.
il_node *SHC_CDECL narrow_compound_assignment(il_node *node);

// Return the NARROW_ code for (dst_ty)(mid_ty)src_ty, or 0 if the conversion
// cannot narrow. Each type is read as a signed byte. A src_ty of -1, for
// none, takes dst_ty's width, and leaves only dst_ty and mid_ty to compare
// for signedness.
int SHC_CDECL classify_size_conversion(signed char dst_ty, signed char mid_ty,
                                       signed char src_ty);

// Return 1 where node is its parent's condition, and 0 for any other
// operand. An if or ?: tests its first operand, a for its fourth, and a
// while or do its second. node must have a parent.
int SHC_CDECL is_condition_operand(il_node *node);

// lhs and rhs are the operands of a & used as a condition, one a cast and the
// other a cast or a constant. Where one is a char under #pragma gbr_base or
// gbr_base1, and the other a constant mask of 0 to 255, drop the casts and
// give the mask and the & the char's type. The mask keeps its value, even
// 255 for a signed char. Return the & in every case.
il_node *SHC_CDECL narrow_bit_test_to_char(il_node *lhs,
                                           il_node *rhs);

// Replace each cast among lhs and rhs with its operand, and free the cast.
// The caller reads the new operands from the parent afterwards.
void SHC_CDECL strip_operand_casts(il_node *lhs, il_node *rhs);

// Cast each operand to node's unqualified type: a cast is retyped in place,
// and any other operand gets a new cast above it.
void SHC_CDECL cast_operands_to_node_type(il_node *node);

// Propagate constants and share common expressions in every block after the
// entry. Through R03 the DAG and dataflow are rebuilt before each block.
// From R04 on they are built once, and not redone after a block changes.
void SHC_CDECL optimize_all_block_expressions(void);

// Build the DAG and reaching definitions, run optimize_expression_tree on
// each statement and forward_member_constant_store after it, then free the
// def-use tables. Through R03 the statements are block's. From R04 on they
// are every block's after the entry, and block goes unread.
void SHC_CDECL optimize_block_expressions(bblock *block);

// Run propagate_constants and then common_expression_to_temp on node's
// operands and then on node, and return what stands in node's place. stmt
// is the cell that holds node's statement, and block its block.
il_node *SHC_CDECL optimize_expression_tree(il_node *node,
                                            node_list *stmt,
                                            bblock *block);

// Put known constants into node's operands where they fit as immediates,
// and fold node once all its operands are constant. x op= k, with x's value
// c known, becomes x = c op k, folded. Return what stands in node's
// place.
il_node *SHC_CDECL propagate_constants(il_node *node);

// Make node the constant cnode: it takes cnode's op, type and value words,
// and its operands are freed. Return node.
il_node *SHC_CDECL overwrite_with_constant(il_node *node,
                                           il_node *cnode);

// Return node's rank by its whole type byte: CHAR_RANK, SHORT_RANK,
// WORD_RANK for int, long and pointers, FLOAT_RANK, DOUBLE_RANK or
// LDOUBLE_RANK. Signedness leaves the rank alone, but a qualified type, and
// any other, returns NO_RANK.
int SHC_CDECL node_type_rank(il_node *node);

// After the plain store s.m = c in stmt, put c for s.m in the next statement
// of the block. The store's target must be member accesses over a variable,
// with no side effect, indirection or floating type. The next statement must
// be no ++ or --, and its operands must have no side effect or indirection.
// In a store, only its right operand changes.
void SHC_CDECL forward_member_constant_store(node_list *stmt);

// Return 1 if node or an operand under it has a side effect or an & or *,
// and 0 otherwise or for a null node. The side effects are calls,
// assignments, ++ and --, bit-field accesses and volatile values.
int SHC_CDECL has_side_effect_or_indirection(il_node *node);

// Make each subtree of tree that matches target a constant of its own type,
// holding cnode's value. A replaced subtree's operands are freed. Only its
// first operand and the nodes under it leave the common-expression chains: a
// later operand is freed while still on its chain.
void SHC_CDECL replace_subtrees_with_constant(il_node *tree,
                                              il_node *target,
                                              il_node *cnode);

// The special change, under SHCMDL_SPECIAL_CHANGE_ENABLED, of the one loop
// special_change_body describes.

// Run special_change_body on g_func_node's body when the function takes
// exactly two parameters, and both are pointers.
void SHC_CDECL special_change(void);

// Look for this whole body before the flow graph is built:
//
//     for (i = 0; i < n; i++) {
//         a = p[0]->f[i];
//         b = q[0]->f[i];
//         if (a == 2) a = 0;
//         if (b == 2) b = 0;
//         if (a != b) { if (a < b) { return -1; } else { return 1; } }
//     }
//     return 0;
//
// i, a and b have register storage, and n has extern storage. p and q may be
// one variable, and need not be the function's parameters. The braces matter:
// each reset is a bare assignment, and each inner return has a block of its
// own. Replace the three ifs with build_spec_change_tree's tree. A body that
// doesn't match is left as it was, though g_spec_index_sym, g_spec_sym1 and
// g_spec_sym2 may already be set.
void SHC_CDECL special_change_body(il_node *body);

// Match the load of a = p[0]->f[i]: the first subscript selects a four-byte
// pointer, and f, at offset 0 of the structure, is itself a pointer to short
// or unsigned short. An inline array fails. Keep p's symbol in g_spec_sym1
// for load_number 1, and in g_spec_sym2 for 2. Return 1 on a match, else
// 0.
int SHC_CDECL match_spec_load(il_node *node, char load_number);

// For p[0]->f[i], subscript 1 matches 0 scaled by 4, a pointer's size, and
// subscript 2 matches g_spec_index_sym scaled by 2, a short's. The front end
// casts both indices to unsigned long first. Return 1 on a match, else 0.
int SHC_CDECL match_spec_scale(il_node *node, char subscript);

// Match if (x == 2) x = 0, for x the symbol symx, with both constants direct
// operands: a cast for an unsigned x fails. The caller has checked the
// operators. Return 1 on a match, else 0.
int SHC_CDECL match_spec_reset(il_node *node, short symx);

// Match the last test in the loop, node. special_change_body has checked the
// outer !=, its block and its empty else. The inner < must have two arms,
// each a block with one return: -1, as a unary minus applied to 1, and 1.
// Both comparisons must read sym1 and sym2, in that order. Return 1 on a
// match, else 0.
int SHC_CDECL match_spec_compare(il_node *node, short sym1, short sym2);

// Return the IL_IF that replaces the two resets and the comparison. Equal
// loads go on to the next pair without a test for 2. For unequal loads,
// each 2 compares as 0 in its own place. With a and b the symbols sym1 and
// sym2:
//
//     if (a != b) {
//         if (a == 2) {
//             if (b == 0) continue;
//             if (0 < b) return -1; else return 1;
//         } else if (b == 2) {
//             if (a == 0) continue;
//             if (a < 0) return -1; else return 1;
//         } else if (a < b) return -1; else return 1;
//     }
//
// Neither variable is written. The new comparisons are signed int even
// where the loads are unsigned. node goes unread.
il_node *SHC_CDECL build_spec_change_tree(il_node *node, short sym1,
                                          short sym2);

// Fill the two arms of blk's first operand, an IL_IF: an IL_CONTINUE and an
// IL_EMPTY. Return the continue, before which the caller puts the test for
// 0.
il_node *SHC_CDECL add_continue_to_first_child(il_node *blk);

// Give if_node the two exits of a comparison: return -1, then return 1.
// Return the return -1, before which the caller puts an IL_LT with the
// lesser value on the left.
il_node *SHC_CDECL add_return_one_pair(il_node *if_node);

// Return a new block that holds only its end, an IL_E_BLOCK. The block's
// parent is the block itself until the caller places it.
il_node *SHC_CDECL make_empty_block(void);

// Return symx == val as a new IL_EQ of an int IL_ID and an int constant.
il_node *SHC_CDECL make_id_equals_const(short symx, int val);

// Put two new IL_IF nodes, with no operands, before target.
void SHC_CDECL insert_two_if_nodes(il_node *target);

// Give a new temporary the next symbol number down from g_temp_symx and the
// next entry of g_leaf_table, cleared, and return the entry's number. When
// that number reaches SHCMDL_LEAF_LIMIT, abandon the function's optimization
// through abort_function_optimization, which doesn't return. The register
// allocator calls it.
short SHC_CDECL new_temporary_leaf(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(index_type_range) == 0x0c &&
                      SHC_OFFSETOF(index_type_range, max_val) == 0x04 &&
                      SHC_OFFSETOF(index_type_range, min_val) == 0x08 &&
                      sizeof(reassoc_term) == 0x0c &&
                      SHC_OFFSETOF(reassoc_term, node) == 0x04 &&
                      SHC_OFFSETOF(reassoc_term, next) == 0x08,
                  shcmdl_opt_layout);
#endif

#endif // SHCMDL_OPT_H
