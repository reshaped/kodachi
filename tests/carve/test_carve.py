"""Exercise the command on small, hand-assembled SH-4 and SH-2 programs."""

from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

KODACHI = Path('build/kodachi')
BASE = 0x8c010000
SH2_BASE = 0x06004000
RTS, NOP = 0x000b, 0x0009


def words(*ops):
    return struct.pack(f'<{len(ops)}H', *ops)


def be_words(*ops):
    return struct.pack(f'>{len(ops)}H', *ops)


def rows(path):
    return [line.split() for line in path.read_text().splitlines()
            if line and not line.startswith('#')]


class Carve(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.image = self.root / 'game.bin'
        self.run_number = 0

    def invoke(self, *args, status=0):
        proc = subprocess.run([KODACHI, 'carve', *args], capture_output=True, text=True)
        self.assertEqual(proc.returncode, status, proc.stderr)
        if not status:
            self.assertEqual(proc.stderr, '')
        return proc.stdout

    def carve(self, data, *args, base=None):
        self.image.write_bytes(data)
        self.run_number += 1
        folder = self.root / f'part{self.run_number}'
        sh2 = '--sh2' in args
        default_base = SH2_BASE if sh2 else BASE
        if base is None:
            base = default_base
        elif base != default_base:
            args = ('--base', hex(base), *args)
        self.invoke(*args, '-o', folder, self.image)
        parts = rows(folder / 'map.txt')
        splits = rows(folder / 'splits.txt')
        for table, column in [(parts, 0), (splits, 2)]:
            pos = base
            for row in table:
                start, end = [int(n, 16) for n in row[column:column + 2]]
                self.assertEqual(start, pos)
                self.assertLess(start, end)
                pos = end
            self.assertEqual(pos, base + len(data))
        self.regions = [(int(a, 16) - base, int(b, 16) - base, kind,
                         int(owner, 16) - base if owner != '-' else None, evidence)
                        for a, b, kind, owner, evidence in parts]
        self.symbols = {int(a, 16) - base: name for a, name in rows(folder / 'symbols.txt')}
        self.refs = [(int(a, 16) - base, b, kind) for a, b, kind in rows(folder / 'refs.txt')]
        self.units = [int(a, 16) - base for _, section, a, _ in splits if section == 'P']
        # References keep the encoded RAM alias. The map uses the load address.
        ram = (0x0c, 0x8c, 0xac)
        targets = set()
        for _, target, kind in self.refs:
            if target.startswith('0x'):
                addr = int(target, 16)
                if sh2 and (base >> 29) <= 1 and (addr >> 29) <= 1:
                    addr = (base & 0xe0000000) | (addr & 0x1fffffff)
                elif not sh2 and base >> 24 in ram and addr >> 24 in ram:
                    addr = (base & 0xff000000) | (addr & 0xffffff)
                targets.add((addr - base, kind))
        for start, end, kind, owner, why in self.regions:
            if kind in ('long', 'case.l'):
                self.assertEqual(((start + base) | (end + base)) & 3, 0)
            if owner is not None:
                self.assertEqual(self.symbols.get(owner), f'fun_{base + owner:08x}')
            if why in ('call', 'pointer'):
                self.assertIn((start, why), targets)
        return folder

    def test_twins(self):
        # The second function loads a literal that decodes as the entire first function.
        data = bytes.fromhex('0b002ae0 01d00b00 09000000 0b002ae0')
        folder = self.carve(data)
        self.assertEqual(self.regions, [
            (0, 4, 'code', 0, 'boundary'),
            (4, 10, 'code', 4, 'boundary'),
            (10, 12, 'fill', None, '-'),
            (12, 16, 'long', 4, '-'),
        ])
        self.assertEqual(self.refs, [(4, '0x8c01000c', 'mov.l')])
        self.assertEqual(self.symbols, {0: 'fun_8c010000', 4: 'fun_8c010004'})
        self.assertEqual(self.units, [0, 4])
        self.assertEqual(self.invoke(self.image), (folder / 'map.txt').read_text())

        # Padding past the first scan block must preserve both leaves and the pool.
        regions = self.regions
        for size in (1024, 1025, 1026, 8192):
            self.carve(data.ljust(size, b'\0'))
            self.assertEqual(self.regions, regions + [(len(data), size, 'unknown', None, '-')])

    def test_isolated_jump(self):
        # JMP @R1 ends the walk. A second JMP could just be data.
        for op, entries in [(0x412b, [0]), (RTS, [0, 4])]:
            data = words(0x412b, NOP, op, NOP)
            for size in (len(data), 1026):
                self.carve(data.ljust(size, b'\0'))
                self.assertEqual(list(self.symbols), entries)

    def test_leaf_load_precedes_apparent_save(self):
        data = words(RTS, NOP, 0xd101, RTS, NOP, 0, 0x4f22, RTS, NOP)
        self.carve(data)
        self.assertIn((12, 16, 'long', 4, '-'), self.regions)
        self.carve(data, '--entry', '8c01000c')
        self.assertIn((12, 18, 'code', 12, 'entry'), self.regions)

    def test_pc_relative_pools(self):
        # Both pool entries look like register saves.
        self.carve(words(0x9102, 0xd202, RTS, NOP, 0x4f22, 0, 0x2fe6, 0x4f22))
        self.assertEqual(self.regions[1:], [
            (8, 10, 'word', 0, '-'),
            (10, 12, 'fill', None, '-'),
            (12, 16, 'long', 0, '-'),
        ])
        self.carve(words(0xd301, RTS, NOP, 0x2fe6, 0x4f22), base=0x1002)
        self.assertEqual(self.regions[-1], (6, 10, 'long', 0, '-'))
        self.assertEqual(self.refs, [(0, '0x00001008', 'mov.l')])

    def test_return_slot_read_as_a_literal(self):
        self.carve(words(0x9003, RTS, NOP, 0xffff, RTS, 0xe007),
                   '--entry', '8c010000', '--entry', '8c010008')
        self.assertIn((8, 12, 'code', 8, 'entry'), self.regions)
        self.assertIn((0, '0x8c01000a', 'mov.w'), self.refs)
        # BSR discovers the second return after a long already covered its slot.
        self.carve(words(0xd102, 0xb002, NOP, RTS, NOP, RTS, 0xe007, 0xffff))
        self.assertIn((10, 14, 'code', 10, 'call'), self.regions)
        self.assertIn((0, '0x8c01000c', 'mov.l'), self.refs)
        self.assertNotEqual(self.regions[-1][2], 'long')

    def test_mixed_width_pool_has_one_owner(self):
        for load in (0x9004, 0x9005):
            self.carve(words(load, RTS, NOP, 0xd001, RTS, NOP, 0x1234, 0x5678))
            self.assertEqual(self.regions[-1], (12, 16, 'long', 6, '-'))

    def test_overlapping_pool_reads(self):
        # The high word of a long looks like a frame save.
        for narrow, ops in [(0, (0x9004, 0xd102)), (2, (0xd102, 0x9003))]:
            self.carve(words(*ops, RTS, NOP, 0xffff, 0xffff, 0xffff, 0x4f22, RTS, NOP))
            self.assertIn((narrow, '0x8c01000c', 'mov.w'), self.refs)
            self.assertIn((2 - narrow, '0x8c01000c', 'mov.l'), self.refs)
            self.assertNotIn(14, self.symbols)
            for pos in (12, 14):
                self.assertTrue(any(a <= pos < b and kind in ('word', 'long')
                                    for a, b, kind, _, _ in self.regions))

    def test_branch_into_a_known_pool(self):
        # Both paths from the apparent BT enter the literal loaded at +4.
        for op in (0xffff, 0x8900):
            self.carve(words(NOP, NOP, 0xd001, RTS, NOP, op, RTS, NOP),
                       '--entry', '8c010000')
            self.assertEqual(self.regions[-1], (12, 16, 'long', 0, '-'))
            self.assertNotIn(10, self.symbols)
            self.assertEqual(self.refs, [(4, '0x8c01000c', 'mov.l')])

    def test_consecutive_float_loads(self):
        # FMOV.S @R0+ twice reads at least eight bytes, unless R0 changes.
        tail = words(0xffff, 0xffff, 0x4f22, RTS, NOP)
        self.carve(words(0xc702, 0xf209, 0xf409, RTS, NOP, 0) + tail)
        self.assertIn((12, 20, 'long', 0, '-'), self.regions)
        self.assertNotIn(16, self.symbols)
        self.carve(words(0xc702, 0xf209, 0xe000, 0xf409, RTS, NOP) + tail)
        self.assertIn((12, 16, 'long', 0, '-'), self.regions)

    def test_possible_float_operand_looks_like_a_save(self):
        # R1 and its copy R2 both set FPSCR.SZ. Only the first is known.
        for lds in (0x416a, 0x426a):
            self.carve(words(0xd102, 0x6213, lds, 0xc702, RTS, 0xf208, 0, 0x10,
                             0xffff, 0xffff, 0x4f22, RTS, NOP), '--entry', '8c010000')
            kind = next(k for a, b, k, _, _ in self.regions if a <= 20 < b)
            self.assertNotEqual(kind, 'code')
            if lds == 0x416a:
                self.assertEqual(kind, 'long')

    def test_fmov_width(self):
        # The upper half of an eight-byte FMOV operand looks like a return.
        # LDS R2,FPSCR leaves SZ unknown. Only R1 has a known value.
        for lds, high, last in [(0x416a, 0, (20, 24, 'code', 20, 'boundary')),
                                (0x416a, 0x10, (12, 24, 'long', 0, '-')),
                                (0x426a, 0, (20, 24, 'unknown', None, '-'))]:
            self.carve(words(0xd102, lds, 0xc702, 0xf208, RTS, NOP, 0, high,
                             0, 0, RTS, 0x3ff0), '--entry', '8c010000')
            self.assertEqual(self.regions[-1], last)
            self.assertEqual(20 in self.symbols, last[2] == 'code')
            self.assertIn((4, '0x8c010010', 'mova'), self.refs)

    def test_mova_with_load_in_return_slot(self):
        for op, kind in [(0xe100, 'long'), (0xe000, 'unknown')]:
            # MOVA points at +8. The second variant overwrites R0 before FMOV.S.
            self.carve(words(0xc701, op, RTS, 0xf208, 0xffff, 0xffff))
            self.assertEqual(self.regions[-1][2], kind)
            self.assertEqual(self.refs, [(0, '0x8c010008', 'mova')])

    def test_mova_across_a_direct_branch(self):
        # Only the slot can use this MOVA. A later FMOV.S proves nothing.
        for branch in (0xa002, 0xb002):
            for slot, kind in [(0xf308, 'long'), (0xf309, 'long'), (NOP, 'unknown')]:
                self.carve(words(0xc703, branch, slot, 0xf308, NOP, RTS, NOP,
                                 0, 0xffff, 0xffff))
                self.assertEqual(self.regions[-1][2], kind)

    def test_calls_in_both_directions(self):
        self.carve(words(0xb002, NOP, RTS, NOP, 0xbffa, NOP, RTS, NOP),
                   '--entry', '8c010000')
        self.assertEqual(self.regions, [(0, 8, 'code', 0, 'entry'),
                                        (8, 16, 'code', 8, 'call')])
        self.assertEqual(self.refs, [(0, '0x8c010008', 'call'), (8, '0x8c010000', 'call')])
        self.assertEqual(self.units, [0])

    def test_indirect_call(self):
        # MOV.L @pool,R1 / MOV R1,R2 / ADD #-2,R2 / JSR @R2
        for high in [0x0c01, 0x8c01, 0xac01]:
            self.carve(words(0xd103, 0x6213, 0x72fe, 0x420b, NOP, RTS, NOP, 0xffff,
                             0x16, high, RTS, NOP))
            self.assertEqual(self.regions[-1], (20, 24, 'code', 20, 'call'))
            self.assertIn((6, f'0x{high:04x}0014', 'call'), self.refs)
            self.assertIn((16, f'0x{high:04x}0016', 'pointer'), self.refs)

    def test_indirect_call_at_a_join(self):
        # The taken path skips the second load. It reaches JSR first via BT
        # or last via two NOPs and a backward BRA.
        pool = words(32, 0x8c01, 36, 0x8c01, RTS, NOP, RTS, NOP)
        for branch, path in [(0x8900, words(0xffff) * 4),
                             (0x8904, words(NOP, NOP, 0xaff8, NOP)),
                             (NOP, words(0xffff) * 4)]:
            head = words(0xd105, branch, 0xd105, 0x410b, NOP, RTS, NOP)
            self.carve(head + path + words(0xffff) + pool)
            target = '0x8c010024' if branch == NOP else 'R1'
            self.assertIn((6, target, 'call'), self.refs)
            self.assertEqual(any(r[4] == 'call' for r in self.regions), branch == NOP)

    def test_discarded_call_cannot_seed_a_neighbor(self):
        # The backward BRA reaches BSRF before or after its first visit.
        for bt in (0x8904, 0x8903):
            self.carve(words(bt, 0xd104, 0x0103, NOP, RTS, NOP, NOP, 0xaff9, NOP,
                             0xffff, 20, 0, 0xffff, 0xffff, RTS, NOP, RTS, NOP),
                       '--entry', '8c010000')
            self.assertIn((4, 'R1', 'call'), self.refs)
            self.assertNotIn(28, self.symbols)
            self.assertNotIn(32, self.symbols)

    def test_discarded_jump_cannot_supply_a_pointer(self):
        # Only MOV.W still reads +24 once the branch into BRAF is known.
        self.carve(words(0xd104, 0x0123, NOP, 0x4f22, 0x9006, 0xaffa, 0x4f26, 0xd002,
                         RTS, NOP, 8, 0, 28, 0x8c01, RTS, NOP))
        self.assertIn((2, 'R1', 'jump'), self.refs)
        self.assertNotIn((24, '0x8c01001c', 'pointer'), self.refs)
        self.assertNotIn(28, self.symbols)

    def test_shared_call_stub(self):
        # The BSR enters at +2, bypassing the load of R1.
        for op, dest in [(NOP, '0x8c01001c'), (0xbff7, 'R1')]:
            self.carve(words(0xd105, 0x4f22, 0x410b, NOP, 0x4f26, RTS, NOP, 0x4f22,
                             op, NOP, RTS, 0x4f26, 28, 0x8c01, RTS, NOP),
                       '--entry', '8c010000')
            self.assertIn((4, dest, 'call'), self.refs)
            self.assertIn((24, '0x8c01001c', 'pointer'), self.refs)
            if op == NOP:
                self.assertIn((28, 32, 'code', 28, 'call'), self.regions)
            else:
                self.assertIn((16, '0x8c010002', 'call'), self.refs)

    def test_pointer_evidence_requires_data(self):
        # SETT and BRA spell a P2 pointer when read as a long.
        pair = words(0x0018, 0xac01)
        leaf = words(RTS, NOP)
        self.carve(pair + words(NOP) + words(0xffff) * 9 + leaf, '--entry', '8c010000')
        self.assertNotIn(24, self.symbols)
        self.carve(leaf + words(0xffff) * 2 + pair + words(0xffff) * 6 + leaf,
                   '--entry', '8c010000')
        self.assertIn((8, '0xac010018', 'pointer'), self.refs)
        self.assertIn((24, 28, 'code', 24, 'pointer'), self.regions)

    def test_pointer_to_aliased_entry(self):
        for high in (0x0c01, 0x8c01, 0xac01):
            self.carve(words(0xffff, 0xffff, 8, high, 0x4f22, RTS, 0x4f26))
            self.assertIn((4, f'0x{high:04x}0008', 'pointer'), self.refs)
            self.assertEqual(self.regions[-1], (8, 14, 'code', 8, 'pointer'))

    def test_register_clobber_loses_the_call_target(self):
        self.carve(words(0xd102, 0xe100, 0x410b, NOP, RTS, NOP, 0x20, 0x8c01))
        self.assertIn((4, 'R1', 'call'), self.refs)

    def test_sr_load_can_switch_the_register_bank(self):
        # LDC and LDC.L can switch R0..R7. CMP/PL and CMP/PZ only set T.
        for op in (0x420e, 0x4207, 0x4115, 0x4111):
            self.carve(words(0xd102, op, 0x410b, NOP, RTS, NOP, 16, 0x8c01, RTS, NOP))
            target = 'R1' if op in (0x420e, 0x4207) else '0x8c010010'
            self.assertIn((4, target, 'call'), self.refs)
        # R8 has no bank, but LDC.L @R8+,SR still increments it.
        for op, target in [(0x480e, '0x8c010010'), (0x4807, 'R8')]:
            self.carve(words(0xd802, op, 0x480b, NOP, RTS, NOP, 16, 0x8c01, RTS, NOP))
            self.assertIn((4, target, 'call'), self.refs)

    def test_preserved_call_register(self):
        # Reusing a loaded address is safe across a JSR only if the ABI
        # preserves its register and the caller leaves it alone in the slot.
        for reg, slot, dest in [(10, NOP, '0x8c010014'), (10, 0xea00, 'R10'),
                                (1, NOP, 'R1')]:
            jsr = 0x400b | reg << 8
            self.carve(words(0xd003 | reg << 8, jsr, slot, jsr, NOP, RTS, NOP,
                             0xffff, 20, 0x8c01, RTS, NOP))
            self.assertIn((6, dest, 'call'), self.refs)

    def test_relative_indirect_call(self):
        # BSRF adds PC + 4 to its register.
        self.carve(words(0xd102, 0x0103, NOP, RTS, NOP, 0, 10, 0, RTS, NOP))
        self.assertIn((2, '0x8c010010', 'call'), self.refs)
        self.assertEqual(self.regions[-1], (16, 20, 'code', 16, 'call'))

    def test_relative_register_branches_constrain_the_cut(self):
        for op, kind in [(0x0123, 'jump'), (0x0103, 'call'), (0x410b, 'call')]:
            # BRAF and BSRF carry a displacement. JSR uses an absolute pointer.
            target = (24, 0x8c01) if op == 0x410b else (18, 0)
            self.carve(words(0xd102, op, NOP, RTS, NOP, 0xffff, *target,
                             RTS, NOP, 0xffff, 0xffff, RTS, NOP),
                       '--entry', '8c010000', '--entry', '8c010010')
            self.assertIn((2, '0x8c010018', kind), self.refs)
            self.assertIn(16, self.symbols)
            self.assertEqual(self.units, [0, 16, 24] if op == 0x410b else [0])

    def test_conditional_branch_and_loop(self):
        # BT/S +8. The other arm loops to the start after the ADD in its slot.
        self.carve(words(0x8d02, 0x7101, 0xaffc, 0x7201, RTS, NOP))
        self.assertEqual(self.refs, [(0, '0x8c010008', 'branch'), (4, '0x8c010000', 'branch')])
        self.assertEqual(self.regions, [(0, 12, 'code', 0, 'boundary')])

    def test_tail_call_to_a_leaf(self):
        # BRA +0 restores a saved register on the way into the leaf.
        for save, restore in [(0x4f22, 0x4f26), (0x2fe6, 0x6ef6), (0xffcb, 0xfcf9)]:
            self.carve(words(save, 0xa000, restore, RTS, NOP))
            self.assertIn((6, 10, 'code', 6, 'jump'), self.regions)
            self.assertEqual(self.units, [0])
        # The same exit through JMP @R1, with PR restored in its slot.
        self.carve(words(0x4f22, 0xd102, 0x412b, 0x4f26, RTS, NOP, 8, 0x8c01))
        self.assertIn((8, 12, 'code', 8, 'jump'), self.regions)
        # Releasing stack space can just be argument cleanup.
        self.carve(words(0x7ffc, 0xa000, 0x7f04, RTS, NOP))
        self.assertNotIn(6, self.symbols)

    def test_return_shared_by_two_paths(self):
        # One arm restores R8 in a BRA slot. The other falls through to RTS.
        self.carve(words(0x8b03, 0x2f86, 0xe001, 0xa001, 0x68f6, 0xe0ff, RTS, NOP))
        self.assertEqual(self.regions, [(0, 16, 'code', 0, 'boundary')])

    def test_jump_to_an_earlier_routine(self):
        # The routine at +12 jumps back to +8. The return at +4 separates
        # two functions. Without it the first function runs through +8.
        for op, separate in [(RTS, True), (NOP, False)]:
            self.carve(words(0xb004, NOP, op, NOP, RTS, NOP, 0xaffc, NOP))
            self.assertEqual(8 in self.symbols, separate)

    def test_branch_at_the_end_of_a_wrapper(self):
        # The BRA at +4 skips +8. Only a known callee at +16 gives
        # the walk evidence that the wrapper ends before +8.
        data = words(0xb004, NOP, 0xa004, NOP, RTS, NOP, 0xaffc, NOP, RTS, NOP)
        self.carve(data)
        self.assertNotIn(8, self.symbols)
        self.carve(data, '--entry', '8c010010')
        self.assertIn(8, self.symbols)

    def test_distant_jump_with_fallthrough(self):
        # JMP @R1 reaches +0x1010 before the other arm walks there from +16.
        head = words(0x8906, 0xd102, 0x412b, NOP, 0xffff, 0xffff, 0x1010, 0x8c01)
        self.carve(head + words(NOP) * 2048 + words(RTS, NOP))
        self.assertIn((4, '0x8c011010', 'jump'), self.refs)
        self.assertNotIn(0x1010, self.symbols)

    def test_shared_pool_constrains_the_cut(self):
        self.carve(words(0xd103, RTS, NOP, 0, 0xd201, RTS, NOP, 0, 0xffff, 0xffff))
        self.assertEqual(self.units, [0])
        self.assertIn((8, '0x8c010010', 'mov.l'), self.refs)

    def test_word_switch(self):
        # SHCASM's table at +24 uses offsets from BRAF + 4 (+18).
        # An extra plausible offset follows the last entry.
        head = words(0xe102, 0x3012, 0x890c, 0x4000, 0x6103, 0xc703, 0x001d,
                     0x0023, NOP, 0xffff, RTS, NOP)
        self.carve(head + words(2, 0xffee, 2, 0xffff, RTS, NOP))
        self.assertIn((24, 28, 'case.w', 0, '-'), self.regions)
        self.assertEqual([row for row in self.refs if row[2] == 'case'],
                         [(24, '0x8c010014', 'case'), (26, '0x8c010000', 'case')])
        for bad in [words(2), words(2, 1), words(2, 6), words(2, 0x100)]:
            self.carve(head + bad, '--entry', '8c010000')
            self.assertIn((14, 'R0', 'jump'), self.refs)
            self.assertFalse(any(row[2] == 'case' for row in self.refs))

    def test_word_load_from_a_switch_table(self):
        self.carve(words(0x930c, NOP, 0xe102, 0x3012, 0x890c, 0x4000, 0x6103, 0xc703,
                         0x001d, 0x0023, NOP, 0xffff, RTS, NOP, 2, 0xffee, 2, 0xffff, RTS, NOP))
        self.assertIn((0, '0x8c01001c', 'mov.w'), self.refs)
        self.assertIn((28, 32, 'case.w', 0, '-'), self.regions)
        self.assertEqual([r for r in self.refs if r[2] == 'case'],
                         [(28, '0x8c010018', 'case'), (30, '0x8c010004', 'case')])

    def test_long_load_overlaps_last_switch_word(self):
        # The low half of the load at +32 is the final table entry.
        self.carve(words(0xd307, NOP, 0xe103, 0x3012, 0x890c, 0x4000, 0x6103, 0xc703,
                         0x001d, 0x0023, NOP, 0xffff, RTS, NOP, 2, 0xffee, 2, 0xffff, RTS, NOP))
        self.assertIn((0, '0x8c010020', 'mov.l'), self.refs)
        self.assertIn((28, 34, 'case.w', 0, '-'), self.regions)
        self.assertIn((34, 36, 'unknown', None, '-'), self.regions)

    def test_case_return_slot_overlaps_table(self):
        # The return at +18 needs the table word itself as its slot.
        for delta in (6, 2):
            self.carve(words(0xe101, 0x3412, 0x8907, 0x4400, 0xc702, 0x004d, 0x0023,
                             NOP, 0xffff, RTS, delta, RTS, NOP), '--entry', '8c010000')
            self.assertEqual([r for r in self.refs if r[2] == 'case'],
                             [(20, '0x8c010016', 'case')] if delta == 6 else [])
            self.assertEqual((12, 'R0', 'jump') in self.refs, delta == 2)

    def test_long_switch(self):
        # R4 is already the index. MOV.W loads the count from between the slot and table.
        self.carve(words(0x9107, 0x3412, 0x890c, 0x4408, 0xc703, 0x004e, 0x0023,
                         NOP, 0xffff, 2, RTS, NOP, 4, 0, 16, 0, RTS, NOP))
        self.assertIn((24, 32, 'case.l', 0, '-'), self.regions)
        self.assertIn((24, '0x8c010014', 'case'), self.refs)
        self.assertIn((28, '0x8c010020', 'case'), self.refs)

    def test_switch_guard_and_index_must_reach_the_table(self):
        # MOVA overwrites a copy into R0. A BT to the shift checks nothing.
        for guard, copy, load, valid in [(0x890a, 0x6043, 0x000d, False),
                                         (0x89ff, 0x6143, 0x001d, False),
                                         (0x890a, 0x6143, 0x001d, True),
                                         (0x89fc, 0x6143, 0x001d, True)]:
            self.carve(words(0xe102, 0x3412, guard, 0x4400, copy, 0xc703, load, 0x0023,
                             NOP, 0xffff, RTS, NOP, 2, 10, RTS, NOP))
            self.assertEqual([r for r in self.refs if r[2] == 'case'],
                             [(24, '0x8c010014', 'case'), (26, '0x8c01001c', 'case')]
                             if valid else [])
            self.assertEqual((14, 'R0', 'jump') in self.refs, not valid)

    def test_branch_bypasses_switch_guard(self):
        # BRA enters at the count load or skips straight to the shift.
        for bra, guarded in [(0xa000, True), (0xa003, False)]:
            self.carve(words(bra, 0xe401, 0xe101, 0x3412, 0x8904, 0x4400, 0xc702, 0x004d,
                             0x0023, NOP, RTS, NOP, 0, 8, RTS, NOP), '--entry', '8c010000')
            self.assertEqual([r for r in self.refs if r[2] == 'case'],
                             [(24, '0x8c010014', 'case')] if guarded else [])
            self.assertEqual((16, 'R0', 'jump') in self.refs, not guarded)

    def test_inverted_switch_guard(self):
        # BF over BRA and its slot to the shift. The table starts at BRAF + 6.
        self.carve(words(0xe102, 0x3012, 0x8b01, 0xa00b, NOP, 0x4000, 0x6103, 0xc702,
                         0x001d, 0x0023, NOP, 0, 6, 10, RTS, NOP, RTS, NOP))
        self.assertIn((24, 28, 'case.w', 0, '-'), self.regions)
        self.assertIn((24, '0x8c01001c', 'case'), self.refs)
        self.assertIn((26, '0x8c010020', 'case'), self.refs)

    def test_far_switch_default(self):
        # BF skips a MOV.L and JMP. The default must leave the dispatch.
        for load, dest, valid in [(0xd204, 36, True), (0xd104, 36, False), (0xd204, 12, False)]:
            self.carve(words(0xe102, 0x3412, 0x8b02, load, 0x422b, NOP, 0x4400, 0x6143,
                             0xc702, 0x001d, 0x0023, NOP, dest, 0x8c01, 8, 12, RTS, NOP, RTS, NOP))
            self.assertEqual(sum(kind == 'case' for _, _, kind in self.refs), 2 if valid else 0)

    def test_repeated_epilogue(self):
        restore = words(0x7f08, 0x4f26, RTS, NOP)
        data = words(0x4f22, 0x7ff8) + restore * 2
        self.carve(data)
        self.assertEqual(self.regions, [(0, 20, 'code', 0, 'boundary')])
        self.carve(data, '--entry', '8c01000c')
        self.assertEqual(self.regions[-1], (12, 20, 'code', 12, 'entry'))

    def test_repeated_epilogue_must_be_all_code(self):
        # Only a literal makes the first return look like the second.
        for literal in (0xffff, 0x4f26):
            self.carve(words(0x9001, RTS, NOP, literal, RTS, NOP, 0x4f26, RTS, NOP),
                       '--entry', '8c010000')
            self.assertIn((6, 8, 'word', 0, '-'), self.regions)
            self.assertIn((12, 18, 'code', 12, 'boundary'), self.regions)

    def test_identical_returns_load_different_words(self):
        restore = words(0x4f26, 0x9005, RTS, NOP)
        data = words(0x4f22) + restore * 2 + words(0x1234, 0xffff, 0xffff, 0xffff, 0x5678)
        for args in [(), ('--entry', '8c01000a')]:
            self.carve(data, '--entry', '8c010000', *args)
            self.assertIn((18, 20, 'word', 0, '-'), self.regions)
            self.assertIn((26, 28, 'word', 10, '-'), self.regions)
            self.assertEqual(self.refs, [(4, '0x8c010012', 'mov.w'), (12, '0x8c01001a', 'mov.w')])

    def test_a_scheduled_load_belongs_to_the_prologue(self):
        self.carve(words(RTS, NOP, 0xd101, 0x2fe6, RTS, 0x6ef6, 0xffff, 0xffff))
        self.assertEqual(self.regions[1], (4, 12, 'code', 4, 'boundary'))
        self.assertNotIn(6, self.symbols)

    def test_unreached_bytes_and_odd_data_addresses(self):
        self.carve(words(0xffff, 0xffff, 9, 0x8c01, 0xffff) + b'\xff')
        self.assertEqual(self.regions, [(0, 11, 'unknown', None, '-')])
        self.assertEqual(self.symbols, {9: 'dat_8c010009'})

    def test_mova_into_apparent_fill(self):
        for op in (NOP, 0xc701):
            self.carve(words(op, 0x6102, RTS, NOP, 0, 0, RTS, NOP),
                       '--entry', '8c010000', '--entry', '8c01000c')
            self.assertEqual((0, '0x8c010008', 'mova') in self.refs, op != NOP)
            for a, b, kind, _, _ in self.regions:
                if a < 12 and b > 8:
                    self.assertIn(kind, ('fill',) if op == NOP else ('unknown', 'word', 'long'))

    def test_pointer_into_apparent_fill(self):
        for value, target in [(0xffff, 8), (0, 8), (0, 9)]:
            load = 0x6012 if target == 8 else 0x6010  # MOV.L or MOV.B @R1,R0
            self.carve(words(0xd102, load, RTS, NOP, value, value, target, 0x8c01),
                       '--entry', '8c010000')
            self.assertIn((12, f'0x{BASE + target:08x}', 'pointer'), self.refs)
            self.assertIn((8, 12, 'unknown', None, '-'), self.regions)
            self.assertEqual(self.symbols[target], f'dat_{BASE + target:08x}')

    def test_fill_alone_is_not_code(self):
        for value in [0, NOP, 0x0900, 0xffff]:
            self.carve(words(value) * 4096)
            self.assertEqual(self.regions, [(0, 8192, 'unknown', None, '-')])
        self.carve(b'1st_read.bin' * 4096)
        self.assertFalse(self.symbols)

    def test_entry_addresses_and_delay_slots(self):
        self.carve(words(0xffff, RTS, NOP, 0xffff, RTS, NOP),
                   '--entry', '0xac010008', '--entry', '0x0c010002')
        self.assertEqual([a for a, _, _, _, why in self.regions if why == 'entry'], [2, 8])
        for value in ['8c010000', '8c010001', '8c01000c', '-2', '0x', '0x100000000']:
            self.invoke('--entry', value, self.image, status=2)
        for data in [b'\x0b', words(RTS), words(RTS, RTS), words(RTS, 0xc301)]:
            self.image.write_bytes(data)
            self.invoke('--entry', '8c010000', self.image, status=2)

    def test_slot_illegal_instructions(self):
        for slot in (0x9100, 0xd100, 0xc700, 0x420e, 0x4207):
            self.image.write_bytes(words(0xa000, slot, RTS, NOP))
            self.invoke('--entry', '8c010000', self.image, status=2)

    def test_bad_inputs_do_not_replace_work(self):
        self.image.write_bytes(b'')
        self.invoke(self.image, status=1)
        folder = self.carve(words(RTS, NOP))
        symbols = folder / 'symbols.txt'
        symbols.write_text('mine')
        self.invoke('-o', folder, self.image, status=1)
        self.assertEqual(symbols.read_text(), 'mine')
        self.invoke('--base', 'fffffffc', self.image, status=1)
        self.invoke('--base', '1001', self.image, status=2)

    def test_lds_does_not_clobber_source_register(self):
        # Direct LDS/LDC and TAS.B read Rn without modifying it; LDS.L @Rn+ advances Rn.
        for op, target in [(0x481a, '0x8c010010'), (0x482a, '0x8c010010'),
                           (0x481e, '0x8c010010'), (0x481b, '0x8c010010'),
                           (0x4816, 'R8')]:
            self.carve(words(0xd802, op, 0x482b, NOP, RTS, NOP, 16, 0x8c01, RTS, NOP),
                       '--entry', '8c010000')
            self.assertIn((4, target, 'jump'), self.refs)

    def test_sh2_big_endian_pools_and_cache_through_aliases(self):
        # Default --sh2 base is 0x06004000; 0x26004000 is its uncached mirror.
        for high in (0x0600, 0x2600):
            self.carve(be_words(0xd102, 0x410b, NOP, RTS, NOP, 0,
                                high, 0x4010, RTS, NOP), '--sh2')
            self.assertEqual(self.regions[-1], (16, 20, 'code', 16, 'call'))
            self.assertIn((2, f'0x{high:04x}4010', 'call'), self.refs)
            self.assertIn((12, f'0x{high:04x}4010', 'pointer'), self.refs)
        # Low work RAM (0x00200000) and its uncached mirror (0x20200000) also alias.
        self.carve(be_words(0xd102, 0x410b, NOP, RTS, NOP, 0,
                            0x2020, 0x0010, RTS, NOP),
                   '--sh2', base=0x00200000)
        self.assertEqual(self.regions[-1], (16, 20, 'code', 16, 'call'))
        # Flag order between --base and --sh2 must not change the base.
        out_a = self.invoke('--sh2', '--base', '06078000', self.image)
        out_b = self.invoke('--base', '06078000', '--sh2', self.image)
        self.assertEqual(out_a, out_b)
        self.assertIn('0x06078000', out_a)

    def test_sh2_rejects_sh4_only_opcodes_and_keeps_sr_unbanked(self):
        # SH-2 has no FPU, dynamic shifts, cache prefetches or banked registers.
        for bad in (0xf00c, 0xffcb, 0x410c, 0x410d, 0x0183, 0x0182, 0x016a, 0x413e):
            self.image.write_bytes(be_words(bad, RTS, NOP))
            self.invoke('--sh2', '--entry', '06004000', self.image, status=2)
        # On SH-2, LDC R2,SR changes the interrupt mask without switching R0..R7.
        # LDC.L @R1+,SR still post-increments R1.
        for op, target in [(0x420e, '0x06004010'), (0x4107, 'R1')]:
            self.carve(be_words(0xd102, op, 0x410b, NOP, RTS, NOP,
                                0x0600, 0x4010, RTS, NOP), '--sh2')
            self.assertIn((4, target, 'call'), self.refs)

    def test_sh2_delay_slot_pc_relative_loads(self):
        # On SH-2, BRA +8 sets PC to 0x06004008 + 2 in its slot: MOV.L @(2,PC)
        # reads 0x06004010 (+16), not sequential +12.
        self.carve(be_words(0xa002, 0xd102, 0xffff, 0xffff, RTS, NOP,
                            0xffff, 0xffff, 0x4f22, 0x4f22, RTS, NOP),
                   '--sh2', '--entry', '06004000')
        self.assertIn((12, 16, 'unknown', None, '-'), self.regions)
        self.assertIn((16, 20, 'long', 0, '-'), self.regions)
        self.assertIn((2, '0x06004010', 'mov.l'), self.refs)
        # MOV.W @(3,PC) in BRA +8's slot reads 0x0600400a + 6 = 0x06004010 (+16).
        self.carve(be_words(0xa002, 0x9103, 0xffff, 0xffff, RTS, NOP,
                            0xffff, 0xffff, 0x4f22, 0xffff),
                   '--sh2', '--entry', '06004000')
        self.assertIn((16, 18, 'word', 0, '-'), self.regions)
        self.assertIn((2, '0x06004010', 'mov.w'), self.refs)
        # MOVA @(2,PC) in BRA +8's slot protects +16 from being marked as fill.
        for slot, kind in [(NOP, 'fill'), (0xc702, 'unknown')]:
            self.carve(be_words(0xa002, slot, 0xffff, 0xffff, 0x6102, RTS, NOP,
                                0, 0, 0, RTS, NOP),
                       '--sh2', '--entry', '06004000', '--entry', '06004014')
            self.assertEqual((2, '0x06004010', 'mova') in self.refs, slot != NOP)
            self.assertIn((14, 20, kind, None, '-'), self.regions)
        # Resolved JSR @R1 to +16 resolves MOV.L @(2,PC) in its slot to +24.
        self.carve(be_words(0xd102, 0x410b, 0xd402, RTS, NOP, 0xffff,
                            0x0600, 0x4010, RTS, NOP, 0xffff, 0xffff,
                            0x4f22, 0x4f22),
                   '--sh2', '--entry', '06004000')
        self.assertIn((24, 28, 'long', 0, '-'), self.regions)
        self.assertIn((4, '0x06004018', 'mov.l'), self.refs)
        # Unknown transfer targets accept the SH-2 slot but leave it unresolved.
        self.carve(be_words(RTS, 0xd101, 0xffff, 0xffff, 0x1234, 0x5678),
                   '--sh2', '--entry', '06004000')
        self.assertEqual(self.regions, [(0, 4, 'code', 0, 'entry'),
                                        (4, 12, 'unknown', None, '-')])
        self.assertEqual(self.refs, [])

    def test_sh2_macsave_frame_and_big_endian_switch(self):
        # STS.L MACL,@-R15 / LDS.L @R15+,MACL acts as a frame save/restore.
        self.carve(be_words(0x4f12, 0xa000, 0x4f16, RTS, NOP), '--sh2')
        self.assertIn((6, 10, 'code', 6, 'jump'), self.regions)
        restore = be_words(0x7f08, 0x4f16, 0x4f26, RTS, NOP)
        self.carve(be_words(0x4f22, 0x4f12, 0x7ff8) + restore * 2, '--sh2')
        self.assertEqual(self.regions, [(0, 26, 'code', 0, 'boundary')])
        # Big-endian word and long BRAF switch tables.
        self.carve(be_words(0xe102, 0x3012, 0x890b, 0x4000, 0x6103, 0xc702,
                            0x001d, 0x0023, NOP, 0, 6, 10, RTS, NOP, RTS, NOP),
                   '--sh2')
        self.assertIn((20, 24, 'case.w', 0, '-'), self.regions)
        self.assertIn((20, '0x06004018', 'case'), self.refs)
        self.assertIn((22, '0x0600401c', 'case'), self.refs)
        self.carve(be_words(0x9106, 0x3412, 0x890c, 0x4408, 0xc702, 0x004e,
                            0x0023, NOP, 2, 0, 0, 12, 0, 16, RTS, NOP, RTS, NOP),
                   '--sh2')
        self.assertIn((20, 28, 'case.l', 0, '-'), self.regions)
        self.assertIn((20, '0x0600401c', 'case'), self.refs)
        self.assertIn((24, '0x06004020', 'case'), self.refs)

    def test_pointer_table_at_image_base(self):
        # At 0x06078000, 0x06078008 decodes as MUL.L R0,R6 + MOV.B R0,@(8,R0),
        # so offset 0 is otherwise a plausible basic block into the first entry.
        img = be_words(
            0x0607, 0x8008, 0x0607, 0x8010,
            0x4f22, 0x4f26, RTS, NOP,
            0x4f22, 0x4f26, RTS, NOP,
        )
        self.carve(img, '--sh2', base=0x06078000)
        self.assertEqual(self.regions[0], (0, 8, 'unknown', None, '-'))
        self.assertIn((8, 16, 'code', 8, 'pointer'), self.regions)
        self.assertIn((16, 24, 'code', 16, 'pointer'), self.regions)

    def test_switch_count_in_call_slot_is_rejected(self):
        # BSR runs after its delay slot, so the callee may overwrite R1 before CMP/HS.
        self.carve(words(0xb00a, 0xe102, 0x3012, 0x8909, 0x4000, 0x6103, 0xc702,
                         0x001d, 0x0023, NOP, 0xffff, 2, 6, RTS, NOP, RTS, NOP),
                   '--entry', '8c010000')
        self.assertIn((16, 'R0', 'jump'), self.refs)
        self.assertFalse(any(kind == 'case' for _, _, kind in self.refs))

    def test_uncertain_float_upper_word_is_not_fill(self):
        # With FPSCR.SZ unknown, the second longword after MOVA + FMOV must not become fill.
        self.carve(words(0xc701, 0xf208, RTS, NOP, 0, 0, 0, 0, RTS, NOP),
                   '--entry', '8c010000', '--entry', '8c010010')
        self.assertIn((8, 12, 'long', 0, '-'), self.regions)
        self.assertIn((12, 16, 'unknown', None, '-'), self.regions)

    def test_backward_tail_call_to_offset_zero(self):
        self.carve(words(RTS, NOP, 0xaffc, NOP), '--entry', '8c010004')
        self.assertEqual(self.regions, [(0, 4, 'code', 0, 'jump'),
                                        (4, 8, 'code', 4, 'entry')])

    def test_backward_slot_reference_includes_lower_endpoint_in_split(self):
        # BRA to base - 2 sets PC to base in its slot; MOVA @(0,PC) ties +6 back to +0.
        self.carve(be_words(0xffff, 0xffff, 0xaffb, 0xc700),
                   '--sh2', '--entry', '06004004')
        self.assertEqual(self.units, [0])

    def test_withdrawn_pointer_to_odd_trailing_byte_leaves_no_symbol(self):
        # 0x0c120014 at +12 names the trailing byte +20 until AFTER claims +12..+20 as code.
        data = (words(0x4f22, 0x2fe6, 0x6ef6, 0x4f26, RTS, NOP,
                      0x0014, 0x0c12, RTS, NOP) + b'\xff')
        self.carve(data, '--entry', '8c120000', base=0x8c120000)
        self.assertIn((12, 20, 'code', 12, 'boundary'), self.regions)
        self.assertNotIn(20, self.symbols)

    def test_unreachable_inverted_switch_guard_is_rejected(self):
        # BRA skips an unreached inverted guard directly to the shift at +12.
        self.carve(words(0xa004, NOP, 0xe102, 0x3012, 0x8b01, 0xa00b, NOP,
                         0x4000, 0x6103, 0xc702, 0x001d, 0x0023, NOP, 0,
                         6, 10, RTS, NOP, RTS, NOP), '--entry', '8c010000')
        self.assertIn((22, 'R0', 'jump'), self.refs)
        self.assertFalse(any(kind == 'case' for _, _, kind in self.refs))

    def test_float_load_ignores_data_word_matching_fmov(self):
        # +0 claims +10 (0xf008) as WORD; pointer-seeded +6 falls into MOVA at +8.
        self.carve(words(0x9103, RTS, NOP, 0x8901, 0xc703, 0xf008, RTS, NOP,
                         6, 0x8c01, 0xffff, 0xffff, 0x4f22, 0x4f22),
                   '--entry', '8c010000')
        self.assertIn((10, 12, 'word', 0, '-'), self.regions)
        self.assertNotIn((24, 28, 'long', 6, '-'), self.regions)

    def test_conditional_sh2_slot_load_with_converging_longword_pc(self):
        # At +2, BT/S +1 has slot PCs base + 8 and base + 10, which both round to base + 8.
        self.carve(be_words(NOP, 0x8d01, 0xd102, NOP, RTS, NOP,
                            0xffff, 0xffff, 0x4f22, 0x4f22),
                   '--sh2', '--entry', '06004000')
        self.assertIn((16, 20, 'long', 0, '-'), self.regions)
        self.assertEqual([r for r in self.refs if r[2] == 'mov.l'],
                         [(4, '0x06004010', 'mov.l')])
        # MOV.W @(2,PC) at +4 does not round, so it records both taken (+14) and fallthrough (+12).
        self.carve(be_words(NOP, 0x8d01, 0x9102, NOP, RTS, NOP,
                            0x4f22, 0x4f22, 0xffff),
                   '--sh2', '--entry', '06004000')
        self.assertIn((12, 16, 'word', 0, '-'), self.regions)
        self.assertEqual([r for r in self.refs if r[2] == 'mov.w'],
                         [(4, '0x0600400e', 'mov.w'), (4, '0x0600400c', 'mov.w')])

    def test_float_load_discards_misaligned_cursor_without_dropping_aligned_quadword(self):
        # Load 1 (@R0+, SZ unknown -> +4 or +8), Load 2 (@R0+, SZ=0 -> +8 or +12),
        # Load 3 (@R0, SZ=1 -> +8 reaches +16 while misaligned +12 is discarded).
        data = words(
            0xc707,        # +0:  MOVA @(7,PC),R0 -> +32
            0xf209,        # +2:  FMOV.S @R0+,FR2
            0xe100,        # +4:  MOV #0,R1
            0x416a,        # +6:  LDS R1,FPSCR (SZ=0)
            0xf309,        # +8:  FMOV.S @R0+,FR3
            0xf3fd,        # +10: FSCHG (SZ=1)
            0xf408,        # +12: FMOV @R0,DR4
            RTS, NOP,      # +14..+18
            0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
            0, 0, 0, 0, 0, 0, 0, 0,
            RTS, NOP,
        )
        self.carve(data, '--entry', '8c010000', '--entry', '8c010030')
        self.assertIn((32, 48, 'long', 0, '-'), self.regions)

    def test_word_literal_matching_push_does_not_hide_following_prologue(self):
        # Sparse block at +1024 (no RTS/JSR, <16 code words): +1032 is WORD 0x2fe6,
        # and pointer-backed +1034 needs prologue() to trace in a non-dense block.
        head = words(RTS, NOP, 0, 0, 1034, 0x8c01).ljust(1024, b'\xff')
        tail = words(0x9102, 0xaffd, NOP, 0xffff, 0x2fe6, 0x2fe6, 0x412b, NOP)
        self.carve(head + tail, '--entry', '8c010000', '--entry', '8c010400')
        self.assertIn((1032, 1034, 'word', 1024, '-'), self.regions)
        self.assertIn((1034, 1040, 'code', 1034, 'pointer'), self.regions)

    def test_alias_lookup_across_region_boundary(self):
        # 8-byte SH-2 image at 0x1ffffffc spans into 0x20000000..0x20000003.
        data = be_words(0x0000, 0x0000, RTS, NOP)
        self.image.write_bytes(data)
        out = self.invoke('--sh2', '--base', '1ffffffc', '--entry', '0x00000000', self.image)
        self.assertIn('0x20000000  0x20000004  code     0x20000000  entry', out)

    def test_mova_targeting_odd_final_byte_stays_in_split(self):
        # 9-byte image: MOVA @(1,PC),R0 at +0 addresses byte +8, keeping +0..+9 in one unit.
        self.carve(words(0xc701, RTS, NOP, 0xffff) + b'\x2a', '--entry', '8c010000')
        self.assertEqual(self.units, [0])
        splits = rows(self.root / f'part{self.run_number}' / 'splits.txt')
        self.assertEqual(len(splits), 1)


if __name__ == '__main__':
    if len(sys.argv) > 1:
        KODACHI = Path(sys.argv.pop(1))
    unittest.main()
