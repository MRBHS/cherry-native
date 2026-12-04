package dev.nxnative.android;

/** DEF-A A4: BuildRoots on the JVM, driven by dm/tools/tests/test_android_buildroots.py. Prints "ok &lt;checks&gt;"; exits non-zero on the first failure. */
public final class BuildRootsJvmTest {
    static final String Z = "0400486024DEC000", S1 = "0100ABCD00010000";
    private static int n;

    static void eq(String got, String want, String what) {
        n++;
        if (got == null ? want != null : !got.equals(want)) { System.out.println("FAIL " + what + ": got " + got + ", want " + want); System.exit(1); }
    }

    public static void main(String[] args) {
        String r = "/storage/emulated/0/Builds";
        // a 273-style pack: <root>/<id>/<id>-work/android-pack → the root, never the -work folder (the bug 273 had)
        eq(BuildRoots.root(r + "/" + Z + "/" + Z + "-work/android-pack", Z), r, "legacy pack");
        // a pack beside the dump: <dir>/<id>-work/android-pack → <dir>
        eq(BuildRoots.root("/storage/emulated/0/Games/" + Z + "-work/android-pack", Z), "/storage/emulated/0/Games", "beside the dump");
        // the console layout: <root>/SWITCH2/<id>/<id>-work/android-pack and SWITCH1
        eq(BuildRoots.root(r + "/SWITCH2/" + Z + "/" + Z + "-work/android-pack", Z), r, "SWITCH2 pack");
        eq(BuildRoots.root(r + "/SWITCH1/" + S1 + "/" + S1 + "-work/android-pack", S1), r, "SWITCH1 pack");
        // a repaired pack (<id>-prepare-<uuid>) under the work folder
        eq(BuildRoots.root(r + "/" + Z + "/" + Z + "-work/" + Z + "-prepare-1234", Z), r, "prepare pack");
        // the app's own storage is never a build folder
        eq(BuildRoots.root("/storage/emulated/0/Android/data/dev.nxnative.android/files/packs/" + Z, Z), null, "app storage");
        eq(BuildRoots.root("/data/user/0/dev.nxnative.android/files/packs/" + Z, Z), null, "app data");
        eq(BuildRoots.root(null, Z), null, "no pack");
        // a job's paths follow a moved folder, escaped or not; others stay
        String from = r + "/" + Z, to = r + "/SWITCH2/" + Z;
        eq(BuildRoots.moved("{\"pack\":\"" + from + "/" + Z + "-work/android-pack\"}", from, to), "{\"pack\":\"" + to + "/" + Z + "-work/android-pack\"}", "moved");
        eq(BuildRoots.moved("{\"pack\":\"" + from.replace("/", "\\/") + "\\/x\"}", from, to), "{\"pack\":\"" + to.replace("/", "\\/") + "\\/x\"}", "moved escaped");
        eq(BuildRoots.moved("{\"dump\":\"/other/x\"}", from, to), "{\"dump\":\"/other/x\"}", "not moved");
        System.out.println("ok " + n);
    }
}
