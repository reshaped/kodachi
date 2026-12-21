// The mangler's node and text pools, and the encoders parse_mangle's actions
// call.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_mangle.h"

lnk_mangle_node *SHC_CDECL make_node(short kind, const char *text)
{
    lnk_mangle_node *node;
    node = allocate_node();
    node->kind = kind;
    node->text = text;
    node->length = strlen(text);
    node->prev = node->next = NULL;
    return node;
}

lnk_mangle_node *SHC_CDECL allocate_node(void)
{
    int end, start;

    end = g_mangle_used + (int)sizeof(lnk_mangle_node);
    start = g_mangle_used;

    if (end > (int)sizeof(g_mangle_nodes)) {
        report_error(LNK_PROGRAM_ERROR, g_mangle_error, NULL, NULL);
        fatal_exit();
    }
    g_mangle_used = end;
    return (lnk_mangle_node *)((char *)g_mangle_nodes + start);
}

char *SHC_CDECL save_text(const char *text)
{
    int start, end, bytes;

    start = g_text_used;
    bytes = (int)strlen(text) + 1;
    end = g_text_used + bytes;

    if (end > (int)sizeof(g_mangle_text)) {
        report_error(LNK_PROGRAM_ERROR, g_mangle_error, NULL, NULL);
        fatal_exit();
    }
    g_text_used = end;
    return strcpy(g_mangle_text + start, text);
}

lnk_mangle_node *SHC_CDECL append_node(lnk_mangle_node *head,
                                       lnk_mangle_node *tail)
{
    lnk_mangle_node *node = head;
    while (head->next) {
        head = head->next;
    }
    head->next = tail;
    tail->prev = head;
    return node;
}

lnk_mangle_node *SHC_CDECL append_argument(lnk_mangle_node *head,
                                           lnk_mangle_node *tail, int *is_void)
{
    lnk_mangle_node *node;

    *is_void = 0;
    node = head;
#if SHC_VC4
    // R10's code here is VC4.1's inline memcmp, a REPE CMPSB over the two
    // bytes of "v". The REPE CMPSB stops at the first byte that differs, so
    // it never reads past an empty text's NUL. With strcmp, VC4.1 inlines a
    // byte loop instead. VC5.0 builds R26's byte loop only from strcmp, and
    // memcmp gives it the REPE CMPSB.
    if (!head->next && memcmp(head->text, g_void_code, 2) == 0)
#else
    if (!head->next && strcmp(head->text, g_void_code) == 0)
#endif
        *is_void = 1;
    while (head->next) {
        head = head->next;
    }
    head->next = tail;
    tail->prev = head;
    return node;
}

lnk_mangle_node *SHC_CDECL encode_argument(lnk_mangle_node *node)
{
    lnk_mangle_node *head = node;
    int i;

    g_argument_text[0] = 0;
    if (!node->next) {
        for (i = 0; i < DEFAULT_TYPE_COUNT; i++) {
            if (strcmp(node->text, g_default_types[i].name) == 0) {
                node->text = g_default_types[i].encoding;
                node->length = g_default_types[i].length;
            }
        }
    }
    while (node->next) {
        strcat(g_argument_text, node->text);
        node = node->next;
    }
    strcat(g_argument_text, node->text);
    g_type_arguments[g_argument_index].mark = MARK_LIST_START;
    save_argument(g_argument_text);
    return head;
}

void SHC_CDECL save_argument(const char *text)
{
    g_type_arguments[g_argument_index].encoding = save_text(text);
    g_argument_index++;
}

lnk_mangle_node *SHC_CDECL encode_next_argument(lnk_mangle_node *list,
                                                lnk_mangle_node *node)
{
    lnk_mangle_node *head, *argument;
    short found;
    short index;
    int i;
#if SHC_VC4
    int first;
#endif
    short j;

    found = 0;
    g_type_key[0] = 0;
    g_reference_key[0] = 0;
    head = list;
    argument = node;
    while (list->next) {
        list = list->next;
    }
    if (!node->next) {
        for (j = 0; j < DEFAULT_TYPE_COUNT; j++) {
            if (strcmp(node->text, g_default_types[j].name) == 0) {
                node->text = g_default_types[j].encoding;
                node->length = g_default_types[j].length;
            }
        }
    }
    while (node->next) {
        strcat(g_type_key, node->text);
        node = node->next;
    }
    strcat(g_type_key, node->text);
    // Step back to the parameter list's first argument. R10's code steps
    // back in a variable of its own, first, and then copies it to i. Stepping
    // i itself makes VC4.1 step in ECX and count index in AX, where R10 uses
    // EDX and CX. R26's code steps i itself. Stepping first makes VC5.0 step
    // in EAX and copy it to i in EBP, one MOV more.
#if SHC_VC4
    first = g_argument_index;
    while (g_type_arguments[first].mark != MARK_LIST_START) {
        first--;
    }
    i = first;
#else
    i = g_argument_index;
    while (g_type_arguments[i].mark != MARK_LIST_START) {
        i--;
    }
#endif
    index = 0;
    for (; i < g_argument_index; i++, index++) {
        if (strcmp(g_type_arguments[i].encoding, g_type_key) == 0) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        stock_sprintf(g_reference_key, g_reference_format, index + 1);
        save_argument(g_reference_key);
        argument->text = g_type_arguments[g_argument_index - 1].encoding;
        argument->length = strlen(g_reference_key);
        argument->prev = argument->next = NULL;
    } else {
        save_argument(g_type_key);
    }
    list->next = argument;
    argument->prev = list;
    return head;
}

