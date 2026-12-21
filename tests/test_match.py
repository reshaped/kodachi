"""Check the recipe index and link a tiny, synthetic Windows function."""

import argparse
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
from pathlib import Path
from struct import pack_into
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import extract
import match
import vc4_names
from match_coff import Executable, Object


class Recipes(unittest.TestCase):
    def test_inventory(self):
        releases = extract.releases()
        files = list(match.targets(releases, 'all', None))
        self.assertEqual(len(files), 113)
        images = set()
        count = 0
        for path in match.MAPS.glob('*.txt'):
            program = match.Program(path.stem)
            root = match.ROOT / 'src' / program.name
            sources = set(program.names)
            for release, functions in program.functions.items():
                images.add(releases[release][1][program.name + '.exe'])
                count += len(functions)
                end = 0
                for start, size in sorted({(f.start, f.size) for f in functions.values()}):
                    self.assertGreaterEqual(start, end)
                    self.assertGreater(size, 0)
                    end = start + size
                for fn in functions.values():
                    sources.add(fn.recipe.source)
                    self.assertIn(fn.recipe.variant, match.DEFINES)
            for source in sources:
                self.assertTrue((root / source).is_file(), source)
        self.assertEqual(count, 36981)
        self.assertEqual(len(images), 103)
        self.assertEqual(images, {digest for _, _, _, digest in files})

    def test_shared_recipe(self):
        fn = match.Program('shc').functions['r01']['init_driver']
        self.assertEqual((fn.start, fn.size), (0x1df0, 10))
        self.assertEqual(fn.recipe.source, 'driver/driver_main.c')
        self.assertEqual(fn.recipe.flags[-2:], ['/DSHC_R32', '/DSHC_R03'])

    def test_narrow_parameters(self):
        marked = match.Program('shc').old_style
        self.assertIn('record_stage_time', marked)
        source = 'void SHC_CDECL record_stage_time(short phase)'
        header = vc4_names.restore(source + ';', marked, True)
        self.assertEqual(header.replace(' ', ''), 'voidSHC_CDECLrecord_stage_time(int);')
        body = vc4_names.restore(source + '\n{\n}', marked, False)
        self.assertEqual(body, 'void SHC_CDECL record_stage_time(phase)\nshort phase;\n{\n}')
        self.assertEqual(vc4_names.restore(source + '\n{\n}', set(), False), source + '\n{\n}')
        pointers = 'void SHC_CDECL f(unsigned short *ptr, char value);'
        self.assertEqual(vc4_names.restore(pointers, {'f'}, True).replace(' ', ''),
                         'voidSHC_CDECLf(unsignedshort*,int);')

    def test_shared_declaration_count(self):
        text = ('#if SHC_RELEASE == 5010\n'
                'void SHC_CDECL f(unsigned short code);\n'
                '#else\n'
                'void SHC_CDECL f(int code);\n'
                '#endif\n')
        # A single insertion point applies the count to both releases.
        result = vc4_names.restore(text, {'f'}, True)
        self.assertEqual(result.replace(' ', ''), 'voidSHC_CDECLf(int);\n')
        self.assertIn('#else', vc4_names.restore(text, set(), True))

    def test_repeated_image(self):
        # The alias still needs a hash check. A failed build must stay failed
        # across all aliases, without trying to create its work directory twice.
        with TemporaryDirectory() as tmp:
            args = argparse.Namespace(release='all', program='cnvs', function=None,
                                      msvc='vc40', jobs=1, shc=Path(tmp))
            files = {'cnvs.exe': sha256(executable()).hexdigest()}
            versions = {}
            for revision in ('r10', 'r26'):
                version = 'v5.0' + revision
                versions[revision] = (version, files)
                folder = args.shc / version
                folder.mkdir()
                (folder / 'cnvs.exe').write_bytes(executable())
            out = StringIO()
            with patch.object(extract, 'generate') as generate, redirect_stdout(out), redirect_stderr(out):
                with patch.object(match, 'verify', side_effect=ValueError('bad function')):
                    with self.assertRaisesRegex(ValueError, 'r10/cnvs.exe, r26/cnvs.exe'):
                        match.run(args, versions)
                generate.assert_called_once()
                self.assertNotIn('matched', out.getvalue())
                (folder / 'cnvs.exe').write_bytes(b'changed')
                with patch.object(match, 'verify'):
                    with self.assertRaisesRegex(ValueError, 'does not match'):
                        match.run(args, versions)


