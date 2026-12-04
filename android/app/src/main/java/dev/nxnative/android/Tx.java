package dev.nxnative.android;

import android.content.res.Resources;

/** The launcher's text from resources (the strings.xml files of res; English is the fallback), for the places that have no Context at hand.
 *  The Application's resources follow the app's language (Languages.apply: LocaleManager.setApplicationLocales), in every process. */
public final class Tx {   // DEF-B B7: public, the dev.peanuts classes take their text from resources too
    private Tx() {}

    private static Resources res() { return NxApp.app.getResources(); }

    /** A string; with arguments it is a format string with positional %1$s / %2$d */
    public static String s(int id, Object... args) { return args.length == 0 ? res().getString(id) : res().getString(id, args); }

    /** A list of labels (a string-array resource) */
    public static String[] arr(int id) { return res().getStringArray(id); }

    /** A string that depends on a count (plurals; the language picks the form) */
    public static String n(int id, int count, Object... args) { return res().getQuantityString(id, count, args); }
}
