// Sega Saturn SHCASM rule: ASM_VOLATILE.
#include "shc_v4_profile.h"
#include "shcasm_v4_rules.h"

static int volatile_mode(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_ADX || prof == SHC_PROFILE_FFS) ? 0 : 2;
        cached = shc_v4_env_int("ASM_VOLATILE", dflt);
    }
    return cached;
}

int shcasm_volatile_fence(const shcasm_inst_record *rec)
{
    return (rec->flags & SHCASM_SCHEDULE_BARRIER) != 0 && volatile_mode() == 0;
}

int shcasm_volatile_orders(const shcasm_inst_record *rec)
{
    return (rec->flags & SHCASM_SCHEDULE_BARRIER) != 0 && volatile_mode() == 1;
}
