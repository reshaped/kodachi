// Decode only what the walk needs. The four hex digits of each mask
// follow the instruction manual's opcode, register and operand fields.
#include "sh4.h"

enum flow flow_of(uint16_t op)
{
    switch (op >> 12) {
    case 0:
        if (op == 0x000b || op == 0x002b) {
            return RETURN;
        }
        if ((op & 255) == 0x03) {
            return BSRF;
        }
        if ((op & 255) == 0x23) {
            return BRAF;
        }
        break;
    case 4:
        if ((op & 255) == 0x0b) {
            return JSR;
        }
        if ((op & 255) == 0x2b) {
            return JMP;
        }
        break;
    case 8:
        if ((op & 0x0900) == 0x0900) {
            return op & 0x0400 ? COND_SLOT : COND;
        }
        break;
    case 10:
        return BRA;
    case 11:
        return BSR;
    }
    return NEXT;
}

static bool group_zero(uint16_t op, bool sh2)
{
    if (op & 4) {
        return true;
    }
    // STC Rm_BANK,Rn
    if (!sh2 && (op & 0x008f) == 0x0082) {
        return true;
    }
    switch (op & 255) {
    case 0x02:
    case 0x12:
    case 0x22:
    case 0x0a:
    case 0x1a:
    case 0x2a:
    case 0x03:
    case 0x23:
    case 0x29:
        return true;
    case 0x32:
    case 0x42:
    case 0x3a:
    case 0xfa:
    case 0x5a:
    case 0x6a:
    case 0x83:
    case 0x93:
    case 0xa3:
    case 0xb3:
    case 0xc3:
        return !sh2;
    }
    switch (op) {
    case 0x0008:
    case 0x0009:
    case 0x000b:
    case 0x0018:
    case 0x0019:
    case 0x001b:
    case 0x0028:
    case 0x002b:
        return true;
    case 0x0038:
    case 0x0048:
    case 0x0058:
        return !sh2;
    }
    return false;
}

static bool group_four(unsigned low, bool sh2)
{
    // SHAD, SHLD, MAC.W and the banked register transfers
    switch (low & 15) {
    case 12:
    case 13:
        return !sh2;
    case 15:
        return true;
    case 3:
    case 7:
    case 14:
        return sh2 ? low <= 0x2f : (low <= 0x4f || low >= 0x80);
    case 2:
    case 6:
    case 10:
        return sh2 ? low <= 0x2f
                   : (low <= 0x3f || low >> 4 == 5 || low >> 4 == 6 ||
                      low >> 4 == 15);
    }
    switch (low) {
    case 0x00:
    case 0x01:
    case 0x04:
    case 0x05:
    case 0x08:
    case 0x09:
    case 0x0b:
    case 0x10:
    case 0x11:
    case 0x15:
    case 0x18:
    case 0x19:
    case 0x1b:
    case 0x20:
    case 0x21:
    case 0x24:
    case 0x25:
    case 0x28:
    case 0x29:
    case 0x2b:
        return true;
    }
    return false;
}

bool valid(uint16_t op, bool sh2)
{
    switch (op >> 12) {
    case 0:
        return group_zero(op, sh2);
    case 2:
        return (op & 15) != 3;
    case 3:
        return (op & 15) != 1 && (op & 15) != 9;
    case 4:
        return group_four(op & 255, sh2);
    case 8:
        switch ((op >> 8) & 15) {
        case 0:
        case 1:
        case 4:
        case 5:
        case 8:
        case 9:
        case 11:
        case 13:
        case 15:
            return true;
        }
        return false;
    case 15:
        if (sh2) {
            return false;
        }
        if ((op & 15) != 13) {
            return (op & 15) != 15;
        }
        return (op & 255) <= 0xbd || (op & 255) == 0xed ||
               (op & 0x01ff) == 0x00fd || (op & 0x03ff) == 0x01fd ||
               op == 0xf3fd || op == 0xfbfd;
    }
    return true;
}

