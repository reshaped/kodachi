// Test the stage order, SHCPREP's early exits and the files and requests
// left after each unit. Only the saved command test uses real files.
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE 1
#include "shc_driver_state.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern shc_cmn_info *g_cur_cmn_info;
extern shc_request_node *g_request_queue;
extern short g_compile_mode, g_cur_stage;
extern int g_til_flags;
extern char *g_exec_dir, *g_cmn_path;
extern char *g_prm_cmd_path, *g_til_cmd_path;
extern int g_driver_flags, g_prm_cmd_pending;
extern shc_cmn_info *g_cmn_info, *g_pending_cmn_info;

short SHC_CDECL run_compiler_stages(void);
void SHC_CDECL delete_intermediate_files(void);
void SHC_CDECL finish_compile_unit(void);
void SHC_CDECL free_compile_unit(void);

// calls holds a digit for each stage spawned, its g_cur_stage. removed
// holds the first character of each path deleted.
static char calls[8], removed[16];
static int ncalls, ndeleted, prep_status;
static void *freed[13];
static int nfreed;
static int use_files;
static const char *frontend;

void SHC_CDECL stock_exit(int status)
{
    (void)status;
    abort();
}

void SHC_CDECL stock_free(void *address)
{
    int i;
    if (address != 0) {
        for (i = 0; i < nfreed; i++) {
            assert(freed[i] != address);
        }
        assert((size_t)nfreed < sizeof(freed) / sizeof(freed[0]));
        freed[nfreed++] = address;
    }
}

int SHC_CDECL stock_spawnv(int mode, const char *cmd, char **argv)
{
    assert(mode == SHC_SPAWN_WAIT && cmd == argv[0]);
    assert(argv[1] == g_request_queue->cmn_path);
    if (g_cur_stage == STAGE_SHCFRT) {
        assert(strcmp(cmd, frontend) == 0);
    } else if (g_cur_stage == STAGE_SHCPREP) {
        assert(strcmp(cmd, "bin/shcprep.exe") == 0);
    }
    assert(ncalls < 7);
    calls[ncalls++] = (char)('0' + g_cur_stage);
    calls[ncalls] = 0;
    return g_cur_stage == STAGE_SHCPREP ? prep_status * 2 : 0;
}

int SHC_CDECL stock_access(const char *path, int mode)
{
    if (use_files) {
        return access(path, mode);
    }
    assert(path && mode == SHC_ACCESS_EXISTS);
    return 0;
}

int SHC_CDECL stock_remove(const char *path)
{
    if (use_files) {
        return remove(path);
    }
    assert(ndeleted < 15);
    removed[ndeleted++] = path[0];
    removed[ndeleted] = 0;
    return 0;
}

int SHC_CDECL stock_rename(const char *src, const char *dst)
{
    assert(use_files);
    return rename(src, dst);
}

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
    assert(use_files);
    return (shc_file *)fopen(path, mode);
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
    return fclose((FILE *)fp);
}
int SHC_CDECL stock_fputs(const char *text, shc_file *fp)
{
    return fputs(text, (FILE *)fp);
}
char *SHC_CDECL stock_fgets(char *buf, int size, shc_file *fp)
{
    return fgets(buf, size, (FILE *)fp);
}

void SHC_CDECL set_signal_handlers(int mode)
{
    (void)mode;
}
void SHC_CDECL format_arg_pair_buffers(char **pair)
{
    (void)pair;
}
void SHC_CDECL report_error_and_exit(int code)
{
    (void)code;
    abort();
}
int SHC_CDECL run_stage_in_dbx(const char *exe, char **vec)
{
    (void)exe;
    (void)vec;
    abort();
}
long SHC_CDECL stock_time(long *t)
{
    (void)t;
    abort();
}
int SHC_CDECL stock_printf(const char *fmt, ...)
{
    (void)fmt;
    abort();
}

static void check_request_ownership(void)
{
    static shc_request_node job;
    static shc_cmn_info info;
    static shc_cmn_file_tag file;
    static shc_cmn_str_node first, second;
    static shc_cmn_inline function, assembly;
    static shc_cmn_switch table;
    char path[] = "unit.cmn";
    char copy[] = "unit.cmn";

    job.cmn_path = path;
    g_request_queue = &job;
    g_cmn_path = copy;
    g_cmn_info = g_pending_cmn_info = g_cur_cmn_info = &info;
    file.name = "unit.c";
    info.file_tags = &file;
    first.str = "CPU=4";
    first.next = &second;
    second.str = "DEBUG";
    info.macro_options = &first;
    info.inline_list = &function;
    info.inlasm_list = &assembly;
    info.switch_positions = &table;
    nfreed = 0;
    free_compile_unit();
    // Each macro owns its text. The other nine blocks are the file tag
    // and its name, three list entries, two copies of the request path,
    // the request and the queue entry.
    assert(nfreed == 13);
    assert(freed[0] == first.str && freed[1] == &first);
    assert(freed[2] == second.str && freed[3] == &second);
    assert(!g_cmn_path && !g_request_queue && !g_cur_cmn_info);
    assert(!g_cmn_info && !g_pending_cmn_info);
}

static void write_text(const char *path, const char *text)
{
    FILE *fp = fopen(path, "w");
    assert(fp && fputs(text, fp) >= 0 && fclose(fp) == 0);
}

static void check_text(const char *path, const char *text)
{
    char buf[128];
    FILE *fp = fopen(path, "r");
    assert(fp && fread(buf, 1, sizeof(buf), fp) == strlen(text));
    assert(feof(fp) && memcmp(buf, text, strlen(text)) == 0);
    assert(fclose(fp) == 0);
}

