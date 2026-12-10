"""Adjacent code pairs with an aligned or unaligned control section."""
import unittest

from dm.tools.tests.test_split_targeted import ps, ss, vs


class AdjacentRawSplit(unittest.TestCase):
    def test_code_before_control_without_address_evidence(self):
        ctl, code = vs(1)
        for start in (0x20, 0x21):
            with self.subTest(start=start):
                data = bytes(start) + code + ctl
                expected = [(f'main#RAW@{start + len(code):#x}', 'vs', ctl, code)]
                self.assertEqual(ss.raw_shaders(data, 'main', set()), expected)

    def test_two_neighbors_are_ambiguous(self):
        ctl, code = vs(1)
        _, other = ps(2)
        data = bytes(0x21) + code + ctl + bytes(15) + other
        self.assertEqual(ss.raw_shaders(data, 'main', set()), [])


if __name__ == '__main__':
    unittest.main()