bool instruction(const struct image *im, uint32_t pc)
{
    if (!in_image(im, pc)) {
        return false;
    }
    uint16_t op = half(im, pc);
    if (!valid(op, im->sh2)) {
        return false;
    }
    if (delayed(flow_of(op))) {
        if (pc + 4 > im->size) {
            return false;
        }
        uint16_t slot = half(im, pc + 2);
        // SuperH forbids branches, TRAPA and both forms of LDC to SR in a
        // delay slot. SH-4 also traps on PC-relative loads and MOVA there.
        return valid(slot, im->sh2) && flow_of(slot) == NEXT &&
               (im->sh2 || (!literal(slot) && !mova(slot))) &&
               slot >> 8 != 0xc3 && (slot & 0xf0ff) != 0x400e &&
               (slot & 0xf0ff) != 0x4007;
    }
    return true;
}

// A branch and its delay slot must both fit outside established pools.
bool available(const struct image *im, uint32_t pc)
{
    if (!instruction(im, pc) || at(im, pc)->kind > CODE) {
        return false;
    }
    return !delayed(flow_of(half(im, pc))) || at(im, pc + 2)->kind <= CODE;
}

static uint32_t pc_address(uint16_t op, uint32_t arch)
{
    return op >> 12 == 9 ? arch + 2U * (op & 255)
                         : (arch & ~3U) + 4U * (op & 255);
}

// On SH-2, a taken delayed transfer loads PC with target and advances
// it by two bytes before the slot computes its PC-relative address.
unsigned slot_pools(const struct image *im, uint32_t pc, uint32_t addresses[2])
{
    if (!im->sh2 || !in_image(im, pc) || im->size - pc < 4) {
        return 0;
    }
    uint16_t op = half(im, pc);
    enum flow flow = flow_of(op);
    if (!delayed(flow)) {
        return 0;
    }
    uint16_t slot = half(im, pc + 2);
    if (!literal(slot) && !mova(slot)) {
        return 0;
    }
    if (flow == COND_SLOT) {
        uint32_t taken = pc_address(slot, im->base + branch(pc, op) + 2);
        uint32_t fall = pc_address(slot, im->base + pc + 6);
        addresses[0] = taken;
        if (fall == taken) {
            return 1;
        }
        addresses[1] = fall;
        return 2;
    }
    uint32_t target;
    if (flow == BRA || flow == BSR) {
        target = im->base + branch(pc, op);
    } else if ((flow == JMP || flow == JSR || flow == BRAF || flow == BSRF) &&
               (at(im, pc)->marks & RESOLVED) && indirect(im, pc, &target) &&
               !(target & 1)) {
        // Resolved unconditional register transfer.
    } else {
        return 0;
    }
    addresses[0] = pc_address(slot, target + 2);
    return 1;
}

// SHCASM pushes the high general registers first, then floating point
// registers, then PR, MACH and MACL. A leaf may save registers without PR.
bool push(uint16_t op, bool sh2)
{
    return ((op & 0xffcf) == 0x4f02 && op != 0x4f32) ||
           ((op & 0xff8f) == 0x2f86 && op != 0x2ff6) ||
           (!sh2 && (op & 0xffcf) == 0xffcb);
}

bool pop(uint16_t op, bool sh2)
{
    return ((op & 0xffcf) == 0x4f06 && op != 0x4f36) ||
           ((op & 0xf8ff) == 0x68f6 && op != 0x6ff6) ||
           (!sh2 && (op & 0xfcff) == 0xfcf9);
}

