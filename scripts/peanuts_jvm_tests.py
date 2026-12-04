#!/usr/bin/env python3
"""296: runs the Peanuts 0.1.11-1 JVM tests that came in with its interface (android/app/src/jvmtest/java/dev/peanuts). Each test is compiled with the
launcher's sources on the source path (javac compiles only the classes the test reaches) and android.jar for the compile only, then run on the JVM; a test
prints "ok <n>" and exits 0. Usage: peanuts_jvm_tests.py <android.jar> [test name ...]. Exits 1 when a test listed in jvm_tests.txt fails; with names,
only those run. The list (android/app/src/jvmtest/peanuts_jvm_tests.txt) is the tests of plain-Java classes; a test whose class needs Android at run
time is not in it (javac with android.jar compiles it, but the JVM has no Android to run it)."""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.join(HERE, '..', 'android', 'app', 'src')
MAIN = os.path.join(APP, 'main', 'java')
TESTS = os.path.join(APP, 'jvmtest', 'java')
MISTEL = os.path.join(HERE, '..', 'dm', 'third_party', 'mistel', 'java')
GEN = os.path.join(HERE, '..', 'android', 'app', 'build', 'generated', 'source', 'buildConfig', 'release')
LIST = os.path.join(APP, 'jvmtest', 'peanuts_jvm_tests.txt')


def tool(name):
    home = os.environ.get('JAVA_HOME')
    if home:
        p = os.path.join(home, 'bin', name + ('.exe' if os.name == 'nt' else ''))
        if os.path.isfile(p):
            return p
    return name


def run(line, android_jar):
    test, *args = line.split()
    rel = test.replace('.', os.sep) + '.java'
    with tempfile.TemporaryDirectory(prefix='pjvm_') as out:
        c = subprocess.run([tool('javac'), '-encoding', 'UTF-8', '-nowarn', '-proc:none', '-d', out, '-sourcepath', os.pathsep.join([MAIN, TESTS, MISTEL, GEN]),
                            '-cp', android_jar, os.path.join(TESTS, rel)], capture_output=True, text=True)
        if c.returncode:
            return False, 'compile: ' + (c.stdout + c.stderr)[-1500:]
        work = os.path.join(out, 'work')
        os.makedirs(work)
        args = [x.replace('{tmp}', work) for x in args]
        r = subprocess.run([tool('java'), '-cp', out, test] + args, capture_output=True, text=True, timeout=300)
        ok = r.returncode == 0 and r.stdout.strip().split('\n')[-1].startswith('ok')
        return ok, (r.stdout + r.stderr)[-1500:]


def all_tests():
    found = []
    root = os.path.join(TESTS, 'dev', 'peanuts')
    for dp, _, fs in os.walk(root):
        for f in sorted(fs):
            if f.endswith('JvmTest.java'):
                found.append(os.path.relpath(os.path.join(dp, f), TESTS)[:-5].replace(os.sep, '.'))
    return sorted(found)


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    jar = argv[1]
    if argv[2:] == ['--all']:
        names = all_tests()
    elif argv[2:]:
        names = argv[2:]
    else:
        with open(LIST, encoding='utf-8') as fh:
            names = [l.strip() for l in fh if l.strip() and not l.startswith('#')]
    bad = 0
    for t in names:
        ok, text = run(t, jar)
        print(('ok   ' if ok else 'FAIL ') + t + ('' if ok else '\n' + text))
        bad += not ok
    print(f'{len(names) - bad}/{len(names)} Peanuts JVM tests passed')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
