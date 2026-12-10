"""The Vulkan library's direct_raw_loads (vk_android_spv.py): a straight vertex main whose raw global memory loads take their address from pointers in a storage
buffer runs as a copy that finds each pointer's pool table entry once and reads every load directly behind an arithmetic check, with the original main after it for
a vertex whose check failed.

The fixture is a vertex shader as vk_android_build.py's finish hands it over (promote_locals, loop_pool_search, cache_raw_loads): the word helper of
test_vk_gmem_helpers, and a wide helper as the translator writes it (one read of four words, word 0 returned, words 1..3 left in a Private array, zeros in no
pool). main reads two pointers A and B and an index x from io and loads: a record of three wide loads at A + (x + c) * 48 (c = 0, 1, 3: the address the translator's
way, the 64-bit product and its carry), one wide load at B + 8, a run of four words at B + 32 and a run of two at A + 4, and it reads the wide helper's words
after each wide load and once more after a run.

test_vk_gmem_cache's interpreter runs main before and after over a table of 300 pools: both pointers in one pool (the second found in the first's entry), in two
pools, at a pool's start (a chunk the pool covers only partly: the search) and in its middle (the hint), records and runs that leave their pool or run into the next
one, addresses in no pool, an index that wraps. The outputs are the same every time; the copy alone gives them whenever every load lies in its pointer's pool and
does not otherwise (so the original's second run is what a failed check needs); and no address is read that the original did not read, but a pool's or the sink's."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[0] / 'tools'))
sys.path.insert(0, str(HERE))
import vk_android_spv as spv  # noqa: E402
from test_vk_gmem_cache import run  # noqa: E402
from test_vk_gmem_helpers import ADDR, FIND_NEW, pool_table  # noqa: E402

M = 0xffffffff
SCALE = 48   # bytes between a record's wide loads
OFF = '''    uint {n}l = {p}lo + {c}u, {n}h = {p}hi + ({n}l < {p}lo ? 1u : 0u);
'''   # pointer + a constant, the high word with the translator's carry
REC = '''    uint v{c} = x + {c}u, m{c} = v{c} * 48u, mh{c}, ml{c}; umulExtended(v{c}, 48u, mh{c}, ml{c});
    uint r{c}l = m{c} + alo, r{c}h = (mh{c} + ahi) + (r{c}l < m{c} ? 1u : 0u);
    uint r{c} = gwide(r{c}l, r{c}h), r{c}a = g_w[0], r{c}b = g_w[1], r{c}c = g_w[2];
'''   # A + (x + c) * 48 and its four words
SHADER = '''#version 450
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require
layout(set = 0, binding = 0, std430) readonly buffer Map { uint w[]; } map;
layout(set = 0, binding = 2, std430) @IO@ buffer Io { uint w[]; } io;
layout(buffer_reference, std430, buffer_reference_align = 4) buffer Word { uint v; };
layout(buffer_reference, std430, buffer_reference_align = 4) buffer Wide { uvec4 v; };
layout(location = 0) out uint o0;
layout(location = 1) out uint o1;
layout(location = 2) out uint o2;
layout(location = 3) out uint o3;
uint g_last;
uint g_w[3];

uint gload(uint lo, uint hi)
{
@LOAD@
@ADDR@
        return Word(packUint2x32(uvec2(hl, hh))).v;
}

uint gwide(uint lo, uint hi)
{
@WIDE@
@ADDR@
        uvec4 v = Wide(packUint2x32(uvec2(hl, hh))).v;
        g_w[0] = uvec4(v).y; g_w[1] = uvec4(v).z; g_w[2] = uvec4(v).w;
        return uvec4(v).x;
}

void main()
{
    uint alo = io.w[0], ahi = io.w[1], blo = io.w[2], bhi = io.w[3], x = io.w[4];
    uint v0 = x, m0 = v0 * 48u, mh0, ml0; umulExtended(v0, 48u, mh0, ml0);
    uint r0l = m0 + alo, r0h = (mh0 + ahi) + (r0l < m0 ? 1u : 0u);
    uint r0 = gwide(r0l, r0h), r0a = g_w[0], r0b = g_w[1], r0c = g_w[2];
@REC1@@REC3@@B8@    uint s = gwide(b8l, b8h), sa = g_w[0];
@B32@@B36@@B40@@B44@    uint q0 = gload(b32l, b32h), q1 = gload(b36l, b36h), q2 = gload(b40l, b40h), q3 = gload(b44l, b44h);
    uint sc = g_w[2];   // still the wide load's word: a run leaves the words alone
@A4@@A8@    uint p0 = gload(a4l, a4h), p1 = gload(a8l, a8h);
    o0 = r0 ^ (r0a << 1) ^ (r0b << 2) ^ (r0c << 3) ^ r1 ^ (r1a << 4) ^ (r1b << 5) ^ (r1c << 6);
    o1 = r3 + r3a * 3u + r3b * 5u + r3c * 7u + s * 11u + sa * 13u + sc * 17u;
    o2 = q0 ^ (q1 << 1) ^ (q2 << 2) ^ (q3 << 3) ^ (p0 << 4) ^ (p1 << 5);
    o3 = o0 + o1;   // an output read after this run of main wrote it
@MORE@}
'''.replace('@LOAD@', FIND_NEW.replace('@RET@', ' 0u')).replace('@WIDE@', FIND_NEW.replace('return@RET@;', '{ g_w[0] = 0u; g_w[1] = 0u; g_w[2] = 0u; return 0u; }'))
SHADER = SHADER.replace('@ADDR@', ADDR).replace('@REC1@', REC.format(c=1)).replace('@REC3@', REC.format(c=3))
for tag, p, c in (('B8', 'b', 8), ('B32', 'b', 32), ('B36', 'b', 36), ('B40', 'b', 40), ('B44', 'b', 44), ('A4', 'a', 4), ('A8', 'a', 8)):
    SHADER = SHADER.replace(f'@{tag}@', OFF.format(n=f'{p}{c}', p=p, c=c))
LOADS = 6   # the calls main is left with after cache_raw_loads: four wide loads, the run of four and the run of two


def build(d, more='', io='readonly'):
    """the fixture as finish hands it to the pass → (module before, module after, the pass's result, spirv-val's result of the module after)"""
    (d / 's.vert').write_text(SHADER.replace('@MORE@', more).replace('@IO@', io))
    r = subprocess.run(['glslangValidator', '-V', '--target-env', 'vulkan1.2', str(d / 's.vert'), '-o', str(d / 's.spv')], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr
    m = spv.Module((d / 's.spv').read_bytes())
    spv.promote_locals(m)
    spv.loop_pool_search(m)
    tables, runs = {next(v['id'] for v in m.resources() if v['binding'] == 0)}, {}
    spv.cache_raw_loads(m, tables, runs)
    before = spv.Module(m.data())
    n = spv.direct_raw_loads(m, tables, runs)
    (d / 'r.spv').write_bytes(m.data())
    return before, spv.Module(m.data()), n, subprocess.run(['spirv-val', '--target-env', 'vulkan1.3', str(d / 'r.spv')], capture_output=True, text=True)


def copy_only(m):
    """the module without the original main's second run: what the copy alone gives"""
    x = spv.Module(m.data())
    a, e = x.function_range(x.entry_function())
    br = max(k for k in range(a, e) if x.ins[k][0] & 0xffff == spv.OP_BRANCH_CONDITIONAL)
    end = max(k for k in range(a, e) if x.ins[k][0] & 0xffff == spv.OP_BRANCH)
    assert x.ins[br + 1][:2] == [2 << 16 | spv.OP_LABEL, x.ins[br][3]] and x.ins[end][1] == x.ins[br][2], 'main ends in `if (!ok) { the original }`'
    del x.ins[br + 2:end]
    return x


