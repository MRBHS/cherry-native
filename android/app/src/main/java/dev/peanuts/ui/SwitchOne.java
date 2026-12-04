package dev.peanuts.ui;

import android.content.Context;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * EVOLVED: 272 — the Switch 1 side of the library, in folders of its own beside the Switch 2 ones (igawa6/peanuts-native@4ae5c269's import flow, the folders kept
 * apart as Evolved asks): <app files>/switch1/{keys,packs,shaders,saves,covers}. Keys are the user's own files, copied here from their pick; the app never ships nor
 * downloads keys or firmware. A title ID starting with 01 is a Switch 1 game, 04 a Switch 2 one (the library's filter).
 */
public final class SwitchOne {
    private SwitchOne() {}
    public static final String[] CONTAINERS = {".nsp", ".xci", ".nsz", ".xcz"};
    public static final String PROD_KEYS = "prod.keys", TITLE_KEYS = "title.keys";

    public static File root(Context c) { File e = c.getExternalFilesDir(null); return new File(e != null ? e : c.getFilesDir(), "switch1"); }
    public static File dir(Context c, String kind) { File d = new File(root(c), kind); d.mkdirs(); return d; }
    public static File keys(Context c) { return dir(c, "keys"); }
    public static File packs(Context c) { return dir(c, "packs"); }
    public static File covers(Context c) { return dir(c, "covers"); }

    /** Whether a file name is a container the importer reads (NSP, XCI, NSZ, XCZ) */
    public static boolean container(String name) {
        String n = name == null ? "" : name.toLowerCase(java.util.Locale.ROOT);
        for (String x : CONTAINERS) if (n.endsWith(x)) return true;
        return false;
    }
    /** Switch 1 (01…) or Switch 2 (04…) by title ID; 0 when it is neither */
    public static int generation(String titleId) { return titleId == null || titleId.length() < 2 ? 0 : titleId.startsWith("01") ? 1 : titleId.startsWith("04") ? 2 : 0; }
    /** The library filter: 0 all, 1 Switch 1 only, 2 Switch 2 only */
    public static List<String> filter(List<String> titleIds, int which) {
        List<String> out = new ArrayList<>();
        for (String t : titleIds) if (which == 0 || generation(t) == which) out.add(t);
        return out;
    }
    /** The .nup packs imported so far */
    public static List<File> imported(Context c) {
        List<File> out = new ArrayList<>(); File[] fs = packs(c).listFiles((d, n) -> n.endsWith(".nup"));
        if (fs != null) for (File f : fs) out.add(f);
        return out;
    }
}