lnk_mangle_node *SHC_CDECL qualify_name(lnk_mangle_node *node)
{
    lnk_mangle_node *head;
    short depth;

    g_qualified_name[0] = 0;
    g_component[0] = 0;
    g_component_list[0] = 0;
    head = node;
    depth = 0;
    while (node->next) {
        stock_sprintf(g_component, g_length_format, node->length);
        strcat(g_component, node->text);
        strcat(g_component_list, g_component);
        depth++;
        node = node->next;
    }
    if (depth == 0) {
        stock_sprintf(g_qualified_name, g_length_format, node->length);
        strcat(g_qualified_name, node->text);
    } else {
        stock_sprintf(g_component, g_length_format, node->length);
        strcat(g_component, node->text);
        strcat(g_component_list, g_component);
        depth++;
        stock_sprintf(g_qualified_name, g_depth_format, depth);
        strcat(g_qualified_name, g_component_list);
    }
    head->kind = KIND_QUALIFIED;
    head->text = save_text(g_qualified_name);
    head->next = NULL;
    head->prev = NULL;
    head->length = strlen(g_qualified_name);
    return head;
}

lnk_mangle_node *SHC_CDECL length_name(lnk_mangle_node *node)
{
    stock_sprintf(g_length_name, g_length_format, node->length);
    strcat(g_length_name, node->text);
    node->text = save_text(g_length_name);
    node->prev = node->next = NULL;
    node->length = strlen(g_length_name);
    return node;
}

lnk_mangle_node *SHC_CDECL member_name(lnk_mangle_node *node)
{
    lnk_mangle_node *head = node;
    lnk_mangle_node *parent;
    short depth = 0;

    while (node->next) {
        node = node->next;
        depth++;
    }
    if (depth == 0) {
        strcpy(g_wrapped_name, g_name_sep);
        strcat(g_wrapped_name, node->text);
        strcat(g_wrapped_name, g_name_sep);
        node->text = save_text(g_wrapped_name);
        node->length = strlen(g_wrapped_name);
        return node;
    }
    parent = node->prev;
    if (strcmp(node->text, parent->text) == 0) {
        node->text = g_constructor;
        node->length = strlen(g_constructor);
    } else {
        strcpy(g_wrapped_name, g_name_sep);
        strcat(g_wrapped_name, node->text);
        strcat(g_wrapped_name, g_name_sep);
        node->text = save_text(g_wrapped_name);
        node->length = strlen(g_wrapped_name);
    }
    parent->next = NULL;
    node->next = qualify_name(head);
    node->next->prev = node;
    return node;
}

lnk_mangle_node *SHC_CDECL append_underscore(lnk_mangle_node *node)
{
    lnk_mangle_node *head = node;

    while (node->next) {
        node = node->next;
    }
    strcpy(g_suffix_buffer, node->text);
    strcat(g_suffix_buffer, g_underscore);
    node->text = save_text(g_suffix_buffer);
    node->length = strlen(g_suffix_buffer);
    return head;
}

lnk_mangle_node *SHC_CDECL append_separator(lnk_mangle_node *node)
{
    lnk_mangle_node *head = node;

    while (node->next) {
        node = node->next;
    }
    strcpy(g_separator_buffer, node->text);
    strcat(g_separator_buffer, g_name_sep);
    node->text = save_text(g_separator_buffer);
    node->length = strlen(g_separator_buffer);
    return head;
}

lnk_mangle_node *SHC_CDECL destructor_name(lnk_mangle_node *node,
                                           lnk_mangle_node *name, int *error)
{
    lnk_mangle_node *head;
    lnk_mangle_node *result;

    *error = 0;
    head = node;
    if (!name->next) {
        while (node->next) {
            node = node->next;
        }
        if (strcmp(node->text, name->text) == 0) {
            head = qualify_name(head);
            name->text = g_destructor;
            name->length = strlen(g_destructor);
            name->next = head;
            head->prev = name;
            result = name;
        } else {
            *error = 1;
            result = head;
        }
    } else {
        *error = 1;
        result = node;
    }
    return result;
}

void SHC_CDECL emit_mangled_name(lnk_mangle_node *node)
{
    while (node->next) {
        strcat(g_mangled_name, node->text);
        node = node->next;
    }
    strcat(g_mangled_name, node->text);
}

void SHC_CDECL reset_mangler(void)
{
    short i;

    g_text_used = 0;
    g_mangle_used = 0;
    g_argument_index = 0;
    g_mangle_pos = 0;
    memset(g_mangled_name, 0, sizeof(g_mangled_name));
    for (i = 0; i < ARGUMENT_ENTRIES; i++) {
        g_type_arguments[i].mark = 0;
    }
}

void SHC_CDECL pop_arguments(void)
{
    while (g_type_arguments[g_argument_index].mark != MARK_LIST_START) {
        g_argument_index--;
    }
    g_type_arguments[g_argument_index].mark = 0;
}

LNK_MANGLE_RESULT SHC_CDECL mangle_name(const char *name, char *output)
{
    reset_mangler();
    strcpy(g_mangle_input, name);
    if (parse_mangle() == 0) {
        strcpy(output, g_mangled_name);
        return 0;
    }
    return -1;
}

int SHC_CDECL next_mangle_char(void)
{
    int c = g_mangle_input[g_mangle_pos];
    if (!c) {
        c = -1;
    }
    g_mangle_pos++;
    return c;
}
