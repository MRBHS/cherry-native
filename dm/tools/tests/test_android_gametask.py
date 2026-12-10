"""The game's task (android/README.md, "The game's task"; docs/reference/threads.md, "Two game instances"): GameActivity has a task affinity of its own and leaves
Recents when it finishes, its screen's finish ends the :game process, a screen for another game while one runs says "stop it first" (RunGuard, on the JVM with
android/app/src/jvmtest's RunGuardJvmTest), and Stop goes through the activity's own end. The JVM part is skipped without a JDK."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/main/java/dev/nxnative/android'
TEST = REPO / 'android/app/src/jvmtest/java/dev/nxnative/android/RunGuardJvmTest.java'
MANIFEST = REPO / 'android/app/src/main/AndroidManifest.xml'


class Manifest(unittest.TestCase):
    def test_game_has_its_own_task(self):
        act = re.search(r'<activity\s[^>]*android:name="\.GameActivity"[^>]*>', MANIFEST.read_text())
        self.assertIsNotNone(act)
        a = act.group(0)
        self.assertIn('android:launchMode="singleTask"', a)
        self.assertIn('android:process=":game"', a)
        self.assertIn('android:taskAffinity="${applicationId}.game"', a)   # never Home's task: the icon cannot close the game's screen
        self.assertIn('android:autoRemoveFromRecents="true"', a)   # no empty card left once the game ends
        self.assertNotIn('excludeFromRecents', a)   # the game's card is the one Recents keeps


class Wiring(unittest.TestCase):
    def test_screen_end_ends_process(self):
        g = (SRC / 'GameActivity.java').read_text(encoding='utf-8')
        self.assertIn('RunGuard.endsProcess(isFinishing(), isChangingConfigurations())', g)
        self.assertIn('RunGuard.otherRunning(hostRunning', g)
        self.assertIn('finishAndRemoveTask()', g)
        self.assertIn('GameReturn.homeInRecents(this, false)', g)
        self.assertIn('GameReturn.homeInRecents(this, true)', (SRC / 'MainActivity.java').read_text(encoding='utf-8'))
        # Stop ends the screen and its task first (a bare kill left an empty card in Recents that started the game again)
        p = (SRC / 'SidePanel.java').read_text(encoding='utf-8')
        self.assertIn('((GameActivity) act).stop()', p)

    def test_stop_shows_home_by_name(self):
        # A game Home started ends on Home's screen, started by name before the game's task goes: the task order does not say so where a second screen takes the
        # focus at the game's start (the Thor: its lower screen brings the game's task forward as Recents does, which puts the phone's home screen between the
        # two tasks; aw39 to aw41 ended a game there). A frontend's game ends on Home too
        g = (SRC / 'GameActivity.java').read_text(encoding='utf-8')
        end = g[g.index('    void end() {'):g.index('    void stop() {')]
        self.assertLess(end.index('backToHome();'), end.index('finishAndRemoveTask();'))
        home = g[g.index('    void backToHome() {'):]; home = home[:home.index('\n    }\n')]
        self.assertNotIn('getBooleanExtra("frontend"', home)
        self.assertIn('new Intent(this, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)', home)
        # the lower screen's own call stays the one that gives the game's screen the focus back: moveTaskToFront left the lower screen focused with no window (aw42)
        self.assertIn('.moveToFront()', (SRC / 'ThorLowerScreen.java').read_text(encoding='utf-8'))


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class ResumedBeforeStart(unittest.TestCase):
    # onResume returns before Native.lifecycle(3) while the game has not started (the readiness check of a first start after an install comes first). The host then never
    # learned the screen was resumed, and the first Pause > Continue left the game OutOfFocus for good (input_android.c suspend_apply: InFocus only when resumed):
    # Ocarina of Time stopped its frames at a loading screen and waited for focus that never came. hostSetup, which every start and attach runs, sends it
    def test_host_setup_tells_the_host_it_is_resumed(self):
        t = (SRC / 'GameActivity.java').read_text()
        on_resume = t[t.index('protected void onResume()'):]
        self.assertLess(on_resume.index('if (!started) return;'), on_resume.index('Native.lifecycle(3)'), 'onResume no longer returns before lifecycle(3): this test is out of date')
        setup = t[t.index('private void hostSetup()'):]
        setup = setup[:setup.index('\n    }\n')]
        self.assertIn('if (resumedNow) Native.lifecycle(3);', setup)
        self.assertLess(setup.index('if (resumedNow) Native.lifecycle(3);'), setup.index('Native.motionStart()'))

    def test_continue_gives_focus_only_when_resumed(self):   # the host rule the fix relies on
        t = (REPO / 'dm/host/android/input_android.c').read_text()
        self.assertIn('if (g_resumed) dm_focus_set(1);', t)
        self.assertIn('case 3: g_resumed = 1;', t)


class Guard(unittest.TestCase):
    def test_run_guard(self):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(['javac', '-Xlint:all', '-Werror', '-d', d, str(SRC / 'RunGuard.java'), str(TEST)], check=True, capture_output=True, text=True)
            r = subprocess.run(['java', '-cp', d, 'dev.nxnative.android.RunGuardJvmTest'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertTrue(r.stdout.startswith('ok '), r.stdout)


if __name__ == '__main__':
    unittest.main()