// Stop at a possible write, including a predecrement or postincrement.
// A stale register value could turn an unresolved call into a false entry.
static bool clobbers(uint16_t op, unsigned reg, bool sh2)
{
    unsigned n = (op >> 8) & 15;
    unsigned m = (op >> 4) & 15;
    unsigned sub = op & 15;
    switch (op >> 12) {
    case 0:
        if (sub == 15) {
            return n == reg || m == reg;
        }
        return (sub == 2 || sub == 10 || sub >= 12 || (op & 255) == 0x29) &&
               n == reg;
    case 1:
    case 10: // BRA and BSR carry a displacement where Rn would be.
    case 11:
        return false;
    case 2:
        return n == reg &&
               ((sub >= 4 && sub <= 6) || (sub >= 9 && sub <= 11) || sub == 13);
    case 3:
        return n == reg && (sub == 4 || sub == 8 || sub == 10 || sub == 11 ||
                            sub == 12 || sub == 14 || sub == 15);
    case 4:
        // On SH-4, loading SR can switch the active bank of R0..R7. LDC.L
        // also advances its address register, even outside that bank.
        if ((op & 255) == 0x0e || (op & 255) == 0x07) {
            return (!sh2 && reg < 8) || (sub == 7 && n == reg);
        }
        if (sub == 10 || sub == 14 || (op & 255) == 0x11 ||
            (op & 255) == 0x15 || (op & 255) == 0x1b) {
            return false; // Direct LDS/LDC, CMP/P* and TAS.B keep Rn intact.
        }
        return n == reg || (sub == 15 && m == reg);
    case 6:
        return n == reg || (sub >= 4 && sub <= 6 && m == reg);
    case 8:
        return (n == 4 || n == 5) && reg == 0;
    case 12:
        return n == 3 ||
               (reg == 0 && ((n >= 4 && n <= 7) || (n >= 9 && n <= 11)));
    case 15:
        return (sub == 9 && m == reg) || (sub == 11 && n == reg);
    }
    return n == reg;
}

// Find the last LDS Rn,FPSCR, then the constant in Rn. FSCHG toggles
// bit 20. Stop at a join or a slot from an earlier transfer of control.
static unsigned float_width(const struct image *im, uint32_t pc, uint32_t load)
{
    unsigned reg = 16;
    bool toggle = false;
    uint32_t pos = load;
    while (pos && load - pos < 32) {
        const struct word *w = at(im, pos);
        if (w->reason || (w->marks & TARGET)) {
            break;
        }
        pos -= 2;
        w = at(im, pos);
        uint16_t op = half(im, pos);
        if ((pos < pc && w->kind != CODE) || (w->marks & SLOT) ||
            flow_of(op) != NEXT || op >> 8 == 0xc3) {
            break;
        }
        unsigned n = (op >> 8) & 15;
        if (reg == 16) {
            if (op == 0xf3fd) {
                toggle = !toggle;
            } else if ((op & 0xf0ff) == 0x4066) {
                break; // LDS.L @Rn+,FPSCR
            } else if ((op & 0xf0ff) == 0x406a) {
                reg = n;
            }
            continue;
        }
        if (n == reg && op >> 12 == 14) {
            return (signed_byte(op) < 0) != toggle ? 8 : 4;
        }
        if (n == reg && op >> 12 == 13) {
            uint32_t p = pool(im, pos);
            if (p + 4 <= im->size) {
                bool wide = (full(im, p) & (1U << 20)) != 0;
                return wide != toggle ? 8 : 4;
            }
            break;
        }
        if (clobbers(op, reg, im->sh2)) {
            break;
        }
    }
    return 0;
}

