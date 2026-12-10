"""Every activity the app starts by class (new Intent(…, X.class)) is declared in the manifest: an undeclared one crashes the app at the tap
(ActivityNotFoundException; Settings › Display › Companion started CompanionImport, which had no entry)."""
import re
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/main/java/dev/nxnative/android'
MANIFEST = REPO / 'android/app/src/main/AndroidManifest.xml'


class ManifestActivities(unittest.TestCase):
    def test_started_activities_are_declared(self):
        started = set()
        for f in SRC.glob('*.java'):
            started |= set(re.findall(r'new Intent\([^;]*?,\s*([A-Z]\w*)\.class\)', f.read_text(encoding='utf-8')))
        declared = set(re.findall(r'<activity\s+android:name="\.(\w+)"', MANIFEST.read_text(encoding='utf-8')))
        self.assertIn('CompanionImport', started)
        self.assertEqual(sorted(started - declared), [])


if __name__ == '__main__':
    unittest.main()
