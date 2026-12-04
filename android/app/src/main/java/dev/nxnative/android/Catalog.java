package dev.nxnative.android;

import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;

/**
 * 298 item 2: the one answer to "does this app run this title": a Switch 2 title (0400...) with a profile of this tree (BuildConfig.NX_PROFILES), or a Switch 1 title
 * (0100...) of the Peanuts 0.1.11 catalog (dev.nxnative.android.s1.S1Config.NX_PROFILES). The cover's tape (CoverMarks, through LibraryScanner's status), the
 * library's filters and Native.load all ask here.
 */
public final class Catalog {
    private Catalog() {}

    public static boolean supported(String titleId) {
        if (titleId == null || titleId.length() != 16) return false;
        String id = titleId.toUpperCase(Locale.ROOT);
        return (id.startsWith("04") || id.startsWith("01")) && Names.MAP.containsKey(id);
    }

    /** Every supported title with its catalog name (both consoles) */
    public static Map<String, String> names() { return Names.MAP; }

    private static final class Names {
        static final Map<String, String> MAP;
        static {
            Map<String, String> out = new LinkedHashMap<>();
            add(out, BuildConfig.NX_PROFILES, "04");
            add(out, dev.nxnative.android.s1.S1Config.NX_PROFILES, "01");
            MAP = Collections.unmodifiableMap(out);
        }
        private static void add(Map<String, String> out, String table, String prefix) {
            for (String line : table.split("\n")) {
                String[] c = line.split("\t");
                if (c.length >= 1 && c[0].matches("[0-9A-F]{16}") && c[0].startsWith(prefix)) out.put(c[0], c.length > 1 && !c[1].isEmpty() ? c[1] : c[0]);
            }
        }
    }
}
