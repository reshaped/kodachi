// The second pass's rows: a statement's lines, each with its row, and the
// rows of the object bytes left.
#include "asmsh_listing.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_types.h"

// The object bytes a row lists.
#define ROW_BYTES 8

// The row that breaks the page.
#define FORM_FEED "\f"

// R26's original reads these bytes and counts from memory at each test,
// which VC4.0 at /O2 does only for a volatile read. R10's reads the bytes
// signed, with MOVSX.
#if SHC_VC4
#define RELOAD(byte) (*(volatile signed char *)&(byte))
#define RENDER_REMAINING (*(volatile int *)&g_render_remaining)
#define PAGE_ROW (*(volatile short *)&g_page_row)
#define PAGE_WIDTH (*(volatile short *)&g_page_width)
#else
#define RELOAD(byte) ((signed char)(byte))
#define RENDER_REMAINING g_render_remaining
#define PAGE_ROW g_page_row
#define PAGE_WIDTH g_page_width
#endif

// R10's original reads these bytes signed too, and R26's as they are.
#if SHC_VC4 && SHC_RELEASE == 5010
#define LOAD(byte) ((signed char)(byte))
#else
#define LOAD(byte) (byte)
#endif

// Where the row's address is, and its write into the row.
#define LISTED_ADDRESS (&RENDER(render_address))
#define WRITE_ADDRESS()                                                        \
    hex_field((const int *)LISTED_ADDRESS, ADDRESS_WIDTH,                      \
              (char *)g_listing_buffer_line + ADDRESS_COLUMN)

// Blank the row. R26's original tests the width once and then fills the row
// with REP STOS, reading the width again for its count. VC4.0 at /O2 builds
// the two reads only from this test and call.
#if SHC_VC4 && SHC_RELEASE != 5010
#define BLANK_ROW()                                                            \
    if (PAGE_WIDTH > 0) {                                                      \
        memset(g_listing_buffer_line, ' ', (unsigned short)g_page_width);      \
    }
#else
#define BLANK_ROW()                                                            \
    for (i = 0; i < PAGE_WIDTH; i++) {                                         \
        g_listing_buffer_line[i] = ' ';                                        \
    }
#endif

// Pass to the next row's address. Nothing reads value_add's status, which
// R10's original keeps.
#define NEXT_ROW()                                                             \
    status = value_add(LISTED_ADDRESS, &row_step, LISTED_ADDRESS);             \
    (void)status

void SHC_CDECL list_statement(void)
{
    int i;
    int visible;

    g_render_cursor = RENDER(render_bytes);
    visible = listing_visible();
    if (visible) {
        if (!(signed char)g_render_address_set) {
            g_render_address.high = g_location.high;
            g_render_address.low = g_location.low;
        }
        for (i = 0; i < g_statement_lines; i++) {
            print_source_line();
        }
        while (RENDER_REMAINING > 0) {
            print_object_row();
        }
    } else {
        for (i = 0; i < g_statement_lines; i++) {
            read_second_pass_line();
            if (RELOAD(g_expand_enabled) == 1) {
                write_expansion_line();
            }
        }
        g_render_remaining = 0;
    }
    print_listing_diagnostics();
    if ((signed char)g_page_break_pending == 1) {
        if (PAGE_ROW && g_page_length - MARGIN_ROWS != g_page_row) {
            print_listing_line(FORM_FEED, PAGE_SOURCE);
        }
        g_page_break_pending = 0;
    }
}

// R10's original tests each switch with an if and an else, and returns
// through result. R26's folds each pair of tests into one value and returns
// early. VC4.0 builds each release's code only from its own body: from R10's,
// R26's function has 290 bytes and not 309.
#if !SHC_VC4 || SHC_RELEASE == 5010
// Set bit in hidden if the option, or else the .LIST setting, hides what
// a line is.
#define HIDE(option, setting, bit)                                             \
    if (!(signed char)(option) &&                                              \
        (signed char)g_list_settings[setting] == SWITCH_OFF) {                 \
        hidden |= bit;                                                         \
    } else if ((signed char)(option) == SWITCH_OFF) {                          \
        hidden |= bit;                                                         \
    }

