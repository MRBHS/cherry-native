package dev.nxnative.android;

import android.content.Context;
import android.content.SharedPreferences;

/**
 * DEF-B B1/B2: the Switch 2 engine (Banana's and ours): settings_s2. Only a row of this console may write here: every write names its console and its key, and both must be this file's
 * (PrefsSplit.consoleOf), else IllegalStateException. Reads take the launcher's key as Prefs.of does.
 */
public final class S2Prefs {
    private S2Prefs() {}
    public static final PrefsSplit.Console CONSOLE = PrefsSplit.Console.S2;

    /** The check every write goes through: the row's console is this file's, and so is the key */
    public static void check(PrefsSplit.Console row, String key) {
        if (row != CONSOLE) throw new IllegalStateException("S2Prefs: a " + row + " row writes " + key);
        if (PrefsSplit.consoleOf(key) != CONSOLE) throw new IllegalStateException("S2Prefs: " + key + " belongs to " + PrefsSplit.consoleOf(key));
    }
    public static SharedPreferences read(Context c) { return SplitPrefs.of(c); }
    public static void putBoolean(Context c, PrefsSplit.Console row, String key, boolean v) { check(row, key); SplitPrefs.of(c).edit().putBoolean(key, v).commit(); }
    public static void putInt(Context c, PrefsSplit.Console row, String key, int v) { check(row, key); SplitPrefs.of(c).edit().putInt(key, v).commit(); }
    public static void putString(Context c, PrefsSplit.Console row, String key, String v) { check(row, key); SplitPrefs.of(c).edit().putString(key, v).commit(); }
    public static void remove(Context c, PrefsSplit.Console row, String key) { check(row, key); SplitPrefs.of(c).edit().remove(key).commit(); }
}