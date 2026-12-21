// Each table's growth unit and record size, by table number. -1 marks a slot
// no table uses.
#include "lnk_driver.h"
#include "lnk_tables.h"
const int g_table_quantum[LNK_TABLE_COUNT] = {
#include "lnk/table_quantum.inc"
};

const int g_table_stride[LNK_TABLE_COUNT] = {
#include "lnk/table_stride.inc"
};
