// The queue between the passes (pass/queue.c, pass/packets.c). The first
// pass leaves each statement to the second as packets: an instruction's
// records, a directive's operands, a literal pool, and the line to list.
// The queue is in memory, in the pool.
#ifndef ASMSH_PASS_H
#define ASMSH_PASS_H

#include "asmsh_types.h"

// A packet's tag. The second pass acts on the tags that 0x10 divides, and
// each of those reads the packets that follow it: an instruction's
// records, a value's terms, a line's marks, a pool's literals. An
// OPERAND_BLOCK record's data shares its tag with a branch's term.
#define TAG_OPERANDS 0x10
#define TAG_OPERAND 0x11
#define TAG_OPERAND_SIZE 0x12
#define TAG_OPERAND_TERM 0x13
#define TAG_BRANCH_TERM 0x14
#define TAG_OPERAND_BLOCK 0x14
#define TAG_DIRECTIVE 0x20
#define TAG_VALUE 0x22
#define TAG_VALUE_TERM 0x23
#define TAG_FLOAT 0x24
#define TAG_STRING 0x25
#define TAG_VALUE_END 0x2f
#define TAG_LISTING 0x30
#define TAG_MARKS 0x40
#define TAG_POOL 0x50
#define TAG_LITERAL 0x51
#define TAG_LITERAL_TERM 0x52
#define TAG_LITERAL_LINES 0x53
#define TAG_POOL_PADDING 0x54
#define TAG_DSP 0x60
#define TAG_DSP_VALUE 0x62
#define TAG_DSP_TERM 0x63
#define TAG_DSP_END 0x6f
#define TAG_REPEAT 0x70

// A packet: its tag, the length of its data, and the data. g_packet is
// where a packet is built and read. PACKET is its first byte, which a
// packet's data is built and loaded from, over the tag and the length.
#define PACKET_BYTES 255
typedef struct asmsh_packet {
    unsigned char tag, length, data[PACKET_BYTES];
} asmsh_packet;
extern asmsh_packet g_packet;
#define PACKET ((unsigned char *)&g_packet)

// The tag, where R26's originals compare it in memory with each of two
// bounds. VC4.0 at /O2 loads a plain one into AL once, for both.
#if SHC_VC4
#define PACKET_TAG (*(volatile char *)&g_packet.tag)
#else
#define PACKET_TAG ((char)g_packet.tag)
#endif

// A term in a packet: its VALUE_ flags, its ATOM_ kind, which is 0 for an
// operator, its mode and its value.
typedef struct asmsh_term_record {
    unsigned char flags, kind, mode;
    asmsh_value value;
} asmsh_term_record;
ASMSH_RECORD_SIZE(asmsh_term_record, 12);
extern asmsh_term_record g_term_record;

// The packets' queue, and the queue as the stream it once was: a queue is
// opened in place of a temporary file, and its address stands for the
// FILE. g_line_stream is the line queue's.
extern asmsh_record_queue g_packet_queue;
extern FILE *g_packet_stream, *g_line_stream;

// PASS_ENDED once .END has been reached, in either pass. PASS_INPUT_ENDED
// once the inputs have run out and the reader has supplied the .END.
#define PASS_ENDED 1
#define PASS_INPUT_ENDED 0x80
extern unsigned char g_pass_flags;

// Open queue: rewind it for a mode that starts with 'r' or 'R', and empty
// it for any other. Return queue as a FILE, never NULL. The nodes of a
// queue emptied stay in the pool.
FILE *SHC_CDECL open_record_queue(asmsh_record_queue *queue,
                                  const char *mode);

// Append the size bytes at src to queue as one record, and return size, or
// 0 if the pool is full. A queue that was read part way loses the records
// after the one read last.
short SHC_CDECL queue_record(const unsigned char *src, int size,
                             asmsh_record_queue *queue);

// Copy the next size bytes of queue's current record to dst, and return
// size, or 0 if there is no current record. Nothing checks that the record
// holds them.
short SHC_CDECL read_record_bytes(unsigned char *dst, int size,
                                  asmsh_record_queue *queue);

// Move to queue's next record and copy its first size bytes to dst.
// Return size, or 0 at the queue's end, with nothing changed.
short SHC_CDECL next_record(unsigned char *dst, int size,
                            asmsh_record_queue *queue);

// Open the packets' queue if it isn't open, and make it g_packet_stream:
// for writing in the first pass, after naming it if it has no name, and for
// reading in the second.
void SHC_CDECL ensure_packet_queue(void);

// Queue a packet of tag with the size bytes at data, PACKET_BYTES at most.
// The queue must be open already, as ensure_packet_queue leaves it: a
// packet written before is lost when the queue opens. A full pool reports
// ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL write_packet(int tag, const void *data,
                            int size);

// Read the next packet's tag and length into g_packet, and its data into
// data. A packet with another tag than tag reports
// ASMSH_MEMORY_OVERFLOW_902. At the queue's end g_packet keeps the tag and
// the length it held. If that tag is tag, as many bytes are copied from
// past the end of the last record.
void SHC_CDECL read_packet(int tag, void *data);

// Open the packets' queue if it isn't open, read the next packet's tag and
// length into g_packet, and return the tag of a packet the second pass acts
// on. Any other tag reports ASMSH_MEMORY_OVERFLOW_902. At the queue's end
// the originals take the tag that g_packet still holds, which a loader may
// have overwritten with data. The native build returns -1 there.
int SHC_CDECL next_packet_tag(void);

// Load the data of the packet whose tag next_packet_tag returned into
// g_packet, over the tag and the length. The three do the same, for a
// TAG_DIRECTIVE, a TAG_DSP and a TAG_REPEAT.
void SHC_CDECL load_directive_packet(void);
void SHC_CDECL load_dsp_packet(void);
void SHC_CDECL load_repeat_packet(void);

// Open the packets' queue if it isn't open, and queue the first size bytes
// of g_packet as the data of a packet of tag. g_packet keeps them. A full
// pool reports ASMSH_MEMORY_OVERFLOW_902. The two do the same: the
// directives call queue_packet, and the DSP statements queue_dsp_packet.
void SHC_CDECL queue_packet(int tag, int size);
void SHC_CDECL queue_dsp_packet(int tag, int size);

#endif // ASMSH_PASS_H
