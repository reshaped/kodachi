// R10 builds the rounding and bigint_mul_norm as one unit, the rounding first,
// against the image's order. With fp_mul_norm.c first, VC4.1 changes
// bigint_round_even through R03 and R10's bigint_mul_norm.
#include "../softfloat/fp_round.c"

#include "../softfloat/fp_mul_norm.c"
