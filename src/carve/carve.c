// Trace code and pools from the strongest evidence first. Replay the
// surviving paths with all branch targets known before proposing cuts.
#include "sh4.h"

#include <stdlib.h>
#include <string.h>

enum { CACHE_LINE = 32, BLOCK = 1024, BRANCH_RANGE = 4096 };

static bool main_ram(uint32_t address)
{
    unsigned high = address >> 24;
    return high == 0x0c || high == 0x8c || high == 0xac;
}

static bool sh2_ram(uint32_t address)
{
    return (address >> 29) <= 1;
}

uint32_t offset(const struct image *im, uint32_t address)
{
    uint32_t pos = address - im->base;
    if (pos < im->size) {
        return pos;
    }
    if (im->sh2) {
        if (sh2_ram(address)) {
            pos = (address ^ 0x20000000U) - im->base;
        }
    } else if (main_ram(address)) {
        static const uint32_t banks[] = {0x0c000000U, 0x8c000000U, 0xac000000U};
        for (unsigned i = 0; i < 3; ++i) {
            pos = (banks[i] | (address & 0xffffffU)) - im->base;
            if (pos < im->size) {
                return pos;
            }
        }
    }
    return pos < im->size ? pos : UINT32_MAX;
}

uint32_t data_pointer(const struct image *im, uint32_t pc)
{
    if (pc > im->size || im->size - pc < 4 || ((im->base + pc) & 3)) {
        return 0;
    }
    enum kind kind = at(im, pc)->kind;
    if ((kind == LONG || kind == UNKNOWN) && at(im, pc + 2)->kind == kind) {
        uint32_t value = full(im, pc);
        if (value && offset(im, value) != UINT32_MAX) {
            return value;
        }
    }
    return 0;
}

bool anchor(struct image *im, uint32_t address)
{
    uint32_t pos = offset(im, address);
    if (!instruction(im, pos)) {
        return false;
    }
    at(im, pos)->reason = ENTRY;
    return true;
}

enum pass { DISCOVER, VALIDATE, ASSIGN };

// An instruction enters the queue once per pass. A delay slot executes
// without a fallthrough of its own unless another path enters it directly.
struct walk {
    struct image *im;
    uint32_t *queue;
    unsigned count;
    enum pass pass;
};

static void queue(struct walk *walk, uint32_t pc, uint32_t owner,
                  enum reason why)
{
    struct image *im = walk->im;
    if (!available(im, pc)) {
        return;
    }
    struct word *w = at(im, pc);
    if (walk->pass != DISCOVER && w->kind != CODE) {
        return;
    }
    // Keep an independent start even if a provisional call also reaches it.
    if (why > w->reason && (walk->pass != DISCOVER || !w->reason)) {
        w->reason = why;
        w->owner = pc;
    }
    if (w->marks & REACHED) {
        return;
    }
    w->marks |= REACHED;
    w->kind = CODE;
    w->owner = w->reason ? pc : owner;
    if (delayed(flow_of(half(im, pc)))) {
        struct word *slot = at(im, pc + 2);
        if (!(slot->marks & REACHED)) {
            slot->kind = CODE;
            slot->owner = w->owner;
        }
        slot->marks |= SLOT;
    }
    walk->queue[walk->count++] = pc;
}

static void transfer(struct walk *walk, uint32_t pc, uint32_t owner,
                     enum reason why)
{
    if (in_image(walk->im, pc)) {
        struct word *w = at(walk->im, pc);
        if (walk->pass == DISCOVER) {
            w->marks |= (w->marks & TARGET) ? MULTIPLE_BRANCHES : TARGET;
        }
        queue(walk, pc, owner, why);
    }
}

static bool claim(struct image *im, uint32_t pos, unsigned size, enum kind kind,
                  uint32_t owner)
{
    if (pos > im->size || size > im->size - pos) {
        return false;
    }
    for (unsigned i = 0; i < size; i += 2) {
        struct word *w = at(im, pos + i);
        if (w->kind == CODE ||
            (w->kind == CASE_W && (kind == LONG || kind == CASE_L)) ||
            (w->kind == CASE_L && kind == CASE_W)) {
            return false;
        }
    }
    for (unsigned i = 0; i < size; i += 2) {
        struct word *w = at(im, pos + i);
        // Keep one owner for the whole object, even if another function
        // read just one half first. Equal claims keep the first owner.
        if (kind > w->kind) {
            w->kind = kind;
            w->owner = owner;
        }
    }
    return true;
}

