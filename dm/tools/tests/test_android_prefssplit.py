"""DEF-B B1/B2: the launcher's settings in three files (PrefsSplit, PrefsSplitJvmTest: the migration key by key) and the two consoles' settings panels
(SettingsSections, SettingsSplitJvmTest: no row of one console on the other's page, every row's string in English and Portuguese). Skipped without a JDK."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
MAIN = REPO / 'android/app/src/main/java'
JVM = REPO / 'android/app/src/jvmtest/java'
RES = REPO / 'android/app/src/main/res'
SRC = [MAIN / 'dev/nxnative/android/PrefsSplit.java', MAIN / 'dev/peanuts/ui/SettingsSections.java',
       JVM / 'dev/nxnative/android/PrefsSplitJvmTest.java', JVM / 'dev/peanuts/ui/SettingsSplitJvmTest.java',
       MAIN / 'dev/peanuts/ui/DeviceScreens.java', JVM / 'dev/peanuts/ui/DeviceScreensJvmTest.java']   # DEF-B B6: Peanuts 0.1.10's DeviceScreens with its own test


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class PrefsSplitJvm(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = Path(tempfile.mkdtemp(prefix='prefssplit_'))
        r = subprocess.run(['javac', '-encoding', 'UTF-8', '-d', str(cls.tmp), *map(str, SRC)], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr

    @classmethod
    def tearDownClass(cls): shutil.rmtree(cls.tmp, ignore_errors=True)

    def run_java(self, cls, *a):
        r = subprocess.run(['java', '-cp', str(self.tmp), cls, *a], capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stderr + r.stdout)
        self.assertTrue(r.stdout.startswith('ok '), r.stdout)

    def test_migration_key_by_key(self): self.run_java('dev.nxnative.android.PrefsSplitJvmTest')

    def test_settings_split(self): self.run_java('dev.peanuts.ui.SettingsSplitJvmTest', str(RES))

    def test_device_screens(self): self.run_java('dev.peanuts.ui.DeviceScreensJvmTest')


if __name__ == '__main__':
    unittest.main()
