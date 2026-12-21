// String-literal pool lookup, conditional name-block deallocation, integer
// bit-width query, and function inline-eligibility checks.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_io.h"
#include "shcfrt_sema.h"

short SHC_CDECL find_str_lit_pool(short len, const char *s, unsigned int hash,
                                  short sec_no)
{
    shcfrt_string_node *p;
    short sym_no;

    sym_no = 0;
    for (p = g_str_hash_tbl[hash]; p != 0; p = p->next) {
        if (p->sec_no == sec_no && p->len == len &&
            memcmp(s, p->str, (unsigned int)(int)len) == 0) {
            sym_no = p->sym_no;
            break;
        }
    }
    return sym_no;
}

void SHC_CDECL fre_name(void *ptr, short flag)
{
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_FRE_NAME_START);
    }
    if (flag != 0) {
        stock_free(ptr);
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_FRE_NAME_END);
    }
}

// Return the width in bits of the integer type code kind. char has 8, short
// 16, and int and long 32. Return 0 for a type that isn't an integer.
// Nothing calls it, and get_bitfield_max_bits is the same code.
short SHC_CDECL intTYPE(unsigned char kind)
{
    short bits;

    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INTTYPE_START);
    }
    if (!TB_IS_INTEGER(kind)) {
        bits = 0;
    } else if ((kind & 0x18) == TB_LONG) {
        bits = 32;
    } else if ((kind & 0x10) == TB_INT) {
        bits = 32;
    } else if ((kind & 0x08) == TB_SHORT) {
        bits = 16;
    } else if ((kind & 0x10) == TB_INT) {
        bits = 32;
    } else if ((kind & 0x18) == TB_CHAR) {
        bits = 8;
    } else {
        bits = 0;
    }
    if ((g_debug_flags & SHCFRT_DBG_DECLS) != 0) {
        stock_printf(TRACE_INTTYPE_END);
    }
    return bits;
}

int SHC_CDECL can_inline_call(shcfrt_expr *node)
{
    int ok;
    shcfrt_proto_arg *param;
    shcfrt_sym *sym;

    if (node == 0) {
        return 0;
    }
    ok = 1;
    for (param = node->typep->info_0c.proto_args; param != 0;
         param = param->ptnext) {
        if (param->ptsymep != 0 &&
            (param->ptsymep->vrflag & VR_ADDRESS_TAKEN) != 0) {
            ok = 0;
            break;
        }
    }
    if (ok != 0) {
        sym = g_gbl_sym_head;
        if (sym != 0) {
            while (sym != 0) {
                if (sym->vtnamec == SHCFRT_NAME_OBJECT &&
                    node->data.value.variable.number == (int)sym->vrsymtno) {
                    break;
                }
                sym = sym->blk_next;
            }
            if (sym == 0 || sym->vttypep == 0 ||
                (sym->vttypep->info_08.fn.tbfunflg & FN_VARIADIC) != 0) {
                ok = 0;
            }
        }
    }
    return ok;
}
