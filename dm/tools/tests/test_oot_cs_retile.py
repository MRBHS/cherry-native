"""EVOLVED: 273 — DM_VK_OOT_CS_RETILE (erickmendes22/Swap2-Native@dbdc11c's rewriters in dm/gfx/vk_android/vka_spvpatch.c).

Builds vka_spvpatch.c with clang and runs the rewriters on hand-written 8x4x4 compute modules (no game code): the virtual rewrite of a module that reads WorkgroupId,
LocalInvocationId and NumWorkgroups gives a valid (spirv-val) 8x4x2 module; a module with only GlobalInvocationId takes the LocalSize change; a barrier or workgroup
memory is refused. The invocation mapping itself is t_android_csretile."""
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
HEAD = '''OpCapability Shader
OpMemoryModel Logical GLSL450
OpEntryPoint GLCompute %main "main" {ifc}
OpExecutionMode %main LocalSize 8 4 4
{dec}
OpDecorate %ra ArrayStride 4
OpDecorate %blk Block
OpMemberDecorate %blk 0 Offset 0
OpDecorate %buf DescriptorSet 0
OpDecorate %buf Binding 0
%void = OpTypeVoid
%fn = OpTypeFunction %void
%uint = OpTypeInt 32 0
%v3 = OpTypeVector %uint 3
%pin = OpTypePointer Input %v3
%pinu = OpTypePointer Input %uint
{vars}
%ra = OpTypeRuntimeArray %uint
%blk = OpTypeStruct %ra
%pb = OpTypePointer StorageBuffer %blk
%buf = OpVariable %pb StorageBuffer
%pu = OpTypePointer StorageBuffer %uint
%u0 = OpConstant %uint 0
%u2 = OpConstant %uint 2
%u264 = OpConstant %uint 264
%main = OpFunction %void None %fn
%l = OpLabel
{body}
OpReturn
OpFunctionEnd
'''
IDS = dict(ifc='%wg %lid %nwg', dec='OpDecorate %wg BuiltIn WorkgroupId\nOpDecorate %lid BuiltIn LocalInvocationId\nOpDecorate %nwg BuiltIn NumWorkgroups',
           vars='%wg = OpVariable %pin Input\n%lid = OpVariable %pin Input\n%nwg = OpVariable %pin Input',
           body='''%cg = OpAccessChain %pinu %wg %u2
%ct = OpAccessChain %pinu %lid %u2
%cn = OpAccessChain %pinu %nwg %u2
%gz = OpLoad %uint %cg
%tz = OpLoad %uint %ct
%nz = OpLoad %uint %cn
%a = OpIMul %uint %gz %nz
%b = OpIAdd %uint %a %tz
%p = OpAccessChain %pu %buf %u0 %b
OpStore %p %b''')
GLOBAL = dict(ifc='%gid', dec='OpDecorate %gid BuiltIn GlobalInvocationId', vars='%gid = OpVariable %pin Input',
              body='''%g = OpLoad %v3 %gid
%x = OpCompositeExtract %uint %g 0
%p = OpAccessChain %pu %buf %u0 %x
OpStore %p %x''')


@unittest.skipUnless(CC and shutil.which('spirv-as') and shutil.which('spirv-val') and os.name == 'posix', 'clang, spirv-as and spirv-val (Linux)')
class Retile(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = Path(tempfile.mkdtemp(prefix='retile_'))
        lib = cls.work / 'libspv.so'
        subprocess.run([CC, '-shared', '-fPIC', '-O1', '-w', str(ROOT / 'dm/gfx/vk_android/vka_spvpatch.c'), '-o', str(lib)], check=True)
        cls.lib = C.CDLL(str(lib)); cls.libc = C.CDLL(None)
        cls.lib.vka_spv_oot_cs_virtual_retile.argtypes = [C.POINTER(C.c_uint32), C.c_size_t, C.POINTER(C.c_size_t), C.c_char_p, C.c_size_t]
        cls.lib.vka_spv_oot_cs_virtual_retile.restype = C.POINTER(C.c_uint32)
        cls.lib.vka_spv_oot_cs_retile.argtypes = [C.POINTER(C.c_uint32), C.c_size_t, C.c_char_p, C.c_size_t]

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.work, ignore_errors=True)

    def words(self, **kw):
        asm, spv = self.work / 'm.spvasm', self.work / 'm.spv'
        asm.write_text(HEAD.format(**kw))
        subprocess.run(['spirv-as', '--target-env', 'spv1.3', str(asm), '-o', str(spv)], check=True)
        return list(struct.unpack(f'<{spv.stat().st_size // 4}I', spv.read_bytes()))

    def valid(self, w):
        p = self.work / 'o.spv'; p.write_bytes(struct.pack(f'<{len(w)}I', *w))
        subprocess.run(['spirv-val', '--target-env', 'vulkan1.1', str(p)], check=True)

    @staticmethod
    def local_size(w):
        i = 5
        while i < len(w):
            n, op = w[i] >> 16, w[i] & 0xffff
            if op == 16 and w[i + 2] == 17: return tuple(w[i + 3:i + 6])
            i += n

    def virtual(self, w):
        src = (C.c_uint32 * len(w))(*w); n = C.c_size_t(); why = C.create_string_buffer(256)
        o = self.lib.vka_spv_oot_cs_virtual_retile(src, len(w), C.byref(n), why, 256)
        if not o: return None, why.value.decode()
        r = list(o[:n.value]); self.libc.free(o); return r, why.value.decode()

    def test_virtual_rewrite_of_group_ids(self):
        w = self.words(**IDS)
        out, why = self.virtual(w)
        self.assertIsNotNone(out, why)
        self.valid(out)
        self.assertEqual(self.local_size(w), (8, 4, 4)); self.assertEqual(self.local_size(out), (8, 4, 2), why)

    def test_global_only_takes_local_size(self):
        w = self.words(**GLOBAL); src = (C.c_uint32 * len(w))(*w); why = C.create_string_buffer(256)
        self.assertEqual(self.lib.vka_spv_oot_cs_retile(src, len(w), why, 256), 1, why.value)
        out = list(src); self.valid(out); self.assertEqual(self.local_size(out), (8, 4, 2))

    def test_barrier_refused(self):
        kw = dict(IDS); kw['body'] = 'OpControlBarrier %u2 %u2 %u264\n' + kw['body']
        out, why = self.virtual(self.words(**kw))
        self.assertIsNone(out); self.assertTrue(why)
        w = self.words(**dict(GLOBAL, body='OpControlBarrier %u2 %u2 %u264\n' + GLOBAL['body'])); src = (C.c_uint32 * len(w))(*w)
        self.assertEqual(self.lib.vka_spv_oot_cs_retile(src, len(w), None, 0), 0)


if __name__ == '__main__':
    unittest.main()
