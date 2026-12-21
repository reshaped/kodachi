// The .sua reader leaves an unused base or index at zero.
#include "shcpep_reorder.h"

void SHC_CDECL shift_ea_registers(shcpep_ea *operand)
{
    operand->base = g_reg_remap_table[operand->base];
    operand->index = g_reg_remap_table[operand->index];
}
