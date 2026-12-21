// Diagnostics: the message codes, the reports that every part of the
// assembler makes (driver/report.c, driver/reports.c), and the log file
// (driver/log.c). An error or a warning is recorded as a mark of its
// statement, which the listing prints. A fatal error prints at once and
// ends the run with FATAL_STATUS.
#ifndef ASMSH_DIAGNOSTIC_H
#define ASMSH_DIAGNOSTIC_H

#include "asmsh_types.h"

// A message code is the number its message prints with. A name is the
// message's text, with the code after it where another message has the
// same text. The errors, which count in g_error_count:
#define ASMSH_OPERATION_TOO_COMPLEX 100
#define ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101 101
#define ASMSH_SYNTAX_ERROR_IN_DIRECTIVE 102
#define ASMSH_LOCATION_COUNTER_OVERFLOW 104
#define ASMSH_ILLEGAL_INSTRUCTION_IN_STACK_SECTION 105
#define ASMSH_TOO_MANY_ERRORS 106
#define ASMSH_ILLEGAL_CONTINUATION_LINE 108
#define ASMSH_LINE_NUMBER_OVERFLOW 109
#define ASMSH_INVALID_DELAY_SLOT_INSTRUCTION 150
#define ASMSH_ILLEGAL_EXTENDED_INSTRUCTION_POSITION 151
#define ASMSH_ILLEGAL_BOUNDARY_ALIGNMENT_VALUE 152
#define ASMSH_ILLEGAL_ADDRESS 153
#define ASMSH_REPEAT_LOOP_NESTING 160
#define ASMSH_ILLEGAL_START_ADDRESS_FOR_REPEAT_LOOP 161
#define ASMSH_ILLEGAL_DATA_BEFORE_REPEAT_LOOP 162
#define ASMSH_UNDEFINED_SYMBOL_REFERENCE 200
#define ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201 201
#define ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202 202
#define ASMSH_ILLEGAL_LOCAL_LABEL 203
#define ASMSH_ILLEGAL_MNEMONIC 300
#define ASMSH_TOO_MANY_OPERANDS_OR_ILLEGAL_COMMENT 301
#define ASMSH_LACKING_OPERANDS 304
#define ASMSH_ILLEGAL_ADDRESSING_MODE_307 307
#define ASMSH_SYNTAX_ERROR_IN_OPERAND_308 308
#define ASMSH_FLOATING_POINT_REGISTER_MISMATCH 309
#define ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_350 350
#define ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_351 351
#define ASMSH_ILLEGAL_CONDITION 352
#define ASMSH_ILLEGAL_POSITION_OF_INSTRUCTION 353
#define ASMSH_ILLEGAL_ADDRESSING_MODE_354 354
#define ASMSH_ILLEGAL_REGISTER_NAME_355 355
#define ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_356 356
#define ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_357 357
#define ASMSH_ILLEGAL_COMBINATION_OF_MNEMONICS_371 371
#define ASMSH_ILLEGAL_ADDRESSING_MODE_372 372
#define ASMSH_ILLEGAL_REGISTER_NAME_373 373
#define ASMSH_CHARACTER_CONSTANT_TOO_LONG 400
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_402 402
#define ASMSH_ILLEGAL_OPERATION_FOR_RELATIVE_VALUE 403
#define ASMSH_ILLEGAL_OPERAND_406 406
#define ASMSH_MEMORY_OVERFLOW_407 407
#define ASMSH_DIVISION_BY_ZERO 408
#define ASMSH_REGISTER_IN_EXPRESSION 409
#define ASMSH_INVALID_STARTOF_SIZEOF_OPERAND 411
#define ASMSH_ILLEGAL_SYMBOL_IN_EXPRESSION 412
#define ASMSH_ILLEGAL_DISPLACEMENT_VALUE_450 450
#define ASMSH_ILLEGAL_DATA_AREA_ADDRESS_452 452
#define ASMSH_LITERAL_POOL_OVERFLOW_453 453
#define ASMSH_ILLEGAL_SYMBOL 460
#define ASMSH_SYNTAX_ERROR_IN_OPERAND_461 461
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_462 462
#define ASMSH_NO_INSTRUCTION_IN_REPEAT_LOOP 463
#define ASMSH_SYMBOL_NOT_FOUND 500
#define ASMSH_ILLEGAL_ADDRESS_VALUE_IN_OPERAND 501
#define ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_502 502
#define ASMSH_UNDEFINED_EXPORT_SYMBOL 503
#define ASMSH_INVALID_RELATIVE_SYMBOL_IN_OPERAND 504
#define ASMSH_ILLEGAL_OPERAND_505 505
#define ASMSH_ILLEGAL_OPERAND_506 506
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_508 508
#define ASMSH_ILLEGAL_BOUNDARY_VALUE_510 510
#define ASMSH_ILLEGAL_EXECUTION_START_ADDRESS 512
#define ASMSH_ILLEGAL_REGISTER_NAME_513 513
#define ASMSH_INVALID_EXPORT_SYMBOL 514
#define ASMSH_EXCLUSIVE_DIRECTIVES 516
#define ASMSH_INVALID_VALUE_IN_OPERAND 517
#define ASMSH_INVALID_IMPORT_SYMBOL 518
#define ASMSH_ILLEGAL_CPU_POSITION 520
#define ASMSH_ILLEGAL_NOPOOL_POSITION 521
#define ASMSH_ILLEGAL_POOL_POSITION 522
#define ASMSH_ILLEGAL_OPERAND_523 523
#define ASMSH_ILLEGAL_LINE_POSITION 525
#define ASMSH_INVALID_CHARACTER 600
#define ASMSH_INVALID_DELIMITER 601
#define ASMSH_INVALID_CHARACTER_STRING_FORMAT 602
#define ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603 603
#define ASMSH_ILLEGAL_SYMBOL_IN_OPERAND_604 604
#define ASMSH_MULTIPLE_MACRO_NAMES 610
#define ASMSH_MACRO_NAME_NOT_FOUND 611
#define ASMSH_ILLEGAL_MACRO_NAME 612
#define ASMSH_ILLEGAL_MACRO_POSITION 613
#define ASMSH_MULTIPLE_MACRO_PARAMETERS 614
#define ASMSH_ILLEGAL_END_POSITION_615 615
#define ASMSH_MACRO_DIRECTIVES_MISMATCH 616
#define ASMSH_MACRO_EXPANSION_TOO_LONG 618
#define ASMSH_ILLEGAL_MACRO_PARAMETER 619
#define ASMSH_UNDEFINED_PREPROCESSOR_VARIABLE 620
#define ASMSH_ILLEGAL_END_POSITION_621 621
#define ASMSH_PAREN_NOT_FOUND 622
#define ASMSH_SYNTAX_ERROR_IN_STRING_FUNCTION 623
#define ASMSH_MACRO_PARAMETERS_MISMATCH 624
#define ASMSH_END_DIRECTIVE_MISMATCH 631
#define ASMSH_SYNTAX_ERROR_IN_OPERAND_640 640
#define ASMSH_INVALID_RELATIONAL_OPERATOR 641
#define ASMSH_ILLEGAL_END_POSITION_642 642
#define ASMSH_DIRECTIVE_MISMATCH 643
#define ASMSH_ILLEGAL_AENDW_OR_AENDR_POSITION 644
#define ASMSH_EXPANSION_TOO_LONG_645 645
#define ASMSH_INVALID_INCLUDE_FILE 650
#define ASMSH_CANNOT_OPEN_INCLUDE_FILE 651
#define ASMSH_INCLUDE_NEST_TOO_DEEP 652
#define ASMSH_SYNTAX_ERROR_IN_OPERAND_653 653
#define ASMSH_ENDM_NOT_FOUND 660
#define ASMSH_ILLEGAL_END_POSITION_662 662
#define ASMSH_ILLEGAL_END_POSITION_663 663
#define ASMSH_ILLEGAL_END_POSITION_664 664
#define ASMSH_EXPANSION_TOO_LONG_665 665
#define ASMSH_SUCCESSFUL_AERROR 667
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_668 668

