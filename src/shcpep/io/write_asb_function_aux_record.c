// Function frames and the class and call fields added to .asb in R03.
#include "asb_write.h"
#include "shcpep_alloc.h"
#include "shcpep_output.h"
#include "shcpep_records.h"

#define MSG_BAD_SP_KIND 4720
#define TRAPA_VECTOR_PRESENT 0x80
#define FRAME_BYTES 19
#define AUX_FLAGS                                                              \
    (SHCPEP_OMIT_PR_SAVE | SHCPEP_AUX_INTERRUPT | SHCPEP_AUX_TRAPA_EXIT |      \
     SHCPEP_AUX_SP_KIND)
#define AUX_EXTRA_FLAGS 0x0780

#if SHC_RELEASE >= 5103
// The variable-length symbol prefix goes out separately.
#define FRAME_START 0
#define SYMBOL_PREFIX(buf, length)                                             \
    do {                                                                       \
        (buf)[3] = g_current_symbol->storage_class;                            \
        (length) = 4;                                                          \
        if (SHCPEP_HAS_EXTRA_VALUE(g_current_symbol)) {                        \
            SHCPEP_COPY_B4_TO((buf) + 4, g_current_symbol->class_value);       \
            (length) = 8;                                                      \
        }                                                                      \
    } while (0)
#else
#define FRAME_START 3
#endif

void SHC_CDECL write_asb_function_aux_record(void)
{
    shcpep_func_aux *frame;
    shcpep_remap_item *remap;
    shcpep_remap_item *next;
    unsigned char record[22];
    int label;
    int length;
#if SHC_RELEASE >= 5103
    unsigned short extra;
    unsigned char *head;
#endif
#if SHC_VC4
    char byte;
#endif
    unsigned short flags;

    frame = &g_func_aux_table[g_current_symbol->func_aux_idx];
    record[0] = (unsigned char)g_current_symbol->kind;
    record[0] |= g_current_symbol->flags;
    SHCPEP_COPY_B2_TO(record + 1, g_current_symbol->labno);
#if SHC_RELEASE >= 5103
    SYMBOL_PREFIX(record, length);
    WRITE_ASB(record, length);
#endif
    SHCPEP_COPY_B4_TO(record + FRAME_START, frame->frame_size);
    SHCPEP_COPY_B4_TO(record + FRAME_START + 4, frame->max_frame);
    SHCPEP_COPY_B4_TO(record + FRAME_START + 8, frame->exit_sp_adjust);
    SHCPEP_COPY_B2_TO(record + FRAME_START + 12, frame->fpr_mask);
#if SHC_VC4
    // Taking the address of byte puts label below record on VC4.1's
    // stack. The volatile read loads the system mask into DL in R10 to
    // R03. Without it VC4.1 uses AL.
    record[FRAME_START + 14] = *(const unsigned char *)&frame->gpr_mask;
    byte = ((const char *)&frame->gpr_mask)[1];
    record[FRAME_START + 15] = *(const unsigned char *)&byte;
    record[FRAME_START + 16] = frame->mac_mask;
    byte = *(const char *)&frame->sys_mask;
    byte = *(const volatile char *)&byte;
    record[FRAME_START + 17] = *(const unsigned char *)&byte;
    byte = *(const char *)&frame->remap_count;
    record[FRAME_START + 18] = *(const unsigned char *)&byte;
#else
    SHCPEP_COPY_B2_TO(record + FRAME_START + 14, frame->gpr_mask);
    record[FRAME_START + 16] = frame->mac_mask;
    record[FRAME_START + 17] = frame->sys_mask;
    record[FRAME_START + 18] = (unsigned char)frame->remap_count;
#endif
    WRITE_ASB(record, FRAME_START + FRAME_BYTES);

    for (remap = frame->remap_list; remap != 0; remap = remap->next) {
        record[0] = (unsigned char)remap->var_reg;
        record[1] = remap->scratch_reg;
        SHCPEP_COPY_B4_TO(record + 2, remap->start_exp);
        SHCPEP_COPY_B4_TO(record + 6, remap->end_exp);
        WRITE_ASB(record, SHC_AS_REMAP_BYTES);
    }

    flags = frame->flags & AUX_FLAGS;
    record[0] = 0;
    if ((flags & SHCPEP_OMIT_PR_SAVE) == SHCPEP_OMIT_PR_SAVE) {
        record[0] = 1;
    }
#if SHC_RELEASE >= 5103
    extra = frame->flags & AUX_EXTRA_FLAGS;
    // Restore the .asa flags, reversing bits 10 through 7 into bits
    // 1 through 4. Through head, VC6 merges them in that order and
    // VC4.1 in R03 finishes byte 0 before clearing byte 1.
    head = record;
    *head |= (extra >> 9) & 0x02;
    *head |= (extra >> 7) & 0x04;
    *head |= (extra >> 5) & 0x08;
    *head |= (extra >> 3) & 0x10;
#endif
    record[1] = 0;
    if ((flags & SHCPEP_AUX_INTERRUPT) == SHCPEP_AUX_INTERRUPT) {
        record[1] = 1;
    }
    length = 2;
    switch (flags & SHCPEP_AUX_SP_KIND) {
    case 0:
        record[2] = 0;
        length = 3;
        break;
    case SHCPEP_AUX_SP_INTEGER:
        record[2] = SHC_AS_SP_INTEGER;
        SHCPEP_COPY_B4_TO(record + 3, frame->sp.integer);
        length = 7;
        break;
    case SHCPEP_AUX_SP_SYMBOL:
        record[2] = SHC_AS_SP_SYMBOL;
        label = frame->sp.label;
        SHCPEP_COPY_B4_TO(record + 3, label);
        length = 7;
        break;
    case SHCPEP_AUX_SP_ADDRESS:
        record[2] = SHC_AS_SP_ADDRESS;
        label = frame->sp.label;
        SHCPEP_COPY_B4_TO(record + 3, label);
        length = 7;
        break;
    default:
        // SHCPEP_AUX_SP_KIND has only the four values above.
        report_fatal_message(0, 0, MSG_BAD_SP_KIND);
        break;
    }
    if ((flags & SHCPEP_AUX_TRAPA_EXIT) == SHCPEP_AUX_TRAPA_EXIT) {
        record[length++] = TRAPA_VECTOR_PRESENT;
        record[length++] = frame->trapa_vec;
    } else {
        record[length++] = 0;
    }
    WRITE_ASB(record, length);

    for (remap = frame->remap_list; remap != 0; remap = next) {
        next = remap->next;
        pool_free(remap, sizeof(*remap));
    }
}

