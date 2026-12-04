"""EVOLVED: 273 — DM_VK_OOT_GSR2 (erickmendes22/Swap2-Native@dbdc11c's GSR2 runner and Qualcomm's GSR2 passes, dm/gfx/vk_android/gsr2).

The five passes are in the tree with their BSD-3-Clause licence and the real temporal inputs (depth, colour, motion, history, a reset), the generated header holds
every pass as SPIR-V that spirv-val accepts for Vulkan 1.1, the runner takes only 640x360 / 960x540 -> 1280x720 and the guest's own view and sampler, and the replay
runs it only for Ocarina of Time with DM_VK_OOT_GSR2 before the stand-ins."""
import re
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
VK = ROOT / 'dm/gfx/vk_android'; D = VK / 'gsr2'


class Gsr2(unittest.TestCase):
    def test_passes_and_licence(self):
        for name in ('convert', 'activate', 'upscale'):
            s = (D / f'gsr2_{name}.comp').read_text()
            self.assertIn('#version 450', s); self.assertIn('Qualcomm Innovation Center', s); self.assertIn('BSD-3-Clause', s)
            self.assertIn('layout(local_size_x = 8, local_size_y = 8)', s)
        self.assertIn('Redistribution and use', (D / 'LICENSE').read_text())
        conv, act, up = ((D / f'gsr2_{n}.comp').read_text() for n in ('convert', 'activate', 'upscale'))
        for n in ('InputDepth', 'InputColor', 'InputVelocity'): self.assertIn(n, conv)
        for n in ('PrevLumaHistory', 'PrevMotionDepthAlphaBuffer'): self.assertIn(n, act)
        for n in ('PrevHistoryOutput', 'MotionDepthClipAlphaBuffer', 'HistoryOutput'): self.assertIn(n, up)
        self.assertRegex(up, r'float reset;')

    def test_runner_limits_and_guest_view(self):
        run = (VK / 'vka_gsr2.c').read_text()
        self.assertIn('(src->w==640 && src->h==360)', run); self.assertIn('(src->w==960 && src->h==540)', run)
        self.assertIn('vka_tex_id_view_rec(srcid,cb,srcdim,0,NULL)', run); self.assertIn('vka_samp_id_rec(samplerid)', run)
        self.assertNotIn('VkImageView colour=vka_view(src,', run)
        draw = (VK / 'vka_draw.c').read_text()
        hook = draw[draw.index('DM_VK_OOT_GSR2 (erickmendes22'):]
        hook = hook[:hook.index('vka_gsr2_try')]
        self.assertIn('VKA_ENV("DM_VK_OOT_GSR2", 0)', hook); self.assertIn('"0400486024DEC000"', hook)
        self.assertIn('b->w == 1280 && b->h == 720', hook); self.assertIn('!dp->ind', hook)

    def test_header_is_valid_spirv(self):
        h = (VK / 'vka_gsr2_spv.h').read_text()
        arrays = dict(re.findall(r'static const uint32_t (vka_gsr2_\w+)\[\] = \{([^}]*)\}', h))
        self.assertEqual(set(arrays), {'vka_gsr2_convert', 'vka_gsr2_activate', 'vka_gsr2_upscale', 'vka_gsr2_flow', 'vka_gsr2_rcas'})
        val = shutil.which('spirv-val')
        if not val: self.skipTest('spirv-val')
        with tempfile.TemporaryDirectory() as t:
            for name, body in arrays.items():
                words = [int(x, 0) for x in re.findall(r'0x[0-9a-fA-F]+|\d+', body)]
                self.assertEqual(words[0], 0x07230203, name)
                p = Path(t) / f'{name}.spv'; p.write_bytes(struct.pack(f'<{len(words)}I', *words))
                r = subprocess.run([val, '--target-env', 'vulkan1.1', str(p)], capture_output=True, text=True)
                self.assertEqual(r.returncode, 0, (name, r.stdout, r.stderr))


if __name__ == '__main__':
    unittest.main()
