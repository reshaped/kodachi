// The token stream's records for pragmas.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"

// Write 'p', the kind byte and the 2-byte count that open a list record.
// kind and count must be lvalues.
#define WRITE_LIST_HEADER(kind, count)                                         \
    do {                                                                       \
        buf_write(g_tkn_stream, g_pragma_rec_tag, 1);                          \
        buf_write(g_tkn_stream, &(kind), 1);                                   \
        buf_write(g_tkn_stream, &(count), 2);                                  \
    } while (0)

void SHC_CDECL emit_pragma_asm_block(int body_offset, int declared_size)
{
    char kind;

    kind = SHCPREP_PRAGMA_REC_ASM;
    buf_write(g_tkn_stream, g_pragma_rec_tag, 1);
    buf_write(g_tkn_stream, &kind, 1);
    buf_write(g_tkn_stream, &body_offset, 4);
    buf_write(g_tkn_stream, &declared_size, 4);
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_pragma_inlasm_list(shcprep_inline_asm *head)
{
    shcprep_inline_asm *entry;
    short count;
    char kind;

    count = 0;
    kind = SHCPREP_PRAGMA_REC_INLINE_ASM;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    WRITE_LIST_HEADER(kind, count);
    for (; head != 0; head = head->next) {
        buf_write(g_tkn_stream, &head->sym_id, 2);
        buf_write(g_tkn_stream, &head->declared_size, 4);
    }
    buf_flush(g_tkn_stream);
}

#if SHC_RELEASE >= 5031
#define WRITE_NAME(node)                                                       \
    do {                                                                       \
        shcprep_pragma_part *part;                                             \
        buf_write(g_tkn_stream, &(node)->parts.count, 2);                      \
        buf_write(g_tkn_stream, &(node)->parts.first_id, 2);                   \
        for (part = (node)->parts.head; part != 0; part = part->next) {        \
            buf_write(g_tkn_stream, &part->id, 2);                             \
        }                                                                      \
    } while (0)
#else
#define WRITE_NAME(node) buf_write(g_tkn_stream, &(node)->sym_id, 2)
#endif

void SHC_CDECL emit_pragma_interrupt_list(shcprep_pragma_interrupt *head)
{
    shcprep_pragma_interrupt *entry;
    short count;
    char kind;
    char sp;
    char tn;

    count = 0;
    kind = SHCPREP_PRAGMA_REC_INTERRUPT;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    WRITE_LIST_HEADER(kind, count);
    for (; head != 0; head = head->next) {
        WRITE_NAME(head);
        if (head->flags & SHCPREP_INTR_SP) {
            if (head->flags & SHCPREP_INTR_SP_SYMBOL) {
                sp = SHCPREP_SP_CODE_SYMBOL;
                if (head->flags & SHCPREP_INTR_SP_ADDRESS) {
                    sp = SHCPREP_SP_CODE_ADDRESS;
                }
                buf_write(g_tkn_stream, &sp, 1);
                buf_write(g_tkn_stream, &head->sp.sym_id, 2);
            } else {
                sp = SHCPREP_SP_CODE_NUMBER;
                buf_write(g_tkn_stream, &sp, 1);
                buf_write(g_tkn_stream, &head->sp.int_val, 4);
            }
        } else {
            sp = SHCPREP_SP_CODE_NONE;
            buf_write(g_tkn_stream, &sp, 1);
        }

        if (head->flags & SHCPREP_INTR_TN) {
            tn = 1;
            buf_write(g_tkn_stream, &tn, 1);
            buf_write(g_tkn_stream, &head->tn_val, 4);
        } else {
            tn = 0;
            buf_write(g_tkn_stream, &tn, 1);
        }
    }
    buf_flush(g_tkn_stream);
}

#define NAME_WRITER emit_pragma_inline_list
#define NAME_KIND SHCPREP_PRAGMA_REC_INLINE
#include "pragma_name_writer.inc"

void SHC_CDECL emit_pragma_gbr_list(shcprep_pragma_gbr *head, short mode)
{
    shcprep_pragma_gbr *entry;
    short count;
    char kind;

    if (mode == SHCPREP_GBR_BASE) {
        kind = SHCPREP_PRAGMA_REC_GBR_BASE;
    } else if (mode == SHCPREP_GBR_BASE1) {
        kind = SHCPREP_PRAGMA_REC_GBR_BASE1;
    } else {
        REPORT(SHCPREP_MSG_BAD_GBR_MODE);
        abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
    }

    count = 0;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    WRITE_LIST_HEADER(kind, count);
    for (; head != 0; head = head->next) {
        WRITE_NAME(head);
    }
    buf_flush(g_tkn_stream);
}

void SHC_CDECL emit_pragma_attr_list(shcprep_pragma_attr *head, char attr)
{
    shcprep_pragma_attr *entry;
    short count;
    char kind;

    if (attr == SHCPREP_ATTR_NOREGSAVE) {
        kind = SHCPREP_PRAGMA_REC_NOREGSAVE;
    } else if (attr == SHCPREP_ATTR_NOREGALLOC) {
        kind = SHCPREP_PRAGMA_REC_NOREGALLOC;
    } else if (attr == SHCPREP_ATTR_REGSAVE) {
        kind = SHCPREP_PRAGMA_REC_REGSAVE;
    } else {
        REPORT(SHCPREP_MSG_BAD_REGISTER_ATTRIBUTE);
        abort_listing_line(SHC_STAGE_STATUS_INTERNAL);
    }

    count = 0;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    WRITE_LIST_HEADER(kind, count);
    for (; head != 0; head = head->next) {
        WRITE_NAME(head);
    }
    buf_flush(g_tkn_stream);
}

#define NAME_WRITER emit_pragma_abs16_list
#define NAME_KIND SHCPREP_PRAGMA_REC_ABS16
#include "pragma_name_writer.inc"

void SHC_CDECL emit_pragma_global_registers(shcprep_global_register *head)
{
    shcprep_global_register *entry;
    short count;
    char kind;

    count = 0;
    kind = SHCPREP_PRAGMA_REC_GLOBAL_REGISTER;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    WRITE_LIST_HEADER(kind, count);
    for (; head != 0; head = head->next) {
        WRITE_NAME(head);
        buf_write(g_tkn_stream, &head->reg_code, 1);
    }
    buf_flush(g_tkn_stream);
}

#define NAME_WRITER emit_pragma_aligndata8_list
#define NAME_KIND SHCPREP_PRAGMA_REC_ALIGNDATA8
#include "pragma_name_writer.inc"

void SHC_CDECL emit_inlasm_body_offset(int sym_id, int body_offset)
{
    char kind;

    kind = SHCPREP_PRAGMA_REC_INLINE_ASM_BODY;
    buf_write(g_tkn_stream, g_pragma_rec_tag, 1);
    buf_write(g_tkn_stream, &kind, 1);
    buf_write(g_tkn_stream, &sym_id, 2);
    buf_write(g_tkn_stream, &body_offset, 4);
    buf_flush(g_tkn_stream);
}
