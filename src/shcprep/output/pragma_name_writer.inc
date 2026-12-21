// The record writer of inline, abs16 and the two alignment directives,
// which carry just a list of names. The token stream distinguishes them by
// the record kind.
void SHC_CDECL NAME_WRITER(shcprep_pragma_name *head)
{
    shcprep_pragma_name *entry;
#if SHC_RELEASE >= 5031
    shcprep_pragma_part *part;
#endif
    short count;
    char kind;

    count = 0;
    kind = NAME_KIND;
    for (entry = head; entry != 0; entry = entry->next) {
        ++count;
    }
    if (count <= 0) {
        return;
    }
    buf_write(g_tkn_stream, g_pragma_rec_tag, 1);
    buf_write(g_tkn_stream, &kind, 1);
    buf_write(g_tkn_stream, &count, 2);
    for (; head != 0; head = head->next) {
#if SHC_RELEASE >= 5031
        buf_write(g_tkn_stream, &head->parts.count, 2);
        buf_write(g_tkn_stream, &head->parts.first_id, 2);
        for (part = head->parts.head; part != 0; part = part->next) {
            buf_write(g_tkn_stream, &part->id, 2);
        }
#elif NAME_KIND == SHCPREP_PRAGMA_REC_INLINE
        buf_write(g_tkn_stream, &head->inline_id, 2);
#else
        buf_write(g_tkn_stream, &head->sym_id, 2);
#endif
    }
    buf_flush(g_tkn_stream);
}

#undef NAME_WRITER
#undef NAME_KIND