// SHCPRM runs once. Both saved commands belong to the first request,
// even though SHCTIL runs again for the second.
static void check_saved_commands(void)
{
    static shc_request_node first, second;
    static shc_cmn_info one, two;
    char dir[] = "/tmp/shc-stages-XXXXXX";
    int cwd = open(".", O_RDONLY);

    if (cwd < 0 || !mkdtemp(dir) || chdir(dir) != 0) {
        abort();
    }
    use_files = 1;
    nfreed = 0;
    first.cmn_path = "req1.cmn";
    first.next = &second;
    second.cmn_path = "req2.cmn";
    one.src_file = "one.part.c";
    two.src_file = "two.c";
    g_request_queue = &first;
    g_cur_cmn_info = &one;
    g_driver_flags = SHC_CMN_KEEP_INTERMEDIATES;
    g_prm_cmd_path = "run.prm";
    g_til_cmd_path = "req1.til";
    write_text(first.cmn_path, "request 1");
    write_text(second.cmn_path, "request 2");
    write_text(g_prm_cmd_path, "4\nshcprm\nrun.stk\none.part.c\ntwo.c\n");
    write_text(g_til_cmd_path, "3\nshctil\nreq1.cmn\n65536\n");
    assert(g_prm_cmd_pending);
    finish_compile_unit();
    assert(!g_prm_cmd_pending && !nfreed);
    assert(g_request_queue == &first && g_cur_cmn_info == &one);
    assert(access("req1.cmn", F_OK) && access("run.prm", F_OK) &&
           access("req1.til", F_OK));
    check_text("one.part.cmn", "request 1");
    check_text("req2.cmn", "request 2");
    free_compile_unit();
    assert(g_request_queue == &second && !g_cur_cmn_info && nfreed == 4);

    g_cur_cmn_info = &two;
    g_til_cmd_path = "req2.til";
    write_text(g_til_cmd_path, "3\nshctil\nreq2.cmn\n65536\n");
    finish_compile_unit();
    assert(g_request_queue == &second && g_cur_cmn_info == &two);
    assert(access("req2.cmn", F_OK) && access("req2.til", F_OK));
    assert(access("two.prm", F_OK) && access("two.til", F_OK));
    check_text("two.cmn", "request 2");
    check_text("one.part.prm", "4\nshcprm\none.part.cmn\none.part.c\ntwo.c\n");
    check_text("one.part.til", "3\nshctil\none.part.cmn\n65536\n");
    free_compile_unit();
    assert(!g_request_queue && !g_cur_cmn_info && nfreed == 8);

    assert(remove("one.part.cmn") == 0 && remove("two.cmn") == 0);
    assert(remove("one.part.prm") == 0 && remove("one.part.til") == 0);
    use_files = 0;
    assert(fchdir(cwd) == 0 && close(cwd) == 0 && rmdir(dir) == 0);
}

int main(void)
{
    static shc_request_node node;
    static shc_cmn_info info;
    static struct shc_cmn_cpp_info cpp;
    const int first = SHC_RELEASE >= 5032 ? 1 : 0;

    node.cmn_path = "unit.cmn";
    g_request_queue = &node;
    g_cur_cmn_info = &info;
    g_exec_dir = "bin/";
    info.cpp_info = &cpp;
    frontend = "bin/shcfrt.exe";
    assert(run_compiler_stages() == 0);
    assert(strcmp(calls, "2346") == 0 && g_til_flags == SHC_TIL_ALL_STAGES_RAN);
    ncalls = 0;
    g_compile_mode = 1;
    frontend = "bin/shcppfrt.exe";
    info.cpp_mode = 1;
    assert(run_compiler_stages() == 0);
    assert(strcmp(calls, "823456") == 0);
    ncalls = 0;
    prep_status = 3;
    assert(run_compiler_stages() == 3);
    assert(strcmp(calls, "82") == 0);
    prep_status = 5;
    ncalls = 0;
    assert(run_compiler_stages() == 5);
    assert(strcmp(calls, "8") == 0);
    prep_status = 0;
    ncalls = 0;
    info.cpp_mode = 0;
    cpp.preprocessor = 1;
    assert(run_compiler_stages() == 0);
    assert(strcmp(calls, "8") == 0 && g_til_flags == 0);

    cpp.tkn_path = "a";
    cpp.id_path = "b";
    cpp.preprocessor_path = "c";
    cpp.dtb_path = "d";
    cpp.path_14 = "e";
    info.iop_path = "x.iop";
    info.dwi_path = "y.dwi";
    // delete_intermediate_files removes the .dwi file only while
    // dwi_enabled is set. The cleanup after a failed stage tests
    // debug_enabled instead, so the two can disagree.
    info.dwi_enabled = 1;
    delete_intermediate_files();
    assert(strcmp(removed, "y") == 0);
    info.debug_enabled = 1;
    info.dwi_enabled = 0;
    info.iop_enabled = 1;
    info.cpp_mode = 1;
    ndeleted = 0;
    delete_intermediate_files();
    assert(strcmp(removed, "abdex") == 0);
    info.cpp_info = 0;
    ndeleted = 0;
    delete_intermediate_files();
    assert(strcmp(removed, "x") == 0);
    info.cpp_info = &cpp;
#if SHC_RELEASE >= 5032
    info.temp_id = "temp-id";
#endif
    free_compile_unit();
    assert(g_cur_cmn_info == 0 && g_request_queue == 0);
#if SHC_RELEASE >= 5032
    assert(freed[0] == info.temp_id);
#endif
    assert(nfreed == first + 11);
    assert(freed[first] == info.iop_path && freed[first + 1] == info.dwi_path);
    assert(freed[first + 7] == &cpp && freed[first + 8] == &info);
    assert(freed[first + 10] == &node);
    check_request_ownership();
    check_saved_commands();
    return 0;
}
