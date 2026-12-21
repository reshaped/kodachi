// Settle a pass's outputs and modes once its options are read. Predefine its
// macros, and find the CPU that SHCPU names.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

// How many of g_shcpu_values detect_env_shcpu compares: all nine in R10,
// the first eight in R26 and R28, and all ten from R31 on.
#if SHC_RELEASE == 5010
#define SHCPRM_CPU_LOOKUP_COUNT 9
#elif SHC_RELEASE >= 5031
#define SHCPRM_CPU_LOOKUP_COUNT 10
#else
#define SHCPRM_CPU_LOOKUP_COUNT 8
#endif
// g_shcpu_values' rows.
#define SHCPRM_SHCPU_SH1 0
#define SHCPRM_SHCPU_7000 1
#define SHCPRM_SHCPU_SH2 2
#define SHCPRM_SHCPU_7600 3
#define SHCPRM_SHCPU_SHDSP 4
#define SHCPRM_SHCPU_SH3 5
#define SHCPRM_SHCPU_7700 6
#define SHCPRM_SHCPU_SH3E 7
#define SHCPRM_SHCPU_SH4 8
#if SHC_RELEASE >= 5031
#define SHCPRM_SHCPU_SH2E 9
#endif

#if !defined(_MSC_VER)
// Return the output name. With given null, use the source's file name with
// its last extension replaced by extension. A source file name without a dot
// gets no extension. With given nonnull, return given unchanged if its file
// name has a dot. Otherwise free given and return a new copy with extension
// appended.
static char *output_name(char *given, const char *extension)
{
    const char *base;
    char *dot;
    char *path;

    if (!given) {
        base = file_name_of(g_prm.request->src_file);
        path = dup_string_n(base, (int)(strlen(base) + strlen(extension)));
        dot = strrchr(path, '.');
        if (dot) {
            *dot = '\0';
            strcat(path, extension);
        }
        return path;
    }
    if (strrchr(file_name_of(given), '.')) {
        return given;
    }
    path = dup_string_n(given, (int)(strlen(given) + strlen(extension)));
    strcat(path, extension);
    stock_free(given);
    return path;
}
#endif

