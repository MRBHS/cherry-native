package dev.nxnative.android;

/**
 * 297 S1: the engine versions a pack is checked and built against: the Switch 2 engine's (BuildConfig, this tree) or, for a Switch 1 game, the S1 engine's
 * (Peanuts 0.1.11, dev.nxnative.android.s1.S1Config). A process works on one console at a time: the game process (Native.load), a Prepare job
 * (PackService, BuildService) or the game page (GamePage) names its title with {@link #use}. 0400... titles always read BuildConfig.
 */
public final class Chains {
    private Chains() {}
    private static volatile boolean s1;

    /** The console of the title the process now works on */
    public static void use(String titleId) { s1 = titleId != null && titleId.startsWith("01") && Profile.isS1(titleId.toUpperCase(java.util.Locale.ROOT)); }
    public static boolean s1() { return s1; }
    public static boolean s1(String titleId) { return titleId != null && titleId.startsWith("01") && Profile.isS1(titleId.toUpperCase(java.util.Locale.ROOT)); }

    public static String VK() { return s1 ? dev.nxnative.android.s1.S1Config.NX_DMSH_VK_CHAIN : BuildConfig.NX_DMSH_VK_CHAIN; }
    public static String CHAIN() { return s1 ? dev.nxnative.android.s1.S1Config.NX_DMSH_CHAIN : BuildConfig.NX_DMSH_CHAIN; }
    public static String ABI() { return s1 ? dev.nxnative.android.s1.S1Config.NX_DMSH_VK_ABI : BuildConfig.NX_DMSH_VK_ABI; }
    public static String ABI_COMPAT() { return s1 ? "" : BuildConfig.NX_DMSH_VK_ABI_COMPAT; }
    public static String ABI_SAME() { return s1 ? "" : BuildConfig.NX_DMSH_VK_ABI_SAME; }
    public static String KNOWN_FROM() { return s1 ? "" : BuildConfig.NX_KNOWN_FROM; }
    public static String REWRITER() { return s1 ? dev.nxnative.android.s1.S1Config.NX_REWRITER : BuildConfig.NX_REWRITER; }
    public static String XLATE_SOURCE() { return s1 ? dev.nxnative.android.s1.S1Config.NX_XLATE_SOURCE : BuildConfig.NX_XLATE_SOURCE; }

    // Per-title forms, for code that knows its game (the UI process lists both consoles' games at once): the title's own console, else the process's
    private static boolean on(String titleId) { return titleId != null ? s1(titleId) : s1; }
    public static String VK(String titleId) { return on(titleId) ? dev.nxnative.android.s1.S1Config.NX_DMSH_VK_CHAIN : BuildConfig.NX_DMSH_VK_CHAIN; }
    public static String ABI(String titleId) { return on(titleId) ? dev.nxnative.android.s1.S1Config.NX_DMSH_VK_ABI : BuildConfig.NX_DMSH_VK_ABI; }
    public static String ABI_COMPAT(String titleId) { return on(titleId) ? "" : BuildConfig.NX_DMSH_VK_ABI_COMPAT; }
    public static String ABI_SAME(String titleId) { return on(titleId) ? "" : BuildConfig.NX_DMSH_VK_ABI_SAME; }
    public static String CHAIN(String titleId) { return on(titleId) ? dev.nxnative.android.s1.S1Config.NX_DMSH_CHAIN : BuildConfig.NX_DMSH_CHAIN; }
    public static String REWRITER(String titleId) { return on(titleId) ? dev.nxnative.android.s1.S1Config.NX_REWRITER : BuildConfig.NX_REWRITER; }
    /** The title a pack folder is for (its pack.tsv title_id row), null when it has none */
    public static String idOf(java.io.File packDir) {
        try (java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(new java.io.File(packDir, "pack.tsv")))) {
            for (String l; (l = r.readLine()) != null; ) if (l.startsWith("title_id\t")) return l.substring(9).trim().toUpperCase(java.util.Locale.ROOT);
        } catch (java.io.IOException | RuntimeException e) { }
        return null;
    }
}