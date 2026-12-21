// Check -subcommand and -ws, and record the files that they splice into the
// line. Check that an output file can be written.
#include "shcprm_driver.h"
#include "shcprm_io.h"
#include "shcprm_options.h"

// R10's Windows build records no subcommand file, and its
// check_output_writable checks no output against the inputs. The native R10
// build does both, as R26 does. check_output_writable opens its path for
// writing, which would empty an input of the same name.
#if SHC_RELEASE >= 5026 || !defined(_MSC_VER)
#define SHCPRM_CHECK_INPUT_PATHS
#endif

void SHC_CDECL check_not_in_subcommand(void)
{
#if SHC_VC4 && SHC_RELEASE == 5103
    // VC4.1 builds R03's original only with both offsets in short locals.
    // It then compares g_tok.subcmd_end_pos in memory with start in AX, and
    // jumps on JLE. Compared directly, start in AX comes first, with JGE.
    // VC6 builds either.
    short end;
    short start;

    start = get_token_start_offset();
    end = g_tok.subcmd_end_pos;
    if (start < end) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
#else
    if (get_token_start_offset() < g_tok.subcmd_end_pos) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
#endif
}

int SHC_CDECL push_subcommand_file(const char *path, const shcprm_val_opt *spec,
                                   int level)
{
#ifdef SHCPRM_CHECK_INPUT_PATHS
    shcprm_subcmd_node *node;
#endif

    (void)spec;
    (void)level;
#ifdef SHCPRM_CHECK_INPUT_PATHS
    node = (shcprm_subcmd_node *)alloc_zeroed_or_fatal(
        (int)sizeof(shcprm_subcmd_node));
    node->file_path = dup_string_n(path, 0);
    // alloc_zeroed_or_fatal has left next 0, so the test changes nothing. The
    // originals of R26 and later make the test. Without it, VC4.1 is 9 bytes
    // short, and VC6 drops its TEST and JE.
    if (g_subcmd_stack != 0) {
        node->next = g_subcmd_stack;
    }
    g_subcmd_stack = node;
#endif
    return splice_subcommand_file(path);
}

#if SHC_RELEASE >= 5031
// SHCPRM_COMPARE_BASENAMES(out, in) is 0 when out and in end in the same
// file name, whatever their directories.
#if !defined(_MSC_VER)
#define SHCPRM_COMPARE_BASENAMES(out, in)                                      \
    (strcmp((out) + file_name_offset(out), (in) + file_name_offset(in)))
#else
// file_name_of returns one static buffer. The Windows build copies each file
// name out of it, into SHCPRM_BASENAME_ROOM bytes, before the compare.
#define SHCPRM_COMPARE_BASENAMES(out, in)                                      \
    (strcpy(output_name, file_name_of(out)),                                   \
     strcpy(input_name, file_name_of(in)), strcmp(output_name, input_name))
#if SHC_RELEASE >= 5101
#define SHCPRM_BASENAME_ROOM 264
#else
#define SHCPRM_BASENAME_ROOM 140
#endif
#endif
#endif