// The warnings, which count in g_warning_count:
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_700 700
#define ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_701 701
#define ASMSH_ILLEGAL_OPERATION_SIZE_702 702
#define ASMSH_MULTIPLE_REGISTER_IN_DESTINATION_703 703
#define ASMSH_SYMBOL_NAME_TOO_LONG 800
#define ASMSH_MULTIPLE_SYMBOLS 801
#define ASMSH_ILLEGAL_OPERATION_SIZE_807 807
#define ASMSH_ILLEGAL_CONSTANT_SIZE_808 808
#define ASMSH_TOO_MANY_OPERANDS 810
#define ASMSH_ILLEGAL_SYMBOL_DEFINITION_811 811
#define ASMSH_SECTION_ATTRIBUTE_MISMATCH 813
#define ASMSH_MULTIPLE_MODULE_NAMES 815
#define ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816 816
#define ASMSH_ILLEGAL_BOUNDARY_VALUE_817 817
#define ASMSH_OPTION_MISMATCH_FOR_FLOATING_DIRECTIVE 818
#define ASMSH_ILLEGAL_INSTRUCTION_IN_DUMMY_SECTION 825
#define ASMSH_ILLEGAL_PRECISION 826
#define ASMSH_MULTIPLE_P_DEFINITIONS 832
#define ASMSH_ILLEGAL_VALUE_IN_OPERAND_835 835
#define ASMSH_ILLEGAL_CONSTANT_SIZE_836 836
#define ASMSH_SOURCE_STATEMENT_TOO_LONG 837
#define ASMSH_ILLEGAL_CHARACTER_CODE 838
#define ASMSH_ILLEGAL_FIGURE_IN_OPERAND 839
#define ASMSH_OPERAND_OVERFLOW 840
#define ASMSH_OPERAND_UNDERFLOW 841
#define ASMSH_OPERAND_DENORMALIZED 842
#define ASMSH_ILLEGAL_SYMBOL_DEFINITION_850 850
#define ASMSH_MACRO_SERIAL_NUMBER_OVERFLOW 851
#define ASMSH_UNNECESSARY_CHARACTER 852
#define ASMSH_AWHILE_ABORTED_BY_ALIMIT 854
#define ASMSH_ILLEGAL_DISPLACEMENT_VALUE_870 870
#define ASMSH_PC_RELATIVE_IN_DELAY_SLOT 871
#define ASMSH_CANNOT_CHECK_DATA_AREA_BOUNDARY 874
#define ASMSH_CANNOT_CHECK_DISPLACEMENT_SIZE 875
#define ASMSH_ASSEMBLER_OUTPUTS_BRA_INSTRUCTION 876
#define ASMSH_END_NOT_FOUND 880
#define ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP 881

