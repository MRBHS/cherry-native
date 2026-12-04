"""EVOLVED: 273 — DM_VK_MEMU_DIRECT_PAYLOAD (erickmendes22/Swap2-Native@dbdc11c's payload scanner, ported onto dm/gfx/vk_android/vka_memu_spv.c).

Builds the converter with clang and converts the hand-written mesh fixture (dm/host/tests/memu/mesh_tri.spvasm, no game code) at payload sizes 8, 64 and 1024 words:
with the switch the module validates (spirv-val), the payload's workgroup copy and exactly one barrier (the copy's) are gone, guest barriers stay; 1 changes only
payloads of 256 words or more; a volatile load of the payload keeps the copy."""
import ctypes as C
import os
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CC = shutil.which('clang') or shutil.which('cc')
FIX = ROOT / 'dm/host/tests/memu/mesh_tri.spvasm'


def instructions(w):
    i = 5
    while i < len(w):
        n, op = w[i] >> 16, w[i] & 0xffff
        yield op, w[i + 1:i + n], i, n
        i += n


@unittest.skipUnless(CC and shutil.which('spirv-as') and shutil.which('spirv-val') and os.name == 'posix', 'clang, spirv-as and spirv-val (Linux)')
class DirectPayload(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = Path(tempfile.mkdtemp(prefix='memu_pl_'))
        lib = cls.work / 'libmemu.so'
        subprocess.run([CC, '-shared', '-fPIC', '-O1', '-w', '-I', str(ROOT / 'dm/gfx/vk_android'), '-I', str(ROOT / 'dm/gfx/nvn'),
                        str(ROOT / 'dm/gfx/vk_android/vka_memu_spv.c'), '-o', str(lib)], check=True)
        cls.lib = C.CDLL(str(lib)); cls.libc = C.CDLL(None)
        cls.lib.vka_memu_cs.argtypes = [C.POINTER(C.c_uint32), C.c_size_t, C.POINTER(C.c_size_t), C.c_char_p, C.c_size_t]
        cls.lib.vka_memu_cs.restype = C.POINTER(C.c_uint32)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def words(self, width):
        asm, spv = self.work / 'm.spvasm', self.work / 'm.spv'
        asm.write_text(FIX.read_text().replace('%uint_8 = OpConstant %uint 8', f'%uint_8 = OpConstant %uint {width}'))
        subprocess.run(['spirv-as', '--target-env', 'vulkan1.3', str(asm), '-o', str(spv)], check=True)
        return list(struct.unpack(f'<{spv.stat().st_size // 4}I', spv.read_bytes()))

    def convert(self, words, mode):
        os.environ['DM_VK_MEMU_DIRECT_PAYLOAD'] = mode
        src = (C.c_uint32 * len(words))(*words); n = C.c_size_t(); err = C.create_string_buffer(256)
        out = self.lib.vka_memu_cs(src, len(words), C.byref(n), err, 256)
        self.assertTrue(out, err.value)
        res = list(out[:n.value]); self.libc.free(out)
        p = self.work / 'c.spv'; p.write_bytes(struct.pack(f'<{len(res)}I', *res))
        subprocess.run(['spirv-val', '--target-env', 'vulkan1.3', str(p)], check=True)
        return res

    def test_copy_and_its_barrier_go(self):
        barriers = lambda m: sum(op == 224 for op, *_ in instructions(m))
        for width in (8, 64, 1024):
            w = self.words(width)
            base, direct = self.convert(w, '0'), self.convert(w, '2')
            self.assertNotEqual(base, direct, width)
            self.assertEqual(barriers(base) - barriers(direct), 1, width)
            wg = lambda m: sum(op == 59 and a[2] == 4 for op, a, *_ in instructions(m))   # Workgroup variables
            self.assertLess(wg(direct), wg(base), width)
            large = self.convert(w, '1')
            self.assertEqual(large == base, width < 256, width)

    def test_volatile_load_keeps_the_copy(self):
        w = self.words(64)
        payload = next(a[1] for op, a, *_ in instructions(w) if op == 59 and a[2] == 5402)
        ptrs = {a[1] for op, a, *_ in instructions(w) if op == 65 and a[2] == payload}
        for op, a, i, n in instructions(w):
            if op == 61 and a[2] in ptrs:
                q = w[:i] + [(n + 1) << 16 | op] + w[i + 1:i + n] + [1] + w[i + n:]
                self.assertEqual(self.convert(q, '0'), self.convert(q, '2'))
                return
        self.fail('no payload load in the fixture')


if __name__ == '__main__':
    unittest.main()
