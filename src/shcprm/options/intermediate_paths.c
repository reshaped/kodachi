// Name a pass's intermediate files, and check that its output files can be
// written.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"
#include "shcprm_request.h"

// The macros below are build_intermediate_paths's steps, and use its locals.
// SHCPRM_BUILD_NAMED_PATH appends extension to g_path_buf, copies the result to
// buffer and sets field to a new copy of it. SHCPRM_BUILD_STEM_PATH first cuts
// g_path_buf at dot, where the stem ends. SHCPRM_BUILD_TEMP_PATH sets field to
// a new copy of a new temporary file's path with extension.
//
// In R04 and later, VC6 builds the original only with strcpy inside
// dup_string_n's call. It then pushes strcpy's result from a register. With
// strcpy in a statement of its own, VC6 pushes the buffer as a constant. In
// SHCPRM_BUILD_TEMP_PATH it also pushes dup_string_n's 0 after the call to
// make_temp_path_with_ext, where the original pushes it before. VC4.1 builds
// either.
#define SHCPRM_BUILD_NAMED_PATH(field, extension, buffer)                      \
    g_prm.request->field =                                                     \
        dup_string_n(strcpy(buffer, strcat(g_path_buf, extension)), 0)
#define SHCPRM_BUILD_STEM_PATH(field, extension)                               \
    do {                                                                       \
        g_path_buf[dot] = '\0';                                                \
        SHCPRM_BUILD_NAMED_PATH(field, extension, g_path_copy);                \
    } while (0)
#define SHCPRM_BUILD_TEMP_PATH(field, extension)                               \
    g_prm.request->field = dup_string_n(                                       \
        strcpy(g_path_copy, make_temp_path_with_ext(extension)), 0)

#if SHC_RELEASE >= 5031
// Room for ".pp" after a name.
#define SHCPRM_PP_ROOM 3

// SHCPRM_APPEND_PP_EXTENSION appends the extension of the preprocessor's output
// to out: ".pp" for a C++ source, and ".p" for a C source.
#define SHCPRM_APPEND_PP_EXTENSION(out)                                        \
    do {                                                                       \
        if (g_prm.request->cpp_mode == 1) {                                    \
            strcat((out), g_str_dot_pp);                                       \
        } else {                                                               \
            strcat((out), g_str_dot_p);                                        \
        }                                                                      \
    } while (0)

#if SHC_RELEASE >= 5108
#define SHC_V51_SIDECAR_INFO shc_cmn_info
#define SHC_V51_SOURCE_MEMBER src_file
#define SHC_V51_OBJECT_MEMBER output_path
#define SHC_V51_SIDECAR_FATAL report_message
#include "shc_v51_sidecar.h"

// A sidecar is the .dtb, .iop or .dwi file, each kept in a directory of its
// own. SHCPRM_BUILD_SIDECAR_PATH makes directory beside the object if it is
// missing, and sets field to a sidecar's path. From R08 on, that path is a new
// temporary file's, which SHCTIL later moves into directory. Earlier
// releases put the temporary file's name in directory itself.
#define SHCPRM_BUILD_SIDECAR_PATH(directory, extension, field)                 \
    do {                                                                       \
        strcpy(g_path_copy, g_prm.request->output_path);                       \
        len =                                                                  \
            (int)strlen(g_path_copy) - (int)strlen(file_name_of(g_path_copy)); \
        g_path_copy[len] = '\0';                                               \
        strcat(g_path_copy, (directory));                                      \
        if (SHCPRM_ACCESS_UNLESS_EMPTY(g_path_copy, SHC_ACCESS_EXISTS) != 0) { \
            stock_mkdir(g_path_copy);                                          \
        }                                                                      \
        SHCPRM_BUILD_TEMP_PATH(field, extension);                              \
    } while (0)
