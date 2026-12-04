#!/usr/bin/env python3
"""Evolved 272 release check: exits 1 when the APK lacks anything the 272 delivery requires.

  python3 scripts/evolved_verify_272.py <apk> [--build-tools <dir>] [--tools-zip <path inside the apk>]

Checks: versionCode 272 / versionName 0.2.23.16 (aapt2), the signer certificate, zipalign, the build tag (no
unknown), strings in the Ocarina of Time host library, strings in the DEX, the tools archive. Prints one line per
check (PASS / FAIL) and a summary. Never relaxes a check: a missing feature is a FAIL.
"""
import argparse, hashlib, re, subprocess, sys, zipfile
from pathlib import Path

CERT = 'fc50e41d5f86954fce2c2407d0d1668c6a52d37a463dc7644d3e37e6ba9d4f52'
HOST = 'lib/arm64-v8a/libnxhost_0400486024DEC000.so'
HOST_STRINGS = ['DM_RES_SCALE', 'DM_VK_VRS', 'DM_VK_OOT_HOTPASS_VRS', 'VK_KHR_fragment_shading_rate', 'DM_VK_PRESENT_ORDER',
                'DM_LSFG_PACE_GAME', 'FRAME_STEP_120', 'DM_NVN_VIS_NEED', 'DM_NVN_PASS_SPLIT']
DEX_STRINGS = ['dev/peanuts/', 'ResScale', 'Resolution', 'Mode', 'Upscaler', 'VRS', 'prod.keys', '.xci', '.nsz', '.xcz', 'AutoCover']


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('apk')
    ap.add_argument('--build-tools', help='Android build-tools folder (aapt2, apksigner, zipalign); without it those checks FAIL')
    ap.add_argument('--commit', help='the 12-hex commit the APK was built from (default: git rev-parse --short=12 HEAD)')
    a = ap.parse_args()
    apk = Path(a.apk); results = []
    ok = lambda name, cond, detail='': results.append((name, bool(cond), detail))
    z = zipfile.ZipFile(apk)
    names = set(z.namelist())

    bt = Path(a.build_tools) if a.build_tools else None
    def tool(n):
        for c in (n, n + '.exe', n + '.bat'):
            if bt and (bt / c).exists(): return str(bt / c)
        return None
    def run(cmd):
        try: return subprocess.run(cmd, capture_output=True, text=True, shell=cmd[0].endswith('.bat'))
        except OSError as e: return None
    aapt = tool('aapt2'); r = run([aapt, 'dump', 'badging', str(apk)]) if aapt else None
    badge = r.stdout if r else ''
    ok('versionCode 272', "versionCode='272'" in badge)
    ok('versionName 0.2.23.16', "versionName='0.2.23.16'" in badge)
    ok('package dev.nxnative.android.evolved', "name='dev.nxnative.android.evolved'" in badge)
    signer = tool('apksigner'); r = run([signer, 'verify', '--print-certs', str(apk)]) if signer else None
    ok('signature ' + CERT[:8] + '…' + CERT[-4:], r is not None and r.returncode == 0 and CERT in r.stdout)
    za = tool('zipalign'); r = run([za, '-c', '-P', '16', '4', str(apk)]) if za else None
    ok('zipalign', r is not None and r.returncode == 0)

    dex = b''.join(z.read(n) for n in names if re.fullmatch(r'classes\d*\.dex', n))
    # BuildConfig.NX_COMMIT / NX_BRANCH (build.gradle; the launcher joins them as NX_BUILD_TAG, the host gets DM_BUILD_COMMIT): the commit given, or git's HEAD here
    commit = a.commit
    if not commit:
        try: commit = subprocess.run(['git', 'rev-parse', '--short=12', 'HEAD'], capture_output=True, text=True, cwd=Path(__file__).resolve().parent).stdout.strip()
        except OSError: commit = ''
    ok('build tag without unknown (NX_COMMIT ' + (commit or '?') + ')', bool(commit) and commit.encode() in dex)
    host = z.read(HOST) if HOST in names else b''
    ok('OoT host library present', bool(host), HOST)
    for s in HOST_STRINGS: ok('host: ' + s, s.encode() in host)
    for s in DEX_STRINGS: ok('dex: ' + s, s.encode() in dex)
    ok('lib: libnximport.so (Switch 1 importer)', 'lib/arm64-v8a/libnximport.so' in names)
    tz = [n for n in names if n.endswith('tools.zip')]
    tools = zipfile.ZipFile(__import__('io').BytesIO(z.read(tz[0]))) if tz else None
    tn = tools.namelist() if tools else []
    ok('tools.zip: scene_res.py (fixed_<factor> overlays)', any(n.endswith('scene_res.py') for n in tn), tz[0] if tz else 'no tools.zip')
    ok('tools.zip: OoT profile has fixed_ rows', any(n.endswith('0400486024DEC000/game.tsv') and b'fixed_050' in tools.read(n) for n in tn) if tools else False)

    fails = [r for r in results if not r[1]]
    for name, good, detail in results: print(('PASS ' if good else 'FAIL ') + name + (f'  ({detail})' if detail else ''))
    print(f'sha256 {hashlib.sha256(apk.read_bytes()).hexdigest()}')
    print(f'{len(results) - len(fails)}/{len(results)} checks pass' + (f'; {len(fails)} FAIL' if fails else ''))
    sys.exit(1 if fails else 0)


if __name__ == '__main__':
    main()
