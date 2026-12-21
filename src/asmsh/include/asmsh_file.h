// The files: which are open (g_file_flags), their paths and streams, and
// the object file's buffered writer (file/paths.c, file/object.c).
#ifndef ASMSH_FILE_H
#define ASMSH_FILE_H

#include "asmsh_crt.h"

// What is open: the packets' queue, the listing, the object file, a
// primary input, the line queue, the -EXPAND file, the log and the .DWF
// file.
#define FILE_PACKETS 1
#define FILE_LISTING 2
#define FILE_OBJECT 4
#define FILE_PRIMARY 8
#define FILE_LINES 0x10
#define FILE_EXPAND 0x20
#define FILE_LOG 0x40
#define FILE_ELF 0x80
extern unsigned char g_file_flags;

// The first input's path, which the default names of the outputs start
// with: the path, the length of its part before the extension, by two
// names, and the length of its file name without the extension.
extern const unsigned char *g_output_stem;
extern short g_output_length;
extern short g_input_prefix_length, g_input_stem_length;

// The buffers of the listing's path, of an input's, and of the line queue's
// and the spills' temporary names. The scanner fills the first two from the
// command line, for which asmsh_abi.h's OPTION_ROOM makes room.
extern char g_listing_buffer[OPTION_ROOM(PATH_NAME_BYTES)];
extern char g_input_filename[OPTION_ROOM(PATH_NAME_BYTES)];
extern char g_line_temp_buffer[PATH_NAME_BYTES];
extern char g_elf_temp_buffer[PATH_NAME_BYTES];

// The temporary names select_output_path builds. g_line_temp_path names
// the line queue, and g_elf_temp_path the packets' queue or a spill of the
// .DWF writer. The queues are in memory and are opened by no name, but a
// spill is a file, which the writer opens by a copy of its name.
extern char *g_elf_temp_path;
extern const char *g_line_temp_path;

// The files select_output_path names: the object file and the listing by
// their default names, and the packets' queue, the line queue and the .DWF
// writer's four spills by temporary names.
#define PATH_OBJECT 1
#define PATH_LISTING 2
#define PATH_PACKETS 3
#define PATH_LINES 4
#define PATH_SPILLS 5

// Build the name of the file kind stands for, and point its path at it.
// PATH_OBJECT's is the output stem then ".OBJ", in g_object_name for
// g_object_path, and PATH_LISTING's the same with ".LIS", in
// g_listing_buffer for g_listing_path. A temporary name is a letter, the
// last five digits of the process ID, and ".TMP". Its letter is A for
// PATH_PACKETS, B for PATH_LINES, and C to F for the spills, PATH_SPILLS to
// PATH_SPILLS + 3. PATH_LINES's goes in g_line_temp_buffer for
// g_line_temp_path, and every other in g_elf_temp_buffer for
// g_elf_temp_path. Any other kind does nothing. Nothing checks that the
// stem fits its buffer with the extension.
void SHC_CDECL select_output_path(int kind);

// Open path in mode with g_binary_suffix, "b", added, and return fopen's
// result. mode holds 10 characters at most.
FILE *SHC_CDECL open_binary(const char *path, const char *mode);
extern const char g_binary_suffix[];

#if defined(_MSC_VER)
// The files' paths, flags and streams, their name buffers, and the .DWF
// and .DWI files' state, as the originals hold them in one block. The
// originals reach a member as the block's address plus its offset, through
// either g_file_state or g_dwi_state. Each member takes the name of the
// global it replaces. output_stem is also g_input_files, prefix_length
// g_output_length, and input_filename g_elf_temp_buffer. dwi_filename has
// DWI_PATH_BYTES, and dwi_directory the rest of the block.
typedef struct asmsh_file_state {
    const unsigned char *output_stem, *object_path;
    char *listing_path, *elf_temp_path;
    const char *line_temp_path;
    char *expand_path, *ws_path, *log_path;
    unsigned char flags;
    short prefix_length, stem_length;
    FILE *primary_stream, *object_file, *listing_stream, *packet_stream;
    FILE *line_stream, *expand_stream, *ws_stream, *log_file;
    const unsigned char *primary_input;
    char object_name[PATH_NAME_BYTES], listing_buffer[PATH_NAME_BYTES];
    char input_filename[PATH_NAME_BYTES], line_temp_buffer[PATH_NAME_BYTES];
    char expand_name[PATH_NAME_BYTES], ws_name[PATH_NAME_BYTES];
    char log_filename[PATH_NAME_BYTES];
    short elf_root_source;
    int primary_line;
    unsigned char include_pending;
    char *elf_filename;
    FILE *elf_file;
    char *dwi_path;
    FILE *dwi_file;
    char dwi_filename[150], dwi_directory[142];
} asmsh_file_state;
ASMSH_RECORD_SIZE(asmsh_file_state, 1304);
extern asmsh_file_state g_file_state, g_dwi_state;
#endif

// g_file_flags as most of the originals reach it: R26's load it again at each
// test and store it at each change, as VC4.0 at /O2 does only for a volatile
// object, and R10's read it as a signed byte.
#if SHC_VC4
#define FILE_FLAGS (*(volatile signed char *)&g_file_flags)
#else
#define FILE_FLAGS g_file_flags
#endif

// The object writer's state for each of the three streams it knows, at the
// stream's STREAM_ index: a buffer, the bytes it holds, and the stream's
// size, the bytes written less those read back. Bit 1 << index of dirty is
// set while the buffer holds bytes to flush. Only the object file is ever
// passed: the other two are the queues.
#define STREAM_PACKETS 0
#define STREAM_LINES 1
#define STREAM_OBJECT 2
#define STREAM_BUFFER_BYTES 512
typedef struct asmsh_stream_state {
    char dirty;
    int length[3], size[3];
    unsigned char buffer[3][STREAM_BUFFER_BYTES];
} asmsh_stream_state;
extern asmsh_stream_state g_stream_state;

// Write count bytes to file through its buffer, which goes out when it is
// full. Return count, or 0 for a stream it doesn't know or a short write.
// size is unused.
short SHC_CDECL object_write(const unsigned char *bytes, int size,
                             int count, FILE *file);

// Read count bytes from g_packet_stream or g_line_stream, through its
// buffer, and clear its bit of dirty. Return count, or -1 for another
// stream, a short fread or a read past the stream's size. size is unused.
// Nothing calls it. The packets and the lines are held in memory, and
// neither stream is one that fread could read.
short SHC_CDECL object_read(unsigned char *bytes, int size,
                            int count, FILE *file);

// Flush file's buffer and close it. Return fclose's result, or -1 for a
// stream it doesn't know or a short write, which leaves the file open.
short SHC_CDECL object_close(FILE *file);

// Remove the file at path, and return remove's result.
short SHC_CDECL remove_output_file(const char *path);

#if !defined(_MSC_VER)
// The originals have two names for the first input's path and for the
// length of its part before the extension: the path is also the primary
// inputs, g_input_files of asmsh_option.h, and the length is
// g_input_prefix_length. The native build has the one object for each.
extern char *g_input_files;
#define g_output_stem ((const unsigned char *)g_input_files)
#define g_output_length g_input_prefix_length
#endif

#endif // ASMSH_FILE_H