// The fatal errors, from ASMSH_FIRST_FATAL on, each of which ends the
// run:
#define ASMSH_FIRST_FATAL 900
#define ASMSH_SOURCE_FILE_INPUT_ERROR 901
#define ASMSH_MEMORY_OVERFLOW_902 902
#define ASMSH_LISTING_FILE_OUTPUT_ERROR 903
#define ASMSH_OBJECT_FILE_OUTPUT_ERROR 904
#define ASMSH_MEMORY_OVERFLOW_905 905
#define ASMSH_MEMORY_OVERFLOW_906 906
#define ASMSH_MEMORY_OVERFLOW_907 907
#define ASMSH_SECTION_OVERFLOW 908
#define ASMSH_SYMBOL_OVERFLOW 909
#define ASMSH_SOURCE_LINE_NUMBER_OVERFLOW 910
#define ASMSH_IMPORT_SYMBOL_OVERFLOW 911
#define ASMSH_EXPORT_SYMBOL_OVERFLOW 912
#define ASMSH_INTERNAL_ERROR_913 913
#define ASMSH_INTERNAL_ERROR_914 914
#define ASMSH_INTERNAL_ERROR_915 915
#define ASMSH_INTERNAL_ERROR_916 916
#define ASMSH_INTERNAL_ERROR_917 917
#define ASMSH_INTERNAL_ERROR_918 918
#define ASMSH_INTERNAL_ERROR_920 920
#define ASMSH_INTERNAL_ERROR_921 921
#define ASMSH_INTERNAL_ERROR_922 922
#define ASMSH_INTERNAL_ERROR_923 923
#define ASMSH_INTERNAL_ERROR_925 925
#define ASMSH_INTERNAL_ERROR_926 926
#define ASMSH_INTERNAL_ERROR_928 928
#define ASMSH_INTERNAL_ERROR_930 930
#define ASMSH_INTERNAL_ERROR_932 932
#define ASMSH_ILLEGAL_ENVIRONMENT_VARIABLE 933
#define ASMSH_LOG_FILE_OUTPUT_ERROR 934
#define ASMSH_SUBCOMMAND_FILE_INPUT_ERROR 935
#define ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR 936
#define ASMSH_INTERNAL_ERROR_940 940
#define ASMSH_INTERNAL_ERROR_949 949
#define ASMSH_MEMORY_OVERFLOW_950 950
#define ASMSH_LITERAL_POOL_OVERFLOW_951 951
#define ASMSH_LITERAL_POOL_OVERFLOW_952 952
#define ASMSH_MEMORY_OVERFLOW_953 953
#define ASMSH_LOCAL_BLOCK_NUMBER_OVERFLOW 954
#define ASMSH_INTERNAL_ERROR_955 955
#define ASMSH_EXPAND_FILE_IO_ERROR 956
#define ASMSH_MEMORY_OVERFLOW_957 957
#define ASMSH_MEMORY_OVERFLOW_958 958
#define ASMSH_FILE_INPUT_ERROR 959
#define ASMSH_INTERNAL_ERROR_960 960
#define ASMSH_INTERNAL_ERROR_980 980
#define ASMSH_INTERNAL_ERROR_990 990

