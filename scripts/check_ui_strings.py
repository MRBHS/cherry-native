#!/usr/bin/env python3
"""DEF-B B7: fails (exit 1) when an interface class shows an English literal instead of a string resource: a row's title or value, a button, a heading,
a dialog's title, message or buttons, a toast, setText. The launcher's text lives in res/values*/strings*.xml (Portuguese in values-pt-rBR, written by
hand). Log lines (Native.note, Log.*) and the env / key names stay English and are not checked. Run from the repository: python3 scripts/check_ui_strings.py
(the APK's preBuild runs it too)."""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'android', 'app', 'src', 'main', 'java')
LIT = r'("(?:[^"\\]|\\.)*")'
CALLS = re.compile(
    r'new (?:P?Ui)\.Setting\([^,]+,\s*"[^"]*",\s*' + LIT
    + r'|\.setText\(\s*' + LIT
    + r'|PUi\.(?:text|button|heading|small|body|title|chip|action)\(\s*\w+\s*,\s*(?:R\.drawable\.\w+\s*,\s*)?' + LIT
    + r'|\bUi\.(?:text|button|heading|small|body|section|chip)\(\s*\w+\s*,\s*' + LIT
    + r'|\.setTitle\(\s*' + LIT
    + r'|\.setMessage\(\s*' + LIT
    + r'|Toast\.makeText\([^,]+,\s*' + LIT
    + r'|(?<!Native)\.value\(\s*' + LIT
    + r'|(?<!Native)\.note\(\s*' + LIT
    + r'|set(?:Positive|Negative|Neutral)Button\(\s*' + LIT)
WORD = re.compile(r'[A-Za-z]{2,}')


def hits(text):
    for m in CALLS.finditer(text):
        lit = next(g for g in m.groups() if g)
        if WORD.search(lit[1:-1]):
            yield text.count('\n', 0, m.start()) + 1, lit


def main():
    bad = []
    for dp, _, fs in os.walk(ROOT):
        for f in sorted(fs):
            if not f.endswith('.java'):
                continue
            p = os.path.join(dp, f)
            with open(p, encoding='utf-8') as fh:
                for line, lit in hits(fh.read()):
                    bad.append(f'{os.path.relpath(p, ROOT)}:{line}: {lit}')
    for b in bad:
        print(b)
    if bad:
        print(f'{len(bad)} visible English literal(s): put the text in res/values/strings*.xml and its Portuguese in values-pt-rBR (by hand)', file=sys.stderr)
        return 1
    print('ok: no visible English literal in the interface classes')
    return 0


if __name__ == '__main__':
    sys.exit(main())
