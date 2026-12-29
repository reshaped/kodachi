// Sega Saturn SHCPEP rule: PEP_POST_INC.
#include "shc_v4_profile.h"
#include "shcpep_v4_rules.h"

int shcpep_keep_memory_post_inc(void)
{
    static int cached = -1;

    if (cached < 0) {
        cached = shc_v4_env_int("PEP_POST_INC", 1);
    }
    return cached != 0;
}
