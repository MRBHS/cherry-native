#!/usr/bin/env python3
"""293: fails (exit 1) when a Zelda preset in GameDisplay.java differs from android/app/zelda_env_ref.tsv (a key gone or changed, mesh included),
or when one of the host defaults listed as @engine rows (BUILD-A items 1-7) is no longer in its file.
The APK's preBuild runs it. An intended change updates the reference in the same commit."""
import os, re, sys
APP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'android', 'app')
SRC = os.path.join(APP, 'src', 'main', 'java', 'dev', 'nxnative', 'android', 'GameDisplay.java')
PRE = re.compile(r'static final Preset (\w+) = new Preset\(([^;]*)\);')

def main():
    src = {m.group(1): [a.strip().strip('"') for a in m.group(2).split(',')] for m in PRE.finditer(open(SRC, encoding='utf-8').read())}
    bad = []
    for line in open(os.path.join(APP, 'zelda_env_ref.tsv'), encoding='utf-8'):
        if line.startswith('#') or not line.strip():
            continue
        name, *want = line.rstrip('\n').split('\t')
        if name == '@engine':
            path, lit = want[0], '\t'.join(want[1:])
            if lit not in open(os.path.join(APP, '..', '..', path), encoding='utf-8').read():
                bad.append(f'{path}: the default {lit!r} is gone')
            continue
        if src.get(name) != want:
            bad.append(f'{name}: reference {want}, GameDisplay {src.get(name)}')
    for b in bad:
        print(b)
    if bad:
        print('Zelda preset differs from android/app/zelda_env_ref.tsv', file=sys.stderr)
        return 1
    print('ok: Zelda presets match zelda_env_ref.tsv')
    return 0

if __name__ == '__main__':
    sys.exit(main())