// MOVA can also point to a switch table. Follow @R0+ through a run
// of floating loads. SHC can schedule the last one in a delay slot.
struct float_load float_load(const struct image *im, uint32_t pc)
{
    struct float_load span = {0};
    if (im->sh2) {
        return span;
    }
    uint32_t end = pool(im, pc);
    uint64_t cursors = 1;
    bool slot = false;
    for (uint32_t pos = pc + 2;
         pos < end && pos - pc <= 32 && in_image(im, pos); pos += 2) {
        const struct word *w = at(im, pos);
        if (w->kind != CODE || !(w->marks & (slot ? SLOT : REACHED))) {
            break;
        }
        uint16_t op = half(im, pos);
        enum flow flow = flow_of(op);
        if ((op & 0xf0fe) == 0xf008) {
            unsigned width = float_width(im, pc, slot ? pos - 2 : pos);
            // The SH7750 raises an address error for an unaligned quadword.
            uint64_t next = 0;
            for (unsigned k = 0; k <= 32; ++k) {
                if (!(cursors & (1ULL << k))) {
                    continue;
                }
                if (width != 8) {
                    next |= 1ULL << (k + 1);
                }
                if (width != 4 && !((im->base + end + 4 * k) & 7)) {
                    next |= 1ULL << (k + 2);
                }
            }
            if (!next) {
                break;
            }
            cursors = next;
            unsigned hi = 0;
            for (unsigned k = 1; k <= 34; ++k) {
                if (cursors & (1ULL << k)) {
                    hi = 4 * k;
                }
            }
            span.size += width ? width : 4;
            span.possible = hi;
            if (slot || !(op & 1)) {
                break;
            }
        } else if (slot || !valid(op, im->sh2)) {
            break;
        } else if (delayed(flow)) {
            slot = true;
        } else if (flow != NEXT || clobbers(op, 0, im->sh2)) {
            break;
        }
    }
    return span;
}

bool indirect(const struct image *im, uint32_t pc, uint32_t *destination)
{
    uint16_t branch_op = half(im, pc);
    unsigned reg = (branch_op >> 8) & 15;
    uint32_t add = branch_op >> 12 == 0 ? im->base + pc + 4 : 0;
    uint32_t pos = pc;
    while (pos && pc - pos < 128) {
        // A branch into the sequence can bypass the load, even when it
        // lands on the call itself.
        if (at(im, pos)->reason || (at(im, pos)->marks & TARGET)) {
            break;
        }
        pos -= 2;
        uint16_t op = half(im, pos);
        const struct word *w = at(im, pos);
        if (w->kind != CODE || flow_of(op) != NEXT) {
            break;
        }
        // SHC can keep a repeated call's target in R8..R14. The callee
        // preserves these registers, but the call's delay slot can set one.
        // Read the slot before stepping over the call.
        if (w->marks & SLOT) {
            if (pos < 2 || reg < 8 || reg > 14 ||
                (w->marks & (REACHED | TARGET))) {
                break;
            }
            enum flow prior = flow_of(half(im, pos - 2));
            if (prior != JSR && prior != BSR && prior != BSRF) {
                break;
            }
            if (literal(op) || mova(op)) {
                break;
            }
            pos -= 2;
        }
        if (((op >> 8) & 15) == reg) {
            if (op >> 12 == 13) {
                uint32_t p = pool(im, pos);
                if (p + 4 <= im->size) {
                    *destination = full(im, p) + add;
                    return true;
                }
                break;
            }
            if ((op & 0xf00f) == 0x6003) {
                reg = (op >> 4) & 15;
                continue;
            }
            if (op >> 12 == 7) {
                add += signed_byte(op);
                continue;
            }
        }
        if (mova(op) && reg == 0) {
            *destination = im->base + pool(im, pos) + add;
            return true;
        }
        if (clobbers(op, reg, im->sh2)) {
            break;
        }
    }
    return false;
}

uint32_t case_target(const struct image *im, uint32_t pc, uint32_t pos,
                     unsigned width)
{
    uint32_t delta =
        width == 2 ? (half(im, pos) ^ 0x8000U) - 0x8000U : full(im, pos);
    return pc + 4 + delta;
}

static unsigned case_count(const struct image *im, uint32_t pc)
{
    unsigned op = half(im, pc);
    if (op >> 12 == 14) {
        return op & 128 ? 0 : op & 127;
    }
    if (!literal(op)) {
        return 0;
    }
    uint32_t pos = pool(im, pc);
    if (op >> 12 == 9) {
        return pos + 2 <= im->size ? half(im, pos) : 0;
    }
    return pos + 4 <= im->size ? full(im, pos) : 0;
}