int SHC_CDECL listing_visible(void)
{
    short blocked, suppressed;
    char hidden;
    int result = 0;

    if (!(signed char)g_list_mode &&
        (signed char)g_default_modes.listing == SWITCH_ON) {
        blocked = 0;
    } else if ((signed char)g_list_mode == SWITCH_ON) {
        blocked = 0;
    } else {
        blocked = 1;
    }
    if (!blocked) {
        if (!(signed char)g_source_mode &&
            (signed char)g_default_modes.source != SWITCH_OFF) {
            suppressed = 0;
        } else if ((signed char)g_source_mode == SWITCH_ON) {
            suppressed = 0;
        } else {
            suppressed = 1;
        }
    }
    if (!blocked) {
        if ((signed char)g_has_marks) {
            result = 1;
        } else if (!((signed char)g_row_flags & ROW_HIDDEN) &&
                   (signed char)g_list_settings[LIST_OPTION_LISTING] !=
                       SWITCH_OFF &&
                   !suppressed) {
            if (!(signed char)g_listing_flags) {
                result = 1;
            } else {
                hidden = 0;
                HIDE(g_show_conditional, LIST_OPTION_COND, LISTING_SKIPPED);
                HIDE(g_show_calls, LIST_OPTION_CALL, LISTING_CALL);
                HIDE(g_show_definitions, LIST_OPTION_DEF, LISTING_DEFINITION);
                HIDE(g_show_expansions, LIST_OPTION_EXP, LISTING_EXPANSION);
                if (!((signed char)g_listing_flags & hidden)) {
                    result = 1;
                }
            }
        }
    }
    return result;
}
#else
// 0 if the option, or else its fallback, is value, and else 1.
#define SWITCH_IS_NOT(option, fallback, value)                                 \
    (!RELOAD(option) && (fallback) == (value)                                  \
         ? 0                                                                   \
         : (RELOAD(option) == (value) ? 0 : 1))

int SHC_CDECL listing_visible(void)
{
    short list_off, source_off;
    char hidden;
    int show = 0;

    list_off = SWITCH_IS_NOT(g_list_mode, g_default_modes.listing, SWITCH_ON);
    if (!list_off) {
        source_off =
            !RELOAD(g_source_mode) && g_default_modes.source != SWITCH_OFF
                ? 0
                : (g_source_mode == SWITCH_ON ? 0 : 1);
    }
    if (!list_off) {
        if (g_has_marks) {
            return 1;
        }
        if (!(g_row_flags & ROW_HIDDEN) &&
            g_list_settings[LIST_OPTION_LISTING] != SWITCH_OFF && !source_off) {
            if (!RELOAD(g_listing_flags)) {
                return 1;
            }
            hidden = 0;
            if ((!RELOAD(g_show_conditional) &&
                 g_list_settings[LIST_OPTION_COND] == SWITCH_OFF) ||
                g_show_conditional == SWITCH_OFF) {
                hidden = LISTING_SKIPPED;
            }
            if ((!RELOAD(g_show_calls) &&
                 g_list_settings[LIST_OPTION_CALL] == SWITCH_OFF) ||
                g_show_calls == SWITCH_OFF) {
                hidden |= LISTING_CALL;
            }
            if ((!RELOAD(g_show_definitions) &&
                 g_list_settings[LIST_OPTION_DEF] == SWITCH_OFF) ||
                g_show_definitions == SWITCH_OFF) {
                hidden |= LISTING_DEFINITION;
            }
            if ((!RELOAD(g_show_expansions) &&
                 g_list_settings[LIST_OPTION_EXP] == SWITCH_OFF) ||
                g_show_expansions == SWITCH_OFF) {
                hidden |= LISTING_EXPANSION;
            }
            if (!(g_listing_flags & hidden)) {
                show = 1;
            }
        }
    }
    return show;
}
#endif

