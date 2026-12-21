// Arithmetic, shifts and casts. In the imported tables g_tmpl_NAME is
// the header and s_entries_NAME is the sequence it runs. The sequence
// ends at SHCGEN_TEMPLATE_END. R10 encodes operand descriptors directly.
// Later releases use indices into g_operand_desc_table.
//
//   acast   casts
//   amncm   unary - and ~
//   apre    ++x and --x
//   apost   x++ and x--
//   aadd    + and some floating-point -, * and /
//   asub    -
//   amul    *
//   advmd   / and %
//   adiv    / and, from R03, % by a power of two
//   asl     <<
//   asr     >>
//   abop    &, ^ and |
//   aaadd   compound assignments, continued in shcgen_templates_assign.c
//
// Three casts illustrate how operand classes select a sequence. acast001
// extends a temporary in its own register. acast002 extends a fixed operand
// into a new register so the original keeps its value. acast003 loads a
// constant or memory operand into a new register. template_sequence.c can
// skip its optional extension if the load already sign-extended the value.
//
// From R03, SHCGEN_MACRO_SIGNED_SHIFT_SEQUENCE can branch on the sign of
// its operand when optimizing for speed. Both paths shift logically. The
// negative path complements the value before and after the shift. The
// continuation entry names the scratch register for the two jumps.
#include "shcgen_standalone_tables.h"
#include "shcgen/arith.inc"
