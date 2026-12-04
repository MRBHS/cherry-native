"""EVOLVED: 273 — the VRS coverage profile keys (dm/games/game.py vrs_lines): vrs_passes shapes, vrs_wide keys from shader_map.tsv by source with vrs_wide_exclude,
and Ocarina of Time's own rows: Wide takes far more than the light path's 4-17 shaders, and never a UI, text or shadow shader"""
import os, re, subprocess, sys, tempfile, unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
GAME = REPO / 'dm/games/game.py'
OOT = '0400486024DEC000'
TSV = (REPO / 'dm/games' / OOT / 'game.tsv').read_text()


def header(rows, smap=''):
    with tempfile.TemporaryDirectory() as d:
        p = Path(d, OOT); p.mkdir()
        (p / 'game.tsv').write_text('\n'.join(l for l in TSV.split('\n') if not l.startswith(('vrs_passes', 'vrs_wide', 'cheat'))) + '\n' + rows)
        (p / 'shader_map.tsv').write_text(smap)
        r = subprocess.run([sys.executable, str(GAME), 'header', OOT, str(p / 'h')], env={**os.environ, 'DM_GAMES_DIR': d, 'DM_GAMES_FIRST': '1'}, capture_output=True, text=True)
        return r.returncode, (p / 'h').read_text() if (p / 'h').exists() else r.stderr


class VrsCoverage(unittest.TestCase):
    def test_passes(self):
        rc, h = header('vrs_passes\tc0:122 d:126\nvrs_passes\tc0:122\n')
        self.assertEqual(rc, 0, h); self.assertIn('#define DM_GAME_VRS_PASSES "c0:122 d:126;c0:122"', h)
        rc, out = header('vrs_passes\tfog\n'); self.assertNotEqual(rc, 0); self.assertIn('vrs_passes takes', out)

    def test_wide_by_source(self):
        smap = ('ps\t1\tpixel\t00000000000000aa\t/Lib/agl/x/agl_technique_lght.sharcb#BAHS@0x1\n'
                'ps\t2\tpixel\t00000000000000bb\t/Layout2Shader/MergeShader.bfsha.zs#var1\n'
                'ps\t3\tpixel\t00000000000000cc\t/Lib/agl/x/agl_technique_shdw.sharcb#BAHS@0x2\n'
                'vs\t4\tvertex\t00000000000000dd\t/Lib/agl/x/agl_technique_lght.sharcb#BAHS@0x3\n'
                'ps\t5\tpixel\t00000000000000ee\t/Effect/static.vsetb.byml.zs#x\n')
        rc, h = header('vrs_wide\tagl_technique\t/Effect/\nvrs_wide_exclude\tagl_technique_shdw\tLayout2Shader\n', smap)
        self.assertEqual(rc, 0, h)
        self.assertIn('#define DM_GAME_VRS_WIDE {0x00000000000000aaull, 0x00000000000000eeull}', h)
        self.assertIn('#define DM_GAME_NVRS_WIDE 2', h)
        rc, out = header('vrs_wide\tnothing_matches\n', smap); self.assertNotEqual(rc, 0)

    def test_oot_rows(self):
        with tempfile.TemporaryDirectory() as d:
            r = subprocess.run([sys.executable, str(GAME), 'header', OOT, str(Path(d, 'h'))], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr); h = Path(d, 'h').read_text()
        n = int(re.search(r'DM_GAME_NVRS_WIDE (\d+)', h).group(1))
        self.assertGreater(n, 17, 'Wide must cover more than the light path')
        keys = set(re.findall(r'0x([0-9a-f]{16})ull', re.search(r'DM_GAME_VRS_WIDE \{([^}]*)\}', h).group(1)))
        smap = (REPO / 'dm/games' / OOT / 'shader_map.tsv').read_text().split('\n')
        bad = [f[3] for f in (l.split('\t') for l in smap) if len(f) >= 5 and f[3] in keys and ('Layout2Shader' in f[4] or 'agl_technique_shdw' in f[4])]
        self.assertFalse(bad, 'a UI or shadow shader in Wide')
        for k in ('1e4d2630d24846d0', '185d371b6c9475b2'): self.assertIn(k, keys)   # the light path's scene shaders are in Wide too
        self.assertIn('"c0:122 d:126;c0:122"', h)


if __name__ == '__main__':
    unittest.main()
