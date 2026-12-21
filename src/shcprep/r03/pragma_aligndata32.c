// #pragma aligndata32, which R01 adds: the parser of its list and the
// writer of its token record.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_memory.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#define NAME_WRITER emit_pragma_aligndata32_list
#define NAME_KIND SHCPREP_PRAGMA_REC_ALIGNDATA32
#include "../output/pragma_name_writer.inc"

#define ALIGNMENT_PARSER parse_pragma_aligndata32_list
#define ALIGNMENT_WRITER emit_pragma_aligndata32_list
#define ALIGNMENT_LIST g_pragma_aligndata32_list
#include "../directive/pragma_alignment.inc"
