"""scripts/pack_android.py's swap of a rewritten module into a pack (the phone's packer updates the user's pack in place): the module's files go in from its
staging folder by rename and its key file comes last, so a pack stopped before the key is written has a module without a key, which the launcher refuses.
Also: the check of the modules' builds against every build row of the profile."""
import contextlib
import hashlib
import io
import os
import sys
import tempfile
import unittest
from unittest import mock
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'scripts'))
import pack_android   # noqa: E402


class Swap(unittest.TestCase):
    def test_swap_in_replaces_files_and_writes_the_key_last(self):
        with tempfile.TemporaryDirectory() as d:
            out = Path(d)
            (out / 'main.patched.bin').write_bytes(b'old'); (out / 'main.fixups.tsv').write_text('old\n')
            st = pack_android.staging(out, 'main'); st.mkdir()
            (st / 'main.patched.bin').write_bytes(b'new'); (st / 'main.fixups.tsv').write_text('new\n'); (st / 'build_src.sha256').write_text('x\n')
            seen = []
            real = os.replace
            def spy(a, b): seen.append(Path(b).name); real(a, b)
            pack_android.os.replace = spy
            try: pack_android.swap_in(out, 'main', 'k target=android')
            finally: pack_android.os.replace = real
            self.assertEqual(seen[-1], 'main.android.key', 'the key must go in last')
            self.assertEqual((out / 'main.patched.bin').read_bytes(), b'new')
            self.assertEqual((out / 'main.fixups.tsv').read_text(), 'new\n')
            self.assertEqual((out / 'main.android.key').read_text(), 'k target=android\n')
            self.assertFalse(st.exists())


class Builds(unittest.TestCase):
    def test_every_build_row_counts(self):
        class G:   # a profile with an update's row and the base's, as dm/games/game.py builds() gives them
            def builds(self): return {'v131072': {'display': 'unknown', 'main': 'aa', 'sdk': 'bb'}, 'v0': {'display': 'unknown', 'main': 'cc', 'sdk': 'dd'}}
        self.assertEqual(pack_android.unregistered(G(), {'main': 'aa', 'sdk': 'bb'}), {}, 'the update, named by the first row')
        self.assertEqual(pack_android.unregistered(G(), {'main': 'cc', 'sdk': 'dd'}), {}, 'the base, named by the last row')
        self.assertEqual(pack_android.unregistered(G(), {'main': 'ee', 'subsdk0': 'ff'}), {'main': ['aa', 'cc']}, 'an unknown main; a module no row names is not listed')


class Progress(unittest.TestCase):
    """The phone's rewrite step: a tool run in process passes its progress lines on, placed in the module's share of the step's 1000 (Prepare's bar)"""
    def test_run_in_process_passes_progress_on_in_the_module_share(self):
        import io
        with tempfile.TemporaryDirectory() as d:
            tool = Path(d) / 'tool.py'
            tool.write_text("print('working')\nprint('progress 0 1000 load')\nprint('progress 500 1000 x18', flush=True)\nprint('progress 1000 1000 write')\n")
            out, real = io.StringIO(), sys.stdout
            sys.stdout = out
            try: rc = pack_android.run_in_process(tool, [], {}, Path(d) / 'tool.log', (200, 600))
            finally: sys.stdout = real
            self.assertEqual(rc, 0)
            self.assertEqual(out.getvalue().splitlines(), ['progress 200 1000 code', 'progress 500 1000 code', 'progress 800 1000 code'])
            self.assertIn('working', (Path(d) / 'tool.log').read_text())
            self.assertIn('progress 500 1000 x18', (Path(d) / 'tool.log').read_text(), 'the tool\'s own log keeps its lines')

    def test_nso_text_size(self):
        with tempfile.TemporaryDirectory() as d:
            f = Path(d) / 'main'
            f.write_bytes(b'NSO0' + bytes(0x14) + (0x123400).to_bytes(4, 'little') + bytes(0x80))
            self.assertEqual(pack_android.nso_text_size(f), 0x123400)
            f.write_bytes(b'NOPE' + bytes(0x40))
            self.assertEqual(pack_android.nso_text_size(f), 0)


