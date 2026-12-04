"""DEF-A A4: the build-folder paths (BuildRoots.java) on the JVM: a pack's build folder is never its <title ID>-work folder (the 273 migration's bug), the console
layout SWITCHn/<title ID>/ is understood, the app's own storage is never one, and a moved folder's job paths follow it. Skipped without a JDK."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/main/java/dev/nxnative/android/BuildRoots.java'
TEST = REPO / 'android/app/src/jvmtest/java/dev/nxnative/android/BuildRootsJvmTest.java'


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class BuildRootsJvm(unittest.TestCase):
    def test_roots(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            r = subprocess.run(['javac', '-Xlint:all', '-Werror', '-d', str(d), str(SRC), str(TEST)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            r = subprocess.run(['java', '-cp', str(d), 'dev.nxnative.android.BuildRootsJvmTest'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertTrue(r.stdout.startswith('ok '), r.stdout)


if __name__ == '__main__':
    unittest.main()
