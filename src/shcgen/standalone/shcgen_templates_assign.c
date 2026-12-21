// Assignment, comparisons and address operations.
//
//   aaadd   compound assignments, begun in shcgen_templates_arith.c
//   aamul   *= and some forms of += without an FPU
//   aadiv   /= and %=
//   aasl    <<=
//   aasr    >>=
//   aaop    &=, ^= and |=
//   aid     a function's address in position-independent code
//   aqual   a member that ++, -- or op= updates through @(R0,Rn)
//   aamper  unary &
//   anot    !
//   abqual  a bit-field's value
//   aassgn  =, including stores to bit-fields and copies of structures
//   aequal  == and !=
//   acomp   <, <=, > and >=
//
// On SH-4, anot009 tests !d for a double. R26 and R28 compare d with
// 1.0, as g_test_double_fpu_entries does. R31 and later compare with zero.
//
// From R03 select_bit_field_assign_template takes aassgn050 in place of
// aassgn017 when bit_field_byte_offset is odd. Both load, merge and store
// a word. aassgn017 adds the byte offset to the address it loads, while
// aassgn050 uses the address as SHCGEN_OPERAND_LEFT_VALUE gives it.
//
// aassgn029 through aassgn033 copy a structure in longs. From R03
// SHCGEN_MACRO_COPY_ALIGNED_WORDS loads each pair before it stores either.
// The continuation entry names a second register for the second long.
#include "shcgen_standalone_tables.h"
#include "shcgen/assign.inc"
