// Populate the common pair for a slot candidate or a record it must cross.
#ifndef SHCPEP_DELAY_MASKS_H
#define SHCPEP_DELAY_MASKS_H

#include "shcpep_mask.h"
#include "shcpep_registers.h"

// The conflict test intersects writes with uses in both directions.
// Put a write in both sets to catch two writes to the same register.
#define USE_FIXED(r) ADD_FIXED_REGISTER(g_common_use_mask, r)
#define DEF_FIXED(r) ADD_FIXED_REGISTER(g_common_def_mask, r)
#define WRITE_FIXED(r)                                                         \
    {                                                                          \
        DEF_FIXED(r);                                                          \
        USE_FIXED(r);                                                          \
    }

#define USE_REGISTER(r) ADD_REGISTER(g_common_use_mask, r)
#define DEF_REGISTER(r) ADD_REGISTER(g_common_def_mask, r)
#define WRITE_REGISTER(r)                                                      \
    {                                                                          \
        DEF_REGISTER(r);                                                       \
        USE_REGISTER(r);                                                       \
    }

// The expansion can use a scratch register as both source and destination.
#define MACRO_FIXED(rec, r)                                                    \
    {                                                                          \
        if (macro_record_changes_register(rec, r)) {                           \
            WRITE_FIXED(r);                                                    \
        }                                                                      \
        if (macro_record_references_register(rec, r)) {                        \
            USE_FIXED(r);                                                      \
        }                                                                      \
    }

#define MACRO_TEMP(rec)                                                        \
    {                                                                          \
        if (macro_record_changes_register(rec, (signed char)(rec)->tmp)) {     \
            WRITE_REGISTER((signed char)(rec)->tmp);                           \
        }                                                                      \
        if (macro_record_references_register(rec, (signed char)(rec)->tmp)) {  \
            USE_REGISTER((signed char)(rec)->tmp);                             \
        }                                                                      \
    }

#define IS_MEMORY_MODE(mode)                                                   \
    (((mode) >= SHC_EA_INDIRECT && (mode) <= SHC_EA_POSTINC) ||                \
     ((mode) >= SHC_EA_DISP && (mode) <= SHC_EA_GBR_INDEXED))

#endif // SHCPEP_DELAY_MASKS_H
