// PEANUTS: SetupSteps on the JVM (peanuts/tests/test_setup_steps.py); prints "ok <n>" or throws.
// 296 (Cherry): the Switch 2 step first, Later on every step, the setup ends whatever was left, and a set-up app never shows it again.
package dev.peanuts.setup;

import dev.peanuts.setup.SetupSteps.State;
import dev.peanuts.setup.SetupSteps.Step;

public final class SetupStepsJvmTest {
    private static int n;

    private static void eq(Object want, Object got) {
        n++;
        if (!String.valueOf(want).equals(String.valueOf(got))) throw new AssertionError("\nwant: " + want + "\n got: " + got);
    }

    public static void main(String[] a) {
        eq("[WELCOME, SWITCH2, ACCESS, KEYS, FIRMWARE, GAMES, DONE]", SetupSteps.ORDER);
        eq("[SWITCH2, ACCESS, KEYS, FIRMWARE, GAMES]", SetupSteps.COUNTED);

        // a fresh install: after the welcome, the Switch 2 step; nothing done, the cherry whole; the setup can still end (everything has Later)
        State st = new State();
        eq(Step.SWITCH2, SetupSteps.first(st));
        eq(Step.SWITCH2, SetupSteps.next(Step.WELCOME));
        eq(true, SetupSteps.canFinish(st));
        eq(false, SetupSteps.canGoOn(Step.SWITCH2, st));
        eq(false, SetupSteps.canGoOn(Step.ACCESS, st));
        eq(false, SetupSteps.canGoOn(Step.GAMES, st));
        eq(true, SetupSteps.canGoOn(Step.KEYS, st));
        eq(0f, SetupSteps.crack(Step.WELCOME, st));

        // every counted step can be left for later: Switch 2 and each Switch 1 step (file access, keys, firmware, the games)
        for (Step s : SetupSteps.COUNTED) eq(true, SetupSteps.optional(s));
        eq(false, SetupSteps.optional(Step.WELCOME));
        eq(false, SetupSteps.optional(Step.DONE));

        // a Switch 2 game added on its step: done, a fifth of the seam, Continue goes on to file access
        st.furthest = Step.SWITCH2;
        st.switch2 = true;
        eq(true, SetupSteps.canGoOn(Step.SWITCH2, st));
        eq(0.2f, SetupSteps.crack(Step.SWITCH2, st));
        eq(Step.ACCESS, SetupSteps.first(st));
        eq(Step.ACCESS, SetupSteps.next(Step.SWITCH2));

        // Switch 2 left for later instead: file access next, nothing cracked
        State later = new State();
        later.switch2Later = true;
        later.furthest = Step.ACCESS;
        eq(true, SetupSteps.left(Step.SWITCH2, later));
        eq(Step.ACCESS, SetupSteps.first(later));
        eq(0f, SetupSteps.crack(Step.ACCESS, later));

        // a Switch 2 player leaves every Switch 1 step: the end, which can finish
        State s2only = new State();
        s2only.switch2 = true;
        s2only.accessLater = s2only.keysLater = s2only.firmwareLater = s2only.gamesLater = true;
        eq(Step.DONE, SetupSteps.first(s2only));
        eq(true, SetupSteps.canFinish(s2only));
        eq(true, SetupSteps.left(Step.GAMES, s2only));
        // a step done after Later counts as done, not left
        s2only.access = true;
        eq(true, SetupSteps.done(Step.ACCESS, s2only));
        eq(false, SetupSteps.left(Step.ACCESS, s2only));

        // the Switch 1 path: access, keys, firmware, a game folder
        st.furthest = Step.GAMES;
        st.access = st.keys = st.firmware = true;
        eq(Step.GAMES, SetupSteps.first(st));
        st.gameFolders = 1;
        eq(true, SetupSteps.canGoOn(Step.GAMES, st));
        eq(Step.DONE, SetupSteps.first(st));
        eq(1f, SetupSteps.crack(Step.GAMES, st));
        eq(1f, SetupSteps.crack(Step.DONE, st));

        // "Step 1 of 5" for Switch 2, "Step 5 of 5" for the games; 0 for the welcome and the end
        eq(1, SetupSteps.number(Step.SWITCH2));
        eq(5, SetupSteps.number(Step.GAMES));
        eq(0, SetupSteps.number(Step.WELCOME));
        eq(0, SetupSteps.number(Step.DONE));
        eq(Step.WELCOME, SetupSteps.previous(Step.SWITCH2));
        eq(Step.SWITCH2, SetupSteps.previous(Step.ACCESS));

        // Home shows the setup only for an app never set up: no games listed, no game folder, the setup not done
        eq(true, SetupSteps.needed(0, false, 0));
        eq(false, SetupSteps.needed(0, true, 0));    // set up once (whatever was left): never again
        eq(false, SetupSteps.needed(1, false, 0));
        eq(false, SetupSteps.needed(0, false, 3));   // an install that lists games already

        // the keys a screen is kept by, and further
        eq(Step.SWITCH2, SetupSteps.of("switch2"));
        eq(null, SetupSteps.of("nothing"));
        eq(Step.GAMES, SetupSteps.further(Step.KEYS, Step.GAMES));
        eq(Step.WELCOME, SetupSteps.further(null, null));

        System.out.println("ok " + n);
    }
}