class CodeMods(unittest.TestCase):
    def setUp(self):
        from dm.tools.tests.test_android_discovery import module
        from dm.tools.tests.test_nup import dump, VER
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.game = self.root / 'Game'
        dump(self.game)
        self.exe = self.game / f'updates/{VER}/exefs'
        for name in ('main', 'sdk'):
            (self.exe / name).write_bytes(module(name))
        self.raw = (self.exe / 'main').read_bytes()
        self.payload = self.root / (self.raw[0x40:0x60].hex() + '.ips')
        self.digest = hashlib.sha256(self.raw).hexdigest()
        self.guard = Path(str(self.payload) + '.sha256')
        self.guard.write_text(self.digest)
        self.payload.write_bytes(b'PATCH' + bytes.fromhex('002100 0001 ff') + b'EOF')

    def pack(self, dest, *args):
        argv = ['pack_android.py', str(self.game), '--out', str(dest), '--in-process', *map(str, args)]
        with mock.patch.object(sys, 'argv', argv), contextlib.redirect_stdout(io.StringIO()):
            pack_android.main()

    def test_real_rewrite_with_each_patch_format_and_replacement(self):
        normal = self.root / 'normal'
        self.pack(normal, '--no-shaders')
        ver = pack_android.VK_PREFIX + pack_android.vk_chain()
        lib = normal / 'shaders' / ver
        lib.mkdir(parents=True)
        g = pack_android.game.load('040074A01BF12000')
        header = bytearray(72)
        header[40:56] = g.id.encode()
        inputs = pack_android.dmsh_chain.inputs(g).encode()
        header[56:56+len(inputs)] = inputs
        (lib / pack_android.VK_LIB).write_bytes(header)
        (lib / 'source-programs.tsv').write_bytes(b'programs')
        snapshot = lambda d: {p.relative_to(d): p.read_bytes() for p in d.rglob('*') if p.is_file()}
        before = snapshot(normal)
        rep = self.root / 'main'
        replacement = bytearray(self.raw)
        replacement[0x2100] = 0xff
        rep.write_bytes(replacement)
        Path(str(rep) + '.sha256').write_text(self.digest)
        patch32 = self.payload.with_suffix('.ips32')
        patch32.write_bytes(b'IPS32' + bytes.fromhex('00002100 0000 0001 ff') + b'EEOF')
        Path(str(patch32) + '.sha256').write_text(self.digest)
        outputs = []
        for i, (option, path) in enumerate([('--mod-patches', self.payload), ('--mod-patches', patch32), ('--mod-exefs', rep)]):
            variant = self.root / f'variant-{i}'
            self.pack(variant, '--modules', 'main,sdk', option, f'main={path}', '--shader-cache', normal / 'shaders')
            outputs.append((variant / 'main.patched.bin').read_bytes())
            self.assertNotEqual(outputs[-1], (normal / 'main.patched.bin').read_bytes())
            self.assertNotEqual((variant / 'main.android.key').read_bytes(), (normal / 'main.android.key').read_bytes())
            for f in ('sdk.android.key', 'sdk.patched.bin'):
                self.assertEqual((variant / f).read_bytes(), (normal / f).read_bytes())
            self.assertIn(f'shaders\tshaders/{ver}/{pack_android.VK_LIB}', (variant / 'pack.tsv').read_text())
            self.assertEqual((variant / 'shaders' / ver / pack_android.VK_LIB).read_bytes(), header)
            self.assertTrue((variant / 'shaders' / ver / pack_android.dmsh_chain.STAMP).is_file())
            self.assertEqual((variant / 'shaders' / ver / 'source-programs.tsv').read_bytes(), b'programs')
        self.assertEqual(outputs[0], outputs[1])
        self.assertEqual(outputs[1], outputs[2])
        self.assertEqual(snapshot(normal), before)
        self.assertEqual((self.exe / 'main').read_bytes(), self.raw)

    def test_refuse_wrong_bytes_build_module_and_normal_output(self):
        normal = self.root / 'normal'
        self.pack(normal, '--no-shaders')
        snapshot = {p: p.read_bytes() for p in normal.iterdir() if p.is_file()}
        for out in (normal, normal / 'nested'):
            with self.assertRaisesRegex(SystemExit, 'output folder|separate --out'):
                self.pack(out, '--mod-patches', f'main={self.payload}', '--no-shaders')
        for i, (name, expected, why) in enumerate([('main', '0'*64, 'expected source bytes'), ('sdk', self.digest, 'build ID'),
                                                   ('../main', self.digest, 'existing module'), ('main', None, 'missing')]):
            if expected: self.guard.write_text(expected)
            else: self.guard.unlink()
            dest = self.root / f'bad-{i}'
            with self.assertRaisesRegex(SystemExit, why):
                self.pack(dest, '--mod-patches', f'{name}={self.payload}', '--no-shaders')
            self.assertFalse((dest / 'pack.tsv').exists())
        self.assertEqual({p: p.read_bytes() for p in normal.iterdir() if p.is_file()}, snapshot)

    def test_bad_records_and_conflicts(self):
        srcs = {'main': self.exe / 'main'}
        for records in (b'PATCH', b'IPS32bad', b'PATCHEOFextra', b'PATCH' + bytes.fromhex('000000 0001 aa') + b'EOF',
                        b'IPS32' + bytes.fromhex('ffffffff 0001 ff') + b'EEOF'):
            self.payload.write_bytes(records)
            with self.assertRaises(ValueError):
                pack_android.mod_sources(srcs, None, [], [f'main={self.payload}'], self.root)
        self.payload.write_bytes(b'PATCH' + bytes.fromhex('002100 0001 ff 002100 0001 ee') + b'EOF')
        repeated = pack_android.mod_sources(srcs, None, [], [f'main={self.payload}'], self.root)
        import nso
        self.assertEqual(nso.read(repeated['main']).image[0x2000], 0xee)
        with self.assertRaisesRegex(ValueError, 'previous patch changed expected bytes'):
            pack_android.mod_sources(srcs, None, [], [f'main={self.payload}'] * 2, self.root)
        replacement = self.root / 'main'
        replacement.write_bytes((self.exe / 'sdk').read_bytes())
        Path(str(replacement) + '.sha256').write_text(self.digest)
        with self.assertRaisesRegex(ValueError, 'same NSO build'):
            pack_android.mod_sources(srcs, None, [f'main={replacement}'], [], self.root)
        self.assertEqual((self.exe / 'main').read_bytes(), self.raw)


