"""EVOLVED: 282 fix1 — every NVN implementation the host registers (hle_nvn.c's NVN(name, ...) entries and its g_nops empty implementations) is in main's name table
(dm/gfx/nvn/nvn_thunks.S _nvn_names, made by gen_protos.py from the names the game imports), and none is both. The host makes the same check when its library loads
(nvn_init_slots / nvn_nops_register: die "NVN implementation %s is not in main's name table"), and 282 aborted there in System.loadLibrary: it registered the four
nvnWindow(Builder)Set/GetAcquireTimeout, which games only look up at run time through the NVN loader, so they are not in the table"""
from pathlib import Path
import re
import unittest

REPO = Path(__file__).resolve().parents[3]
NVN = REPO / 'dm/gfx/nvn'


def table():
    return set(re.findall(r'^Ln\d+: \.asciz "(\w+)"', (NVN / 'nvn_thunks.S').read_text(), re.M))


def registered():
    impl, nops = set(), set()
    for p in NVN.glob('*.[ch]'):
        t = p.read_text(errors='replace')
        impl |= set(re.findall(r'^NVN\((nvn\w+),', t, re.M))
        m = re.search(r'g_nops\[\]\s*=\s*\{(.*?)\};', t, re.S)
        if m: nops |= set(re.findall(r'"(nvn\w+)"', m.group(1)))
    return impl, nops


class NameTable(unittest.TestCase):
    def test_every_registered_implementation_is_in_the_table(self):
        names = table(); impl, nops = registered()
        self.assertGreater(len(names), 500); self.assertGreater(len(impl), 100)
        self.assertEqual(sorted(impl - names), [], 'NVN implementations not in main\'s name table: the host aborts at load')
        self.assertEqual(sorted(nops - names), [], 'empty implementations not in main\'s name table')
        self.assertEqual(sorted(impl & nops), [], 'names with an implementation and an empty one')


if __name__ == '__main__':
    unittest.main()
