// The stage's files: reading and writing them whole records at a time, closing
// them, and report_stage_message.
//
// A contract that says a function reports a message, which ends the run, means
// that the message's class is fatal or internal and the function doesn't
// return. The message goes through report_stage_message, which closes the
// stage's files, or in the SUA, OFA and literal writers through
// report_compiler_message, which deletes the temporary files.
#ifndef SHCGEN_IO_H
#define SHCGEN_IO_H

#include "shcgen_state.h"

// The last close's result. -1 keeps a message from closing the files again.
extern int g_close_status;
// The greatest severity report_stage_message has reported, which shcgen_main
// exits by.
extern int g_message_severity;

// Close each stage file still open, and clear its handle. g_close_status takes
// the last result: stock_fclose's whole for SUA and SUD, and its low byte,
// sign-extended, for the other files. A failed close reports
// SHCGEN_MSG_CLOSE_FAILED, which ends the run with that handle still set.
void SHC_CDECL close_stage_files(void);

// Read size bytes from in into buf. A failed read reports
// SHCGEN_MSG_READ_FAILED. A short one, a clean end of the file included,
// reports SHCGEN_MSG_SHORT_RECORD. Either ends the run.
void SHC_CDECL read_bytes_or_fail(void *buf, unsigned int size,
                                  shcgen_file *in);

// Read the size bytes that start a record from in into buf, the two-byte
// symbol number of a SYM or INT record. Return size, or 0 at a clean end of
// the file. A failed read reports SHCGEN_MSG_READ_FAILED and a partial one
// SHCGEN_MSG_SHORT_RECORD, and either ends the run.
short SHC_CDECL read_count_or_fail(void *buf, unsigned int size,
                                   shcgen_file *in);

// Write size bytes of buf to out. A failed write reports
// SHCGEN_MSG_WRITE_FAILED, which ends the run.
void SHC_CDECL write_bytes_or_fail(const void *buf,
                                   unsigned int size,
                                   shcgen_file *out);

// Return the number of bytes in name before its NUL. asa_writer.c has it, for
// the names it writes.
int SHC_CDECL string_length(const char *name);

// Report message msgno, with text, through report_message_by_code. The message
// names line linno of the first source file tagged filno, or
// g_request->src_file if no file is. listno goes unused. A message from
// SHCGEN_FIRST_FATAL_MESSAGE up closes the stage files, unless a close has
// failed, and exits, with SHCGEN_EXIT_FATAL below SHCGEN_FIRST_INTERNAL_MESSAGE
// and with SHCGEN_EXIT_INTERNAL from it. Any other raises g_message_severity to
// at least its class's severity: 3 for an error, 2 for a warning and 1 for
// information. The temporary files stay.
void SHC_CDECL report_stage_message(int msgno, short filno,
                                    unsigned short linno, short listno,
                                    char *text);

// Report message msgno, which takes no text, at the source position that ILB
// gave last.
#define SHCGEN_REPORT_HERE(msgno)                                              \
    report_stage_message(msgno, g_msg_filn, (unsigned int)g_msg_line,          \
                         g_msg_listno, 0)

#endif // SHCGEN_IO_H
