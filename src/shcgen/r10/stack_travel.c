// R10 builds these sources as one unit, whose names above each function settle
// VC4.1's ties. R28 and every release from R31 on but R01 take
// update_stack_travel from it, and R28 new_ea_operand too.
#include "../frame/stack_travel.c"
#include "../addr/new_operand.c"
#include "../frame/fpscr_stack.c"
#include "../io/emit_node.c"
