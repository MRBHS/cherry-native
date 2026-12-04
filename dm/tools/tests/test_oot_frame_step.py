"""EVOLVED: 273 — Ocarina of Time's frame step stub (dm/games/0400486024DEC000/patches.py frame_step) executed on ARM64 without game files: in vsyncs (unit 0) the
controller's fps is 60 / step and its interval the step; in ticks of 1/120 s (FRAME_STEP_120, unit 120 at state +0x48) 3 ticks give fps 40 (the game's ratio 60 / 40 = 1.5:
game time = real time at 25 ms frames), 2 give 60, 4 give 30, the interval the vsyncs rounded up; target 0 or no step yet runs the original; the units are counted"""
import importlib.util, struct, sys, types, unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
try:
    import unicorn as uc
    from unicorn import arm64_const as arm
except ImportError:
    uc = arm = None
spec = importlib.util.spec_from_file_location('oot_patches', Path(__file__).resolve().parents[2] / 'games/0400486024DEC000/patches.py')
patch = importlib.util.module_from_spec(spec); spec.loader.exec_module(patch)
SITE = 0x3b4f074


class FrameStep(unittest.TestCase):
    base, area, state, obj, stack = 0x4000000, 0x9000000, 0x10cec000, 0x11000000, 0x11100000

    def setUp(self):
        self.u = uc.Uc(uc.UC_ARCH_ARM64, uc.UC_MODE_ARM)
        for a, n in ((self.base, 0x4000000), (self.area, 0x20000), (self.state, 0x4000), (self.obj, 0x1000), (self.stack, 0x10000)):
            self.u.mem_map(a, n)
        self.cursor = self.area - self.base; self.caps = set()
        self.ctx = types.SimpleNamespace(here=lambda: self.cursor, emit=self.emit, site=lambda off, orig: None, put=self.put, state=self.state - self.base,
                                         capabilities=self.caps, build_id='other', oot_patches=0)
        patch.frame_step(self.ctx)
        self.u.mem_write(self.base + SITE + 4, struct.pack('<I', 0xd503201f))   # nop: the site's next instruction, where the run stops

    def emit(self, w): self.u.mem_write(self.base + self.cursor, struct.pack('<I', w)); self.cursor += 4
    def put(self, off, words, why): self.u.mem_write(self.base + off, struct.pack('<' + 'I' * len(words), *words))
    def r32(self, a): return struct.unpack('<I', self.u.mem_read(a, 4))[0]

    def run_once(self, target, step, unit):
        self.u.mem_write(self.state, struct.pack('<f', target)); self.u.mem_write(self.state + 0x20, struct.pack('<I', step)); self.u.mem_write(self.state + 0x48, struct.pack('<I', unit))
        self.u.mem_write(self.obj + 0x48, struct.pack('<I', 7)); self.u.mem_write(self.obj + 0x58, struct.pack('<I', 7))
        self.u.reg_write(arm.UC_ARM64_REG_X20, self.obj); self.u.reg_write(arm.UC_ARM64_REG_X0, 0); self.u.reg_write(arm.UC_ARM64_REG_SP, self.stack + 0x8000)
        self.u.emu_start(self.base + SITE, self.base + SITE + 4, count=64)
        self.assertEqual(self.u.reg_read(arm.UC_ARM64_REG_X0), self.obj, 'the original mov x0,x20 runs')
        return self.r32(self.obj + 0x48), self.r32(self.obj + 0x58)

    @unittest.skipIf(uc is None, 'optional ARM64 execution dependency: unicorn')
    def test_steps(self):
        self.assertIn('FRAME_STEP_120', self.caps)
        self.assertEqual(self.run_once(60, 1, 0), (1, 60)); self.assertEqual(self.run_once(30, 2, 0), (2, 30))
        self.assertEqual(self.run_once(40, 3, 120), (2, 40), '40 fps: 3 ticks')
        self.assertEqual(self.run_once(60, 2, 120), (1, 60)); self.assertEqual(self.run_once(30, 4, 120), (2, 30))
        self.assertEqual(self.run_once(0, 3, 120), (7, 7), 'target 0: the game\'s own'); self.assertEqual(self.run_once(40, 0, 120), (7, 7), 'no step decided yet')
        for target, step, unit in ((40, 3, 120), (60, 2, 120), (30, 4, 120), (60, 1, 0), (30, 2, 0)):
            _, fps = self.run_once(target, step, unit)
            frame_s = step / (unit or 60); game_s = 60 / fps / 60   # the game's ratio 60 / fps in sixtieths of a second a frame
            self.assertTrue(0.99 <= game_s / frame_s <= 1.01, (target, step, unit, game_s, frame_s))
        n0 = struct.unpack('<Q', self.u.mem_read(self.state + 0x30, 8))[0]; self.run_once(40, 3, 120)
        self.assertEqual(struct.unpack('<Q', self.u.mem_read(self.state + 0x30, 8))[0] - n0, 3, 'the units stepped')


if __name__ == '__main__':
    unittest.main()
