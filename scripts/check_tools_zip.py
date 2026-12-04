#!/usr/bin/env python3
"""DEF-A A4: every script the on-device packer runs must be in tools.zip, and so must every repository module those scripts import.

Roots: each "<dir>/<name>.py" string literal under dm/ or scripts/ in the launcher's Java sources (PackService, Ondevice, ShaderUpgrade, ...). From each root its
imports are followed: "import x", "from x import y" and "from x.y import z" name a module that, when a file of that name is in the repository (the directories the
tools put on sys.path: the script's own folder, dm/tools, dm/games, dm/gfx/tools, scripts, dm/peanuts/*), must be in the zip too; a name with no file in the
repository is the standard library or python.zip's. A ".py" path literal inside a script is a root as well (runpy, subprocess).

Fails (exit 1) with the list of what is missing: a root that is not in the repository at all, or a file the zip lacks.
Usage: check_tools_zip.py <repo> <tools.zip> <java source dir>...
"""
import re
import sys
import zipfile
from pathlib import Path

LIT = re.compile(r'"((?:dm|scripts)/[A-Za-z0-9_./-]+\.py)"')
PYLIT = re.compile(r'''['"]((?:dm|scripts)/[A-Za-z0-9_./-]+\.py)['"]''')
IMP = re.compile(r'^\s*(?:from\s+([A-Za-z_][\w.]*)\s+import\b|import\s+([A-Za-z_][\w.]*(?:\s*,\s*[A-Za-z_][\w.]*)*))', re.M)
SEARCH = ['dm/tools', 'dm/games', 'dm/gfx/tools', 'scripts', 'dm/peanuts/reuse', 'dm/peanuts']


def roots(java_dirs):
    out = {}
    for d in java_dirs:
        for f in Path(d).rglob('*.java'):
            for m in LIT.finditer(f.read_text(encoding='utf-8', errors='replace')):
                out.setdefault(m.group(1), str(f))
    return out


def module_file(repo, here, name):
    first = name.split('.')[0]
    for d in [here] + SEARCH:
        p = repo / d / (name.replace('.', '/') + '.py')
        if p.is_file():
            return p.relative_to(repo).as_posix()
        p = repo / d / (first + '.py')
        if p.is_file():
            return p.relative_to(repo).as_posix()
    return None


# 297 S3: the Switch 1 jobs (Chains.use) run the same steps from the Switch 1 tree, s1/ in the zip (source/s1, Peanuts Native 0.1.11-1); these must be there
S1_STEPS = ['scripts/pack_android.py', 'dm/gfx/tools/shader_split.py', 'dm/peanuts/reuse/shader_reuse.py', 'dm/gfx/tools/vk_android_build.py', 'dm/peanuts/profile/gen_runtime_profile.py']


def check(repo, zpath, names, todo, prefix=''):
    seen, missing = set(), []
    while todo:
        path, by = todo.popitem()
        if path in seen:
            continue
        seen.add(path)
        f = repo / path
        if not f.is_file():
            missing.append(f'{path} (named by {by}): not in the repository')
            continue
        if prefix + path not in names:
            missing.append(f'{prefix}{path} (named by {by}): not in {zpath.name}')
        text = f.read_text(encoding='utf-8', errors='replace')
        here = Path(path).parent.as_posix()
        for m in IMP.finditer(text):
            for name in ([m.group(1)] if m.group(1) else [n.strip() for n in m.group(2).split(',')]):
                mf = module_file(repo, here, name)
                if mf and mf not in seen:
                    todo.setdefault(mf, path)
        for m in PYLIT.finditer(text):
            if m.group(1) not in seen and '*' not in m.group(1):
                todo.setdefault(m.group(1), path)
    return seen, missing


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    repo, zpath = Path(sys.argv[1]), Path(sys.argv[2])
    names = set(zipfile.ZipFile(zpath).namelist())
    seen, missing = check(repo, zpath, names, dict(roots(sys.argv[3:])))
    s1 = repo / 's1'
    if s1.is_dir():   # 297 S3: the Java's scripts that the Switch 1 tree has, and its steps, with their imports, under s1/
        todo = {p: by for p, by in roots(sys.argv[3:]).items() if (s1 / p).is_file()}
        for p in S1_STEPS: todo.setdefault(p, 'S1_STEPS')
        seen1, missing1 = check(s1, zpath, names, todo, 's1/')
        missing += missing1
        print('check_tools_zip: Switch 1: %d scripts under s1/' % len(seen1))
    if missing:
        print('check_tools_zip: FAIL: %d script(s) the packer runs are missing:' % len(missing))
        for x in sorted(missing):
            print('  ' + x)
        sys.exit(1)
    print('check_tools_zip: ok: %d scripts, every one in %s' % (len(seen), zpath.name))


if __name__ == '__main__':
    main()
