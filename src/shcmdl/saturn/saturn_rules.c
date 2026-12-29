// Sega Saturn SHCMDL rules:
// MDL_NO_IMM, MDL_NO_REGISTER, MDL_MASK_WORD, MDL_OR_TESTS, and
// MDL_TEST_MULTIPLE.
#include "shc_v4_profile.h"
#include "shcmdl_v4_rules.h"

int shcmdl_no_imm(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_hex_or_int("MDL_NO_IMM", 3);
    }
    return cached;
}

int shcmdl_register_weight(void)
{
    static int cached = -1;

    if (cached < 0) {
        int dflt = (shc_v4_profile() == SHC_PROFILE_SATURN) ? 0 : 1;
        cached = shc_v4_env_hex_or_int("MDL_NO_REGISTER", dflt) == 0;
    }
    return cached;
}

int shcmdl_mask_word(void)
{
    static int cached = -1;

    if (cached < 0) {
        shc_v4_profile_id prof = shc_v4_profile();
        int dflt = (prof == SHC_PROFILE_SATURN || prof == SHC_PROFILE_SBL601 ||
                    prof == SHC_PROFILE_CPK)
                       ? 1
                       : 0;
        cached = shc_v4_env_int("MDL_MASK_WORD", dflt);
    }
    return cached;
}

int shcmdl_or_tests(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_OR_TESTS", 1);
    }
    return cached;
}

int shcmdl_test_multiple(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("MDL_TEST_MULTIPLE", 1);
    }
    return cached;
}
