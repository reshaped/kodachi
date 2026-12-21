"""Small synthetic inputs exercise the boundary between an archive and a build."""

from contextlib import redirect_stderr
import hashlib
import io
from pathlib import Path
import struct
import sys
import tarfile
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import extract
from pe import Image, addresses, quote


def executable():
    # Two file-backed words followed by eight zero-filled bytes in memory.
    data = bytearray(256)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 60, 64)
    struct.pack_into('<4sHH12xH', data, 64, b'PE\0\0', 0x14c, 1, 32)
    struct.pack_into('<H26xI', data, 88, 0x10b, 0x400000)
    struct.pack_into('<4I', data, 128, 16, 0x1000, 8, 200)
    data[200:208] = b'abc\0last'
    return bytes(data)


class Addresses(unittest.TestCase):
    def test_release_columns(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / 'tables.txt'
            rows = 'RVA r10 r26\n[shc]\nlabel 1080 1090\nextra - 1100\n[shctil]\nlabel 2100 2120\n'
            path.write_text(rows)
            self.assertEqual(addresses(path, 'shc', 'r10', 0x400000), {'label': 0x401080})
            self.assertEqual(addresses(path, 'shctil', 'r26', 0x400000), {'label': 0x402120})
            path.write_text(rows + 'label 3100 3120\n')
            with self.assertRaisesRegex(ValueError, 'repeated'):
                addresses(path, 'shctil', 'r26', 0x400000)

    def test_virtual_tail(self):
        image = Image(executable())
        self.assertEqual(image.cstring(0x401000), b'abc')
        self.assertEqual(image.u32(0x401004), 0x7473616c)
        self.assertTrue(image.zero_filled(0x401008))
        self.assertFalse(image.zero_filled(0x401010))
        with self.assertRaisesRegex(ValueError, 'unterminated'):
            image.cstring(0x401004)
        with self.assertRaisesRegex(ValueError, 'boundary'):
            image.u32(0x401005)
        with self.assertRaisesRegex(ValueError, 'no file data'):
            image.offset(0x401008)

    def test_truncated_image(self):
        for length in (0, 63, 87, 119, 159, 207):
            with self.assertRaises(ValueError):
                Image(executable()[:length])

    def test_octal_escapes(self):
        self.assertEqual(quote(b'"\\??/\x807'), r'"\042\134\077\077/\2007"')


class Release(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.files = {'shc.exe': executable(), 'shcerr.msg': b'error', 'shcerr.off': b'offset'}
        self.expected = {name: hashlib.sha256(data).hexdigest() for name, data in self.files.items()}

    def read(self):
        return extract.originals(self.root, 'v5.1r13', self.expected)

    def archive(self):
        output = io.BytesIO()
        with tarfile.open(fileobj=output, mode='w:gz') as tar:
            for name, data in self.files.items():
                entry = tarfile.TarInfo('bin/' + name.upper())
                entry.size = len(data)
                tar.addfile(entry, io.BytesIO(data))
        return output.getvalue()

    def test_archive(self):
        archive = self.root / 'shc-v5.1r13.tar.gz'
        archive.write_bytes(self.archive())
        self.assertEqual(self.read(), self.files)
        self.assertEqual(list(self.root.iterdir()), [archive])

    def test_download_and_reuse(self):
        data = self.archive()
        cached = self.root / 'orig' / 'shc-v5.1r13.tar.gz'
        sums = self.root / 'archives.sha256'
        sums.write_text(f'{hashlib.sha256(data).hexdigest()}  {cached.name}\n')
        with patch.multiple(extract, ROOT=self.root, ARCHIVES=sums), redirect_stderr(io.StringIO()):
            with patch.object(extract, 'urlopen', return_value=io.BytesIO(data)) as request:
                for _ in range(2):
                    self.assertEqual(extract.originals(None, 'v5.1r13', self.expected), self.files)
                request.assert_called_once()
                self.assertEqual(request.call_args.args[0], f'{extract.DOWNLOAD}/{cached.name}')
                self.assertEqual(cached.read_bytes(), data)

    def test_failed_download_leaves_no_archive(self):
        cached = self.root / 'orig' / 'shc-v5.1r13.tar.gz'
        with patch.object(extract, 'ROOT', self.root), redirect_stderr(io.StringIO()):
            with patch.object(extract, 'urlopen', side_effect=[OSError('offline'), io.BytesIO(b'partial')]):
                for error in ('offline', 'SHA-256'):
                    with self.assertRaisesRegex(ValueError, error):
                        extract.originals(None, 'v5.1r13', self.expected)
                    self.assertFalse(cached.exists())

    def test_local_inputs_stay_offline(self):
        with patch.object(extract, 'ROOT', self.root), patch.object(extract, 'urlopen') as request:
            with self.assertRaisesRegex(ValueError, 'expected'):
                extract.originals(self.root / 'missing', 'v5.1r13', self.expected)
            with self.assertRaisesRegex(ValueError, 'missing shc.exe'):
                self.read()
            cache = self.root / 'orig'
            cache.mkdir()
            (cache / 'SHC.EXE').write_bytes(executable())
            self.assertEqual(extract.originals(None, 'v5.1r13', self.expected), {'shc.exe': executable()})
            (cache / 'shc-v5.1r13.tar.gz').write_bytes(b'broken')
            with self.assertRaises(tarfile.ReadError):
                extract.originals(None, 'v5.1r13', self.expected)
            request.assert_not_called()

    def test_ambiguous_archive(self):
        with tarfile.open(self.root / 'shc-v5.1r13.tar.gz', 'w:gz') as tar:
            for name in ('bin/SHC.EXE', 'backup/shc.exe'):
                entry = tarfile.TarInfo(name)
                entry.size = len(executable())
                tar.addfile(entry, io.BytesIO(executable()))
        with self.assertRaisesRegex(ValueError, 'duplicate shc.exe'):
            self.read()

    def test_missing_mixed_and_incomplete_inputs(self):
        with self.assertRaisesRegex(ValueError, 'missing shc.exe'):
            self.read()
        directory = self.root / 'v5.1r13'
        directory.mkdir()
        driver = directory / 'SHC.EXE'
        driver.write_bytes(b'wrong release')
        with self.assertRaisesRegex(ValueError, 'does not match'):
            self.read()
        driver.write_bytes(executable())
        self.assertEqual(self.read(), {'shc.exe': executable()})
        (directory / 'shcerr.off').write_bytes(self.files['shcerr.off'])
        with self.assertRaisesRegex(ValueError, 'supply both'):
            self.read()

    def test_incremental_install(self):
        build = self.root / 'build'
        build.mkdir()
        stage = self.root / 'stage'
        stage.mkdir()
        stamp = build / '.import'
        header = Path('include/shc/tables.inc')
        (stage / header.parent).mkdir(parents=True)

        def install(text):
            (stage / header).write_text(text)
            extract.install(stage, build)
            self.assertEqual((build / header).read_text(), text)
            return stamp.stat().st_mtime_ns

        first = install('first')
        self.assertEqual(install('first'), first)
        install('second')

    def test_retired_outputs(self):
        build = self.root / 'build'
        build.mkdir()
        stage = self.root / 'stage'
        (stage / 'include/shc').mkdir(parents=True)
        retired = ('include/shc/old.inc', 'shcpperr.msg', 'shcpperr.off')
        for name in retired:
            (stage / name).write_text('old')
        extract.install(stage, build)
        unrelated = ('include/shc/local.inc', 'shc', 'local.o')
        for name in unrelated:
            (build / name).write_text('keep')
        (stage / 'include/shc/new.h').write_text('new')
        extract.install(stage, build)
        for name in retired:
            self.assertFalse((build / name).exists())
        for name in unrelated:
            self.assertEqual((build / name).read_text(), 'keep')

    def test_invalid_inventory(self):
        build = self.root / 'build'
        build.mkdir()
        stage = self.root / 'stage'
        stage.mkdir()
        (build / 'include').symlink_to(self.root, target_is_directory=True)
        for name in ('../outside', 'obj/main.o', 'include/shc/outside.h'):
            (build / '.import').write_text(name + '\n')
            with self.assertRaisesRegex(ValueError, 'invalid generated path'):
                extract.install(stage, build)


if __name__ == '__main__':
    unittest.main()
