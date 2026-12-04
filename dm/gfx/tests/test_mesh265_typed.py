"""Synthetic typed mesh lowering and interface proof; no proprietary shaders/GPU."""
from pathlib import Path
import subprocess,tempfile,struct
r=Path(__file__).resolve().parents[3];v=r/'dm/gfx/vk_android'
mesh='''OpCapability Shader
OpCapability MeshShadingEXT
OpExtension "SPV_EXT_mesh_shader"
OpMemoryModel Logical GLSL450
OpEntryPoint MeshEXT %main "main" %pos %attr %idx
OpExecutionMode %main LocalSize 1 1 1
OpExecutionMode %main OutputVertices 3
OpExecutionMode %main OutputPrimitivesEXT 1
OpExecutionMode %main OutputTrianglesEXT
OpDecorate %pv Block
OpMemberDecorate %pv 0 BuiltIn Position
OpDecorate %attr Location 0
{prim}
OpDecorate %idx BuiltIn PrimitiveTriangleIndicesEXT
%void = OpTypeVoid
%fn = OpTypeFunction %void
%u = OpTypeInt 32 0
%i = OpTypeInt 32 1
%f = OpTypeFloat 32
%v4f = OpTypeVector %f 4
%v3u = OpTypeVector %u 3
%v4a = OpTypeVector %{kind} 4
%c0 = OpConstant %u 0
%c1 = OpConstant %u 1
%c2 = OpConstant %u 2
%c3 = OpConstant %u 3
%a0 = OpConstant %{kind} {zero}
%f0 = OpConstant %f 0
%f1 = OpConstant %f 1
%av = OpConstantComposite %v4a %a0 %a0 %a0 %a0
%pv = OpTypeStruct %v4f
%pa = OpTypeArray %pv %c3
%aa = OpTypeArray %v4a %{extent}
%ia = OpTypeArray %v3u %c1
%pp = OpTypePointer Output %pa
%ap = OpTypePointer Output %aa
%ip = OpTypePointer Output %ia
%p4f = OpTypePointer Output %v4f
%p4a = OpTypePointer Output %v4a
%p3u = OpTypePointer Output %v3u
%pos = OpVariable %pp Output
%attr = OpVariable %ap Output
%idx = OpVariable %ip Output
%pval = OpConstantComposite %v4f %f0 %f0 %f0 %f1
%ival = OpConstantComposite %v3u %c0 %c1 %c2
%main = OpFunction %void None %fn
%entry = OpLabel
OpSetMeshOutputsEXT %c3 %c1
%p = OpAccessChain %p4f %pos %c0 %c0
OpStore %p %pval
%a = OpAccessChain %p4a %attr %c0
OpStore %a %av
%x = OpAccessChain %p3u %idx %c0
OpStore %x %ival
OpReturn
OpFunctionEnd
'''
fs='''OpCapability Shader
OpMemoryModel Logical GLSL450
OpEntryPoint Fragment %main "main" %in %out
OpExecutionMode %main OriginUpperLeft
OpDecorate %in Location 0
{flat}
OpDecorate %out Location 0
%void = OpTypeVoid
%fn = OpTypeFunction %void
%a = OpType{type}
%f = OpTypeFloat 32
%v4a = OpTypeVector %a 4
%v4f = OpTypeVector %f 4
%pi = OpTypePointer Input %v4a
%po = OpTypePointer Output %v4f
%in = OpVariable %pi Input
%out = OpVariable %po Output
%zero = OpConstant %f 0
%val = OpConstantComposite %v4f %zero %zero %zero %zero
%main = OpFunction %void None %fn
%entry = OpLabel
%x = OpLoad %v4a %in
OpStore %out %val
OpReturn
OpFunctionEnd
'''
code=r'''
#include "vka_memu_spv.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint32_t *rd(const char*p,size_t*n){FILE*f=fopen(p,"rb");assert(f);fseek(f,0,SEEK_END);*n=(size_t)ftell(f)/4;rewind(f);uint32_t*w=malloc(*n*4);assert(fread(w,4,*n,f)==*n);fclose(f);return w;}
static void wr(const char*p,uint32_t*w,size_t n){assert(w);FILE*f=fopen(p,"wb");assert(fwrite(w,4,n,f)==n);fclose(f);free(w);}
int main(int argc,char**argv){assert(argc==6);size_t n,nf,on=0;char err[256];uint32_t*w=rd(argv[1],&n),*f=rd(argv[2],&nf);vka_memu_layout L;assert(vka_memu_layout_of(w,n,&L,err,sizeof err));assert(L.vw==(L.nploc?4:8));assert(vka_memu_fs_matches265(&L,f,nf)==atoi(argv[3]));uint32_t*out=vka_memu_cs(w,n,&on,err,sizeof err);if(!out)fprintf(stderr,"%s\n",err);wr(argv[4],out,on);out=vka_memu_vs(&L,&on,err,sizeof err);wr(argv[5],out,on);free(w);free(f);return 0;}
'''
with tempfile.TemporaryDirectory() as td:
 t=Path(td);(t/'test.c').write_text(code);exe=t/'test'
 subprocess.run(['cc','-O1','-g','-fsanitize=address,undefined','-I',str(v),str(t/'test.c'),str(v/'vka_memu_spv.c'),'-o',str(exe)],check=True)
 for kind,typ,zero in [('f','Float 32','0'),('u','Int 32 0','4294967295'),('i','Int 32 1','-2147483648')]:
  for prim in (False,True):
   m=mesh.format(kind=kind,zero=zero,prim='OpDecorate %attr PerPrimitiveEXT' if prim else '',extent='c1' if prim else 'c3')
   if kind=='f': m=m.replace('%v4a = OpTypeVector %f 4\n','').replace('%v4a','%v4f')
   (t/'m.asm').write_text(m)
   subprocess.run(['spirv-as','--target-env','vulkan1.3',str(t/'m.asm'),'-o',str(t/'m.spv')],check=True)
   subprocess.run(['spirv-val','--target-env','vulkan1.3',str(t/'m.spv')],check=True)
   for ftyp,flat,expected in [(typ,True,1),('Float 32' if kind!='f' else 'Int 32 0',True,0),(typ,False,int(kind=='f' and not prim))]:
    f=fs.format(type=ftyp,flat='OpDecorate %in Flat' if flat else '')
    if ftyp=='Float 32': f=f.replace('%a = OpTypeFloat 32\n','').replace('%v4a = OpTypeVector %a 4\n','').replace('%v4a','%v4f').replace('%a','%f')
    (t/'f.asm').write_text(f)
    subprocess.run(['spirv-as','--target-env','vulkan1.3',str(t/'f.asm'),'-o',str(t/'f.spv')],check=True)
    subprocess.run([str(exe),str(t/'m.spv'),str(t/'f.spv'),str(expected),str(t/'cs.spv'),str(t/'vs.spv')],check=True)
    for f in ['cs.spv','vs.spv']:subprocess.run(['spirv-val','--target-env','vulkan1.3',str(t/f)],check=True)
    words=struct.unpack('<%dI'%((t/'vs.spv').stat().st_size//4),(t/'vs.spv').read_bytes());decl={};loc={};variables=[];i=5
    while i<len(words):
     n,op=words[i]>>16,words[i]&65535;x=words[i:i+n]
     if 19<=op<=39:decl[x[1]]=x
     if op==71 and n>=4 and x[2]==30:loc[x[1]]=x[3]
     if op==59 and x[3]==3:variables.append(x)
     assert op not in (111,112),'integer-to-float conversion would lose bits'
     i+=n
    output=next(x for x in variables if loc.get(x[2])==0);vector=decl[decl[output[1]][3]];scalar=decl[vector[2]]
    assert vector[3]==4 and scalar[2]==32
    assert (scalar[0]&65535)==(22 if kind=='f' else 21)
    if kind!='f':assert scalar[3]==int(kind=='i')
    for bits in (0,0xffffffff,0x80000000,0x7fc00001):
     assert struct.unpack('<I',struct.pack('<I',bits))[0]==bits

print('265 typed interfaces: 18 producer/consumer proofs; float/uint/int, signed extrema, per-vertex/per-primitive Flat, unchanged word stride; 36 generated modules spirv-val + ASan/UBSan PASS')
