// Reads and writes of a stream, the output buffers, the environment's
// directories, the temporary files and file names.
#include "shcprep_crt.h"
#include "shcprep_driver.h"
#include "shcprep_io.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_request.h"

// Report without a file or line, and end the run.
#define FAIL(code)                                                             \
    do {                                                                       \
        append_message(0, 0, (code), 0);                                       \
        stock_exit(SHCPREP_EXIT_FATAL);                                        \
    } while (0)

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int bytes;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        bytes = stock_fread(buf, 1, (int)size, fp);
        if (bytes != 0) {
            return bytes;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        // VC4.1 builds R26 to R03 only with a return of -1 here too. With the
        // last one shared, VC4.1 is 7 bytes short. VC6 builds either.
        return -1;
    }
    return -1;
}

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int size)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        return stock_fwrite(buf, size, 1, fp) != 0 ? size : -1;
    }
    return -1;
}

// A DOS text file can end in Ctrl-Z.
#define DOS_EOF 0x1a

int SHC_CDECL read_text_line(char *buf, int max_len, shc_file *fp)
{
    int len;
    char *last;

    if (buf == 0 || fp == 0) {
        return SHCPREP_READ_ERROR;
    }
    if (max_len > 0) {
        if (stock_fgets(buf, max_len, fp) != 0) {
            for (len = 0; buf[len] != '\0'; ++len) {
            }
#if !defined(_MSC_VER)
            // A NUL in column one leaves the original testing buf[-1].
            if (len == 0) {
                return 0;
            }
#endif
            // VC6 builds R04 to R13 only with last, which it keeps in ECX.
            // For a lone Ctrl-Z, the terminating NUL goes through buf, not
            // last. The original stores it through ESI, which holds buf.
            // VC4.1 builds either.
            last = buf + len - 1;
            if (*last == '\n') {
#if SHC_RELEASE >= 5103
                if (len >= 2 && buf[len - 2] == '\r') {
                    buf[len - 2] = '\n';
                    *last = '\0';
                    --len;
                }
#endif
                return len;
            }
            if ((fp->flag & SHC_IOEOF) == 0) {
                return SHCPREP_LINE_TOO_LONG;
            }
            if (len > 0) {
#if SHC_RELEASE >= 5103
                if (*last == DOS_EOF) {
                    if (len == 1) {
                        buf[len - 1] = '\0';
                        --len;
                    } else {
                        *last = '\n';
                    }
                    return len;
                }
#endif
                // fgets takes at most max_len - 1 bytes. The caller
                // reserves one more for the NUL after the added LF.
                if (len < max_len) {
                    buf[len] = '\n';
                    ++len;
                    buf[len] = '\0';
                    return len;
                }
                return SHCPREP_LINE_TOO_LONG;
            }
            return 0;
        }
        return (fp->flag & SHC_IOEOF) ? 0 : SHCPREP_READ_ERROR;
    }
    return SHCPREP_READ_ERROR;
}

void SHC_CDECL buf_write(shcprep_stream *stream, const void *data, int len)
{
    int i;
    const char *src;

    src = data;
    if ((g_debug_flags & SHCPREP_DEBUG_TRACE_WRITES) != 0) {
        stock_printf(g_fmt_buf_write, (const char *)stream->fp);
        stock_printf(g_fmt_buf_pdb_ntb, (unsigned int)(unsigned long)data,
                     (unsigned int)len);
        dump_buf_write_debug(data, len);
        return;
    }
    for (i = 0; i < len; ++i) {
        if (stream->pos == SHCPREP_BUFFER_SIZE) {
            buf_flush(stream);
        }
        stream->buf[stream->pos] = src[i];
        ++stream->pos;
    }
}