#else
// The temporary path's last backslash joins directory and the file's name. A
// temporary path without one follows directory with nothing between.
#define SHCPRM_BUILD_SIDECAR_PATH(directory, extension, field)                 \
    do {                                                                       \
        strcpy(g_path_copy, g_prm.request->output_path);                       \
        len =                                                                  \
            (int)strlen(g_path_copy) - (int)strlen(file_name_of(g_path_copy)); \
        g_path_copy[len] = '\0';                                               \
        strcat(g_path_copy, (directory));                                      \
        if (SHCPRM_ACCESS_UNLESS_EMPTY(g_path_copy, SHC_ACCESS_EXISTS) != 0) { \
            stock_mkdir(g_path_copy);                                          \
        }                                                                      \
        strcpy(g_path_tmp, make_temp_path_with_ext(extension));                \
        pos = (short)strlen(g_path_tmp);                                       \
        while (pos > 0 && g_path_tmp[pos] != '\\') {                           \
            pos--;                                                             \
        }                                                                      \
        strcat(g_path_copy, &g_path_tmp[pos]);                                 \
        g_prm.request->field = dup_string_n(g_path_copy, 0);                   \
    } while (0)
#endif
#endif

// SHCPRM_CHECK_SIDECAR checks that a sidecar's final file can be written.
// Before R08 that file takes the source's stem, in the directory of the
// path given. From R08 on, shc_v51_sidecar_path names it, unless the files
// are kept.
#if SHC_RELEASE >= 5108
#define SHCPRM_CHECK_SIDECAR(sidecar_path, kind)                               \
    do {                                                                       \
        if ((g_prm.request->driver_flags & SHC_CMN_KEEP_INTERMEDIATES) != 0) { \
            path = dup_string_n((sidecar_path), 0);                            \
        } else {                                                               \
            path = shc_v51_sidecar_path(g_prm.request, (kind));                \
        }                                                                      \
        check_output_writable(path);                                           \
        stock_free(path);                                                      \
    } while (0)
#elif SHC_RELEASE >= 5026
// Room for a sidecar's extension, such as ".dtb", and the NUL.
#define SHCPRM_SIDECAR_EXT_ROOM 5

#define SHCPRM_CHECK_SIDECAR(sidecar_path, extension)                          \
    do {                                                                       \
        src = g_prm.request->src_file;                                         \
        sidecar = (sidecar_path);                                              \
        base_len = (int)strlen(file_name_of(src));                             \
        dir_len = (int)strlen(sidecar) - (int)strlen(file_name_of(sidecar));   \
        src_dir_len = (int)strlen(src) - base_len;                             \
        buf = (char *)alloc_zeroed_or_fatal(base_len + dir_len +               \
                                            SHCPRM_SIDECAR_EXT_ROOM);          \
        stock_strncpy(buf, sidecar, (unsigned int)dir_len);                    \
        strcat(buf, &src[src_dir_len]);                                        \
        k = (int)strlen(buf);                                                  \
        while (k > 0 && buf[k] != '.') {                                       \
            k--;                                                               \
        }                                                                      \
        if (buf[k] == '.') {                                                   \
            buf[k] = '\0';                                                     \
        }                                                                      \
        strcat(buf, (extension));                                              \
        check_output_writable(buf);                                            \
        stock_free(buf);                                                       \
    } while (0)
#endif

#if SHC_RELEASE == 5010 && defined(_MSC_VER)
// The command that makes a directory, which its path follows.
#define SHCPRM_MKDIR "mkdir "
#endif

#if SHC_RELEASE >= 5103
// -extra=asm=1000. From R03 on, a pass that keeps no intermediate files
// then asks for no .iop file.
#define SHCPRM_ASM_NO_IOP 0x1000
#endif