void SHC_CDECL print_source_line(void)
{
    asmsh_value row_step = {0, ROW_BYTES};
    int status;
    short i; // BLANK_ROW's index. R26's memset needs none.

    read_second_pass_line();
    if (LOAD(g_expand_enabled) == 1) {
        write_expansion_line();
    }
    BLANK_ROW();
    decimal_field(g_source_line, NUMBER_WIDTH,
                  (char *)g_listing_buffer_line + LINE_COLUMN);
    if (RELOAD(g_row_flags) & ROW_CODE) {
        if (RENDER_REMAINING >= 1 && RENDER_REMAINING <= ROW_BYTES) {
            if (RELOAD(g_row_flags) & ROW_ADDRESS) {
                WRITE_ADDRESS();
            }
            format_object_bytes(g_listing_buffer_line + BYTES_COLUMN,
                                g_render_remaining);
            g_render_remaining = 0;
        } else if (g_render_remaining > ROW_BYTES) {
            if (RELOAD(g_row_flags) & ROW_ADDRESS) {
                WRITE_ADDRESS();
            }
            format_object_bytes(g_listing_buffer_line + BYTES_COLUMN,
                                ROW_BYTES);
            g_render_remaining -= ROW_BYTES;
            NEXT_ROW();
        }
    } else if (RELOAD(g_row_flags) & ROW_ADDRESS) {
        WRITE_ADDRESS();
        g_row_flags = LOAD(g_row_flags) & ~ROW_ADDRESS;
    }
    if (!LOAD(g_line_expanded) && !(LOAD(g_pass_flags) & PASS_INPUT_ENDED)) {
        decimal_field(g_file_line, NUMBER_WIDTH,
                      (char *)g_listing_buffer_line + FILE_LINE_COLUMN);
    }
    COPY_LABEL();
    listing_text(g_listing_buffer_line + TEXT_COLUMN,
                 g_page_width - TEXT_COLUMN);
    print_listing_line((const char *)g_listing_buffer_line, PAGE_SOURCE);
}

void SHC_CDECL listing_text(unsigned char *out, int width)
{
    if (RELOAD(g_effective_code) == CODE_EUC ||
        RELOAD(g_effective_code) == CODE_EUC_AS_SJIS) {
        listing_euc(out, width);
    } else if (RELOAD(g_effective_code) == CODE_SJIS ||
               RELOAD(g_effective_code) == CODE_SJIS_AS_EUC) {
        listing_sjis(out, width);
    }
}

void SHC_CDECL print_object_row(void)
{
    asmsh_value row_step = {0, ROW_BYTES};
    int status;
    short i; // BLANK_ROW's index. R26's memset needs none.
    short code_listed;

    if (RELOAD(g_statement_kind) == STATEMENT_DIRECTIVE) {
        // As in listing_visible, R10's original tests the switch with an if
        // and an else. R26's original folds the tests into one value. From
        // R10's form, VC4.0 builds R26's function in 295 bytes, not 299.
#if !SHC_VC4 || SHC_RELEASE == 5010
        if (!(signed char)g_show_code &&
            (signed char)g_list_settings[LIST_OPTION_CODE] == SWITCH_OFF) {
            code_listed = 0;
        } else if ((signed char)g_show_code == SWITCH_OFF) {
            code_listed = 0;
        } else {
            code_listed = 1;
        }
#else
        code_listed = SWITCH_IS_NOT(
            g_show_code, g_list_settings[LIST_OPTION_CODE], SWITCH_OFF);
#endif
        if (!code_listed) {
            g_render_remaining = 0;
            return;
        }
    }
    BLANK_ROW();
    if (RENDER_REMAINING >= 1 && RENDER_REMAINING <= ROW_BYTES) {
        if (RELOAD(g_row_flags) & ROW_ADDRESS) {
            WRITE_ADDRESS();
        }
        format_object_bytes(g_listing_buffer_line + BYTES_COLUMN,
                            g_render_remaining);
        g_render_remaining = 0;
    } else {
        if (RELOAD(g_row_flags) & ROW_ADDRESS) {
            WRITE_ADDRESS();
        }
        format_object_bytes(g_listing_buffer_line + BYTES_COLUMN, ROW_BYTES);
        g_render_remaining -= ROW_BYTES;
        NEXT_ROW();
    }
    g_listing_buffer_line[BYTES_END] = 0;
    print_listing_line((const char *)g_listing_buffer_line, PAGE_SOURCE);
}

void SHC_CDECL format_object_bytes(unsigned char *out, int length)
{
    hex_bytes(g_render_cursor, length, (char *)out);
    g_render_cursor += length;
}
