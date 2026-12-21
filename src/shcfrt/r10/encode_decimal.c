// R10 builds the bit shift and the IEEE encoders as one unit, the shift first,
// against the image's order. With float_encode.c first, VC4.1 builds R10's
// bigint_shl_bits two bytes short and changes its bigint_add and
// bigint_shl1.
#include "../softfloat/bigint_shl_bits.c"

#include "../softfloat/float_encode.c"