#if SHC_RELEASE >= 5103
void SHC_CDECL write_asb_extended_symbol_record(void)
{
    unsigned char record[14];
    int length;

    record[0] = (unsigned char)g_current_symbol->kind;
    record[0] |= g_current_symbol->flags;
    SHCPEP_COPY_B2_TO(record + 1, g_current_symbol->labno);
    SYMBOL_PREFIX(record, length);
    SHCPEP_COPY_B2_TO(record + length, g_current_symbol->section_id);
    SHCPEP_COPY_B4_TO(record + length + 2, g_current_symbol->value);
    length += 6;
    WRITE_ASB(record, length);
}

#define CALLS_PER_WRITE 20

void SHC_CDECL write_asb_aux_list(void)
{
    int i;
    shcpep_func_aux *frame;
    shcpep_call_record *call;
    shcpep_call_record *next;
    unsigned char buf[256];
    int used;

    frame = &g_func_aux_table[g_current_symbol->func_aux_idx];
    SHCPEP_COPY_B2_TO(buf, frame->call_count);
    WRITE_ASB(buf, 2);
    call = frame->calls;
    i = 0;
    used = 0;
    while (i < frame->call_count) {
        if (used == CALLS_PER_WRITE * SHC_AS_CALL_BYTES) {
            WRITE_ASB(buf, used);
            used = 0;
        }
        SHCPEP_COPY_B4_TO(buf + used, call->flags);
        i++;
        SHCPEP_COPY_B4_TO(buf + used + 4, call->reg_mask);
        SHCPEP_COPY_B2_TO(buf + used + 8, call->label);
        call = call->next;
        used += SHC_AS_CALL_BYTES;
    }
    if (used > 0) {
        WRITE_ASB(buf, used);
    }
    for (call = frame->calls; call != 0; call = next) {
        next = call->next;
        pool_free(call, sizeof(*call));
    }
}
#endif
