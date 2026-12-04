package dev.nxnative.android;

import java.io.File;

/**
 * DEF-A A4: the build-folder paths, with no Android in them (EvolvedMigration uses them; BuildRootsJvmTest checks them). A build folder holds one folder per
 * game, &lt;title ID&gt;/ (before 291) or SWITCHn/&lt;title ID&gt;/ (since), and a game's job and pack live in &lt;title ID&gt;-work/ inside it.
 */
final class BuildRoots {
    private BuildRoots() {}

    /**
     * The build folder a pack lives under: the folder holding its &lt;title ID&gt;/ (or SWITCHn/) folder, or for a pack beside the dump (&lt;dir&gt;/&lt;id&gt;-work/android-pack)
     * the dump's folder. Never a "-work" folder (273 adopted those), never the app's own storage; null when there is none.
     */
    static String root(String packDir, String titleId) {
        if (packDir == null || titleId == null) return null;
        File f = new File(packDir).getAbsoluteFile();
        for (int i = 0; i < 4 && f != null; i++) {
            String n = f.getName();
            if (n.endsWith("-work") || n.equals("android-pack") || n.equals("pack") || n.startsWith(titleId + "-prepare-")) { f = f.getParentFile(); continue; }
            if (n.equalsIgnoreCase(titleId)) f = f.getParentFile();
            break;
        }
        if (f == null) return null;
        if (f.getName().equals("SWITCH1") || f.getName().equals("SWITCH2")) f = f.getParentFile();
        String p = f == null ? null : f.getPath().replace('\\', '/');
        if (p == null || f.getName().endsWith("-work") || p.contains("/Android/data/") || p.startsWith("/data/")) return null;
        return f.getPath();
    }

    /** path with its prefix from/ moved to to/ (a JSON text's escaped slashes too); unchanged when it is not under from/ */
    static String moved(String text, String from, String to) {
        if (text == null) return null;
        String a = from + "/", b = to + "/";
        return text.replace(a, b).replace(a.replace("/", "\\/"), b.replace("/", "\\/"));
    }
}