void SHC_CDECL buf_flush(shcprep_stream *stream)
{
    if ((g_debug_flags & SHCPREP_DEBUG_TRACE_WRITES) != 0) {
        stock_printf(g_fmt_buflsh);
        return;
    }
    if (stream->pos <= 0) {
        return;
    }
    if (write_cmn_bytes(stream->fp, stream->buf, stream->pos) != -1) {
        stream->pos = 0;
        return;
    }
    // A token diagnostic flushes g_tkn_stream. The original retries
    // a failed token write here, even when reporting that very failure.
#if !defined(_MSC_VER)
    if (stream == g_tkn_stream) {
        stream->pos = 0;
        append_message(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
        finish_and_exit(SHC_STAGE_STATUS_FATAL);
        return;
    }
#endif
    emit_diag_by_file_name(g_cmn_info->src_file, 0, SHC_MSG_WRITE_FAILED, 0);
    finish_and_exit(SHC_STAGE_STATUS_FATAL);
}

char *SHC_CDECL get_env_dir(const char *env_name, int *out_ok)
{
    char *directory;
    char *value;
    int len;

    directory = 0;
    *out_ok = 1;
    value = stock_getenv(env_name);
    if (value != 0) {
        if (*value == '\0') {
            // VC4.1 builds R26 to R03 only when the NUL comes from *value.
            // VC4.1 then stores CL, which the test has loaded. With '\0',
            // VC4.1 stores BL and keeps directory in EBX. The originals
            // keep it in EDI. VC6 builds either.
            g_env_dir_buf[0] = *value;
            directory = g_env_dir_buf;
        } else {
            for (len = 0; value[len] != '\0' && len < SHCPREP_ENV_LIMIT;
                 ++len) {
                g_env_dir_buf[len] = value[len];
            }
            if (len == SHCPREP_ENV_LIMIT) {
                if (value[SHCPREP_ENV_LIMIT] == '\0') {
                    if (g_env_dir_buf[SHCPREP_ENV_LIMIT - 1] == '\\') {
                        g_env_dir_buf[SHCPREP_ENV_LIMIT] = '\0';
                        directory = g_env_dir_buf;
                    }
                } else {
                    *out_ok = 0;
                }
            } else {
                if (g_env_dir_buf[len - 1] == '\\') {
                    g_env_dir_buf[len] = '\0';
                } else {
                    g_env_dir_buf[len] = '\\';
                    g_env_dir_buf[len + 1] = '\0';
                }
                directory = g_env_dir_buf;
            }
        }
    }
    return directory;
}

#if SHC_RELEASE < 5031 || !defined(_MSC_VER)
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

#if SHC_RELEASE >= 5104
// From R04 on, SHCPREP shares the naming code with the other stages.
#define SHC_V51_TEMP_DECL char *SHC_CDECL make_temp_name(const char *unused)
#define SHC_V51_TEMP_REPORT(code) append_message(0, 0, code, 0)
#define SHC_V51_TEMP_DIR(ok) get_env_dir(g_str_shc_tmp, ok)
#define SHC_V51_TEMP_INFO g_installed_cmn_info
#define SHC_V51_TEMP_PHASE g_installed_cmn_info->phase_mode
#include "shc_v51_temp_path.h"
#else
// Space for the backslash, the dot, the decimal count and the NUL.
#define TEMP_SUFFIX_SIZE 10

char *SHC_CDECL make_temp_name(const char *unused)
{
    int ok;
    char *dir;
    int pid;
    int len;
#if SHC_RELEASE < 5032
    char *name;
#endif

    (void)unused;
#if SHC_RELEASE >= 5031
    dir = get_env_dir(g_str_shc_tmp, &ok);
#else
    dir = get_env_dir(g_env_tmp_name, &ok);
#endif
    if (dir == 0) {
#if SHC_RELEASE >= 5031
        FAIL(SHC_MSG_BAD_ENV_VAR);
#else
        if (ok == 0) {
            FAIL(SHC_MSG_BAD_ENV_VAR);
        } else {
            dir = g_str_empty;
        }
#endif
    }
    if (g_temp_pid == 0) {
        pid = abs(stock_getpid());
        g_temp_pid = pid;
        while (pid != 0) {
            ++g_temp_pid_digits;
            pid /= 10;
        }
    }
    len = (int)strlen(dir);
    if (len != 0) {
        --len;
    }
#if SHC_RELEASE >= 5032
    if (g_installed_cmn_info == 0) {
        g_temp_name_buf =
            stock_malloc(g_temp_pid_digits + len + TEMP_SUFFIX_SIZE);
        if (g_temp_name_buf == 0) {
            FAIL(SHC_MSG_MEMORY_OVERFLOW);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                          g_temp_seq++);
        }
    } else {
        len += g_temp_pid_digits + (int)strlen(g_installed_cmn_info->temp_id);
        g_temp_name_buf = stock_malloc(len + TEMP_SUFFIX_SIZE);
        if (g_temp_name_buf == 0) {
            FAIL(SHC_MSG_MEMORY_OVERFLOW);
        } else {
            stock_sprintf(g_temp_name_buf, g_fmt_temp_stem, dir, g_temp_pid,
                          g_installed_cmn_info->temp_id, g_temp_seq++);
        }
    }
#else
    // Only the length of tmpnam's name is used, to size the buffer. A null
    // name exits through the failed allocation's report below. Written out
    // here in place of the goto, the report and exit appear twice under
    // VC4.1, which builds R26 and R28. The function is then 314 bytes, not
    // the original's 285. name also holds the new buffer for the test.
    // With g_temp_name_buf assigned and tested in its place, as in R32's
    // arm, the function is 290 bytes.
    name = stock_tmpnam(0);
    if (name == 0) {
        goto no_memory;
    }
    len += (int)strlen(name);
    name = stock_malloc(g_temp_pid_digits + len + 1);
    g_temp_name_buf = name;
    if (name == 0) {
    no_memory:
        FAIL(SHC_MSG_MEMORY_OVERFLOW);
    }
    stock_sprintf(g_temp_name_buf, g_fmt_temp_name, dir, g_temp_pid,
                  g_temp_seq++);
#endif
    return g_temp_name_buf;
}
#endif