void SHC_CDECL resolve_output_and_mode_options(void)
{
    // The original's scans of the source's file name and a -listfile name
    // test path[i] before i >= 0. So does the -objectfile scan before R31.
    // On a file name without a dot, they read path[-1], the byte before the
    // copy's allocation. Where that byte is a '.', the scans of the source's
    // file name write a NUL over it. The -listfile and -objectfile scans only
    // read it. The native build names the outputs through output_name.
#if defined(_MSC_VER)
    int i;
    char *path;
#endif
    short env_cpu;

#if SHC_RELEASE >= 5031
    // cpp_mode is the language the source compiles as, which the driver
    // and the source's extension chose. A -lang language overrides it. The
    // listing's extension follows cpp_mode. From R31 on, the original reads
    // language sign-extended, with MOVSX. Without the cast, VC4.1 and VC6
    // clear ECX and load CL instead.
    switch ((signed char)g_prm.request->language) {
    case SHCPRM_LANGUAGE_UNSET:
        if (g_prm.request->cpp_mode == 1) {
            select_listing_extension(1);
        } else {
            select_listing_extension(0);
        }
        break;
    case SHCPRM_LANGUAGE_CPP:
        g_prm.request->cpp_mode = 1;
        select_listing_extension(1);
        break;
    case SHCPRM_LANGUAGE_C:
        g_prm.request->cpp_mode = 0;
        select_listing_extension(0);
        break;
    }
#endif
    // -preprocessor writes no listing, debug information or browser data.
    // Before R31, its output takes the source's file name with
    // g_str_dot_pp's extension. From R31 on, build_intermediate_paths
    // names it instead, and the request asks for no .iop file.
    if (g_prm.request->cpp_info != 0 &&
        g_prm.request->cpp_info->preprocessor == 1) {
        g_prm.request->list_enabled = 0;
        g_prm.request->debug_enabled = 0;
        g_prm.request->cpp_info->browser = 0;
#if SHC_RELEASE >= 5031
        g_prm.request->iop_enabled = 0;
#elif !defined(_MSC_VER)
        g_prm.request->cpp_info->preprocessor_path =
            output_name(0, g_str_dot_pp);
#else
        path = dup_string_n(file_name_of(g_prm.request->src_file),
                            (int)strlen(g_prm.request->src_file) + 2);
        for (i = (int)strlen(path) - 1;
             path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
        }
        if (path[i] == '.') {
            path[i] = '\0';
            strcat(path, g_str_dot_pp);
        }
        g_prm.request->cpp_info->preprocessor_path = path;
#endif
    }
    // Without a listing, no -show flag stands. With one, SHC_LIST_EXPANSION
    // clears SHC_LIST_SOURCE. VC4.1 builds R10's, R32's and R01's originals
    // only with the flags copied to a local. It then holds the request in EAX
    // and the flags in CX. Read from the request at each use, the flags go
    // to AX and the request to ECX. No count of names above the function
    // restores the original's registers. R26, R28 and VC6 build either, and
    // so does R03 with another count.
    if (g_prm.request->list_enabled == 0) {
        g_prm.request->list_flags = 0;
    } else {
        short flags = g_prm.request->list_flags;
        if ((flags & SHC_LIST_SOURCE) != 0 &&
            (flags & SHC_LIST_EXPANSION) != 0) {
            g_prm.request->list_flags = (short)(flags ^ SHC_LIST_SOURCE);
        }
    }
    // For assembly output SHCASM writes .LINE directives in place of
    // object debug records.
    if (g_prm.request->code_mode == SHCPRM_CODE_ASM &&
        g_prm.request->debug_enabled == 1) {
        g_prm.request->debug_enabled = 0;
        g_prm.request->asm_line_directives = 1;
    }
    // A listing of assembly source shows no object code. VC4.1 builds R03's
    // original only with the flags read through a pointer. It then loads them
    // into CX and adds 6 to EAX. Read directly, they are addressed with LEA
    // ECX and loaded into AX, as R26, R28 and R32 need. R10, R01 and VC6
    // build either.
#if SHC_VC4 && SHC_RELEASE == 5103
    if (g_prm.request->list_enabled == 1 &&
        g_prm.request->code_mode == SHCPRM_CODE_ASM) {
        short *flags = &g_prm.request->list_flags;
        if ((*flags & SHC_LIST_OBJECT) != 0) {
            *flags ^= SHC_LIST_OBJECT;
        }
    }
#else
    if (g_prm.request->list_enabled == 1 &&
        g_prm.request->code_mode == SHCPRM_CODE_ASM &&
        (g_prm.request->list_flags & SHC_LIST_OBJECT) != 0) {
        g_prm.request->list_flags ^= SHC_LIST_OBJECT;
    }
#endif
#if !defined(_MSC_VER)
    if (g_prm.request->list_enabled == 1) {
        g_prm.request->list_output_path =
            output_name(g_prm.request->list_output_path, SHCPRM_LIST_EXTENSION);
    }
    g_prm.request->output_path = output_name(
        g_prm.request->output_path, g_prm.request->code_mode == SHCPRM_CODE_ASM
                                        ? g_asm_src_ext
                                        : g_str_dot_obj);
#else
    if (g_prm.request->list_enabled == 1) {
        if (g_prm.request->list_output_path == 0) {
            path = dup_string_n(file_name_of(g_prm.request->src_file),
                                (int)strlen(g_prm.request->src_file) + 3);
            for (i = (int)strlen(path) - 1;
                 path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
            }
            if (path[i] == '.') {
                path[i] = '\0';
                strcat(path, SHCPRM_LIST_EXTENSION);
            }
            g_prm.request->list_output_path = path;
        } else {
            path =
                dup_string_n(file_name_of(g_prm.request->list_output_path), 0);
            for (i = (int)strlen(path) - 1;
                 path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
            }
            if (i < 0) {
                stock_free(path);
                path = g_prm.request->list_output_path;
                g_prm.request->list_output_path =
                    dup_string_n(path, (int)strlen(path) + 4);
                strcat(g_prm.request->list_output_path, SHCPRM_LIST_EXTENSION);
            }
            stock_free(path);
        }
    }
    if (g_prm.request->output_path == 0) {
        path = dup_string_n(file_name_of(g_prm.request->src_file),
                            (int)strlen(g_prm.request->src_file) + 3);
        for (i = (int)strlen(path) - 1;
             path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
        }
        if (path[i] == '.') {
            path[i] = '\0';
            strcat(path, g_prm.request->code_mode == SHCPRM_CODE_ASM
                             ? g_asm_src_ext
                             : g_str_dot_obj);
        }
        g_prm.request->output_path = path;
    } else {
        path = dup_string_n(file_name_of(g_prm.request->output_path), 0);
#if SHC_RELEASE >= 5031
        for (i = (int)strlen(path) - 1; i >= 0 && path[i] != '.'; i--) {
#else
        for (i = (int)strlen(path) - 1;
             path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
#endif
        }
        if (i < 0) {
            stock_free(path);
            path = g_prm.request->output_path;
            g_prm.request->output_path =
                dup_string_n(path, (int)strlen(path) + 4);
            strcat(g_prm.request->output_path,
                   g_prm.request->code_mode == SHCPRM_CODE_ASM ? g_asm_src_ext
                                                               : g_str_dot_obj);
        }
        stock_free(path);
    }
#endif
    // SHCPU's CPU is compared, not its text: "7000" agrees with -cpu=sh1,
    // and "SH3E" differs from -cpu=sh3.
    env_cpu = detect_env_shcpu();
    if (g_prm.request->cpu == SHCPRM_CPU_UNSET) {
        if (env_cpu != SHCPRM_CPU_UNSET) {
            g_prm.request->cpu = env_cpu;
        } else {
            g_prm.request->cpu = SHCPRM_CPU_SH1;
        }
    } else if (env_cpu != SHCPRM_CPU_UNSET && g_prm.request->cpu != env_cpu) {
        report_message(SHCPRM_MSG_SPECIFIED_TWICE);
    }
    if (g_prm.request->cpu == SHCPRM_CPU_SH1) {
        g_prm.request->pic = 0;
    }
    if (g_prm.request->speed == SHCPRM_SPEED_SIZE) {
        g_prm.request->speed = 0;
        g_prm.request->size_flag = 1;
    }
    // -noinline zeroes inline_limit. So does a request with neither -inline
    // nor -noinline, unless it has both -speed and optimization.
    if ((g_prm.request->inline_mode == 0 &&
         (g_prm.request->speed == 0 || g_prm.request->optimize == 0)) ||
        g_prm.request->inline_mode == SHCPRM_NOINLINE) {
        g_prm.request->inline_limit = 0;
    }
    // -browser asks for debug information. Under -code=asmcode, R10 sets
    // debug_enabled even though the earlier .LINE step left it clear.
    // In that mode, later releases drop -browser and ask for .LINE
    // directives. From R31 on, they also warn SHCPRM_MSG_BROWSER_IGNORED.
    if (g_prm.request->cpp_info != 0 && g_prm.request->cpp_info->browser == 1) {
#if SHC_RELEASE == 5010
        g_prm.request->debug_enabled = 1;
#else
        if (g_prm.request->code_mode == SHCPRM_CODE_ASM) {
#if SHC_RELEASE >= 5031
            report_message_for_token(SHCPRM_MSG_BROWSER_IGNORED, g_str_browser);
#endif
            g_prm.request->cpp_info->browser = 0;
            g_prm.request->asm_line_directives = 1;
        } else {
            g_prm.request->debug_enabled = 1;
        }
#endif
    }
    // The SH3E becomes the SH3 with an FPU that flushes denormals and rounds
    // toward zero. From R31 on, the SH2E becomes the SH2 in the same way.
    // R10's SH4 flushes denormals and rounds toward zero. In later releases
    // the SH4 flushes unless -denormalize=on and rounds toward zero unless
    // -round=nearest. From R31 on, all three carry SHC_FPU_PRESENT.
    if (g_prm.request->cpu == SHCPRM_CPU_SH3E) {
        g_prm.request->fpu_flags |= SHC_FPU_FLUSH_DENORMALS;
        g_prm.request->fpu_flags |= SHC_FPU_ROUND_TO_ZERO;
#if SHC_RELEASE >= 5031
        g_prm.request->fpu_flags |= SHC_FPU_PRESENT;
#endif
        g_prm.request->cpu = SHCPRM_CPU_SH3;
    }
#if SHC_RELEASE >= 5031
    else if (g_prm.request->cpu == SHCPRM_CPU_SH2E) {
        g_prm.request->fpu_flags |= SHC_FPU_FLUSH_DENORMALS;
        g_prm.request->fpu_flags |= SHC_FPU_ROUND_TO_ZERO;
        g_prm.request->fpu_flags |= SHC_FPU_PRESENT;
        g_prm.request->cpu = SHCPRM_CPU_SH2;
    }
#endif
#if SHC_RELEASE == 5010
    if (g_prm.request->cpu == SHCPRM_CPU_SH4) {
        g_prm.request->fpu_flags |= SHC_FPU_FLUSH_DENORMALS;
        g_prm.request->fpu_flags |= SHC_FPU_ROUND_TO_ZERO;
    }
#else
    else if (g_prm.request->cpu == SHCPRM_CPU_SH4) {
        if (g_prm.request->denormalize == 0) {
            g_prm.request->fpu_flags |= SHC_FPU_FLUSH_DENORMALS;
        }
        if (g_prm.request->round_nearest == 0) {
            g_prm.request->fpu_flags |= SHC_FPU_ROUND_TO_ZERO;
        }
#if SHC_RELEASE >= 5031
        g_prm.request->fpu_flags |= SHC_FPU_PRESENT;
#endif
    }
    // On the SH4, -double=float gives way to -fpu=single, with warning
    // SHCPRM_MSG_DOUBLE_FLOAT_IGNORED. With both -double=float and
    // -fpu=double, SHCPRM also warns SHCPRM_MSG_SPECIFIED_TWICE and keeps
    // double precision. Any other CPU drops -fpu.
    if (g_prm.request->cpu == SHCPRM_CPU_SH4) {
        if (g_prm.request->double_as_float != 0) {
            g_prm.request->double_as_float = 0;
            report_message_for_token(SHCPRM_MSG_DOUBLE_FLOAT_IGNORED,
                                     g_str_double_float);
            if (g_prm.request->fpu_precision == SHCPRM_PRECISION_DOUBLE) {
                report_message(SHCPRM_MSG_SPECIFIED_TWICE);
            } else {
                g_prm.request->fpu_precision = SHCPRM_PRECISION_SINGLE;
            }
        }
    } else {
        g_prm.request->fpu_precision = 0;
    }
#endif
    // -optimize=0 forces -noloop. Otherwise a request without -loop or
    // -noloop takes -loop with -speed, and -noloop without it.
    if (g_prm.request->optimize == 0) {
        g_prm.request->loop = 0;
    } else {
        if (g_prm.request->speed == 1 &&
            g_prm.request->loop == SHCPRM_LOOP_UNSET) {
            g_prm.request->loop = 1;
        }
        if (g_prm.request->loop == SHCPRM_LOOP_UNSET) {
            g_prm.request->loop = 0;
        }
    }
    if (g_prm.request->output_encoding == SHCPRM_OUTCODE_UNSET) {
        g_prm.request->output_encoding =
            (unsigned char)g_prm.request->input_encoding;
    }
#if SHC_RELEASE >= 5031
    if (g_prm.request->code_mode == SHCPRM_CODE_ASM) {
        g_prm.request->iop_enabled = 0;
    }
    if (g_prm.request->debug_enabled == 1) {
        g_prm.request->dwi_enabled = 1;
    }
    // A C source drops -browser, with warning SHCPRM_MSG_BROWSER_IGNORED.
    if (g_prm.request->cpp_mode == 0 && g_prm.request->cpp_info->browser == 1) {
        report_message_for_token(SHCPRM_MSG_BROWSER_IGNORED, g_str_browser);
        g_prm.request->cpp_info->browser = 0;
    }
#endif
}

void SHC_CDECL add_default_defines(void)
{
    shc_cmn_str_node *node;

    if (g_prm.request->macro_options != 0) {
        for (node = g_prm.request->macro_options; node->next != 0;
             node = node->next) {
        }
        node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        node = node->next;
    } else {
        node = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        g_prm.request->macro_options = node;
    }
    switch (g_prm.request->cpu) {
    case SHCPRM_CPU_SH1:
        node->str = dup_string_n(g_str_def_sh1, 0);
        break;
    case SHCPRM_CPU_SH2:
#if SHC_RELEASE >= 5031
        if ((g_prm.request->fpu_flags & SHC_FPU_PRESENT) != 0) {
            node->str = dup_string_n(g_str_def_sh2e, 0);
        } else {
            node->str = dup_string_n(g_str_def_sh2, 0);
        }
#else
        node->str = dup_string_n(g_str_def_sh2, 0);
#endif
        break;
    case SHCPRM_CPU_SH3:
        // resolve_output_and_mode_options made the SH3E the SH3, so the
        // FPU's flags tell the two apart.
#if SHC_RELEASE >= 5031
        if ((g_prm.request->fpu_flags & SHC_FPU_PRESENT) != 0) {
#else
        if (g_prm.request->fpu_flags ==
            (SHC_FPU_FLUSH_DENORMALS | SHC_FPU_ROUND_TO_ZERO)) {
#endif
            node->str = dup_string_n(g_str_def_sh3e, 0);
        } else {
            node->str = dup_string_n(g_str_def_sh3, 0);
        }
        break;
    case SHCPRM_CPU_SH4:
        node->str = dup_string_n(g_str_def_sh4, 0);
        break;
    }
    if (g_prm.request->pic == 1) {
        node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        node = node->next;
        node->str = dup_string_n(g_str_def_pic, 0);
    }
    node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
        (int)sizeof(shc_cmn_str_node));
    node = node->next;
    if (g_prm.request->little_endian == 1) {
        node->str = dup_string_n(g_str_def_lit, 0);
    } else {
        node->str = dup_string_n(g_str_def_big, 0);
    }
#if SHC_RELEASE >= 5026
    if (g_prm.request->cpu == SHCPRM_CPU_SH4) {
        if (g_prm.request->fpu_precision == SHCPRM_PRECISION_SINGLE) {
            node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_str_node));
            node = node->next;
            node->str = dup_string_n(g_str_def_fps, 0);
        } else if (g_prm.request->fpu_precision == SHCPRM_PRECISION_DOUBLE) {
            node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_str_node));
            node = node->next;
            node->str = dup_string_n(g_str_def_fpd, 0);
        }
        if (g_prm.request->denormalize == 1) {
            node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_str_node));
            node = node->next;
            node->str = dup_string_n(g_str_def_don, 0);
        }
        if (g_prm.request->round_nearest == 1) {
            node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
                (int)sizeof(shc_cmn_str_node));
            node = node->next;
            node->str = dup_string_n(g_str_def_ron, 0);
        }
    } else if (g_prm.request->double_as_float == 1) {
#else
    if (g_prm.request->double_as_float == 1) {
#endif
        node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        node = node->next;
        node->str = dup_string_n(g_str_def_flt, 0);
    }
#if SHC_RELEASE >= 5026
    if (g_prm.request->cpp_info != 0 && g_prm.request->cpp_info->ecpp == 1) {
        node->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        node = node->next;
        node->str = dup_string_n(g_str_def_ecpp, 0);
    }
#endif
}

