// The demangler's helpers: the copies format_parameters' first pass makes, the
// pools, chains and stacks the texts go into, and the three result buffers.
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_io.h"

void SHC_CDECL demangle_decimal(const char *text, int *value, int *used)
{
    int i = 0;
    unsigned int result = 0;

    for (; text[i]; ++i) {
        result *= 10;
        result += (unsigned char)text[i] - '0';
    }
    *value = (int)result;
    *used = i;
}

short SHC_CDECL copy_counted_name(const char *text, char *out, int *used)
{
    char digits[20];
    int i, length, prefix, size;

    for (i = 0; text[i] && (unsigned char)text[i] >= '0' &&
                (unsigned char)text[i] <= '9';
         ++i) {
        if (i >= 19) {
            return -1;
        }
        digits[i] = text[i];
    }
    digits[i] = 0;
    demangle_decimal(digits, &length, &prefix);
    if (!length) {
        return -1;
    }
#if !defined(_MSC_VER)
    if (length < 0 || length > 255 - prefix) {
        return -1;
    }
#endif
    i = 0;
    size = length + prefix;
    for (; i < size; ++i) {
        if (!text[i]) {
            return -1;
        }
        out[i] = text[i];
    }
    out[i] = 0;
    *used = size;
    return 0;
}

short SHC_CDECL copy_qualified_name(const char *text, char *out, int *used)
{
    char digits[20], part[256];
    unsigned char c;
    int k;
    short status;
    int i, count, n, size, prefix;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
    for (i = 0; text[i + 1]; ++i) {
        c = text[i + 1];
        if (c < '0' || c > '9') {
            break;
        }
        if (i >= 19) {
            return -1;
        }
        digits[i] = (char)c;
    }
    digits[i] = 0;
    demangle_decimal(digits, &count, &prefix);
#if !defined(_MSC_VER)
    if (count < 0) {
        return -1;
    }
#endif
    if (!count) {
        return -1;
    }
    if (text[prefix + 1] != '_' || text[prefix + 2] != '_') {
        return -1;
    }
    size = prefix + 3;
    for (k = 0; k < count; ++k) {
        status = copy_counted_name(text + size, part, &n);
        if (status) {
            return -1;
        }
        size += n;
#if !defined(_MSC_VER)
        if (size > 255) {
            return -1;
        }
#endif
    }
    strncpy(out, text, size);
    out[size] = 0;
    *used = size;
    return 0;
}

short SHC_CDECL copy_array_type(const char *text, char *out, int *used)
{
    int i;
    short found = 0;

    for (i = 0; text[i]; ++i) {
#if !defined(_MSC_VER)
        if (i >= 255) {
            return -1;
        }
#endif
        // Both branches store out[i]. VC5.0 merges the two stores into the
        // one R26's code makes after the comparison. With one store before
        // the if, VC5.0 stores before the comparison, and VC4.1 compares the
        // byte again from memory instead of BL.
        if (text[i] == '_') {
            out[i] = text[i];
            if (!text[i + 1]) {
                break;
            }
            if (text[i + 1] != 'A') {
                found = 1;
                break;
            }
        } else {
            out[i] = text[i];
        }
    }
    if (found == 1) {
        out[i + 1] = 0;
        *used = i + 1;
        return 0;
    }
    return -1;
}

