// select_node_template starts with an operator's selector. For *, /,
// <<, >> and their assignments, select_cpu_variant first chooses one
// from the g_variant_ rows by CPU and optimization mode.
//
// A selector maps a type class or pair of classes to {index, kind}.
// Its targets[index] is a template, an operand matrix or a condition
// list. The first true condition yields a template or a matrix.
// {0xff, 0xff} marks a class the selector cannot take.
//
// In a matrix the left operand picks the row and the right picks the
// column. Each axis has an entry for TEMP, FIXED, CONSTANT and OTHER,
// in that order. A fixed index goes straight to the row or column.
// At -1, scan_matrix_rules starts at first_rule and takes the index
// of the first test the operand passes. row_bytes counts four bytes
// per cell even on a 64-bit host.
//
// For example, post-incrementing a pointer in a fixed register picks
// row 0 if ADD #imm can add the stride. A stride above 127 takes row 1.
//
// From R03, % and %= distinguish signed constant powers of two. Column
// 1 covers 2 through 64, column 2 covers 128 and up. Other divisors
// use column 0. The new %= matrix occupies slot 9. Slots 0 and 6 remain
// in the array even though no type pair selects them.
#include "shcgen_select.h"
#include "shcgen_standalone_tables.h"
#include "shcgen/matrices.inc"