shc_file *SHC_CDECL open_temp_file(void)
{
    char *stem;
    shc_file *fp;

    if (g_temp_file_count >= SHC_TEMP_FILE_SLOTS) {
        return 0;
    }
    stem = make_temp_name(0);
    g_temp_path_scratch = stock_malloc(strlen(stem) + sizeof(".tmp"));
    if (g_temp_path_scratch == 0) {
        FAIL(SHC_MSG_MEMORY_OVERFLOW);
    }
    strcpy(g_temp_path_scratch, stem);
    stock_free(stem);
    strcat(g_temp_path_scratch, g_str_dot_tmp);
    fp = stock_fopen(g_temp_path_scratch, g_str_mode_wb_plus);
    if (fp == 0) {
        FAIL(SHC_MSG_OPEN_FAILED);
    }
    g_temp_files[g_temp_file_count].path = g_temp_path_scratch;
    g_temp_path_scratch = 0;
    g_temp_files[g_temp_file_count].fp = fp;
    ++g_temp_file_count;
    return fp;
}

void SHC_CDECL close_and_delete_temp_files(void)
{
    int i;

    if (g_temp_file_count > 0) {
        for (i = 0; i < g_temp_file_count; ++i) {
            if (stock_fclose(g_temp_files[i].fp) != 0) {
                FAIL(SHC_MSG_CLOSE_FAILED);
            }
            if (stock_remove(g_temp_files[i].path) != 0) {
                FAIL(SHC_MSG_DELETE_FAILED);
            }
            if (g_temp_files[i].path != 0) {
                stock_free(g_temp_files[i].path);
            }
            g_temp_files[i].fp = 0;
        }
        g_temp_file_count = 0;
    }
}

int SHC_CDECL copy_path_string(char *dst, const char *src)
{
    short i;

    for (i = 0; (dst[i] = src[i]) != '\0'; ++i) {
    }
    // The loop has stored the NUL already. The originals store it again, and
    // VC4.1 and VC6 emit no second store without this one.
    dst[i] = '\0';
    return 0;
}

short SHC_CDECL copy_file_name(char *dst, const char *src)
{
    short start;
    short bare;

    bare = 0;
    if (src == 0 || dst == 0) {
        return -1;
    }
    start = (short)file_name_offset(src);
    if (start == 0) {
        bare = 1;
    }
    copy_path_string(dst, src + start);
    return bare;
}

int SHC_CDECL file_name_offset(const char *path)
{
    int position;

    for (position = 0; path[position] != '\0'; ++position) {
    }
    while (position >= 0) {
        if (path[position] == '\\' || path[position] == ':' ||
            path[position] == '/') {
            break;
        }
        --position;
    }
    return position + 1;
}
