package dev.nxnative.android;

/**
 * EVOLVED: 273 — the thermal notice (GameActivity.thermalWatch) and the game mode request's log line (GameMode.request), apart from Android so the JVM test reads
 * them. The notice is quiet: a toast once a run, after 30 s at SEVERE or worse.
 */
final class ThermalText {
    private ThermalText() {}
    static final String NOTICE = "The phone is limiting the clocks (thermal status 3 or more for 30 s): frame rates fall until it cools";
    /** The ticks (two a second) the status must stay hot before the notice */
    static final int TICKS = 60;
    static boolean due(int hotTicks, boolean shown) { return hotTicks == TICKS && !shown; }
    static String gameModeLine(boolean asked, boolean accepted, String why) {
        return "[nxlaunch] game mode: " + (!asked ? "not asked (" + why + ")" : accepted ? "the system's game state set (GameManager.setGameState: gameplay, not interruptible), performance hint session on" : "asked, not accepted (" + why + ")");
    }
}