static void mark_pool(struct image *im, uint32_t pc, uint32_t owner)
{
    uint16_t op = half(im, pc);
    if (literal(op)) {
        uint32_t pos = pool(im, pc);
        bool wide = op >> 12 == 13;
        claim(im, pos, wide ? 4 : 2, wide ? LONG : WORD, owner);
    }
    if (mova(op)) {
        uint32_t pos = pool(im, pc);
        struct float_load span = float_load(im, pc);
        for (unsigned i = 0; i < span.size; i += 4) {
            claim(im, pos + i, 4, LONG, owner);
        }
        for (unsigned i = span.size; i < span.possible && in_image(im, pos + i);
             i += 2) {
            at(im, pos + i)->marks |= POSSIBLE_DATA;
        }
    }
    uint32_t addresses[2];
    unsigned count = slot_pools(im, pc, addresses);
    if (count && literal(half(im, pc + 2))) {
        bool wide = half(im, pc + 2) >> 12 == 13;
        for (unsigned i = 0; i < count; ++i) {
            claim(im, offset(im, addresses[i]), wide ? 4 : 2,
                  wide ? LONG : WORD, owner);
        }
    }
}

static bool padding(uint16_t op)
{
    return op == 0 || op == 0x0900 || op == 0x0009;
}

// SHC can schedule the first load or two ahead of the frame saves.
static bool starts_frame(const struct image *im, uint32_t target)
{
    for (unsigned i = 0; i <= 4 && in_image(im, target); i += 2, target += 2) {
        uint16_t op = half(im, target);
        if (push(op, im->sh2)) {
            return true;
        }
        if (pop(op, im->sh2) || padding(op) || !valid(op, im->sh2) ||
            flow_of(op) != NEXT) {
            break;
        }
    }
    return false;
}

// A JMP beyond BRA range may be a long conditional branch. SHCASM
// inverts the condition and skips over MOV.L, JMP and its slot.
static bool distant_jump(const struct image *im, uint32_t pc, uint32_t target)
{
    int32_t distance = (int32_t)target - (int32_t)(pc + 4);
    if (flow_of(half(im, pc)) != JMP ||
        (distance >= -BRANCH_RANGE && distance < BRANCH_RANGE)) {
        return false;
    }
    return pc < 4 || flow_of(half(im, pc - 4)) != COND ||
           branch(pc - 4, half(im, pc - 4)) != pc + 4;
}

// A restore in the slot suggests a tail call. If the target is just
// RTS, wait to see whether another path falls through to that return.
static void jump(struct walk *walk, uint32_t pc, uint32_t target)
{
    struct image *im = walk->im;
    if (!in_image(im, target)) {
        return;
    }
    uint32_t owner = at(im, pc)->owner;
    bool restored = pop(half(im, pc + 2), im->sh2);
    if ((restored && half(im, target) != 0x000b) || starts_frame(im, target)) {
        transfer(walk, target, owner, JUMP);
        return;
    }
    // A branch back past the current entry can reach an earlier routine.
    if (restored || (target < owner && owner <= pc) ||
        distant_jump(im, pc, target)) {
        at(im, target)->marks |= POSSIBLE_TAIL;
    }
    transfer(walk, target, owner, NONE);
}

// A later branch may disprove a target. Replay can only withdraw edges
// already followed during discovery.
static void trace_indirect(struct walk *walk, uint32_t pc, enum flow flow)
{
    struct image *im = walk->im;
    struct word *w = at(im, pc);
    unsigned edges = walk->pass == DISCOVER ? SWITCH | RESOLVED : w->marks;
    w->marks &= ~(SWITCH | RESOLVED);

    struct dispatch sw;
    if (flow == BRAF && (edges & SWITCH) && dispatch(im, pc, &sw)) {
        enum kind kind = sw.width == 2 ? CASE_W : CASE_L;
        if (!claim(im, sw.table, sw.width * sw.count, kind, w->owner)) {
            return;
        }
        w->marks |= SWITCH;
        for (unsigned i = 0; i < sw.count; ++i) {
            uint32_t pos = sw.table + i * sw.width;
            transfer(walk, case_target(im, pc, pos, sw.width), w->owner, NONE);
        }
        return;
    }

    uint32_t address;
    if (!(edges & RESOLVED) || !indirect(im, pc, &address)) {
        return;
    }
    w->marks |= RESOLVED;
    uint32_t target = offset(im, address);
    if (flow == JMP) {
        jump(walk, pc, target);
    } else {
        transfer(walk, target, w->owner, flow == BRAF ? NONE : CALL);
    }
}