// expand_switch_jump tests the unsigned index against the case count.
// BT takes the default path. In the inverted form, BF skips the BRA
// or far jump to the default case.
static unsigned bound(const struct image *im, uint32_t pc, uint32_t scale,
                      unsigned index, uint32_t *fallback)
{
    if (scale < 6) {
        return 0;
    }
    uint32_t test = scale - 2;
    if (half(im, test) >> 8 == 0x89) {
        *fallback = branch(test, half(im, test));
    } else {
        uint32_t jump = scale - 4;
        uint16_t op = half(im, jump);
        if (!instruction(im, jump)) {
            return 0;
        }
        if (scale >= 10 && flow_of(op) == BRA) {
            test = scale - 6;
            *fallback = branch(jump, op);
        } else if (scale >= 12 && flow_of(op) == JMP) {
            test = scale - 8;
            // MOV.L must load the same register that JMP reads.
            uint16_t load = half(im, jump - 2);
            uint32_t pos = pool(im, jump - 2);
            if (load >> 12 != 13 || ((load ^ op) & 0x0f00) ||
                pos > im->size - 4) {
                return 0;
            }
            *fallback = offset(im, full(im, pos));
        } else {
            return 0;
        }
        op = half(im, test);
        if (op >> 8 != 0x8b || branch(test, op) != scale) {
            return 0;
        }
    }
    unsigned cmp = half(im, test - 2);
    unsigned load = half(im, test - 4);
    unsigned limit = (load >> 8) & 15;
    if (limit == index || cmp != (0x3002 | index << 8 | limit << 4)) {
        return 0;
    }
    // Every path into the dispatch must pass the comparison. In the
    // inverted form the guard itself branches to the shift.
    if (!(at(im, test)->marks & REACHED)) {
        return 0;
    }
    for (uint32_t pos = test - 2; pos <= pc; pos += 2) {
        const struct word *w = at(im, pos);
        bool guard = pos == scale && test != scale - 2;
        if (w->reason || (w->marks & (guard ? MULTIPLE_BRANCHES : TARGET))) {
            return 0;
        }
    }
    if ((at(im, test - 4)->marks & SLOT) ||
        (*fallback > test - 4 && *fallback < pc + 4)) {
        return 0;
    }
    return case_count(im, test - 4);
}

// Both the destination and any delay slot must fit outside the table.
static bool case_code(const struct image *im, uint32_t target, uint32_t table,
                      uint32_t end)
{
    if (!available(im, target)) {
        return false;
    }
    uint32_t size = delayed(flow_of(half(im, target))) ? 4 : 2;
    return target >= end || target + size <= table;
}

// A pool may sit between BRAF and the case table. MOVA names the
// table, while each entry is relative to BRAF + 4.
bool dispatch(const struct image *im, uint32_t pc, struct dispatch *out)
{
    if (pc < 12 || !in_image(im, pc) || half(im, pc) != 0x0023 ||
        !mova(half(im, pc - 4))) {
        return false;
    }
    unsigned load = half(im, pc - 2);
    if ((load & 0xff0f) != 0x000d && (load & 0xff0f) != 0x000e) {
        return false;
    }
    unsigned width = (load & 15) == 13 ? 2 : 4;
    unsigned index = (load >> 4) & 15;
    if (!index) {
        return false; // MOVA overwrote R0 with the table address.
    }
    uint32_t scale = pc - 6;
    unsigned copy = half(im, scale);
    if ((copy & 0xff0f) == (0x6003 | index << 8)) {
        index = (copy >> 4) & 15;
        scale -= 2;
    }
    unsigned shift = width == 2 ? 0x4000 : 0x4008;
    if (half(im, scale) != (shift | index << 8)) {
        return false;
    }
    uint32_t table = pool(im, pc - 4);
    uint32_t fallback;
    unsigned count = bound(im, pc, scale, index, &fallback);
    if (!count || count > INT16_MAX || table < pc + 4 || table >= im->size ||
        count > (im->size - table) / width ||
        !case_code(im, fallback, table, table + count * width)) {
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        uint32_t target = case_target(im, pc, table + i * width, width);
        if (!case_code(im, target, table, table + count * width)) {
            return false;
        }
    }
    *out = (struct dispatch){table, width, count};
    return true;
}