def executable():
    data = bytearray(512)
    data[:2] = b'MZ'
    pack_into('<I', data, 60, 64)
    pack_into('<4sHH12xH', data, 64, b'PE\0\0', 0x14c, 1, 224)
    pack_into('<H26xI', data, 88, 0x10b, 0x400000)
    pack_into('<II', data, 88 + 96 + 5 * 8, 0x1040, 12)
    pack_into('<8s4I', data, 312, b'.text', 128, 0x1000, 128, 384)
    # push address+2, call target, ret
    pack_into('<BIBIB', data, 384, 0x68, 0x401032, 0xe8, 0x20 - 10, 0xc3)
    pack_into('<IIHH', data, 448, 0x1000, 12, 0x3001, 0)
    return data


def object_file():
    data = bytearray(150)
    pack_into('<HH4xII', data, 0, 0x14c, 1, 92, 3)
    pack_into('<8s8xIII4xH', data, 20, b'.text', 12, 60, 72, 2)
    pack_into('<BIBIBB', data, 60, 0x68, 2, 0xe8, 0, 0xc3, 0x90)
    pack_into('<IIHIIH', data, 72, 1, 1, 6, 6, 2, 20)
    pack_into('<8sIhHBB', data, 92, b'_main', 0, 1, 0x20, 2, 0)
    pack_into('<8s', data, 110, b'_address')
    pack_into('<8s', data, 128, b'_target')
    return data


class Link(unittest.TestCase):
    def setUp(self):
        self.exe = executable()
        self.obj = object_file()
        self.symbols = {'_address': 0x1030, '_target': 0x1020}

    def check(self):
        fn = match.Function('main', 0x1000, 11, None)
        Object(self.obj).compare(fn, Executable(self.exe), self.symbols)

    def test_exact(self):
        self.check()

    def test_instructions(self):
        self.obj[70] ^= 1
        with self.assertRaisesRegex(ValueError, 'expected c3'):
            self.check()

    def test_padding(self):
        self.obj[71] = 0xc3
        with self.assertRaisesRegex(ValueError, 'padding'):
            self.check()

    def test_relocation_targets(self):
        for symbol in self.symbols:
            self.symbols[symbol] += 1
            with self.assertRaisesRegex(ValueError, 'expected'):
                self.check()
            self.symbols[symbol] -= 1
        del self.symbols['_target']
        with self.assertRaisesRegex(ValueError, 'unknown _target'):
            self.check()

    def test_loader_fixup(self):
        self.exe[456] = 2
        with self.assertRaisesRegex(ValueError, 'base relocations'):
            self.check()

    def test_pooled_literal(self):
        # Replace _address with a private literal in a second COFF section.
        self.obj[60:60] = bytes(40)
        pack_into('<H4xI', self.obj, 2, 2, 132)
        pack_into('<II', self.obj, 40, 100, 112)
        pack_into('<8s8xII', self.obj, 60, b'.rdata', 4, len(self.obj))
        pack_into('<8sIh', self.obj, 150, b'$SG123', 0, 2)
        self.obj.extend(b'abc\0')
        self.exe[432:436] = b'abc\0'
        self.check()
        self.obj[-2] ^= 1
        with self.assertRaisesRegex(ValueError, 'literal differs'):
            self.check()


if __name__ == '__main__':
    unittest.main()