static void trace(struct walk *walk)
{
    struct image *im = walk->im;
    for (unsigned i = 0; i < walk->count; ++i) {
        uint32_t pc = walk->queue[i];
        struct word *w = at(im, pc);
        uint32_t owner = w->owner;
        uint16_t op = half(im, pc);
        enum flow flow = flow_of(op);
        switch (flow) {
        case BSR:
            transfer(walk, branch(pc, op), owner, CALL);
            break;
        case BRA:
            jump(walk, pc, branch(pc, op));
            break;
        case COND:
        case COND_SLOT:
            transfer(walk, branch(pc, op), owner, NONE);
            break;
        case BRAF:
        case BSRF:
        case JMP:
        case JSR:
            trace_indirect(walk, pc, flow);
            break;
        default:
            break;
        }
        if (falls_through(flow)) {
            queue(walk, pc + (delayed(flow) ? 4 : 2), owner, NONE);
        }
    }
    // A load may read an instruction or a delay slot on another path.
    // Finish the reachable code before reserving data for this walk.
    for (unsigned i = 0; i < walk->count; ++i) {
        uint32_t pc = walk->queue[i];
        mark_pool(im, pc, at(im, pc)->owner);
    }
    walk->count = 0;
}

// Vertex data can match a prologue by chance. Require a decodable
// basic block before letting a match seed a walk.
static bool plausible(const struct image *im, uint32_t start)
{
    for (uint32_t pc = start; pc - start < BLOCK; pc += 2) {
        if (!available(im, pc)) {
            return false;
        }
        const struct word *w = at(im, pc);
        if (w->kind == CODE) {
            return true;
        }
        uint16_t op = half(im, pc);
        if (literal(op) && pool(im, pc) + (op >> 12 == 9 ? 2 : 4) > im->size) {
            return false;
        }
        enum flow flow = flow_of(op);
        uint32_t addresses[2];
        if (delayed(flow) && literal(half(im, pc + 2))) {
            unsigned count = slot_pools(im, pc, addresses);
            unsigned width = half(im, pc + 2) >> 12 == 9 ? 2 : 4;
            for (unsigned i = 0; i < count; ++i) {
                uint32_t pos = offset(im, addresses[i]);
                if (pos > im->size || width > im->size - pos) {
                    return false;
                }
            }
        }
        if (flow != NEXT) {
            if (flow == BRA || flow == COND || flow == COND_SLOT ||
                flow == BSR) {
                return available(im, branch(pc, op));
            }
            return true;
        }
    }
    return false;
}

static bool prologue(const struct image *im, uint32_t pc)
{
    return push(half(im, pc), im->sh2) &&
           (!pc || !push(half(im, pc - 2), im->sh2) ||
            at(im, pc - 2)->kind > CODE);
}

// Use neighborhoods only to find uncalled code. Branches, calls and
// user entries can cross a whole field of data.
static bool neighborhood(const struct image *im, uint32_t pos)
{
    uint32_t end = pos + BLOCK < im->size ? pos + BLOCK : im->size;
    bool save = false, transfer = false;
    unsigned code = 0;
    for (uint32_t pc = pos; pc + 4 <= end; pc += 2) {
        uint16_t op = half(im, pc);
        if (at(im, pc)->kind == CODE) {
            ++code;
        }
        if (op >> 12 != 15 && prologue(im, pc) && plausible(im, pc)) {
            if (push(half(im, pc + 2), im->sh2)) {
                return true;
            }
            save = true;
        }
        if ((op == 0x000b || flow_of(op) == JSR) && instruction(im, pc)) {
            transfer = true;
        }
    }
    // A block of short leaf functions may have returns but no frame saves.
    return code >= 16 || (transfer && (save || code != 0));
}

// Wait for both paths into a loop. The jump can arrive first, before
// the walk discovers that the preceding instruction falls through.
static bool entry_boundary(const struct image *im, uint32_t pc)
{
    if (!pc) {
        return true;
    }
    const struct word *prev = at(im, pc - 2);
    if (prev->kind != CODE) {
        return true;
    }
    if (pc < 4 || !(prev->marks & SLOT) || (prev->marks & REACHED)) {
        return false;
    }
    // A BRA can end a wrapper or just skip a block within the routine.
    // It ends a wrapper if it jumps to this candidate or a known entry.
    uint16_t op = half(im, pc - 4);
    enum flow flow = flow_of(op);
    if (flow == BRA) {
        uint32_t dest = branch(pc - 4, op);
        return dest == pc || (in_image(im, dest) && at(im, dest)->reason);
    }
    return flow == RETURN || flow == JMP;
}

