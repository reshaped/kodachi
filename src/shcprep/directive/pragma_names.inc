// The list parser that the register attributes, inline, gbr_base and
// abs16 share. Only function names can conflict with inline_asm.
void SHC_CDECL LIST_PARSER
{
    shcprep_token separator;
    shcprep_token name;
    short error;
    LIST_ENTRY *entry;
    LIST_ENTRY *previous;
    LIST_ENTRY *last;
    char *spelling;

    FIND_LAST(previous, LIST_HEAD);
    error = 0;
    READ_VALUE(separator);
    if (separator.delc == SHCPREP_LPAREN) {
        READ_VALUE(name);
        while (IS_NAME(name)) {
            if (error) {
                break;
            }
#if defined(FUNCTION_LIST) && SHC_RELEASE < 5031
            if (find_pragma_inlasm(name.text, name.len)) {
                REPORT(SHCPREP_MSG_INLINE_ASM_CONFLICT);
                error = 1;
#ifdef INLINE_LIST
                continue;
#endif
            }
            // The attribute parser can have a conflict here. An inline
            // conflict has already continued. VC4.1 builds R26's inline
            // parser, which R28 shares, only with the test. Without it,
            // VC4.1 drops a TEST DI,DI and a JNE.
            if (error) {
                continue;
            }
#endif
            entry = stock_malloc(sizeof(*entry));
            CHECK_SPACE(entry);
            zero_dwords(entry, sizeof(*entry) / 4);

            entry->name = stock_malloc(name.len + 1);
            CHECK_SPACE(entry->name);
            entry->name_len = (short)name.len;
#if SHC_VC4 && SHC_RELEASE < 5031 && defined(ATTRIBUTE_LIST)
            // VC4.1 builds R26 and R28 only with the copy made through
            // spelling. With entry->name passed directly, VC4.1 exchanges ECX
            // and EDX on the reloads after the copy.
            spelling = entry->name;
            stock_strncpy(spelling, name.text, entry->name_len);
#else
            stock_strncpy(entry->name, name.text, entry->name_len);
#endif
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032) && defined(INLINE_LIST)
            // R32 loads the name before the length. VC4.1 reverses
            // the loads with an ordinary subscript here.
            spelling = ((volatile LIST_ENTRY *)entry)->name;
            spelling[entry->name_len] = '\0';
#else
            entry->name[entry->name_len] = '\0';
#endif
#ifdef SET_ATTRIBUTE
            SET_ATTRIBUTE(entry);
#endif
            // The .id file keeps its own spelling even if a later error
            // discards this list entry.
            spelling = alloc_aligned_copy(name.len, name.text);
#if SHC_RELEASE >= 5031
            entry->parts.first_id =
                intern_pragma_sym_id(name.hash, spelling, name.len);
            entry->parts.count = 1;
            parse_pragma_parts(&entry->parts, &separator);
#ifdef FUNCTION_LIST
            if (entry->parts.count == 1 &&
                find_pragma_inlasm(name.text, name.len)) {
                REPORT(SHCPREP_MSG_INLINE_ASM_CONFLICT);
                error = 1;
                stock_free(entry->name);
                stock_free(entry);
#ifdef INLINE_LIST
                continue;
#endif
            }
#endif
#else
            entry->LIST_ID =
                intern_pragma_sym_id(name.hash, spelling, name.len);
            READ_VALUE(separator);
#endif

            // The attribute parser can have a conflict here. Inline and
            // abs16 never reach this test with the flag set. VC4.1 builds
            // their parsers in R26 to R03 only with the test, and VC4.0
            // builds R01's abs16 parser only with it. Without it, they drop
            // a TEST DI,DI and a JNE. VC6 builds either.
#if (SHC_VC4 && (defined(INLINE_LIST) || defined(ABS16_LIST))) ||              \
    (defined(ATTRIBUTE_LIST) && SHC_RELEASE >= 5031)
            if (error) {
                continue;
            }
#endif
            // Both delimiters accept this entry and permit another.
            if (separator.delc != SHCPREP_RPAREN &&
                separator.delc != SHCPREP_COMMA) {
                REPORT(LIST_ERROR);
                stock_free(entry->name);
#if SHC_RELEASE >= 5031
                free_pragma_parts(entry->parts.head);
#endif
                stock_free(entry);
                error = 1;
                DISCARD_STRING(separator);
            } else {
                READ_VALUE(name);
                APPEND_ENTRY(LIST_HEAD, last, entry);
            }
        }
        if (!error && name.sidc != SHCPREP_NEWLINE) {
            REPORT(LIST_ERROR);
            DISCARD_STRING(name);
        }
    } else {
        REPORT(LIST_ERROR);
        DISCARD_STRING(separator);
    }

    if (!g_cmn_info->cpp_info->preprocessor) {
        // The inline parser calls its writer in each arm. The other three
        // call theirs once. No release builds a parser in the other form.
        // With one call, VC4.1's inline parser is 18 bytes shorter. VC6's
        // loads the list's head into EAX, not EDX. With a call in each arm,
        // the others are 18 to 24 bytes longer, except VC6's abs16 parser,
        // which differs in 2 bytes.
#ifdef INLINE_LIST
        if (!previous) {
            WRITE_LIST(LIST_HEAD);
        } else {
            WRITE_LIST(previous->next);
        }
#else
        WRITE_LIST(!previous ? LIST_HEAD : previous->next);
#endif
    }
}

#undef LIST_PARSER
#undef LIST_ENTRY
#undef LIST_HEAD
#undef LIST_ID
#undef LIST_ERROR
#undef FUNCTION_LIST
#undef SET_ATTRIBUTE
#undef WRITE_LIST
#undef INLINE_LIST
#undef ATTRIBUTE_LIST
#undef ABS16_LIST
