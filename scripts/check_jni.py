#!/usr/bin/env python3
"""check_jni.py <apk> [--dexdump PATH] [--nm PATH]: every `native` method of dev.nxnative.android.* and dev.peanuts.* in the APK's DEX must have its JNI symbol
(Java_<class>_<method>, or the overloaded form Java_<class>_<method>__<args>) exported by one of the APK's arm64-v8a .so files. Prints each one missing and exits 1
when any is; 0 otherwise. Tools: dexdump (Android build-tools) and llvm-nm / nm (the NDK's), found on PATH or given. (EVOLVED: 274 §2)"""
import argparse, os, re, shutil, subprocess, sys, tempfile, zipfile

def find(name, given):
    if given: return given
    for n in (name, name + '.exe', name + '.bat'):
        p = shutil.which(n)
        if p: return p
    sys.exit(f'{name} not found: give --{name.replace("llvm-", "")} or put it on PATH')

def mangle(s):
    out = []
    for ch in s:
        if ch == '.' or ch == '/': out.append('_')
        elif ch == '_': out.append('_1')
        elif ch == ';': out.append('_2')
        elif ch == '[': out.append('_3')
        elif ch.isalnum() and ord(ch) < 128: out.append(ch)
        else: out.append('_0%04x' % ord(ch))
    return ''.join(out)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('apk'); ap.add_argument('--dexdump'); ap.add_argument('--nm'); a = ap.parse_args()
    dexdump = find('dexdump', a.dexdump); nm = a.nm or shutil.which('llvm-nm') or shutil.which('llvm-nm.exe') or find('nm', None)
    with tempfile.TemporaryDirectory() as t, zipfile.ZipFile(a.apk) as z:
        dexes = [n for n in z.namelist() if re.fullmatch(r'classes\d*\.dex', n)]
        libs = [n for n in z.namelist() if n.startswith('lib/arm64-v8a/') and n.endswith('.so')]
        for n in dexes + libs: z.extract(n, t)
        natives = set()
        for d in dexes:
            out = subprocess.run([dexdump, os.path.join(t, d)], capture_output=True, text=True, errors='replace').stdout
            cls = None; name = None
            for line in out.splitlines():
                m = re.match(r"\s*Class descriptor\s*:\s*'L([^;]+);'", line)
                if m: cls = m.group(1); continue
                m = re.match(r"\s*name\s*:\s*'([^']+)'", line)
                if m: name = m.group(1); continue
                if 'NATIVE' in line and line.strip().startswith('access') and cls and name and (cls.startswith('dev/nxnative/android/') or cls.startswith('dev/peanuts/')):
                    natives.add((cls, name))
        syms = set()
        for l in libs:
            out = subprocess.run([nm, '-D', '--defined-only', os.path.join(t, l)], capture_output=True, text=True, errors='replace').stdout
            for line in out.splitlines():
                f = line.split()
                if f and f[-1].startswith('Java_'): syms.add(f[-1])
    missing = []
    for cls, name in sorted(natives):
        base = 'Java_' + mangle(cls) + '_' + mangle(name)
        if base not in syms and not any(s.startswith(base + '__') for s in syms): missing.append(f'{cls.replace("/", ".")}.{name} ({base})')
    print(f'check_jni: {len(natives)} native methods in the DEX, {len(syms)} JNI symbols in {len(libs)} libraries')
    for m in missing: print('MISSING', m)
    print('check_jni: OK' if not missing else f'check_jni: {len(missing)} missing')
    return 1 if missing else 0

if __name__ == '__main__':
    sys.exit(main())
