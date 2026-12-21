// dump_type, which prints a node's type for the tree dump.
#include "shcmdl/trace.h"
#include "shcmdl_driver.h"

void SHC_CDECL dump_type(int type_arg)
{
    char buf[20];
    char *s;
    unsigned char type;

    printf(" type[");
    type = (unsigned char)type_arg;
    if ((type & TY_CONST) != 0) {
        strcpy(buf, "const ");
    } else {
        strcpy(buf, "");
    }
    if ((type & TY_VOLATILE) != 0) {
        strcat(buf, "volatile ");
    } else {
        strcat(buf, "");
    }
    if ((type & TY_KIND_MASK) == TY_INTEGER) {
        switch (type & TY_SIZE_MASK) {
        case TY_CHAR:
            s = "char";
            break;
        case TY_SHORT:
            s = "short";
            break;
        case TY_INT:
            s = "int";
            break;
        case TY_LONG:
            s = "long";
            break;
        default:
            printf("[%02x]", (unsigned int)type);
            s = "";
            break;
        }
    } else if ((type & TY_KIND_MASK) == TY_FLOATING) {
        switch (type & TY_SIZE_MASK) {
        case TY_SIZE_FLOAT:
            s = "float";
            break;
        case TY_SIZE_DOUBLE:
            s = "double";
            break;
        case TY_SIZE_LDOUBLE:
            s = TRACE_LONG_DOUBLE;
            break;
        default:
            printf("[%02x]", (unsigned int)type);
            s = "";
            break;
        }
    } else if ((type & TY_FUNCTION) == TY_FUNCTION) {
        s = "func";
    } else if ((type & TY_KIND_MASK) == TY_POINTER) {
        s = "pointer";
    } else if ((type & TY_KIND_MASK) == TY_STRUCT) {
        s = "struct";
    } else if ((type & TY_KIND_MASK) == TY_ARRAY) {
        s = "array";
    } else if ((type & TY_SIZE_MASK) == (TY_VOID & TY_SIZE_MASK)) {
        s = "void";
    } else {
        printf("[%02x]", (unsigned int)type);
        s = "";
    }
    if ((type & TY_UNSIGNED) != 0) {
        printf("unsigned ");
    }
    strcat(buf, s);
    printf("%s]", buf);
}
