// Definitions in code order and the two records that close .asb.
#include "asb_write.h"
#include "shcpep_output.h"
#include "shcpep_records.h"

#define MSG_BAD_SYMBOL_KIND 4710

void SHC_CDECL define_label_at_location_counter(shcpep_psd *rec)
{
    short label = rec->u1.labno;

    g_current_symbol = g_label_hash_table[label % SHCPEP_LABEL_BUCKETS];
    while (g_current_symbol->labno != label) {
        g_current_symbol = g_current_symbol->hash_next;
    }
    g_current_symbol->value = g_location_counter;
    switch (g_current_symbol->kind & SHC_AS_TAG_MASK) {
    case SHC_AS_FUNCTION_LABEL:
    case SHC_AS_LABEL:
    case SHC_AS_CASE_LABEL:
    case SHC_AS_DEFAULT_LABEL:
        write_asb_symbol_record();
        break;
    case SHC_AS_NAMED_LABEL:
        write_asb_symbol_record();
        write_asb_symbol_name();
        break;
    case SHC_AS_END_CODE:
        write_asb_end_code();
        break;
    case 0:
    case SHC_AS_CONST_LABEL:
    case SHC_AS_DATA_LABEL:
    case SHC_AS_BSS_LABEL:
    case SHC_AS_EXTERN_OBJECT:
    case SHC_AS_EXTERN_FUNCTION:
    case SHC_AS_FUNCTION:
    case SHC_AS_LABEL_COUNT:
    case SHC_AS_TRAILER:
        break;
    default:
        report_fatal_message(0, 0, MSG_BAD_SYMBOL_KIND);
        break;
    }
    g_current_symbol->kind = 0;
    g_current_symbol->def_record = 0;
}

void SHC_CDECL write_asb_symbol_record(void)
{
    unsigned char record[9];

    record[0] = (unsigned char)g_current_symbol->kind;
    record[0] |= g_current_symbol->flags;
    SHCPEP_COPY_B2_TO(record + 1, g_current_symbol->labno);
    SHCPEP_COPY_B2_TO(record + 3, g_current_symbol->section_id);
    SHCPEP_COPY_B4_TO(record + 5, g_current_symbol->value);
    WRITE_ASB(record, sizeof(record));
}

void SHC_CDECL write_asb_symbol_name(void)
{
    unsigned char len = (unsigned char)string_length(g_current_symbol->name);

    WRITE_ASB(&len, 1);
    if (len != 0) {
        WRITE_ASB(g_current_symbol->name, len);
    }
}

void SHC_CDECL write_asb_end_code(void)
{
    unsigned char tag = SHC_AS_END_CODE;

    WRITE_ASB(&tag, 1);
}

void SHC_CDECL write_asb_label_count_record(void)
{
    unsigned char record[3];

    record[0] = SHC_AS_LABEL_COUNT;
    SHCPEP_COPY_B2_TO(record + 1, g_max_label_no);
    WRITE_ASB(record, sizeof(record));
}

void SHC_CDECL write_asb_trailer_record(void)
{
    unsigned char header[5];

    header[0] = SHC_AS_TRAILER;
    SHCPEP_COPY_B2_TO(header + 1, g_asb_trailer_field1);
    SHCPEP_COPY_B2_TO(header + 3, g_asb_trailer_field2);
    WRITE_ASB(header, sizeof(header));
    WRITE_ASB(g_asb_trailer_block, sizeof(g_asb_trailer_block));
}