// The codes that are reported and have no row in g_messages. Each prints
// the text of the last row that message_text searches, INTERNAL ERROR.
// Only ASMSH_INTERNAL_ERROR_961 is fatal.
#define ASMSH_INTERNAL_ERROR_451 451
#define ASMSH_INTERNAL_ERROR_605 605
#define ASMSH_INTERNAL_ERROR_661 661
#define ASMSH_INTERNAL_ERROR_812 812
#define ASMSH_INTERNAL_ERROR_961 961

// The numbers the macro processor, the conditionals and .INCLUDE report
// through report_preprocessor_error, each named after the message it
// prints. These are not message codes: PP_ILLEGAL_MACRO_POSITION is 807,
// and so is ASMSH_ILLEGAL_OPERATION_SIZE_807.
#define PP_MULTIPLE_MACRO_PARAMETERS 800
#define PP_ENDM_NOT_FOUND 801
#define PP_MULTIPLE_MACRO_NAMES 805
#define PP_MACRO_NAME_NOT_FOUND 806
#define PP_ILLEGAL_MACRO_POSITION 807
#define PP_INVALID_CHARACTER 808
#define PP_INVALID_DELIMITER 809
#define PP_INVALID_CHARACTER_STRING_FORMAT 810
#define PP_MACRO_EXPANSION_TOO_LONG 811
#define PP_ILLEGAL_MACRO_PARAMETER 813
#define PP_UNDEFINED_PREPROCESSOR_VARIABLE 814
#define PP_SYNTAX_ERROR_IN_OPERAND_640 816
#define PP_INVALID_RELATIONAL_OPERATOR 819
#define PP_END_DIRECTIVE_MISMATCH 821
#define PP_UNNECESSARY_CHARACTER 822
#define PP_MACRO_SERIAL_NUMBER_OVERFLOW 833
#define PP_ILLEGAL_SYMBOL_DEFINITION_850 834
#define PP_INTERNAL_ERROR_605 835
#define PP_ILLEGAL_END_POSITION_615 836
#define PP_ILLEGAL_MACRO_NAME 837
#define PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603 838
#define PP_INVALID_INCLUDE_FILE 850
#define PP_CANNOT_OPEN_INCLUDE_FILE 851
#define PP_ILLEGAL_SYMBOL_IN_OPERAND_604 860
#define PP_ILLEGAL_END_POSITION_621 870
#define PP_INTERNAL_ERROR_661 871
#define PP_ILLEGAL_END_POSITION_663 872
#define PP_ILLEGAL_END_POSITION_662 873
#define PP_INCLUDE_NEST_TOO_DEEP 874
#define PP_ILLEGAL_END_POSITION_664 875
#define PP_SYNTAX_ERROR_IN_OPERAND_653 876
#define PP_PAREN_NOT_FOUND 877
#define PP_SYNTAX_ERROR_IN_STRING_FUNCTION 878
#define PP_ILLEGAL_END_POSITION_642 890
#define PP_DIRECTIVE_MISMATCH 891
#define PP_ILLEGAL_AENDW_OR_AENDR_POSITION 892
#define PP_MACRO_DIRECTIVES_MISMATCH 893
#define PP_EXPANSION_TOO_LONG_645 894
#define PP_MACRO_PARAMETERS_MISMATCH 896

// A message: its code, which is printed in CODE_DIGITS digits, and its text,
// which starts with its class, (E), (W) or (F).
#define MESSAGE_TEXT_BYTES 60
#define CODE_DIGITS 3
typedef struct asmsh_message {
    short code;
    char text[MESSAGE_TEXT_BYTES];
} asmsh_message;

