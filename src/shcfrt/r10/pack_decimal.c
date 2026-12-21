// The two packers build as one unit, float's first. With double's first,
// VC4.1 changes R10's pack_bigint_to_float and VC4.2 changes R01's
// pack_bigint_to_double.
#include "../softfloat/fp_pack_float.c"

#include "../softfloat/fp_pack_double.c"
