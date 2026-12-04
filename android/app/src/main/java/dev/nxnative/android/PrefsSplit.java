package dev.nxnative.android;

import java.util.Arrays;
import java.util.Collections;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;
import java.util.TreeMap;

/**
 * DEF-B B1: which settings file a launcher key lives in. The one "launcher" file of 290 held the Switch 2 engine, the Switch 1 engine (four keys with an "s1_" prefix)
 * and the app's own settings together; now they are three files, settings_s2, settings_s1 and settings_app (SplitPrefs routes every Prefs.of access by this class).
 * <ul>
 * <li>a game's own key ("key@TID"): the file of the TID's console, 0100… Switch 1, any other Switch 2, the key unchanged</li>
 * <li>a Switch 1 engine key ("s1_key"): settings_s1, without the prefix</li>
 * <li>an app key (APP_KEYS, APP_PREFIXES: look, controls, screens, updates, the home's order, the app's own bookkeeping): settings_app</li>
 * <li>any other key: settings_s2 (the Switch 2 engine: Banana's and ours)</li>
 * </ul>
 * The mapping is one to one (storedKey / originalKey), so a key read back through SplitPrefs is the key written. Plain Java: SettingsSplitJvmTest and PrefsSplitJvmTest run it.
 */
public final class PrefsSplit {
    private PrefsSplit() {}

    public enum Console { S1, S2, APP }

    public static final String LEGACY = "launcher", S2 = "settings_s2", S1 = "settings_s1", APP = "settings_app";
    public static final String FLAG = "prefs_split_v1";   // in settings_app: the one-time migration done (the legacy file is kept as it was)
    public static final String S1_PREFIX = "s1_";

    /** The app's own keys (no engine switch is made from any: SettingsSplitJvmTest) */
    public static final Set<String> APP_KEYS = Collections.unmodifiableSet(new HashSet<>(Arrays.asList(
            "adb_control", "backup_before_update", "bananas_popped", "bottom_screen", "bottom_screen_games", "bottom_screen_games_page", "clean", "demo_games",
            "developer_readout", "game_names", "game_order", "game_order_recent", "haptics_off", "home_layout", "hotfix_updates", "keep_screen_preparing",
            "migration270", "env_mii_clean_275", "mods_tab", "motion_pct", "motion_reduced", "pack_import_pick", "pad_first", "pad_map", "pause_return", "peanuts_home",
            "rotation_auto", "rumble", "setup_done", "setup_done_v2", "startup_log", "stats_shown", "swap_screens", "tab", "tv_play", "ui_background",
            "ui_sounds", "ui_theme", "update_channel", "update_seen", "who_plays", "xbox_buttons", "language", "theme", "background",
            "touch_mode", "touch_toggle", "touch_look", "panel_look", "player_one", "motion_sens", "game_dir", "update_dir", "dlc_dir", "firmware_dir", "build_dir",
            "build_dirs_extra", "firmware_read", FLAG)));
    /** Prefixes of app keys (the overlay's items, the panel's look, users' avatars, the stats guard, the last pick of a dialog, folder pickers) */
    public static final String[] APP_PREFIXES = {"panel_", "user_avatar_", "stats_guard_", "last_", "folder_", "touch_", "ui_", "home_", "update_"};

    /** The console of a game's title ID: 0100… is Switch 1, any other Switch 2 */
    public static Console consoleOfTitle(String titleId) {
        return titleId != null && titleId.regionMatches(true, 0, "0100", 0, 4) ? Console.S1 : Console.S2;
    }

    /** A game's own key's title ID ("key@TID"), null for a key of every game */
    public static String titleOf(String key) {
        int at = key.lastIndexOf('@');
        return at > 0 && at + 1 < key.length() ? key.substring(at + 1) : null;
    }

    /** The console (file) of a key as the launcher writes it */
    public static Console consoleOf(String key) {
        String t = titleOf(key);
        if (t != null) return consoleOfTitle(t);
        if (key.startsWith(S1_PREFIX)) return Console.S1;
        if (APP_KEYS.contains(key)) return Console.APP;
        for (String p : APP_PREFIXES) if (key.startsWith(p)) return Console.APP;
        return Console.S2;
    }

    public static String fileOf(Console c) { return c == Console.S1 ? S1 : c == Console.APP ? APP : S2; }

    /** The key in its file: a Switch 1 key of every game without its "s1_" prefix, every other key unchanged */
    public static String storedKey(String key) {
        return titleOf(key) == null && key.startsWith(S1_PREFIX) ? key.substring(S1_PREFIX.length()) : key;
    }

    /** The launcher's key of a key read from a file (storedKey's inverse) */
    public static String originalKey(Console file, String stored) {
        return file == Console.S1 && titleOf(stored) == null ? S1_PREFIX + stored : stored;
    }

    /**
     * The migration: the legacy file's entries split into the three files (file → stored key → value). Pure: SplitPrefs writes the result once; the legacy file is
     * not touched. A key that is in no file afterwards would be lost: there is none, every key has exactly one place
     */
    public static Map<Console, Map<String, Object>> split(Map<String, ?> legacy) {
        Map<Console, Map<String, Object>> out = new TreeMap<>();
        for (Console c : Console.values()) out.put(c, new TreeMap<>());
        for (Map.Entry<String, ?> e : legacy.entrySet()) {
            if (e.getValue() == null) continue;
            out.get(consoleOf(e.getKey())).put(storedKey(e.getKey()), e.getValue());
        }
        return out;
    }
}