def outputs(m, table, io, reads=None):
    mem = {}
    io2, stores = run(m, table, io, mem, reads)
    assert io2 == io and not stores, 'main writes no memory'
    return {loc: mem[('v', v)] for loc, (v, _) in m.io(spv.SC_OUTPUT).items()}


@unittest.skipUnless(shutil.which('glslangValidator') and shutil.which('spirv-val'), 'needs glslang and SPIRV-Tools')
class GmemDirect(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as t:
            cls.before, cls.after, cls.n, cls.val = build(Path(t))
            cls.twice = build(Path(t), more='    io.w[9] = o0;\n', io='')          # main writes a buffer: it may not run twice
            cls.branch = build(Path(t), more='    if (x == 7u) o3 = 0u;\n')          # main is not one block

    def test_valid(self):
        self.assertEqual(self.val.returncode, 0, self.val.stdout + self.val.stderr)

    def test_shape(self):
        """every load of main is read directly in the copy: it calls nothing, and the original's calls are all still there, after it"""
        self.assertEqual(self.n, LOADS)
        calls = lambda m: [x for x in m.ins[slice(*m.function_range(m.entry_function()))] if x[0] & 0xffff == spv.OP_FUNCTION_CALL]
        self.assertEqual(len(calls(self.before)), LOADS, 'four wide loads and two runs')
        self.assertEqual(calls(self.after), calls(self.before), 'the original main kept as it was')
        self.assertEqual(calls(copy_only(self.after)), [])

    def test_left_alone(self):
        """a main that writes memory, or that branches, is not rewritten"""
        for before, after, n, val in (self.twice, self.branch):
            self.assertEqual(n, 0)
            self.assertEqual(after.data(), before.data())

    def test_same_outputs(self):
        table, pools, sink = pool_table(300)
        # two pools that touch: pool 151 ends where pool 152 starts (a record that leaves one goes on in the next, with another delta)
        s151, _, d151 = pools[150]; e2 = pools[151][0]
        table[151 * 8 + 2:151 * 8 + 4] = [e2 & M, e2 >> 32]; pools[150] = (s151, e2, d151)
        hinted = lambda a: table[((a >> 21) & 8191) * 8 + 6] >> 13 == (a >> 21) & 0x7ffff and table[((a >> 21) & 8191) * 8 + 6] & 8191
        cases = []   # (A, B, x)
        for p in (1, 64, 65, 151, 152, 200, 300):
            s_, e_, _ = pools[p - 1]; mid = (s_ + e_) // 2 & ~3
            cases += [(s_, s_ + 0x2000, 0), (s_ + 0x100, mid, 5), (mid, s_, 1000), (mid, pools[(p * 7) % 300][0] + 64, 3), (s_, s_, 0)]
            cases += [(e_ - 16, mid, 0), (e_ - 160, mid, 0), (e_ - 208, mid, 0), (e_ - 212, mid, 0), (mid, e_ - 48, 0), (mid, e_ - 44, 0), (mid, e_ - 24, 0), (mid, e_ - 8, 0),
                      (e_ - 12, mid, 0), (mid, e_, 1), (e_, mid, 1), (s_ - 4, mid, 0), (mid, s_ - 4, 0), (s_, mid, (e_ - s_) // SCALE - 4), (s_, mid, (e_ - s_) // SCALE + 9)]
        s_, e_, _ = pools[99]; mid = (s_ + e_) // 2 & ~3
        cases += [(0, mid, 0), (mid, 0, 0), (sink, mid, 0), (mid, sink, 2), (0xf_ffff_fff0, mid, 0), (M << 32 | 0xfffffff4, mid, 0), (mid, M << 32 | 0xffffffe0, 0),
                  (mid, mid, M), (mid, mid, M - 1), (mid, mid, M - 3), (mid, mid, 0x10000000), (s_, mid, 0x05555556)]
        self.assertTrue(any(hinted(a) for a, _, _ in cases) and any(not hinted(a) and any(s_ <= a < e_ for s_, e_, _ in pools) for a, _, _ in cases),
                        'pointers found by the hint, and by the search')
        alone = copy_only(self.after)
        def held(ptr, first, last):   # the pool that holds a pointer holds the bytes first..last too
            return any(s_ <= ptr < e_ and s_ <= first and last < e_ for s_, e_, _ in pools)
        direct = fallback = 0
        for a, b, x in cases:
            io = {0: a & M, 1: a >> 32, 2: b & M, 3: b >> 32, 4: x}
            what = f'A {a:#x}, B {b:#x}, x {x:#x}'
            r0, r1 = [], []
            want = outputs(self.before, table, io, r0)
            self.assertEqual(outputs(self.after, table, io, r1), want, what)
            seen = set(r0)
            for addr, n in r1:   # nothing read that the original did not read, but a pool's bytes or the sink's
                self.assertTrue((addr, n) in seen or sink <= addr and addr + n <= sink + 8192 or any(s_ + dl <= addr and addr + n <= e_ + dl for s_, e_, dl in pools),
                                f'{what}: {n} bytes read at {addr:#x}')
            rec = (a + x * SCALE) & (1 << 64) - 1
            inside = x <= M - 3 and held(a, rec, rec + 3 * SCALE + 15) and held(b, b + 8, b + 23) and held(b, b + 32, b + 47) and held(a, a + 4, a + 11)
            if inside: direct += 1; self.assertEqual(outputs(alone, table, io), want, f'{what}: the copy alone')
            elif outputs(alone, table, io) != want: fallback += 1
        self.assertGreater(direct, 30, 'draws whose loads all lie in their pointers\' pools')
        self.assertGreater(fallback, 30, 'draws where the copy alone is wrong and the original\'s run gives the outputs')

    def test_neighbour_hint(self):
        """a pointer in a chunk its pool holds only in part (the pool's first or last chunk) is found through the next or the previous chunk's hint, not the
        13-step search: it reads the table about as often as a pointer in a chunk with a hint of its own (the search alone reads it 26 times)"""
        table, pools, _ = pool_table(300)
        class Counted(list):
            def __getitem__(self, i):
                self.n += 1
                return list.__getitem__(self, i)
        def reads(a):
            t = Counted(table); t.n = 0
            outputs(self.after, t, {0: a & M, 1: a >> 32, 2: a & M, 3: a >> 32, 4: 0})
            return t.n
        s_, e_, _ = pools[9]
        mid = reads((s_ + e_) // 2 & ~3)
        for a in (s_, e_ - 256):
            self.assertLess(reads(a) - mid, 20, f'{a:#x}')


if __name__ == '__main__':
    unittest.main()