void SHC_CDECL check_output_writable(char *path)
{
    shc_file *fp;
#if SHC_RELEASE >= 5031
    shcprm_subcmd_node *subcommand;
    shc_cmn_sized_str *preinclude;
    const char *input;
#if defined(_MSC_VER)
    char input_name[SHCPRM_BASENAME_ROOM];
    char output_name[SHCPRM_BASENAME_ROOM];
#endif

    input = g_prm.request->src_file;
    if (input != 0 && SHCPRM_COMPARE_BASENAMES(path, input) == 0) {
        report_message_for_token(SHC_MSG_CREATE_FAILED, path);
    }
    for (subcommand = g_subcmd_stack; subcommand != 0;
         subcommand = subcommand->next) {
        input = subcommand->file_path;
        if (input != 0 && SHCPRM_COMPARE_BASENAMES(path, input) == 0) {
            report_message_for_token(SHC_MSG_CREATE_FAILED, path);
        }
    }
    for (preinclude = g_prm.request->preincludes; preinclude != 0;
         preinclude = preinclude->next) {
        input = preinclude->str;
        if (input != 0 && SHCPRM_COMPARE_BASENAMES(path, input) == 0) {
            report_message_for_token(SHC_MSG_CREATE_FAILED, path);
        }
    }
    fp = stock_fopen(path, g_str_mode_w);
    if (fp == 0) {
        report_message_for_token(SHC_MSG_CREATE_FAILED, path);
    }
#else
    // R10 to R28 repeat report_message_for_token's statements at each report.
    // With calls in their place, VC4.1 builds 335 bytes for R26 and R28, not
    // 403. For R10 it builds 95, not 114.
    char *saved;
#ifdef SHCPRM_CHECK_INPUT_PATHS
    shcprm_subcmd_node *subcommand;
    shc_cmn_sized_str *preinclude;
    shc_cmn_info *req;

    req = g_prm.request;
    if (req->src_file != 0 && strcmp(path, req->src_file) == 0) {
        saved = g_tok.cur;
        g_tok.cur = path;
        report_message(SHC_MSG_CREATE_FAILED);
        g_tok.cur = saved;
        return;
    }
    for (subcommand = g_subcmd_stack; subcommand != 0;
         subcommand = subcommand->next) {
        if (subcommand->file_path != 0 &&
            strcmp(path, subcommand->file_path) == 0) {
            saved = g_tok.cur;
            g_tok.cur = path;
            report_message(SHC_MSG_CREATE_FAILED);
            g_tok.cur = saved;
            return;
        }
    }
    for (preinclude = g_prm.request->preincludes; preinclude != 0;
         preinclude = preinclude->next) {
        if (preinclude->str != 0 && strcmp(path, preinclude->str) == 0) {
            saved = g_tok.cur;
            g_tok.cur = path;
            report_message(SHC_MSG_CREATE_FAILED);
            g_tok.cur = saved;
            return;
        }
    }
#endif
    fp = stock_fopen(path, g_str_mode_w);
    if (fp == 0) {
        saved = g_tok.cur;
        g_tok.cur = path;
        report_message(SHC_MSG_CREATE_FAILED);
        g_tok.cur = saved;
#if SHC_RELEASE >= 5026
        return;
#endif
    }
#endif
    if (stock_fclose(fp) != 0) {
        report_message(SHC_MSG_CLOSE_FAILED);
    }
    if (stock_remove(path) != 0) {
        report_message(SHC_MSG_DELETE_FAILED);
    }
}

int SHC_CDECL check_subcommand_file(const char *path,
                                    const shcprm_val_opt *spec, int level)
{
#if SHC_RELEASE >= 5031
    if (is_valid_dos_basename(path, (int)strlen(path), 0) == 0) {
#else
    if (is_valid_dos_basename(path, (int)strlen(path)) == 0) {
#endif
        report_message(SHC_MSG_INVALID_PARAM);
    }
    return push_subcommand_file(path, spec, level);
}

void SHC_CDECL require_ws_first(void)
{
    check_not_in_subcommand();
    if (has_parsed_any() != 0) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
}

int SHC_CDECL has_parsed_any(void)
{
    return g_prm.parsed_count != 0;
}

int SHC_CDECL argument_follows_ws(void)
{
    int tok_pos;
    shcprm_arg_offset *cur;
    int found;

    tok_pos = (int)get_token_start_offset();
    cur = g_prm.cmdline_map;
    found = 0;
    while (cur != 0 && cur->arg_index != 0) {
        if ((int)cur->offset > tok_pos) {
            found = 1;
            break;
        }
        cur++;
    }
    return found;
}

void SHC_CDECL check_ws_file(const char *path, const shcprm_val_opt *spec,
                             int level)
{
#if !defined(_MSC_VER)
    char *name;
    int len;
#endif

    // The originals free the map in both arms. One shared free needs the
    // test's result in a local first, since argument_follows_ws reads the map.
    // VC4.1 then builds 76 bytes, not 89, and VC6 80, not 90.
    if (argument_follows_ws() != 0) {
        stock_free(g_prm.cmdline_map);
        g_prm.cmdline_map = 0;
        report_message(SHC_MSG_INVALID_PARAM);
    } else {
        stock_free(g_prm.cmdline_map);
        g_prm.cmdline_map = 0;
#if defined(_MSC_VER)
        push_subcommand_file(path, spec, level);
#else
        name = dup_string_n(path, 0);
        len = (int)strlen(name);
        while (len > 0 && name[len - 1] == ' ') {
            len--;
            name[len] = '\0';
        }
        push_subcommand_file(name, spec, level);
        stock_free(name);
#endif
    }
}

int SHC_CDECL is_inside_subcommand(void)
{
    if (get_token_start_offset() < g_tok.subcmd_end_pos) {
        return 1;
    }
    return 0;
}
