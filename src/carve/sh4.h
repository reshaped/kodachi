// SuperH control flow, PC-relative loads and SHCASM switch dispatch.
#ifndef KODACHI_SH4_H
#define KODACHI_SH4_H

#include "carve.h"

// Every form from COND_SLOT onward executes the following instruction.
enum flow { NEXT, COND, COND_SLOT, BRA, BSR, JMP, JSR, BRAF, BSRF, RETURN };

static inline bool delayed(enum flow flow)
{
    return flow >= COND_SLOT;
}

static inline bool falls_through(enum flow flow)
{
    return flow != BRA && flow != JMP && flow != BRAF && flow != RETURN;
}

static inline bool literal(uint16_t op)
{
    return op >> 12 == 9 || op >> 12 == 13;
}

static inline bool mova(uint16_t op)
{
    return op >> 8 == 0xc7;
}

static inline int signed_byte(unsigned value)
{
    return (int)((value & 255) ^ 128) - 128;
}

// MOV.W uses PC + 4. MOV.L and MOVA round the address down to a longword.
// Round before subtracting the base, which can be two bytes off alignment.
static inline uint32_t pool(const struct image *im, uint32_t pc)
{
    unsigned op = half(im, pc);
    if (op >> 12 == 9) {
        return pc + 4 + 2 * (op & 255);
    }
    return ((im->base + pc + 4) & ~3U) + 4 * (op & 255) - im->base;
}

// All direct branches count halfwords from PC + 4, even without a slot.
static inline uint32_t branch(uint32_t pc, uint16_t op)
{
    int disp =
        op >> 12 == 8 ? signed_byte(op) : (int)((op & 4095) ^ 2048) - 2048;
    return pc + 4 + 2 * disp;
}

// Classify branches and returns. Every other encoding yields NEXT.
enum flow flow_of(uint16_t op);
// Screen for plausible SH-4 or SH-2 encodings without tracking the mode.
bool valid(uint16_t op, bool sh2);
// Check the word at byte offset pc and any required delay slot.
bool instruction(const struct image *im, uint32_t pc);
// Check the instruction and slot against data already in the map.
bool available(const struct image *im, uint32_t pc);
// Resolve a PC-relative load or MOVA in an SH-2 delay slot at pc + 2
// using each architectural PC of the transfer. Write up to two distinct
// RAM addresses and return their count, or zero when unknown.
unsigned slot_pools(const struct image *im, uint32_t pc, uint32_t addresses[2]);
// True for a stack save of PR, MACH, MACL or a callee-saved register.
bool push(uint16_t op, bool sh2);
// True for the matching restore from @R15+.
bool pop(uint16_t op, bool sh2);

// Bytes read through R0 after MOVA. Without a known FPSCR.SZ, each
// transfer proves four bytes and may read eight. Both bounds include
// successive loads through @R0+ and are zero if no load was found.
struct float_load {
    unsigned size;
    unsigned possible;
};

struct float_load float_load(const struct image *im, uint32_t pc);

// Trace the target register backward from a complete JMP, JSR, BRAF or
// BSRF at pc through loads, moves and immediate adds. Stop at entries
// and branch targets. On success, *destination holds the inferred RAM
// address, which can lie outside the image.
bool indirect(const struct image *im, uint32_t pc, uint32_t *destination);

// The table offset and entry width are in bytes. Duplicate targets
// each count as one entry.
struct dispatch {
    uint32_t table;
    unsigned width;
    unsigned count;
};

// Recognize SHCASM's checked switch at BRAF; pc must name a complete
// instruction word in the image. Every case must land on an instruction
// in the image, outside the table.
bool dispatch(const struct image *im, uint32_t pc, struct dispatch *out);
// Each signed table entry counts bytes from pc + 4, just past BRAF's slot.
uint32_t case_target(const struct image *im, uint32_t pc, uint32_t pos,
                     unsigned width);

#endif
