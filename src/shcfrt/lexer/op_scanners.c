// Table-driven C punctuator dispatcher and multi-character operator scanners
// referenced by g_char_table.
#include "shcfrt_crt.h"
#include "shcfrt_io.h"
#include "shcfrt_lexer.h"
#include "shcfrt_token.h"

#if SHC_RELEASE >= 5104
shcfrt_op_desc g_empty_op;
#endif

void SHC_CDECL scan_punctuator(void)
{
    shcfrt_op_desc *op SHCFRT_NATIVE_INIT(0);
    // The originals of R04 and later compare the byte in AL and widen it
    // after. VC6 builds that only from a char: from an int it loads with
    // MOVSX and compares EAX. VC4.1 needs the int. From the char it has 200
    // bytes for 199.
#if SHC_VC6
    char ch;
#else
    int ch;
#endif

    g_rescan_flag = 0;
    g_lex_mode = SHCFRT_LEX_PUNCTUATOR;
    ch = *g_lex_ptr;
    // The originals repeat the rescan for a byte past 0x7f and for one with no
    // operator. With one test of both, VC4.1 emits 175 bytes instead of 199.
    // Under VC6, 87 of 185 bytes differ.
    if ((unsigned int)ch > 0x7fU) {
        g_rescan_flag = 1;
        ++g_lex_ptr;
        refill_src_line();
    } else if (g_char_table[(int)ch].op_mode == SHCFRT_OP_NONE) {
        g_rescan_flag = 1;
        ++g_lex_ptr;
        refill_src_line();
    } else if (g_char_table[(int)ch].op_mode == SHCFRT_OP_DIRECT) {
        op = g_char_table[(int)ch].op_desc;
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = g_char_table[(int)ch].op_fn();
    }
    if (g_rescan_flag == 0) {
        copy_dwords(op, &g_scan_tok->arith_op, 3);
        // Skip the trailing 4 bytes on SHCFRT_EMPTY_OPERATOR so scan_op_hash
        // retains SHCFRT_STRINGIZE or SHCFRT_PASTE in op_sub.
        if (op != SHCFRT_EMPTY_OPERATOR) {
            copy_dwords(&op->tok_class, &g_scan_tok->tok_class, 1);
        }
    }
    g_lex_mode = SHCFRT_LEX_NORMAL;
}

shcfrt_op_desc *SHC_CDECL scan_op_pipe(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_OR_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else if (*g_lex_ptr == '|') {
        op = &g_op_table[SHCFRT_OP_LOGICAL_OR];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_OR];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_gt(void)
{
    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '>') {
        ++g_lex_ptr;
        refill_src_line();
        if (*g_lex_ptr == '=') {
            ++g_lex_ptr;
            refill_src_line();
            return &g_op_table[SHCFRT_OP_SHR_ASSIGN];
        }
        return &g_op_table[SHCFRT_OP_SHR];
    }
    if (*g_lex_ptr == '=') {
        ++g_lex_ptr;
        refill_src_line();
        return &g_op_table[SHCFRT_OP_GE];
    }
    return &g_op_table[SHCFRT_OP_GT];
}

shcfrt_op_desc *SHC_CDECL scan_op_lt(void)
{
    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '<') {
        ++g_lex_ptr;
        refill_src_line();
        if (*g_lex_ptr == '=') {
            ++g_lex_ptr;
            refill_src_line();
            return &g_op_table[SHCFRT_OP_SHL_ASSIGN];
        }
        return &g_op_table[SHCFRT_OP_SHL];
    }
    if (*g_lex_ptr == '=') {
        ++g_lex_ptr;
        refill_src_line();
        return &g_op_table[SHCFRT_OP_LE];
    }
    return &g_op_table[SHCFRT_OP_LT];
}

shcfrt_op_desc *SHC_CDECL scan_op_slash(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_DIV_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_SLASH];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_minus(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_SUB_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else if (*g_lex_ptr == '-') {
        op = &g_op_table[SHCFRT_OP_DEC];
        ++g_lex_ptr;
        refill_src_line();
    } else if (*g_lex_ptr == '>') {
        op = &g_op_table[SHCFRT_OP_ARROW];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_MINUS];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_dot(void)
{
    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '.') {
        ++g_lex_ptr;
        refill_src_line();
        if (*g_lex_ptr == '.') {
            ++g_lex_ptr;
            refill_src_line();
            return &g_op_table[SHCFRT_OP_ELLIPSIS];
        }
        // Two consecutive dots are separate tokens; leave the second unread
        // because it may begin a floating literal.
        --g_lex_ptr;
        refill_src_line();
        // VC4.1 builds the originals only with a separate return here.
        // Sharing the later return makes it emit 76 bytes instead of 82.
        // VC6 builds either.
        return &g_op_table[SHCFRT_OP_DOT];
    }
    return &g_op_table[SHCFRT_OP_DOT];
}

shcfrt_op_desc *SHC_CDECL scan_op_multiply(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_MUL_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_STAR];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_amp(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_AND_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else if (*g_lex_ptr == '&') {
        op = &g_op_table[SHCFRT_OP_LOGICAL_AND];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_AND];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_caret(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_XOR_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_XOR];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_modulo(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_MOD_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_PERCENT];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_equals(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_EQ];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_ASSIGN];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_plus(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_ADD_ASSIGN];
        ++g_lex_ptr;
        refill_src_line();
    } else if (*g_lex_ptr == '+') {
        op = &g_op_table[SHCFRT_OP_INC];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_PLUS];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_exclamation(void)
{
    shcfrt_op_desc *op;

    ++g_lex_ptr;
    refill_src_line();
    if (*g_lex_ptr == '=') {
        op = &g_op_table[SHCFRT_OP_NE];
        ++g_lex_ptr;
        refill_src_line();
    } else {
        op = &g_op_table[SHCFRT_OP_NOT];
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_hash(void)
{
    // op is SHCFRT_EMPTY_OPERATOR in every arm. VC4.1 builds the originals
    // only with it in a local. With the constant returned, it emits 143 bytes
    // instead of 153. VC6 builds either.
    shcfrt_op_desc *op;
    char spelling[2];

    ++g_lex_ptr;
    refill_src_line();
    if (g_scan_sub_mode == SHCFRT_SCAN_SUBTOKEN) {
        if (*g_lex_ptr == '#') {
            g_scan_tok->op_sub = SHCFRT_PASTE;
            op = SHCFRT_EMPTY_OPERATOR;
            ++g_lex_ptr;
            refill_src_line();
        } else {
            g_scan_tok->op_sub = SHCFRT_STRINGIZE;
            op = SHCFRT_EMPTY_OPERATOR;
        }
    } else {
        op = SHCFRT_EMPTY_OPERATOR;
        g_rescan_flag = 1;
        spelling[1] = '\0';
        spelling[0] = *(g_lex_ptr - 1);
        report_cmn_message(g_cur_file_ctx->file_rec->name,
                           g_cur_file_ctx->line_no, SHCFRT_MSG_STRAY_PUNCTUATOR,
                           spelling);
    }
    return op;
}

shcfrt_op_desc *SHC_CDECL scan_op_invalid(void)
{
    char spelling[2];

    ++g_lex_ptr;
    refill_src_line();
    g_rescan_flag = 1;
    spelling[1] = '\0';
    spelling[0] = *(g_lex_ptr - 1);
    report_cmn_message(g_cur_file_ctx->file_rec->name, g_cur_file_ctx->line_no,
                       SHCFRT_MSG_STRAY_PUNCTUATOR, spelling);
    return SHCFRT_EMPTY_OPERATOR;
}
