"""Unreal's FMallocBinned3 found without a build ID (dm/tools/ue_malloc.py) on synthetic images, no game files: the name, its getter, the vtable (in place or through
relative relocations), the constructor and its calls; a broken link changes nothing, with a [RED] reason once the name is there."""
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from nso_asm import ADRP, ADDI, B, NOP, STRX
import ue_malloc

RET = 0xd65f03c0
TEXT, RO, DATA, END = 0x8000, 0x8000, 0xa000, 0xc000
NAME, VT, STUB = 0x8100, 0xa110, 0x1500   # the string, the vtable's address point, a trivial slot
GETTER, DTOR0, DTOR1, CTOR, CALLER = 0x1000, 0x1100, 0x1200, 0x1300, 0x2000


def bl(frm, to): return B(frm, to) | 0x80000000
def put(img, at, *words): struct.pack_into('<' + 'I' * len(words), img, at, *words)
def store_vt(at): return [ADRP(8, at, VT), ADDI(8, 8, VT & 0xfff), STRX(8, 0), RET]   # the vtable into [x0]


def image(slot=19, calls=1, relocated=False, name=True, rtti_name=None):
    img = bytearray(END)
    if name: img[NAME:NAME + 16] = 'Binned3'.encode('utf-16-le') + b'\0\0'
    put(img, GETTER, ADRP(0, GETTER, NAME), ADDI(0, 0, NAME & 0xfff), RET)
    for f in (DTOR0, DTOR1, CTOR): put(img, f, *store_vt(f))
    put(img, STUB, RET)
    for k in range(calls): put(img, CALLER + 8 * k, NOP, bl(CALLER + 8 * k + 4, CTOR))
    slots = [DTOR0, DTOR1] + [STUB] * (slot - 2) + [GETTER] + [STUB] * 3
    if not relocated and rtti_name is None:
        for k, v in enumerate(slots): struct.pack_into('<Q', img, VT + 8 * k, v)
        return img
    # The vtable's words are 0 in place: R_AARCH64_RELATIVE relocations (RELA, in ro as the linker puts them) give them
    struct.pack_into('<I', img, 4, 0x20); img[0x20:0x24] = b'MOD0'; struct.pack_into('<i', img, 0x24, 0xb800 - 0x20)
    rela = 0x9000
    entries = [(VT + 8 * k, v) for k, v in enumerate(slots)]
    if rtti_name is not None:
        typeinfo, name_at = 0xa400, 0x8200
        img[name_at:name_at + len(rtti_name)] = rtti_name
        entries.extend([(VT - 8, typeinfo), (typeinfo + 8, name_at)])
    for k, (at, v) in enumerate(entries): struct.pack_into('<QQq', img, rela + 24 * k, at, 1027, v)
    for k, (tag, v) in enumerate(((7, rela), (8, 24 * len(entries)), (0, 0))): struct.pack_into('<qQ', img, 0xb800 + 16 * k, tag, v)
    return img


def find(img): return ue_malloc.find(bytes(img), TEXT, RO, DATA)


class FindTest(unittest.TestCase):
    @unittest.skipUnless(sys.platform == 'darwin' and shutil.which('clang'), 'Mac host compiler required')
    def test_install_fixup_extent(self):
        dm = Path(__file__).resolve().parents[2]
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 't_uemalloc'
            subprocess.run([sys.executable, dm / 'games/game.py', 'header', '040074A01BF12000',
                            Path(tmp) / 'game_profile.h'], check=True)
            subprocess.run(['clang', '-I' + tmp, dm / 'host/tests/t_uemalloc.c', '-o', exe], check=True)
            subprocess.run([exe], check=True)

    def test_found_in_place(self):
        call, vt, slot, why = find(image())
        self.assertEqual((call, vt, slot), ((CALLER + 4,), VT, 19), why)

    def test_complete_layout_fits(self):
        for slot, count in ((19, 21), (22, 26), (26, 32)):
            with self.subTest(slot=slot):
                img = image(slot=slot)[:VT + count * 8]
                self.assertEqual(find(img)[:3], ((CALLER + 4,), VT, slot))
                for end in (VT + (slot + 1) * 8, len(img) - 1):
                    self.assertEqual(find(img[:end])[:3], (None, None, None))

    def test_found_through_relocations(self):
        call, vt, slot, why = find(image(slot=26, relocated=True))
        self.assertEqual((call, vt, slot), ((CALLER + 4,), VT, 26), why)

    def test_primary_vtable_with_rtti(self):
        calls, vt, slot, why = find(image(slot=26, rtti_name=b'14FMallocBinned3\0'))
        self.assertEqual((calls, vt, slot), ((CALLER + 4,), VT, 26), why)

    def test_rtti_requires_exact_type_and_known_slot(self):
        for slot, rtti_name in ((26, b'14FMallocBinned3Extra\0'), (25, b'14FMallocBinned3\0')):
            with self.subTest(slot=slot, rtti_name=rtti_name):
                self.assertEqual(find(image(slot=slot, rtti_name=rtti_name))[:3], (None, None, None))

    def test_rtti_requires_one_constructor(self):
        img = image(slot=26, rtti_name=b'14FMallocBinned3\0')
        put(img, 0x1600, *store_vt(0x1600))
        put(img, CALLER + 12, bl(CALLER + 12, 0x1600))
        calls, _, _, why = find(img)
        self.assertIsNone(calls)
        self.assertIn('2 constructors', why)

    def test_no_name_is_not_red(self):
        call, _, _, why = find(image(name=False))
        self.assertIsNone(call)
        self.assertFalse(why.startswith('[RED] '), why)

    def test_unknown_layout_is_red(self):
        call, _, _, why = find(image(slot=20))
        self.assertIsNone(call)
        self.assertTrue(why.startswith('[RED] ') and 'slot 20' in why, why)

    def test_every_call_is_cut(self):   # DRAGON BALL Sparking! ZERO: one lazy construction inlined twice
        call, vt, slot, why = find(image(calls=2))
        self.assertEqual((call, vt, slot), ((CALLER + 4, CALLER + 12), VT, 19), why)

    def test_a_jump_to_the_constructor_is_red(self):   # a tail call: a nop there would fall through
        img = image(); put(img, CALLER + 16, B(CALLER + 16, CTOR))
        call, _, _, why = find(img)
        self.assertIsNone(call)
        self.assertTrue(why.startswith('[RED] ') and '1 calls and 1 jumps' in why, why)


if __name__ == '__main__':
    unittest.main()
