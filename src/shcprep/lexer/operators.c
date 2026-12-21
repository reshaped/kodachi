// One scanner for each character that can start an operator.
#include "shcprep_lexer.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

void SHC_CDECL scan_punctuator(void)
{
    shcprep_op_desc *desc SHCPREP_NATIVE_INIT(0);
    char ch;

    g_rescan_flag = 0;
    g_lex_mode = SHCPREP_LEX_PUNCTUATOR;
    ch = *g_lex_ptr;
    if ((unsigned int)ch > 0x7f) {
        g_rescan_flag = 1;
        NEXT_BYTE();
    } else if (g_char_table[(int)ch].op_mode == SHCPREP_OP_NONE) {
        g_rescan_flag = 1;
        NEXT_BYTE();
    } else if (g_char_table[(int)ch].op_mode == SHCPREP_OP_DIRECT) {
        desc = g_char_table[(int)ch].op_desc;
        NEXT_BYTE();
    } else {
        desc = g_char_table[(int)ch].op_fn();
    }

    if (g_rescan_flag == 0) {
        copy_dwords(desc, &g_scan_tok->artc, 3);
        g_scan_tok->op_code = desc->op_code;
        // The empty descriptor would erase scan_op_hash's pcdc.
        if (desc != &g_hash_op) {
            copy_dwords(&desc->sidc, &g_scan_tok->sidc, 1);
            g_scan_tok->kw_index = desc->kw_index;
            // A digraph such as <% carries the index of its plain spelling
            // in g_digraph_table, which get_next_token substitutes.
            if (g_scan_tok->kw_index != 0) {
                g_scan_tok->varc = SHCPREP_WORD_DIGRAPH;
            }
        }
    }
    g_lex_mode = 0;
}

shcprep_op_desc *SHC_CDECL scan_op_colon(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '>') {
        desc = &g_op_table[SHCPREP_PUNCT_ALT_RBRACKET];
        NEXT_BYTE();
    } else if (*g_lex_ptr == ':') {
        desc = &g_op_table[SHCPREP_PUNCT_SCOPE];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_COLON];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_pipe(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_OR_ASSIGN];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '|') {
        desc = &g_op_table[SHCPREP_PUNCT_LOGICAL_OR];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_PIPE];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_gt(void)
{
    NEXT_BYTE();
    if (*g_lex_ptr == '>') {
        NEXT_BYTE();
        if (*g_lex_ptr == '=') {
            NEXT_BYTE();
            return &g_op_table[SHCPREP_PUNCT_SHR_ASSIGN];
        }
        return &g_op_table[SHCPREP_PUNCT_SHR];
    }
    if (*g_lex_ptr == '=') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_GE];
    }
    return &g_op_table[SHCPREP_PUNCT_GT];
}

shcprep_op_desc *SHC_CDECL scan_op_lt(void)
{
    NEXT_BYTE();
    if (*g_lex_ptr == '<') {
        NEXT_BYTE();
        if (*g_lex_ptr == '=') {
            NEXT_BYTE();
            return &g_op_table[SHCPREP_PUNCT_SHL_ASSIGN];
        }
        return &g_op_table[SHCPREP_PUNCT_SHL];
    }
    if (*g_lex_ptr == '=') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_LE];
    }
    if (*g_lex_ptr == '%') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_ALT_LBRACE];
    }
    if (*g_lex_ptr == ':') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_ALT_LBRACKET];
    }
    if (*g_lex_ptr == '>') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_ALT_NE];
    }
    return &g_op_table[SHCPREP_PUNCT_LT];
}

shcprep_op_desc *SHC_CDECL scan_op_slash(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_DIV_ASSIGN];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_SLASH];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_minus(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_SUB_ASSIGN];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '-') {
        desc = &g_op_table[SHCPREP_PUNCT_DEC];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '>') {
        if (g_lex_ptr[1] == '*') {
            g_lex_ptr += 2;
            desc = &g_op_table[SHCPREP_PUNCT_ARROW_STAR];
            advance_lex_char();
        } else {
            desc = &g_op_table[SHCPREP_PUNCT_ARROW];
            NEXT_BYTE();
        }
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_MINUS];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_dot(void)
{
    NEXT_BYTE();
    if (*g_lex_ptr == '.') {
        NEXT_BYTE();
        if (*g_lex_ptr == '.') {
            NEXT_BYTE();
            return &g_op_table[SHCPREP_PUNCT_ELLIPSIS];
        }
        // Two dots start two tokens. The second may start a number.
        --g_lex_ptr;
        advance_lex_char();
        return &g_op_table[SHCPREP_PUNCT_DOT];
    }
    if (*g_lex_ptr == '*') {
        NEXT_BYTE();
        return &g_op_table[SHCPREP_PUNCT_DOT_STAR];
    }
    return &g_op_table[SHCPREP_PUNCT_DOT];
}

shcprep_op_desc *SHC_CDECL scan_op_multiply(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_MUL_ASSIGN];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_STAR];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_amp(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_AND_ASSIGN];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '&') {
        desc = &g_op_table[SHCPREP_PUNCT_LOGICAL_AND];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_AMP];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_xor(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_XOR_ASSIGN];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_XOR];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_pct(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_MOD_ASSIGN];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '>') {
        desc = &g_op_table[SHCPREP_PUNCT_ALT_RBRACE];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '%') {
        desc = &g_op_table[SHCPREP_PUNCT_ALT_HASH];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_PERCENT];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_equals(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_EQ];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_ASSIGN];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_plus(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_ADD_ASSIGN];
        NEXT_BYTE();
    } else if (*g_lex_ptr == '+') {
        desc = &g_op_table[SHCPREP_PUNCT_INC];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_PLUS];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_exclamation(void)
{
    shcprep_op_desc *desc;

    NEXT_BYTE();
    if (*g_lex_ptr == '=') {
        desc = &g_op_table[SHCPREP_PUNCT_NE];
        NEXT_BYTE();
    } else {
        desc = &g_op_table[SHCPREP_PUNCT_NOT];
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_hash(void)
{
    shcprep_op_desc *desc;
    char text[2];

    NEXT_BYTE();
    if (g_scan_sub_mode == SHCPREP_SCAN_SUBTOKEN) {
        if (*g_lex_ptr == '#') {
            g_scan_tok->pcdc = SHCPREP_PASTE;
            desc = &g_hash_op;
            NEXT_BYTE();
        } else {
            g_scan_tok->pcdc = SHCPREP_STRINGIZE;
            desc = &g_hash_op;
        }
    } else {
        desc = &g_hash_op;
        g_rescan_flag = 1;
        text[1] = '\0';
        text[0] = g_lex_ptr[-1];
        emit_diag_by_file_name(g_cur_file_ctx->file_node->name,
                               g_cur_file_ctx->line_no,
                               SHCPREP_MSG_STRAY_PUNCTUATOR, text);
    }
    return desc;
}

shcprep_op_desc *SHC_CDECL scan_op_single(void)
{
    NEXT_BYTE();
    return &g_op_table[SHCPREP_PUNCT_SINGLE];
}
