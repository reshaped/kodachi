// The walk indexes the image by byte offset. Each pair of bytes shares
// one word of state. An odd final byte gets a word of its own.
#ifndef KODACHI_CARVE_H
#define KODACHI_CARVE_H

#include <stdbool.h>
#include <stdint.h>

// Table entries take precedence over plain loads, and long loads over
// word loads. CODE and UNKNOWN are the only kinds a walk may enter.
enum kind { UNKNOWN, CODE, WORD, LONG, CASE_W, CASE_L, FILL };

// Later reasons in this list take precedence over earlier ones.
enum reason { NONE, AFTER, SAVE, POINTER, JUMP, CALL, ENTRY };

// A delay slot also has REACHED if a second path enters it directly.
// TARGET records an incoming branch. MULTIPLE_BRANCHES means at least two.
// SPAN keeps unknown bytes inside a unit when a local reference crosses
// them. REFERENCED and ODD_REFERENCE name the first and second byte.
enum marks {
    REFERENCED = 1,
    REACHED = 2,
    SWITCH = 4,
    SLOT = 8,
    SPLIT = 16,
    SPAN = 32,
    DENSE = 64,
    ODD_REFERENCE = 128,
    POSSIBLE_TAIL = 256,
    TARGET = 512,
    RESOLVED = 1024,
    POSSIBLE_DATA = 2048,
    MULTIPLE_BRANCHES = 4096
};

// Only an entry has a reason. The owner is the entry's byte offset.
struct word {
    uint32_t owner;
    uint8_t kind;
    uint8_t reason;
    uint16_t marks;
};

enum { MAX_IMAGE = 32U * 1024 * 1024 };

// The caller owns both arrays. Supply 1 to MAX_IMAGE bytes and
// (size + 1) / 2 zeroed words. The base must be even and base + size
// must fit in 32 bits.
struct image {
    const uint8_t *bytes;
    uint32_t base;
    uint32_t size;
    struct word *words;
    bool sh2;
};

static inline struct word *at(const struct image *im, uint32_t pos)
{
    return &im->words[pos / 2];
}

// The caller checks that all bytes of a load are present.
static inline uint16_t half(const struct image *im, uint32_t pos)
{
    return im->sh2 ? (uint16_t)(im->bytes[pos] << 8 | im->bytes[pos + 1])
                   : (uint16_t)(im->bytes[pos] | im->bytes[pos + 1] << 8);
}

static inline uint32_t full(const struct image *im, uint32_t pos)
{
    return im->sh2 ? (uint32_t)half(im, pos) << 16 | half(im, pos + 2)
                   : half(im, pos) | (uint32_t)half(im, pos + 2) << 16;
}

static inline bool in_image(const struct image *im, uint32_t pos)
{
    return !(pos & 1) && pos < (im->size & ~1U);
}

// Dreamcast main RAM aliases across P0, P1 and P2; SH-2 aliases cached
// 0x00000000..0x1fffffff with cache-through 0x20000000..0x3fffffff.
// Return an image offset or UINT32_MAX.
uint32_t offset(const struct image *im, uint32_t address);

// Read a pointer at a four-byte boundary. Both words must be LONG or both
// UNKNOWN. Return the in-image RAM address, which may be odd, or zero.
uint32_t data_pointer(const struct image *im, uint32_t pc);

// Mark an entry before tracing. Return false if the instruction or its
// delay slot is invalid or incomplete.
bool anchor(struct image *im, uint32_t address);

// Fill im->words. Return false on allocation failure, leaving entries intact.
bool carve(struct image *im);

// Pass NULL to print the map to stdout. Otherwise create a new directory
// for all four reports. On failure, try to remove this call's files and
// return false.
bool report(const struct image *im, const char *directory);

#endif
