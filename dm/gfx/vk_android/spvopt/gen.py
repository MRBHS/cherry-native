#!/usr/bin/env python3
"""EVOLVED: 273 — the tables SPIRV-Tools' optimizer is built with, generated from the NDK's copy of SPIRV-Tools and SPIRV-Headers
(<ndk>/sources/third_party/shaderc/third_party/spirv-tools, external/spirv-headers) the way its Android.mk does, and the source list of its
SPVTOOLS_SRC_FILES and SPVTOOLS_OPT_SRC_FILES written as <out>/sources.cmake. Called by CMakeLists.txt at configure time (libdmspvopt.so:
the on-device adaptation of a compute module the driver refused, vka_shader.c vka_shader_cs_adapted).

  gen.py <spirv-tools dir> <out dir>
"""
import re, subprocess, sys
from pathlib import Path

T, out = Path(sys.argv[1]), Path(sys.argv[2])
H = T / 'external/spirv-headers/include/spirv'
U = H / 'unified1'
out.mkdir(parents=True, exist_ok=True)
py = sys.executable


def run(script, *args):
    subprocess.run([py, str(T / 'utils' / script), *args], check=True)


g = lambda n: str(U / n)
run('generate_grammar_tables.py', '--spirv-core-grammar=' + g('spirv.core.grammar.json'), '--extinst-glsl-grammar=' + g('extinst.glsl.std.450.grammar.json'),
    '--extinst-opencl-grammar=' + g('extinst.opencl.std.100.grammar.json'), '--extinst-debuginfo-grammar=' + g('extinst.debuginfo.grammar.json'),
    '--extinst-cldebuginfo100-grammar=' + g('extinst.opencl.debuginfo.100.grammar.json'),
    f'--core-insts-output={out}/core.insts-unified1.inc', f'--glsl-insts-output={out}/glsl.std.450.insts.inc',
    f'--opencl-insts-output={out}/opencl.std.insts.inc', f'--operand-kinds-output={out}/operand.kinds-unified1.inc')
for name, grammar in (('DebugInfo', 'extinst.debuginfo.grammar.json'), ('OpenCLDebugInfo100', 'extinst.opencl.debuginfo.100.grammar.json'),
                      ('NonSemanticShaderDebugInfo100', 'extinst.nonsemantic.shader.debuginfo.100.grammar.json')):
    run('generate_language_headers.py', '--extinst-grammar=' + g(grammar), f'--extinst-output-path={out}/{name}.h')
mk = (T / 'Android.mk').read_text()
for vendor, prefix in re.findall(r'gen_spvtools_vendor_tables,\$\(SPVTOOLS_OUT_PATH\),([\w.-]+),"?([\w]*)"?\)', mk):
    run('generate_grammar_tables.py', '--extinst-vendor-grammar=' + g(f'extinst.{vendor}.grammar.json'), f'--vendor-insts-output={out}/{vendor}.insts.inc',
        '--vendor-operand-kind-prefix=' + prefix)
run('generate_grammar_tables.py', '--spirv-core-grammar=' + g('spirv.core.grammar.json'), '--extinst-debuginfo-grammar=' + g('extinst.debuginfo.grammar.json'),
    '--extinst-cldebuginfo100-grammar=' + g('extinst.opencl.debuginfo.100.grammar.json'),
    f'--extension-enum-output={out}/extension_enum.inc', f'--enum-string-mapping-output={out}/enum_string_mapping.inc')
run('generate_registry_tables.py', '--xml=' + str(H / 'spir-v.xml'), f'--generator-output={out}/generators.inc')
run('update_build_version.py', str(T / 'CHANGES'), f'{out}/build-version.inc')


def files(var):
    m = re.search(var + r'\s*:=\s*\\\n((?:.*\\\n)*.*\n)', mk)
    return [f.strip() for f in m.group(1).replace('\\\n', ' ').split() if f.strip().endswith('.cpp')] if m else []


src = files('SPVTOOLS_SRC_FILES') + files('SPVTOOLS_OPT_SRC_FILES')
if len(src) < 100: sys.exit(f'gen.py: only {len(src)} sources found in Android.mk')
(out / 'sources.cmake').write_text('set(DMSPVOPT_SOURCES\n' + ''.join(f'  "{(T / s).as_posix()}"\n' for s in src) + ')\n')
print(f'gen.py: {len(src)} SPIRV-Tools sources, tables in {out}')