void SHC_CDECL build_intermediate_paths(void)
{
    int dot;
    int len;
#if SHC_RELEASE < 5108
    // Each scan for a backslash starts pos at strlen cut to a short. From
    // R10 to R04, the original sign-extends that length from CX with MOVSX.
    // Without the cast, VC4.1 and VC6 drop the MOVSX and scan from the length
    // in ECX.
    int pos;
    int j;
#endif
    shc_file *fp;
#if SHC_RELEASE >= 5108
    int base_len;
#elif SHC_RELEASE >= 5026
    const char *src;
    const char *sidecar;
    int base_len;
    int dir_len;
    int src_dir_len;
    // R01 matches only with k above buf and i above path, and the other
    // VC4.1 releases only with them below. In the other order, VC4.1 swaps
    // the base and index registers of each byte compare in the scans for a
    // dot, as in [EDX+ECX] where R01 has [ECX+EDX].
#if SHC_RELEASE == 5101
    int k;
    char *buf;
#else
    char *buf;
    int k;
#endif
#endif
#if SHC_RELEASE >= 5031
    // Points into file_name_of's buffer, which its next call overwrites.
    const char *pp_name;
#if SHC_RELEASE == 5101
    int i;
    char *path;
#else
    char *path;
    int i;
#endif
#endif

    if ((g_prm.request->driver_flags & SHC_CMN_KEEP_INTERMEDIATES) != 0) {
        strcpy(g_path_buf, g_prm.request->src_file);
        dot = (int)strlen(g_path_buf);
        // A source name without a dot, which the R31 to R01 C++ driver
        // lets through, sends the original's scan below g_path_buf. The
        // native build stops at the buffer's start and cuts nothing.
#if SHC_RELEASE >= 5031 && !defined(_MSC_VER)
        while (dot > 0 && g_path_buf[dot] != '.') {
            dot--;
        }
        if (g_path_buf[dot] != '.') {
            dot = (int)strlen(g_path_buf);
        }
#else
        while (g_path_buf[dot] != '.') {
            dot--;
        }
#endif
        SHCPRM_BUILD_STEM_PATH(msg_path, g_str_ext_msg);
        SHCPRM_BUILD_STEM_PATH(ila_path, g_str_ext_ila);
        SHCPRM_BUILD_STEM_PATH(ilb_path, g_str_ext_ilb);
        SHCPRM_BUILD_STEM_PATH(sym_path, g_str_ext_sym);
        SHCPRM_BUILD_STEM_PATH(swi_path, g_str_ext_swi);
        SHCPRM_BUILD_STEM_PATH(int_path, g_str_ext_int);
        SHCPRM_BUILD_STEM_PATH(db1_path, g_str_ext_db1);
        SHCPRM_BUILD_STEM_PATH(db2_path, g_str_ext_db2);
        SHCPRM_BUILD_STEM_PATH(reg_path, g_str_ext_reg);
        SHCPRM_BUILD_STEM_PATH(sua_path, g_str_ext_sua);
        SHCPRM_BUILD_STEM_PATH(sub_path, g_str_ext_sub);
        SHCPRM_BUILD_STEM_PATH(sud_path, g_str_ext_sud);
        SHCPRM_BUILD_STEM_PATH(ofa_path, g_str_ext_ofa);
        SHCPRM_BUILD_STEM_PATH(ofb_path, g_str_ext_ofb);
        SHCPRM_BUILD_STEM_PATH(asa_path, g_str_ext_asa);
        SHCPRM_BUILD_STEM_PATH(asb_path, g_str_ext_asb);
        SHCPRM_BUILD_STEM_PATH(asl_path, g_str_ext_asl);
        SHCPRM_BUILD_STEM_PATH(lit_path, g_str_ext_lit);
        g_path_buf[dot] = '\0';
        if (g_prm.request->list_enabled == 1) {
            SHCPRM_BUILD_NAMED_PATH(list_bin_path, g_str_ext_obl, g_path_copy);
        }
#if SHC_RELEASE >= 5031
        if (g_prm.request->cpp_mode == 1) {
#else
        if (g_prm.request->cpp_info != 0) {
#endif
            SHCPRM_BUILD_STEM_PATH(cpp_info->tkn_path, g_str_ext_tkn);

            SHCPRM_BUILD_STEM_PATH(cpp_info->id_path, g_str_ext_id);

            if (g_prm.request->debug_enabled == 1) {
                SHCPRM_BUILD_STEM_PATH(cpp_info->dtb_path, g_str_ext_dtb);
            }
        }
#if SHC_RELEASE >= 5031
        if (g_prm.request->cpp_info->preprocessor == 1) {
            if (g_prm.request->cpp_info->preprocessor_path != 0) {
                // With the intermediate files kept, a -preprocessor path
                // loses its directory, and the default name keeps the
                // source's directory.
                pp_name =
                    file_name_of(g_prm.request->cpp_info->preprocessor_path);
                path = dup_string_n(pp_name,
                                    (int)strlen(pp_name) + SHCPRM_PP_ROOM);
                for (i = (int)strlen(path) - 1; i >= 0 && path[i] != '.'; i--) {
                }
                if (i < 0) {
                    SHCPRM_APPEND_PP_EXTENSION(path);
                }
                // The original drops the path it replaces. The native build
                // frees it, since begin_pass gives each pass its own copy.
#if !defined(_MSC_VER)
                stock_free(g_prm.request->cpp_info->preprocessor_path);
#endif
                g_prm.request->cpp_info->preprocessor_path = path;
            } else {
                g_path_buf[dot] = '\0';
                if (g_prm.request->cpp_mode == 1) {
                    SHCPRM_BUILD_NAMED_PATH(cpp_info->preprocessor_path,
                                            g_str_dot_pp, g_path_copy);
                } else {
                    SHCPRM_BUILD_NAMED_PATH(cpp_info->preprocessor_path,
                                            g_str_dot_p, g_path_copy);
                }
            }
        }
#endif
        if (g_prm.request->list_enabled == 1) {
            strcpy(g_path_copy, g_prm.request->list_output_path);
            len = (int)strlen(g_path_copy) -
                  (int)strlen(file_name_of(g_path_copy));
            g_path_copy[len] = '\0';
            // This strcpy overwrites the directory just cut, so list_path is
            // the temporary file's name alone.
            g_prm.request->list_path = dup_string_n(
                strcpy(g_path_copy, file_name_of(make_temp_path_with_ext(
                                        SHCPRM_LIST_EXTENSION))),
                0);
        }
#if SHC_RELEASE >= 5031
        strcpy(g_prm.request->timestamp, format_current_timestamp());
        strcpy(g_path_buf, g_prm.request->output_path);
#if SHC_RELEASE >= 5103
        // R03 and later cut the object's file name at its first dot.
        // R31 to R01 cut its path at the last dot.
        base_len = (int)strlen(file_name_of(g_path_buf));
        dot = (int)strlen(g_path_buf) - base_len;
        while ((unsigned int)dot < strlen(g_path_buf) &&
               g_path_buf[dot] != '.') {
            dot++;
        }
        if (g_path_buf[dot] == '.') {
            g_path_buf[dot] = '\0';
        }
#else
        dot = (int)strlen(g_path_buf);
        // An object named after a source without a dot has none either. The
        // original's scan runs below g_path_buf again, and the native build
        // stops at its start.
#if !defined(_MSC_VER)
        while (dot > 0 && g_path_buf[dot] != '.') {
            dot--;
        }
        if (g_path_buf[dot] != '.') {
            dot = (int)strlen(g_path_buf);
        }
#else
        while (g_path_buf[dot] != '.') {
            dot--;
        }
#endif
#endif
        if (g_prm.request->iop_enabled == 1) {
#if SHC_RELEASE < 5103
            g_path_buf[dot] = '\0';
#endif
            SHCPRM_BUILD_NAMED_PATH(iop_path, g_str_ext_iop, g_path_tmp);
#if SHC_RELEASE >= 5103
            dot = (int)strlen(g_path_buf);
            while (dot > 0 && g_path_buf[dot] != '.') {
                dot--;
            }
            g_path_buf[dot] = '\0';
#endif
        }
        if (g_prm.request->dwi_enabled == 1) {
#if SHC_RELEASE < 5103
            g_path_buf[dot] = '\0';
#endif
            SHCPRM_BUILD_NAMED_PATH(dwi_path, g_str_ext_dwi, g_path_tmp);
        }
#endif
    } else {
        SHCPRM_BUILD_TEMP_PATH(msg_path, g_str_ext_msg);
        SHCPRM_BUILD_TEMP_PATH(ila_path, g_str_ext_ila);
        SHCPRM_BUILD_TEMP_PATH(ilb_path, g_str_ext_ilb);
        SHCPRM_BUILD_TEMP_PATH(sym_path, g_str_ext_sym);
        SHCPRM_BUILD_TEMP_PATH(swi_path, g_str_ext_swi);
        SHCPRM_BUILD_TEMP_PATH(int_path, g_str_ext_int);
        SHCPRM_BUILD_TEMP_PATH(db1_path, g_str_ext_db1);
        SHCPRM_BUILD_TEMP_PATH(db2_path, g_str_ext_db2);
        SHCPRM_BUILD_TEMP_PATH(reg_path, g_str_ext_reg);
        SHCPRM_BUILD_TEMP_PATH(sua_path, g_str_ext_sua);
        SHCPRM_BUILD_TEMP_PATH(sub_path, g_str_ext_sub);
        SHCPRM_BUILD_TEMP_PATH(sud_path, g_str_ext_sud);
        SHCPRM_BUILD_TEMP_PATH(ofa_path, g_str_ext_ofa);
        SHCPRM_BUILD_TEMP_PATH(ofb_path, g_str_ext_ofb);
        SHCPRM_BUILD_TEMP_PATH(asa_path, g_str_ext_asa);
        SHCPRM_BUILD_TEMP_PATH(asb_path, g_str_ext_asb);
        SHCPRM_BUILD_TEMP_PATH(asl_path, g_str_ext_asl);
        SHCPRM_BUILD_TEMP_PATH(lit_path, g_str_ext_lit);

        if (g_prm.request->list_enabled == 1) {
            SHCPRM_BUILD_TEMP_PATH(list_bin_path, g_str_ext_obl);
        }
#if SHC_RELEASE >= 5031
        if (g_prm.request->cpp_info->preprocessor == 1) {
            if (g_prm.request->cpp_info->preprocessor_path != 0) {
                // Here a -preprocessor path keeps its directory, and the
                // default name is the source's file name alone.
                strcpy(g_path_copy, g_prm.request->cpp_info->preprocessor_path);
                pp_name = file_name_of(g_path_copy);
                len = (int)strlen(g_path_copy) - (int)strlen(pp_name);
                g_path_copy[len] = '\0';
                path = dup_string_n(pp_name,
                                    (int)strlen(pp_name) + SHCPRM_PP_ROOM);
                for (i = (int)strlen(path) - 1; i >= 0 && path[i] != '.'; i--) {
                }
                if (i < 0) {
                    SHCPRM_APPEND_PP_EXTENSION(path);
                    strcat(g_path_copy, path);
                    // The original drops the path it replaces. The native
                    // build frees it, since begin_pass gives each pass its
                    // own copy. It clears the field before the copy below. A
                    // failed dup_string_n ends the run, and finish_and_exit's
                    // clear_request would otherwise free the field again.
#if !defined(_MSC_VER)
                    stock_free(g_prm.request->cpp_info->preprocessor_path);
                    g_prm.request->cpp_info->preprocessor_path = 0;
#endif
                    g_prm.request->cpp_info->preprocessor_path =
                        dup_string_n(g_path_copy, 0);
                }
                // The original leaks path. The native build frees it.
#if !defined(_MSC_VER)
                stock_free(path);
#endif
            } else {
                path = dup_string_n(file_name_of(g_prm.request->src_file),
                                    (int)strlen(g_prm.request->src_file) +
                                        SHCPRM_PP_ROOM);
                // The original tests path[i] before i >= 0. On a source file
                // name without a dot it reads path[-1], and writes a NUL
                // there when that byte is a '.'. The native build tests i
                // first.
#if !defined(_MSC_VER)
                for (i = (int)strlen(path) - 1; i >= 0 && path[i] != '.'; i--) {
                }
                if (i >= 0) {
#else
                for (i = (int)strlen(path) - 1;
                     path[i] != '.' && path[i] != '\0' && i >= 0; i--) {
                }
                if (path[i] == '.') {
#endif
                    path[i] = '\0';
                    SHCPRM_APPEND_PP_EXTENSION(path);
                }
                g_prm.request->cpp_info->preprocessor_path = path;
            }
        }
        if (g_prm.request->cpp_mode == 1) {
#else
        if (g_prm.request->cpp_info != 0) {
#endif
            SHCPRM_BUILD_TEMP_PATH(cpp_info->tkn_path, g_str_ext_tkn);

            SHCPRM_BUILD_TEMP_PATH(cpp_info->id_path, g_str_ext_id);

            if (g_prm.request->debug_enabled == 1) {
#if SHC_RELEASE >= 5031
                SHCPRM_BUILD_SIDECAR_PATH(g_str_cppdtb, g_str_ext_dtb,
                                          cpp_info->dtb_path);
#else
                strcpy(g_path_copy, g_prm.request->src_file);
                len = (int)strlen(g_path_copy) -
                      (int)strlen(file_name_of(g_path_copy));
                g_path_copy[len] = '\0';
                strcat(g_path_copy, g_str_cppdtb);
                if (SHCPRM_ACCESS_UNLESS_EMPTY(g_path_copy,
                                               SHC_ACCESS_EXISTS) != 0) {
#if SHC_RELEASE == 5010 && defined(_MSC_VER)
                    // R10's Windows build runs mkdir through the shell. The
                    // native build calls stock_mkdir, as later releases do.
                    char *command = dup_string_n(
                        SHCPRM_MKDIR, (int)strlen(g_path_copy) +
                                          (int)(sizeof(SHCPRM_MKDIR) - 1));
                    strcat(command, g_path_copy);
                    stock_system(command);
                    stock_free(command);
#else
                    stock_mkdir(g_path_copy);
#endif
                }
                strcpy(g_path_tmp, make_temp_path_with_ext(g_str_ext_dtb));
                pos = (short)strlen(g_path_tmp);
                while (pos > 0 && g_path_tmp[pos] != '\\') {
                    pos--;
                }
                // The temporary path's last backslash joins the two. A
                // temporary path without one, from an empty temporary
                // directory, follows cppdtb with nothing between.
                strcat(g_path_copy, &g_path_tmp[pos]);
                g_prm.request->cpp_info->dtb_path =
                    dup_string_n(g_path_copy, 0);
#endif
            }
        }
        if (g_prm.request->list_enabled == 1) {
#if SHC_RELEASE >= 5108
            SHCPRM_BUILD_TEMP_PATH(list_path, SHCPRM_LIST_EXTENSION);
#else
            strcpy(g_path_copy, g_prm.request->list_output_path);
            len = (int)strlen(g_path_copy) -
                  (int)strlen(file_name_of(g_path_copy));
            g_path_copy[len] = '\0';
            strcpy(g_path_tmp, make_temp_path_with_ext(SHCPRM_LIST_EXTENSION));
            pos = (short)strlen(g_path_tmp);
            while (pos > 0 && g_path_tmp[pos] != '\\') {
                pos--;
            }
            // pos is the last backslash, and the copy starts one past it.
            // With no backslash pos is 0, and the name loses its first
            // byte.
            // R04 is the one VC6 release with this copy. Either arm copies
            // the same bytes. VC6 builds R04's original only with the for
            // loop and the strcat inside dup_string_n's call. With the while
            // loop, VC6 adds 1 to pos with INC EAX, where R04 folds it into
            // LEA EDX. With the strcat apart, VC6 pushes g_path_copy as a
            // constant, where R04 pushes strcat's result from EBP. VC4.1
            // builds R10 to R03 only with the while loop. With the for loop,
            // it drops the INC EAX and adds 1 to each displacement.
#if SHC_VC6
            for (j = 0; g_path_tmp[pos + 1] != '\0'; j++) {
                g_path_buf[j] = g_path_tmp[pos + 1];
                pos++;
            }
            g_path_buf[j] = '\0';
            g_prm.request->list_path =
                dup_string_n(strcat(g_path_copy, g_path_buf), 0);
#else
            pos++;
            j = 0;
            while (g_path_tmp[pos] != '\0') {
                g_path_buf[j] = g_path_tmp[pos];
                pos++;
                j++;
            }
            g_path_buf[j] = '\0';
            strcat(g_path_copy, g_path_buf);
            g_prm.request->list_path = dup_string_n(g_path_copy, 0);
#endif
#endif
        }
#if SHC_RELEASE >= 5031
        strcpy(g_prm.request->timestamp, format_current_timestamp());
#if SHC_RELEASE >= 5103
        if (g_prm.request->extra_assembler == SHCPRM_ASM_NO_IOP) {
            g_prm.request->iop_enabled = 0;
        }
#endif
        if (g_prm.request->iop_enabled == 1) {
            SHCPRM_BUILD_SIDECAR_PATH(g_str_shciop, g_str_ext_iop, iop_path);
        }
        if (g_prm.request->dwi_enabled != 0) {
            SHCPRM_BUILD_SIDECAR_PATH(g_str_dwfinf, g_str_ext_dwi, dwi_path);
        }
#endif
    }
#if SHC_RELEASE < 5031
    strcpy(g_timestamp_request->timestamp, format_current_timestamp());
#endif
    fp = stock_fopen(g_prm.request->msg_path, g_str_mode_wb);
    if (fp == 0) {
        report_message(SHC_MSG_OPEN_FAILED);
    }
    if (stock_fclose(fp) != 0) {
        report_message(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_remove(g_prm.request->msg_path) != 0) {
        report_message(SHC_MSG_DELETE_FAILED);
    }
    if (g_prm.request->list_enabled == 1) {
        check_output_writable(g_prm.request->list_output_path);
    }
    // After R10, -preprocessor leaves the object's path unchecked.
#if SHC_RELEASE == 5010
    if (g_prm.request->output_path != 0) {
#else
    if ((g_prm.request->cpp_info == 0 ||
         g_prm.request->cpp_info->preprocessor != 1) &&
        g_prm.request->output_path != 0) {
#endif
        check_output_writable(g_prm.request->output_path);
    }
    if (g_prm.request->log_path != 0) {
        check_output_writable(g_prm.request->log_path);
    }
#if SHC_RELEASE >= 5031
    if (g_prm.request->cpp_info->preprocessor_path != 0) {
        check_output_writable(g_prm.request->cpp_info->preprocessor_path);
    }
    if (g_prm.request->cpp_mode == 1 && g_prm.request->debug_enabled == 1 &&
        g_prm.request->cpp_info->dtb_path != 0) {
#if SHC_RELEASE >= 5108
        SHCPRM_CHECK_SIDECAR(g_prm.request->cpp_info->dtb_path,
                             SHC_SIDECAR_DTB);
#else
        SHCPRM_CHECK_SIDECAR(g_prm.request->cpp_info->dtb_path, g_str_ext_dtb);
#endif
    }
    if (g_prm.request->iop_path != 0) {
#if SHC_RELEASE >= 5108
        SHCPRM_CHECK_SIDECAR(g_prm.request->iop_path, SHC_SIDECAR_IOP);
#else
        SHCPRM_CHECK_SIDECAR(g_prm.request->iop_path, g_str_ext_iop);
#endif
    }
    if (g_prm.request->dwi_path != 0) {
#if SHC_RELEASE >= 5108
        SHCPRM_CHECK_SIDECAR(g_prm.request->dwi_path, SHC_SIDECAR_DWI);
#else
        SHCPRM_CHECK_SIDECAR(g_prm.request->dwi_path, g_str_ext_dwi);
#endif
    }
#else
    if (g_prm.request->cpp_info != 0) {
        if (g_prm.request->cpp_info->preprocessor_path != 0) {
            check_output_writable(g_prm.request->cpp_info->preprocessor_path);
        }
#if SHC_RELEASE >= 5026
        if (g_prm.request->debug_enabled == 1 &&
            g_prm.request->cpp_info->dtb_path != 0) {
            SHCPRM_CHECK_SIDECAR(g_prm.request->cpp_info->dtb_path,
                                 g_str_ext_dtb);
        }
#endif
    }
#endif
}