short SHC_CDECL copy_type_index(const char *text, char *out, int *used)
{
    short i;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
    out[0] = text[0];
    if (!text[1]) {
        return -1;
    }
#if SHC_RELEASE == 5010
    for (i = 1; i < 2; ++i) {
#else
    for (i = 1; text[i]; ++i) {
#endif
        if ((unsigned char)text[i] < '0' || (unsigned char)text[i] > '9') {
            break;
        }
        if (i >= 9) {
            return -1;
        }
        out[i] = text[i];
    }
    out[i] = 0;
    *used = i;
    return 0;
}

short SHC_CDECL copy_member_type(const char *text, char *out, int *used)
{
    char name[256];
    int size;
    short status;

#if !defined(_MSC_VER)
    if (!text[0]) {
        return -1;
    }
#endif
    if (text[1] == 'Q') {
        status = copy_qualified_name(text + 1, name, &size);
    } else {
        status = copy_counted_name(text + 1, name, &size);
    }
    if (!status) {
#if !defined(_MSC_VER)
        if (size >= 255) {
            return -1;
        }
#endif
        strcpy(out + 1, name);
        out[0] = text[0];
        *used = size + 1;
        return 0;
    }
    return -1;
}

int SHC_CDECL save_parameter_text(const char *text)
{
    int start, i;

#if !defined(_MSC_VER)
    if (g_parameter_pos < 0 || g_parameter_pos >= DEMANGLE_POOL_BYTES ||
        strlen(text) >= (unsigned int)(DEMANGLE_POOL_BYTES - g_parameter_pos)) {
        return -1;
    }
#endif
    for (i = 0; text[i]; ++i) {
        g_parameter_text[g_parameter_pos + i] = text[i];
    }
    g_parameter_text[g_parameter_pos + i] = 0;
    start = g_parameter_pos;
    g_parameter_pos += i + 1;
    return start;
}

int SHC_CDECL save_component_text(const char *text)
{
    int start, i;

#if !defined(_MSC_VER)
    if (g_component_pos < 0 || g_component_pos >= DEMANGLE_POOL_BYTES ||
        strlen(text) >= (unsigned int)(DEMANGLE_POOL_BYTES - g_component_pos)) {
        return -1;
    }
#endif
    for (i = 0; text[i]; ++i) {
        g_component_text[g_component_pos + i] = text[i];
    }
    g_component_text[g_component_pos + i] = 0;
    start = g_component_pos;
    g_component_pos += i + 1;
    return start;
}

// BLOCK_APPEND_ADDRESS is the address of a block's free text. R10's code
// adds used to the text's address as an integer. Through the cast, VC4.1
// forms that sum with an LEA whose base is the block. Pointer arithmetic
// makes the offset its base.
#if SHC_VC4
#define BLOCK_APPEND_ADDRESS(p) ((char *)((p)->used + (unsigned long)(p)->text))
#endif

char *SHC_CDECL save_declarator(const char *text)
{
#if SHC_VC4
    lnk_demangle_block *block, *next, *current;
    int length;
    char *saved;
#else
    lnk_demangle_block *block, *next;
    int length, pos;
#endif

    length = strlen(text) + 1;
#if !defined(_MSC_VER)
    if (length > DEMANGLE_BLOCK_BYTES) {
        return 0;
    }
#endif
    block = g_declarator_tail;
    if (block->used + length > DEMANGLE_BLOCK_BYTES) {
        next = stock_malloc(sizeof(*next));
        if (!next) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        next->next = 0;
        next->used = 0;
        block->next = next;
        g_declarator_tail = next;
    }
#if SHC_VC4
    // R10's code loads the tail again here, after any new block. VC4.1 then
    // forms the text's address with one LEA only through the volatile read.
    // A plain read makes it load the tail a second time, into EDX, and form
    // the address with two ADDs. VC5.0 builds R26's code only from the other
    // arm. This one makes it load the tail straight into EDI, where R26
    // loads EAX and copies it to EBP.
    current = *(lnk_demangle_block *volatile *)&g_declarator_tail;
    saved = BLOCK_APPEND_ADDRESS(current);
    strcpy(saved, text);
    current->used += length;
    return saved;
#else
    block = g_declarator_tail;
    pos = block->used;
    strcpy(&block->text[pos], text);
    block->used += length;
    return &block->text[pos];
#endif
}

char *SHC_CDECL save_demangle_name(const char *text)
{
    lnk_demangle_names *next;
    int length;
#if SHC_VC4
    int pos;
#else
    char *saved;
#endif

    length = strlen(text) + 1;
#if !defined(_MSC_VER)
    if (length > DEMANGLE_BLOCK_BYTES) {
        return 0;
    }
#endif
    if (g_demangle_name_pos + length > DEMANGLE_BLOCK_BYTES) {
        next = stock_malloc(sizeof(*next));
        if (!next) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        g_demangle_names->next = next;
        next->next = 0;
        g_demangle_names = next;
        g_demangle_name_pos = 0;
    }
#if SHC_VC4
    // R10's code loads g_demangle_names before the copy and again after it.
    // Through the volatile read, VC4.1 makes the first load into EDI, after
    // it sets up the copy. A plain read makes it load EAX earlier, before
    // SHR ECX,2. VC5.0 builds R26's code only from the other arm. This one
    // makes it load g_demangle_names into EDX, not EAX, and keep ESI on the
    // stack.
    pos = g_demangle_name_pos;
    next = *(lnk_demangle_names *volatile *)&g_demangle_names;
    strcpy(next->text + pos, text);
    next = g_demangle_names;
    g_demangle_name_pos += length;
    return next->text + pos;
#else
    saved = strcpy(g_demangle_names->text + g_demangle_name_pos, text);
    g_demangle_name_pos += length;
    return saved;
#endif
}

char *SHC_CDECL save_argument_type(const char *text)
{
#if SHC_VC4
    char *saved;
    lnk_demangle_block *block, *next, *current;
    int length;
#else
    lnk_demangle_block *block, *next;
    int length, pos;
#endif

    length = strlen(text) + 1;
#if !defined(_MSC_VER)
    if (length > DEMANGLE_BLOCK_BYTES) {
        return 0;
    }
#endif
    block = g_argument_type_tail;
    if (block->used + length > DEMANGLE_BLOCK_BYTES) {
        next = stock_malloc(sizeof(*next));
        if (!next) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        next->next = 0;
        next->used = 0;
        block->next = next;
        g_argument_type_tail = next;
    }
#if SHC_VC4
    // The volatile read loads the tail again, as in save_declarator.
    current = *(lnk_demangle_block *volatile *)&g_argument_type_tail;
    saved = BLOCK_APPEND_ADDRESS(current);
    strcpy(saved, text);
    current->used += length;
    return saved;
#else
    block = g_argument_type_tail;
    pos = block->used;
    strcpy(&block->text[pos], text);
    block->used += length;
    return &block->text[pos];
#endif
}

void SHC_CDECL push_parameter_text(const char *text, short *depth)
{
    int pos;
#if !defined(_MSC_VER)
    if (*depth < 0 || *depth >= DEMANGLE_STACK_ENTRIES) {
        return;
    }
#endif
    pos = save_parameter_text(text);
#if !defined(_MSC_VER)
    if (pos < 0) {
        return;
    }
#endif
    g_parameters[*depth].encoding = g_parameter_text + pos;
    ++*depth;
}

void SHC_CDECL push_declarator(const char *text, short *depth)
{
#if !defined(_MSC_VER)
    if (*depth < 0 || *depth >= DEMANGLE_STACK_ENTRIES ||
        strlen(text) >= DEMANGLE_BLOCK_BYTES) {
        return;
    }
#endif
    g_declarators_stack[*depth].encoding = save_declarator(text);
    ++*depth;
}

void SHC_CDECL write_declarators(short *depth, char *out)
{
    short i;
#if SHC_RELEASE == 5010
    short last, found = -1;
#endif

#if !defined(_MSC_VER)
    if (*depth > DEMANGLE_STACK_ENTRIES) {
        return;
    }
#endif

#if SHC_RELEASE == 5010
    // R10 puts the space just above the nearest member pointer under the base
    // type. Any declarators between them move up with the base type. R26
    // looks only at the entry under the base type.
    last = *depth;
    if (last - 2 >= 0 && g_declarators_stack[last - 1].mark == MARK_BASE_TYPE) {
        for (i = last - 1; i > 0; --i) {
            if (g_declarators_stack[i - 1].mark == MARK_MEMBER_POINTER) {
                found = i;
                break;
            }
        }
        if (found != -1) {
#if !defined(_MSC_VER)
            if (*depth >= DEMANGLE_STACK_ENTRIES) {
                return;
            }
#endif
            while (found != last) {
                g_declarators_stack[last].encoding =
                    g_declarators_stack[last - 1].encoding;
                --last;
            }
            g_declarators_stack[last].encoding = g_demangle_space;
            ++*depth;
        }
    }
#else
    if (*depth - 2 >= 0 &&
        g_declarators_stack[*depth - 1].mark == MARK_BASE_TYPE &&
        g_declarators_stack[*depth - 2].mark == MARK_MEMBER_POINTER) {
#if !defined(_MSC_VER)
        if (*depth >= DEMANGLE_STACK_ENTRIES) {
            return;
        }
#endif
        g_declarators_stack[*depth].encoding =
            g_declarators_stack[*depth - 1].encoding;
        g_declarators_stack[*depth - 1].encoding = g_demangle_space;
        ++*depth;
    }
#endif
    // The loop writes entry i - 1 but clears the mark of entry i. A
    // MARK_MEMBER_POINTER left at entry 0 can give a later type's declarator
    // there a member pointer's space. The native build skips the clear one past
    // the stack.
    for (i = *depth; i > 0; --i) {
        strcat(out, g_declarators_stack[i - 1].encoding);
#if !defined(_MSC_VER)
        if (i == DEMANGLE_STACK_ENTRIES) {
            continue;
        }
#endif
        g_declarators_stack[i].mark = 0;
    }
    *depth = 0;
}

void SHC_CDECL push_argument_type(const char *text)
{
#if !defined(_MSC_VER)
    if (g_argument_type_count < 0 ||
        g_argument_type_count >= DEMANGLE_STACK_ENTRIES ||
        strlen(text) >= DEMANGLE_BLOCK_BYTES) {
        return;
    }
#endif
    g_argument_types[g_argument_type_count].encoding = save_argument_type(text);
    g_argument_types[g_argument_type_count].mark = MARK_IN_USE;
    ++g_argument_type_count;
}

void SHC_CDECL init_demangle_buffers(void)
{
    g_demangle_result.text = 0;
    g_demangle_result.capacity = DEMANGLE_INITIAL_CAPACITY;
    g_demangle_result.length = 0;
    g_demangle_function.text = 0;
    g_demangle_function.capacity = DEMANGLE_INITIAL_CAPACITY;
    g_demangle_function.length = 0;
    g_demangle_type.text = 0;
    g_demangle_type.capacity = DEMANGLE_INITIAL_CAPACITY;
    g_demangle_type.length = 0;
}

void SHC_CDECL free_demangle_buffers(void)
{
    if (g_demangle_result.text) {
        stock_free(g_demangle_result.text);
    }
    if (g_demangle_function.text) {
        stock_free(g_demangle_function.text);
    }
    if (g_demangle_type.text) {
        stock_free(g_demangle_type.text);
    }
}

void SHC_CDECL append_demangle(const char *text, int which)
{
    lnk_demangle_buffer *buffer;
    char *next;
    int size, grow;

    if (which == DEMANGLE_RESULT) {
        buffer = &g_demangle_result;
    } else if (which == DEMANGLE_FUNCTION) {
        buffer = &g_demangle_function;
    } else {
        buffer = &g_demangle_type;
    }
    size = strlen(text);
    grow = 0;
    while (size + buffer->length + 1 > buffer->capacity) {
        buffer->capacity *= 2;
        ++grow;
    }
    if (grow) {
        // The allocation is twice the new capacity, as in the originals.
        // Nothing uses its upper half.
        next = stock_malloc(buffer->capacity * 2);
        if (!next) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        strcpy(next, buffer->text);
        stock_free(buffer->text);
        buffer->text = next;
    }
    strcat(buffer->text, text);
    buffer->length += size;
}

void SHC_CDECL begin_demangle(int which)
{
    lnk_demangle_buffer *buffer;

    if (which == DEMANGLE_RESULT) {
        buffer = &g_demangle_result;
    } else if (which == DEMANGLE_FUNCTION) {
        buffer = &g_demangle_function;
    } else {
        buffer = &g_demangle_type;
    }
    if (!buffer->text) {
        buffer->text = stock_malloc(buffer->capacity);
        if (!buffer->text) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
    }
    buffer->text[0] = 0;
    buffer->length = 0;
}

void SHC_CDECL reset_demangle(int which)
{
    lnk_demangle_buffer *buffer;

    if (which == DEMANGLE_RESULT) {
        buffer = &g_demangle_result;
    } else if (which == DEMANGLE_FUNCTION) {
        buffer = &g_demangle_function;
    } else {
        buffer = &g_demangle_type;
    }
    buffer->text[0] = 0;
    buffer->length = 0;
}

void SHC_CDECL init_demangle_blocks(void)
{
    lnk_demangle_block *block;

    if (!g_declarator_head) {
        block = stock_malloc(sizeof(*block));
        if (!block) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        block->next = 0;
        block->used = 0;
        g_declarator_head = block;
        g_declarator_tail = block;
    }
    if (!g_argument_type_head) {
        block = stock_malloc(sizeof(*block));
        if (!block) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        block->next = 0;
        block->used = 0;
        g_argument_type_head = block;
        g_argument_type_tail = block;
    }
}

void SHC_CDECL free_demangle_blocks(void)
{
    lnk_demangle_block *block, *old;

    block = g_declarator_head;
    while (block) {
        old = block;
        block = block->next;
        stock_free(old);
    }
    block = g_argument_type_head;
    while (block) {
        old = block;
        block = block->next;
        stock_free(old);
    }
}

int SHC_CDECL demangle_digits(const char *text)
{
    int result;
    int i;

    if (!*text) {
        return 0;
    }
    result = 1;
    // VC4.1 builds R10's code only from the index, in EDX, with the byte in
    // BL for both comparisons. A pointer walk makes it step text and hold
    // the byte in DL. VC5.0 builds R26's code, which loads the byte again for
    // the > '9' test, only from the index.
    for (i = 0; text[i]; ++i) {
        if ((unsigned char)text[i] < '0' || (unsigned char)text[i] > '9') {
            result = 0;
            break;
        }
    }
    return result;
}