static void mark_pointers(struct image *im)
{
    for (uint32_t pos = 0; pos < im->size; pos += 2) {
        at(im, pos)->marks &= ~(REFERENCED | ODD_REFERENCE);
    }
    for (uint32_t pos = (-im->base & 3U); pos + 4 <= im->size; pos += 4) {
        uint32_t address = data_pointer(im, pos);
        if (address) {
            at(im, offset(im, address))->marks |=
                address & 1 ? ODD_REFERENCE : REFERENCED;
        }
    }
}

// Allow up to one cache line of padding after code or its pool.
static bool follows_block(const struct image *im, uint32_t pc)
{
    for (uint32_t gap = 0; pc && gap <= CACHE_LINE; gap += 2) {
        pc -= 2;
        const struct word *w = at(im, pc);
        if (w->kind != UNKNOWN) {
            // A discarded start cannot support the next one in a chain.
            return at(im, w->owner)->reason != NONE;
        }
        if (!padding(half(im, pc))) {
            return false;
        }
    }
    return false;
}

static void discover(struct walk *walk)
{
    struct image *im = walk->im;
    uint32_t end = im->size & ~1U;
    for (uint32_t pc = 0; pc < end; pc += 2) {
        if (at(im, pc)->reason == ENTRY) {
            queue(walk, pc, pc, ENTRY);
        }
    }
    trace(walk);
    if (end && at(im, 0)->kind == UNKNOWN && !data_pointer(im, 0) &&
        plausible(im, 0)) {
        queue(walk, 0, 0, AFTER);
        trace(walk);
    }
    bool dense = false;
    for (uint32_t pc = 0; pc < end; pc += 2) {
        if (pc % BLOCK == 0) {
            dense = neighborhood(im, pc);
        }
        if (!dense) {
            continue;
        }
        struct word *w = at(im, pc);
        w->marks |= DENSE;
        if (w->kind != UNKNOWN || (w->marks & POSSIBLE_DATA)) {
            continue;
        }
        // The first instruction after a return may load a literal that
        // looks like a register save. Let the load claim it first.
        bool load = pc >= 4 && literal(half(im, pc)) &&
                    (at(im, pc - 2)->marks & SLOT) &&
                    half(im, pc - 4) == 0x000b;
        if ((load || prologue(im, pc)) && plausible(im, pc)) {
            queue(walk, pc, pc, load ? AFTER : SAVE);
            trace(walk);
        }
    }
    mark_pointers(im);
    for (uint32_t pc = 0; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        if (!(w->marks & REFERENCED) || padding(half(im, pc))) {
            continue;
        }
        if (w->reason == SAVE || w->reason == AFTER) {
            w->reason = POINTER;
        } else if (((w->marks & DENSE) || prologue(im, pc)) &&
                   w->kind == UNKNOWN && plausible(im, pc)) {
            queue(walk, pc, pc, POINTER);
            trace(walk);
        }
    }

    // A leaf or a tail-call wrapper may have no frame.
    for (uint32_t pc = 2; pc < end; pc += 2) {
        const struct word *w = at(im, pc);
        if (w->kind == UNKNOWN && (w->marks & DENSE) &&
            !(w->marks & POSSIBLE_DATA) && !padding(half(im, pc)) &&
            follows_block(im, pc) && plausible(im, pc)) {
            queue(walk, pc, pc, AFTER);
            trace(walk);
        }
    }
}

// Keep the code boundaries from discovery. A new path into a call can
// invalidate its register lookup. Rebuild call and jump evidence from
// the surviving paths before assigning owners.
static void replay(struct walk *walk, enum pass pass)
{
    struct image *im = walk->im;
    uint32_t end = im->size & ~1U;
    walk->pass = pass;
    for (uint32_t pc = 0; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        if (pass == VALIDATE && (w->reason == CALL || w->reason == JUMP)) {
            w->reason = (w->marks & REFERENCED) ? POINTER : NONE;
        }
        if (w->kind != CODE) {
            w->kind = UNKNOWN;
        }
        w->owner = UINT32_MAX;
        w->marks &= TARGET | MULTIPLE_BRANCHES | SLOT | RESOLVED | SWITCH;
    }
    for (uint32_t pc = 0; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        if (w->reason) {
            queue(walk, pc, pc, w->reason);
        }
    }
    trace(walk);
    for (uint32_t pc = 0; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        if (w->owner == UINT32_MAX) {
            *w = (struct word){.marks = w->marks & POSSIBLE_DATA};
        }
    }
}