if __name__ == '__main__':
    unittest.main()


class CopyOnExfat(unittest.TestCase):
    """Issue #360: exFAT storage under Android's FUSE (/mnt/media_rw) refuses chmod and utime, so shutil.copystat raised PermissionError at the end of Prepare"""

    def setUp(self):
        self.d = tempfile.TemporaryDirectory(); self.addCleanup(self.d.cleanup)
        self.src = Path(self.d.name) / 'src.bin'; self.src.write_bytes(os.urandom(300_000))
        self.dst = Path(self.d.name) / 'dst.bin.partial'
        import shutil
        def deny(*a, **k): raise PermissionError(1, 'Operation not permitted')
        for mod, name in ((shutil, 'copystat'), (os, 'utime'), (os, 'chmod')):
            old = getattr(mod, name); setattr(mod, name, deny); self.addCleanup(setattr, mod, name, old)

    def test_copy_counted_completes_without_metadata(self):
        pack_android.copy_counted(self.src, self.dst, 'x')
        self.assertEqual(self.dst.read_bytes(), self.src.read_bytes())

    def test_copy_file_completes_without_metadata(self):
        pack_android.copy_file(self.src, self.dst)
        self.assertEqual(self.dst.read_bytes(), self.src.read_bytes())

    def test_current_copy_is_judged_by_size_not_time(self):
        pack_android.copy_file(self.src, self.dst)
        self.assertNotEqual(self.dst.stat().st_mtime_ns, self.src.stat().st_mtime_ns)
        self.assertTrue(pack_android.same_copy(self.src, self.dst))
        self.dst.write_bytes(b'short')
        self.assertFalse(pack_android.same_copy(self.src, self.dst))
        self.assertFalse(pack_android.same_copy(self.src, self.dst.with_name('none')))