short SHC_CDECL detect_env_shcpu(void)
{
    short cpu;
    short name_index;
    const char *env;

    cpu = SHCPRM_CPU_UNSET;
    env = stock_getenv(g_str_env_shcpu);
    if (env != 0) {
#if SHC_RELEASE >= 5031
        // From R31 on, VC4.1 and VC6 build the originals only with an
        // unsigned compare. It branches on JB where a signed one has JL.
        // VC4.1 also widens the index with MOVSX before it.
        for (name_index = 0; (unsigned int)name_index < SHCPRM_CPU_LOOKUP_COUNT;
             name_index++) {
#else
        for (name_index = 0; name_index < SHCPRM_CPU_LOOKUP_COUNT;
             name_index++) {
#endif
            if (strcmp(env, g_shcpu_values[name_index]) == 0) {
                break;
            }
        }
        switch (name_index) {
        case SHCPRM_SHCPU_SH1:
        case SHCPRM_SHCPU_7000:
            cpu = SHCPRM_CPU_SH1;
            break;
        case SHCPRM_SHCPU_SH2:
        case SHCPRM_SHCPU_7600:
        case SHCPRM_SHCPU_SHDSP:
            cpu = SHCPRM_CPU_SH2;
            break;
        case SHCPRM_SHCPU_SH3:
        case SHCPRM_SHCPU_7700:
            cpu = SHCPRM_CPU_SH3;
            break;
        case SHCPRM_SHCPU_SH3E:
            cpu = SHCPRM_CPU_SH3E;
            break;
        // In R26 and R28, a search that fails also ends here.
        case SHCPRM_SHCPU_SH4:
            cpu = SHCPRM_CPU_SH4;
            break;
#if SHC_RELEASE >= 5031
        case SHCPRM_SHCPU_SH2E:
            cpu = SHCPRM_CPU_SH2E;
            break;
#endif
        default:
            report_message(SHC_MSG_BAD_ENV_VAR);
            break;
        }
    }
    return cpu;
}