// Withdrawing a call can also remove a pool or the preceding return.
// Discard starts that depended on it before assigning owners.
static bool prune(struct image *im)
{
    mark_pointers(im);
    bool removed = false;
    for (uint32_t pc = 0; pc + 2 <= im->size; pc += 2) {
        struct word *w = at(im, pc);
        if (w->reason == POINTER && !(w->marks & REFERENCED)) {
            w->reason = prologue(im, pc) ? SAVE : NONE;
            removed = true;
        } else if (w->reason == AFTER && pc && !follows_block(im, pc)) {
            w->reason = NONE;
            removed = true;
        }
    }
    return removed;
}

static void entries(struct walk *walk)
{
    struct image *im = walk->im;
    discover(walk);
    uint32_t end = im->size & ~1U;
    prune(im);
    for (uint32_t pc = 2; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        // A load before the first save may belong to this frame. A return
        // slot just before the save belongs to the preceding one.
        if (w->reason == SAVE && at(im, pc - 2)->kind == CODE &&
            !(at(im, pc - 2)->marks & SLOT)) {
            w->reason = NONE;
        }
    }
    do {
        replay(walk, VALIDATE);
    } while (prune(im));
    for (uint32_t pc = 0; pc < end; pc += 2) {
        struct word *w = at(im, pc);
        if ((w->marks & POSSIBLE_TAIL) && !w->reason && w->kind == CODE &&
            entry_boundary(im, pc)) {
            w->reason = JUMP;
        }
    }
    // A branch may have visited a routine before a caller gave us its
    // entry point. Assign owners with every surviving start in the queue.
    replay(walk, ASSIGN);
    mark_pointers(im);
}

static bool restore(const struct image *im, uint16_t op)
{
    return pop(op, im->sh2) || (op > 0x7f00 && op < 0x7f80);
}

// Unoptimized SHC can leave a second epilogue after the return.
// Only join an exact repeat whose entry came from the boundary scan.
static void join_epilogue(struct image *im, uint32_t pc)
{
    if (!pc || !restore(im, half(im, pc)) || at(im, pc - 2)->kind != CODE) {
        return;
    }
    uint32_t end = pc;
    while (end + 4 <= im->size && end - pc < 32) {
        if (at(im, end)->owner != pc || at(im, end)->kind != CODE) {
            return;
        }
        if (half(im, end) == 0x000b) {
            const struct word *slot = at(im, end + 2);
            uint16_t op = half(im, end + 2);
            if (slot->owner != pc || (slot->marks & REACHED) ||
                (op != 0x0009 && !restore(im, op))) {
                return;
            }
            end += 4;
            uint32_t size = end - pc;
            if (size <= pc &&
                !memcmp(im->bytes + pc - size, im->bytes + pc, size)) {
                uint32_t owner = at(im, pc - 2)->owner;
                for (uint32_t pos = pc - size; pos < pc; pos += 2) {
                    if (at(im, pos)->kind != CODE ||
                        at(im, pos)->owner != owner) {
                        return;
                    }
                }
                at(im, pc)->reason = NONE;
                for (uint32_t pos = pc; pos < end; pos += 2) {
                    at(im, pos)->owner = owner;
                }
            }
            return;
        }
        if (!restore(im, half(im, end))) {
            return;
        }
        end += 2;
    }
}

// Keep the two ends of a local branch or a pool load in one piece.
// reach[lo / 2] holds the greatest byte offset paired with lo.
static void tie_span(uint32_t *reach, uint32_t pc, uint32_t dest)
{
    uint32_t lo = pc < dest ? pc : dest;
    uint32_t hi = pc < dest ? dest : pc;
    if (reach[lo / 2] < hi) {
        reach[lo / 2] = hi;
    }
}

static void tie(const struct image *im, uint32_t *reach, uint32_t pc,
                uint32_t dest)
{
    if (in_image(im, dest)) {
        tie_span(reach, pc, dest);
    }
}

