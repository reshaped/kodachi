// The list parser of aligndata8 and aligndata32, which require ')'
// before the newline. A comma always introduces another name.

void SHC_CDECL ALIGNMENT_PARSER(void)
{
    shcprep_token delimiter;
    shcprep_token name;
    short error;
    unsigned char closed;
    shcprep_pragma_name *previous;
    shcprep_pragma_name *entry;
    shcprep_pragma_name *last;
    char *spelling;
#if SHC_RELEASE >= 5031
    shcprep_pragma_parts *parts;
#endif

    FIND_LAST(previous, ALIGNMENT_LIST);
    error = 0;
#if SHC_VC4 && SHC_RELEASE == 5028
    {
        // R28 stores an immediate zero here. With a plain zero VC4.0
        // shares EAX with the two zero arguments to scan_token.
        const unsigned __int64 clear = ~(unsigned __int64)0xff;
        closed = (unsigned char)clear;
    }
#else
    closed = 0;
#endif
    READ_VALUE(delimiter);
    if (delimiter.delc == SHCPREP_LPAREN) {
        READ_VALUE(name);
        while (IS_NAME(name)) {
            if (error) {
                break;
            }

            entry = stock_malloc(sizeof(*entry));
            CHECK_SPACE(entry);
            zero_dwords(entry, sizeof(*entry) / 4);
            entry->name = stock_malloc(name.len + 1);
            CHECK_SPACE(entry->name);
            entry->name_len = name.len;
            stock_strncpy(entry->name, name.text, entry->name_len);
            entry->name[entry->name_len] = '\0';
            spelling = alloc_aligned_copy(name.len, name.text);
#if SHC_RELEASE >= 5031
            entry->parts.first_id =
                intern_pragma_sym_id(name.hash, spelling, name.len);
            entry->parts.count = 1;
            // VC4.1 builds R32, R01 and R03 only with parts. With
            // &entry->parts at each use, VC4.1 is 2 bytes short. VC6 builds
            // either.
            parts = &entry->parts;
            parse_pragma_parts(parts, &delimiter);
#else
            entry->sym_id = intern_pragma_sym_id(name.hash, spelling, name.len);
            READ_VALUE(delimiter);
#endif

            if (delimiter.delc != SHCPREP_RPAREN &&
                delimiter.delc != SHCPREP_COMMA) {
                REPORT(SHCPREP_MSG_ALIGNMENT_SYNTAX);
                stock_free(entry->name);
#if SHC_RELEASE >= 5031
                free_pragma_parts(parts->head);
#endif
                stock_free(entry);
                error = 1;
                DISCARD_STRING(delimiter);
            } else {
                READ_VALUE(name);
                APPEND_ENTRY(ALIGNMENT_LIST, last, entry);
                if (delimiter.delc == SHCPREP_RPAREN) {
                    closed = 1;
                    break;
                }
            }
        }

        if (!error && (!closed || name.sidc != SHCPREP_NEWLINE)) {
            REPORT(SHCPREP_MSG_ALIGNMENT_SYNTAX);
            // The original tests the delimiter, never the offending
            // token in name. A trailing string stays open.
            DISCARD_STRING(delimiter);
        }
    } else {
        REPORT(SHCPREP_MSG_ALIGNMENT_SYNTAX);
        DISCARD_STRING(delimiter);
        error = 1;
    }

#if SHC_RELEASE >= 5031
    if (!g_cmn_info->cpp_info->preprocessor && !error) {
        last = !previous ? ALIGNMENT_LIST : previous->next;
        if (last) {
            ALIGNMENT_WRITER(last);
        }
    }
#else
    // Through R28 a valid list reaches the writer even in text mode,
    // where the token stream was never opened.
    if (!g_cmn_info->cpp_info->preprocessor || !error) {
        ALIGNMENT_WRITER(!previous ? ALIGNMENT_LIST : previous->next);
    }
#endif
}

#undef ALIGNMENT_PARSER
#undef ALIGNMENT_WRITER
#undef ALIGNMENT_LIST
