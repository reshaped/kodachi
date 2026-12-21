// R10 builds these sources as one unit, whose names above each function settle
// VC4.1's ties. Every later release takes choose_general_register and
// reset_r0_candidate from it.
#include "../scratch/choose.c"
#include "../scratch/r0_reservations.c"
#include "../scratch/reset_r0_candidates.c"
#include "../scratch/sort_logical_registers.c"
