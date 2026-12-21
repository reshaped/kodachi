// Find the directories the environment names.
#include "shctil_io.h"

char *SHC_CDECL get_env_dir(const char *env_name, int *ok_out)
{
    char *val;
    char *result;
    int i;

    result = 0;
    *ok_out = 1;
    val = stock_getenv(env_name);
    if (val != 0) {
        if (val[0] == '\0') {
            // VC4.1, R10 to R03, builds the original only with the NUL read
            // from val[0]. It then stores CL, which the test has loaded. With
            // '\0' it stores BL and keeps result in EBX, where the original has
            // EDI. VC6 takes either.
            g_env_dir_buf[0] = val[0];
            result = g_env_dir_buf;
        } else {
            for (i = 0; val[i] != '\0' && i < SHCTIL_ENV_LIMIT; i++) {
                g_env_dir_buf[i] = val[i];
            }
            if (i == SHCTIL_ENV_LIMIT) {
                if (val[SHCTIL_ENV_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCTIL_ENV_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCTIL_ENV_LIMIT] = '\0';
                        result = g_env_dir_buf;
                    }
                } else {
                    *ok_out = 0;
                }
            } else {
                if (g_env_dir_buf[i - 1] == '\\') {
                    g_env_dir_buf[i] = '\0';
                } else {
                    g_env_dir_buf[i] = '\\';
                    g_env_dir_buf[i + 1] = '\0';
                }
                result = g_env_dir_buf;
            }
        }
    }
    return result;
}

#if SHC_RELEASE >= 5026 && SHC_RELEASE < 5031

void SHC_CDECL select_compiler_env_names(int is_cpp)
{
    if (is_cpp == 0) {
        g_env_inc_name = g_str_shc_inc;
        g_env_tmp_name = g_str_shc_tmp;
        g_env_lib_name_c = g_str_shc_lib;
        g_env_lib_name_d = g_str_shc_lib;
        g_env_lib_name_a = g_str_shc_lib;
        g_env_lib_name_b = g_str_shc_lib;
    } else {
        g_env_inc_name = g_str_shcpp_inc;
        g_env_tmp_name = g_str_shcpp_tmp;
        g_env_lib_name_c = g_str_shcpp_lib;
        g_env_lib_name_d = g_str_shcpp_lib;
        g_env_lib_name_a = g_str_shcpp_lib;
        g_env_lib_name_b = g_str_shcpp_lib;
    }
}
#endif