static void mark_fill(struct image *im)
{
    uint32_t end = im->size & ~1U;
    for (uint32_t pos = 0; pos < end;) {
        if (at(im, pos)->kind != UNKNOWN || !padding(half(im, pos))) {
            pos += 2;
            continue;
        }
        uint32_t start = pos;
        bool referenced = false;
        do {
            if ((at(im, pos)->marks &
                 (REFERENCED | ODD_REFERENCE | POSSIBLE_DATA)) ||
                data_pointer(im, pos)) {
                referenced = true;
            }
            pos += 2;
        } while (pos < end && at(im, pos)->kind == UNKNOWN &&
                 padding(half(im, pos)));
        if (!referenced && start && pos < end && pos - start <= CACHE_LINE &&
            at(im, start - 2)->kind != UNKNOWN &&
            at(im, pos)->kind != UNKNOWN) {
            for (uint32_t p = start; p < pos; p += 2) {
                at(im, p)->kind = FILL;
            }
        }
    }
}

static void split(struct image *im, uint32_t *reach)
{
    uint32_t end = im->size & ~1U;
    memset(reach, 0, (im->size + 1) / 2 * sizeof *reach);
    for (uint32_t pc = 0; pc < end; pc += 2) {
        const struct word *w = at(im, pc);
        if (w->reason == AFTER) {
            join_epilogue(im, pc);
        }
        if (w->marks & REACHED) {
            uint16_t op = half(im, pc);
            enum flow flow = flow_of(op);
            if (delayed(flow)) {
                tie(im, reach, pc, pc + 2);
            }
            if (falls_through(flow)) {
                tie(im, reach, pc, pc + (delayed(flow) ? 4 : 2));
            }
            if (flow == BRA || flow == BSR || flow == COND ||
                flow == COND_SLOT) {
                tie(im, reach, pc, branch(pc, op));
            }
            if (literal(op)) {
                uint32_t pos = pool(im, pc);
                tie(im, reach, pc, pos);
                if (op >> 12 == 13) {
                    tie(im, reach, pc, pos + 2);
                }
            } else if (mova(op)) {
                uint32_t pos = pool(im, pc);
                if (pos < im->size) {
                    at(im, pos)->marks |= POSSIBLE_DATA;
                    tie_span(reach, pc, pos);
                }
            }
            uint32_t slot_addrs[2];
            unsigned slot_count = slot_pools(im, pc, slot_addrs);
            for (unsigned i = 0; i < slot_count; ++i) {
                uint16_t slot = half(im, pc + 2);
                uint32_t pos = offset(im, slot_addrs[i]);
                if (literal(slot)) {
                    if (pos < im->size) {
                        tie(im, reach, pc + 2, pos);
                        if (slot >> 12 == 13) {
                            tie(im, reach, pc + 2, pos + 2);
                        }
                    }
                } else if (pos < im->size) {
                    at(im, pos)->marks |= POSSIBLE_DATA;
                    tie_span(reach, pc + 2, pos);
                }
            }
            if ((flow == BRAF || flow == BSRF) && (w->marks & RESOLVED)) {
                uint32_t address;
                if (indirect(im, pc, &address)) {
                    tie(im, reach, pc, offset(im, address));
                }
            }
            if (w->marks & SWITCH) {
                struct dispatch sw;
                if (dispatch(im, pc, &sw)) {
                    for (unsigned i = 0; i < sw.count; i++) {
                        uint32_t pos = sw.table + i * sw.width;
                        tie(im, reach, pc, case_target(im, pc, pos, sw.width));
                    }
                }
            }
        }
    }
    mark_fill(im);
    uint32_t limit = 0;
    for (uint32_t pos = 0; pos < im->size; pos += 2) {
        struct word *w = at(im, pos);
        if (pos > limit && w->reason && (im->base + pos) % 4 == 0) {
            w->marks |= SPLIT;
        }
        if (reach[pos / 2] > limit) {
            limit = reach[pos / 2];
        }
        if (pos <= limit && limit && w->kind == UNKNOWN) {
            w->marks |= SPAN;
        }
    }
}

bool carve(struct image *im)
{
    uint32_t *queue = malloc((im->size + 1) / 2 * sizeof *queue);
    if (!queue) {
        return false;
    }
    struct walk walk = {.im = im, .queue = queue};
    entries(&walk);
    split(im, queue);
    free(queue);
    return true;
}