// The messages in code order, and how many message_text searches. The
// count stops one row short of the table's last, whose code is 9999.
extern const asmsh_message g_messages[];
extern short g_message_count;

// What precedes a fatal message's code: "(0) : ".
extern const char g_fatal_prefix[];

// "%s\n", the format of a line of text. R26 holds it once. R10 holds a
// copy for each of the writers that print with it, which the header of
// each declares.
extern const char g_line_format[];
#if SHC_RELEASE == 5010
extern const char g_diagnostic_format[];
#else
#define g_diagnostic_format g_line_format
#endif

// A mark: a message recorded for the statement being read. first and last
// are the two DSP mnemonics a DSP message names, or 0. Nothing reads line
// and column, or writes field_02 and field_0e.
typedef struct asmsh_line_mark {
    short code, field_02;
    int line;
    short column, first, last, field_0e;
} asmsh_line_mark;
ASMSH_RECORD_SIZE(asmsh_line_mark, 16);

// The statement's marks, MARK_LIMIT at most, and whether it has any.
extern asmsh_line_mark g_line_marks[MARK_LIMIT];
extern char g_line_mark_count;
extern unsigned char g_has_marks;

// The errors and the warnings the listing has counted.
extern int g_error_count, g_warning_count;

// The pass under way, 1 or 2. Only the first pass's reports carry a line
// and a column.
extern unsigned char g_pass;

// Set after a line that held no statement, and after one that was read
// ahead and held back. A report then names the line before
// g_source_line.
extern unsigned char g_previous_line;

// The status that a fatal error ends the run with, and so does a failure of
// the command line.
#define FATAL_STATUS 4

// Record or print the message code. A code below ASMSH_FIRST_FATAL becomes
// a mark of the statement, with line, column and the two mnemonics. A
// 31st mark is dropped, and so is any mark of a statement in a branch that
// is skipped. Nothing is printed here.
//
// A fatal code prints "(0) : ", the code and the message's text on standard
// output and in the log, and ends the run with FATAL_STATUS. It first closes
// the expansion file. Unless the object is kept, it closes and removes the
// object file, and removes the .DWF file, which is still open. The object
// is kept under NOOBJECT and under SECRET_OPTION=OBJECT.
void SHC_CDECL emit_diagnostic(int code, int line, int column,
                               short first, short last);

// Copy the text of message code to text, which needs room for
// MESSAGE_TEXT_BYTES. A code that g_messages lacks gets the text of the
// last row searched, INTERNAL ERROR. Return the text's length plus 1.
int SHC_CDECL message_text(int code, char *text);

// Report message code for the line in g_source_text. detail points at the
// byte of that line to report, or is NULL for none. In the first pass the
// line is g_source_line, or the one before while g_previous_line is set,
// and the column detail's place in the line, from 1, or 0. In the second
// pass both are 0. A fatal code does not return.
void SHC_CDECL report_error(int code, const char *detail);

// Report message code at a line and column the caller gives.
void SHC_CDECL report_at(int code, int line, int column);

// Report ASMSH_MEMORY_OVERFLOW_906, which ends the run.
void SHC_CDECL report_memory_overflow(void);

// Report code, as ASMSH_LISTING_FILE_OUTPUT_ERROR when it is 142, without
// a place. Any further arguments are ignored. Its one caller passes
// ASMSH_INTERNAL_ERROR_940.
void SHC_CDECL report_code(int code, ...);

// Report the message that number, a PP_ number, stands for, without a
// place. A number it doesn't know reports
// ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603.
void SHC_CDECL report_preprocessor_error(int number);

// The -LOG file, open while g_file_flags holds FILE_LOG, and the format of
// its last line, "status=%d\n".
extern FILE *g_log_file;
extern const char g_status_format[];
#if SHC_RELEASE == 5010
extern const char g_log_line_format[];
#else
#define g_log_line_format g_line_format
#endif

// Write text and a newline to the log file, if it is open. A failed write
// closes the log to further lines and reports
// ASMSH_LOG_FILE_OUTPUT_ERROR.
void SHC_CDECL write_log_line(const char *text);

// End the log file, if it is open, with the exit status code, and close
// it. A failed write or close reports ASMSH_LOG_FILE_OUTPUT_ERROR.
void SHC_CDECL close_log(int code);

#endif // ASMSH_DIAGNOSTIC_H
