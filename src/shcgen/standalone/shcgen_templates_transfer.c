// Builtins, condition tests and transfers. select_transfer_template
// dispatches to the six selectors after select_builtin_template below.
//
//   ainlin   select_builtin_template, from g_builtin_tmpl_pool
//   ald      select_load_template
//   ast      select_store_template
//   alda     select_load_address_template
//   apusha   select_push_address_template
//   amv      select_move_template
//   apush    select_push_template
//
// The g_test_ lists between ainlin and ald have no header. Unless T
// already holds the condition, emit_branch_on_node_value picks a list
// by type and operand class and branches on T. Floating-point lists use
// FCMP/EQ on the FPU, general registers or a runtime call otherwise.
// R26 and R28 test a double on SH-4 against 1.0 instead of zero.
//
// ainlin033 implements st_ext. SHCASM expands EXTST into ADD #64 and
// sixteen FMOV.S stores to @-Rn. R26 and R28 add 64 before EXTST too,
// so st_ext(p) writes p+64 through p+127. R31 drops the first ADD.
//
// From R31, ald047 and ald048 load a double at @(R0,Rn) and ast031
// and ast032 store one. The second template of each pair swaps words
// for little-endian targets. Both stores add 4 to R0 to reach the second
// word and leave R0 changed. Neither header lists R0 in clobbers.
//
// From R03, ald049 loads a double that fits in a signed byte by moving
// the integer into a scratch register and converting it with LDS and
// FLOAT. double_fits_signed_byte accepts -0.0, which becomes +0.0.
#include "shcgen_emit.h"
#include "shcgen_standalone_tables.h"
#include "shcgen/transfer.inc"
