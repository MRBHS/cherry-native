"""The Android app's split outputs (android/app/src/ondevice Outputs.java): the split writes into split/ in place and the folder counts as complete only once a
marker is written after every output is synced, so Prepare never renames a folder on shared storage (MediaProvider may refuse that with EPERM,
BananaNative issue #1) and a stop at any point never leaves cut tables accepted. Skipped without a JDK."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/ondevice/java/dev/nxnative/android/Outputs.java'
TEST = REPO / 'android/app/src/jvmtest/java/dev/nxnative/android/OutputsJvmTest.java'
PACK_SERVICE = REPO / 'android/app/src/ondevice/java/dev/nxnative/android/PackService.java'


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class SplitOutputs(unittest.TestCase):
    def test_marker(self):
        tmp = Path(tempfile.mkdtemp(prefix='outputs_'))
        try:
            classes = tmp / 'classes'
            subprocess.run(['javac', '-d', str(classes), str(SRC), str(TEST)], check=True)
            work = tmp / 'work'; work.mkdir()
            r = subprocess.run(['java', '-cp', str(classes), 'dev.nxnative.android.OutputsJvmTest', str(work)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertIn('all ok', r.stdout)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


class NoFolderRename(unittest.TestCase):
    def test_split_not_renamed(self):
        """The split step writes into split/ and marks it, with no folder rename (Files.move of a folder) left in PackService"""
        s = PACK_SERVICE.read_text(encoding='utf-8')
        self.assertIn('Outputs.begin(split)', s)
        self.assertIn('Outputs.finish(split)', s)
        self.assertIn('Outputs.complete(split)', s)
        # The only move left is the imported output's staging file to its final name (a file, not a folder)
        self.assertEqual(s.count('Files.move('), s.count('Files.move(staging.toPath(), new File(captured, name).toPath()'))


class OutputsThatWent(unittest.TestCase):
    """BananaNative issue #3: job.json beside the dump outlives the app's pack folder (gone with an uninstall), so a step recorded done is checked against its
    outputs before the pack step uses them, and runs again when they went (OutputsJvmTest checks Outputs.redo and the checks themselves)"""
    def test_wired(self):
        s = PACK_SERVICE.read_text(encoding='utf-8')
        work = s[s.index('private void work()'):s.index('private void finished()')]
        self.assertLess(work.index('dropMissing(j, "before it goes on")'), work.index('while ((i = j.next()) >= 0)'), 'checked before the steps run')
        self.assertIn('j.codeModules(Outputs.codeModules(j.pack()))', work, 'the rewrite records the modules it wrote')
        pack = s[s.index('case "pack": {'):s.index('default:\n                return "unknown step "')]
        self.assertLess(pack.index('dropMissing(j, "before the pack step")'), pack.index('"--keep-code"'), 'the pack step goes back instead of stopping')
        self.assertIn('return "interrupted"', pack)
        job = (SRC.parent / 'Job.java').read_text(encoding='utf-8')
        self.assertIn('USES = {null, {PACK}, null, {PACK}, null}', job)
        self.assertIn('Outputs.codeComplete(pack(), codeModules())', job)
        self.assertIn('Outputs.libraryComplete(shaderCache(), BuildConfig.NX_DMSH_VK_CHAIN)', job)
        fake = (SRC.parent / 'FakeEngine.java').read_text(encoding='utf-8')
        self.assertIn('".android.key"', fake, 'the simulated rewrite writes the key the check looks for')

    def test_stale_pack_requeues_invalidated_steps_once(self):
        service = PACK_SERVICE.read_text()
        self.assertIn('int STALE_CODE = 3;', service)
        self.assertIn('int STALE_SURVEY = 4;', service)
        self.assertLess(service.index('retriedRewrite = false;'), service.index('while ((i = j.next()) >= 0)'))
        retry = service[service.index('if (i == Job.PACK && (code == STALE_CODE || code == STALE_SURVEY) && !retriedRewrite)'):service.index('if (code != 0)', service.index('Log.i(TAG, s + ": exit "'))]
        self.assertIn('retriedRewrite = true;', retry)
        self.assertIn('j.retryRewrite(code == STALE_SURVEY);', retry)
        self.assertIn('save(j, true);', retry)
        self.assertIn('return "interrupted";', retry)
        job = (SRC.parent / 'Job.java').read_text()
        retry = job.split('synchronized void retryRewrite(boolean staleSurvey)', 1)[1].split('\n    }', 1)[0]
        self.assertIn('o.put("redo_code", true)', retry)
        before, conditional = retry.split('if (staleSurvey) {')
        survey, after = conditional.split('}', 1)
        self.assertIn('o.remove("shader_cache")', survey)
        self.assertEqual([line.strip() for line in survey.splitlines() if 'stepState(' in line],
                         ['stepState("split", "pending");', 'stepState("shaders", "pending");'])
        self.assertEqual([line.strip() for line in (before + after).splitlines() if 'stepState(' in line],
                         ['stepState("rewrite", "pending");', 'stepState("pack", "pending");'])



class ShaderResultsInAppStorage(unittest.TestCase):
    """The shaders step's results (DMSH_VK_RESULTS) are a file a shader. Beside the job on shared storage each was written, synced and renamed through FUSE,
    the folder grew to the profile's whole count, and Mario Tennis Fever's 35,045 took over two hours on an Odin 3, its cores mostly idle. They go where
    the split's kept scan results are, in the app's own storage (Outputs.results; OutputsJvmTest checks the rule)"""
    def test_wired(self):
        s = PACK_SERVICE.read_text(encoding='utf-8')
        self.assertNotIn('new File(od, "xlate")', s)
        self.assertNotIn('new File(j.dir(), "xlate")', s)
        self.assertIn('xlate = j.results(this)', s)
        self.assertIn('PackEngine.setenv("DMSH_VK_RESULTS", xlate.getPath())', s)
        job = (SRC.parent / 'Job.java').read_text(encoding='utf-8')
        self.assertIn('Outputs.results(dir(), c.getNoBackupFilesDir(), cacheKey())', job)
        ondevice = (SRC.parent / 'Ondevice.java').read_text(encoding='utf-8')
        self.assertIn('j.deleteResults(a)', ondevice, "Delete working files deletes them too")


if __name__ == '__main__':
    unittest.main()
