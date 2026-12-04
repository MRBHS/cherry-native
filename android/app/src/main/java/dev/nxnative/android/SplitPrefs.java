package dev.nxnative.android;

import android.content.Context;
import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.EnumMap;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Set;

/**
 * DEF-B B1: the launcher's settings as three files (PrefsSplit: settings_s2, settings_s1, settings_app), behind the one SharedPreferences every Prefs.of caller had.
 * Each key goes to its file by PrefsSplit.consoleOf, so a read finds what a write put; getAll gives the launcher's keys back. The first open migrates the legacy
 * "launcher" file once (PrefsSplit.FLAG in settings_app) and leaves it as it was. Every file is opened as Prefs.open does (MODE_MULTI_PROCESS: the game's process
 * writes them too), and a new SplitPrefs is made at each Prefs.of, so a file another process wrote is read again.
 */
public final class SplitPrefs implements SharedPreferences {
    private final Map<PrefsSplit.Console, SharedPreferences> f = new EnumMap<>(PrefsSplit.Console.class);
    private static final Object MIGRATE = new Object();

    private SplitPrefs(Context c) {
        for (PrefsSplit.Console k : PrefsSplit.Console.values()) f.put(k, Prefs.open(c, PrefsSplit.fileOf(k)));
        if (!f.get(PrefsSplit.Console.APP).getBoolean(PrefsSplit.FLAG, false)) migrate(c);
    }

    /** The launcher's settings (Prefs.of): the three files behind one */
    public static SharedPreferences of(Context c) { return new SplitPrefs(c); }

    /** One console's file alone (S1Prefs, S2Prefs, AppPrefs) */
    static SharedPreferences file(Context c, PrefsSplit.Console k) { of(c); return Prefs.open(c, PrefsSplit.fileOf(k)); }

    private void migrate(Context c) {
        synchronized (MIGRATE) {
            if (f.get(PrefsSplit.Console.APP).getBoolean(PrefsSplit.FLAG, false)) return;
            Map<PrefsSplit.Console, Map<String, Object>> parts = PrefsSplit.split(Prefs.open(c, PrefsSplit.LEGACY).getAll());
            for (Map.Entry<PrefsSplit.Console, Map<String, Object>> p : parts.entrySet()) {
                SharedPreferences.Editor e = f.get(p.getKey()).edit();
                for (Map.Entry<String, Object> kv : p.getValue().entrySet()) put(e, kv.getKey(), kv.getValue());
                if (p.getKey() == PrefsSplit.Console.APP) e.putBoolean(PrefsSplit.FLAG, true);
                e.commit();
            }
        }
    }

    @SuppressWarnings("unchecked")
    static void put(SharedPreferences.Editor e, String k, Object v) {
        if (v instanceof Boolean) e.putBoolean(k, (Boolean) v);
        else if (v instanceof Integer) e.putInt(k, (Integer) v);
        else if (v instanceof Long) e.putLong(k, (Long) v);
        else if (v instanceof Float) e.putFloat(k, (Float) v);
        else if (v instanceof Set) e.putStringSet(k, (Set<String>) v);
        else if (v != null) e.putString(k, v.toString());
    }

    private SharedPreferences at(String key) { return f.get(PrefsSplit.consoleOf(key)); }
    private static String sk(String key) { return PrefsSplit.storedKey(key); }

    @Override public Map<String, ?> getAll() {
        Map<String, Object> out = new HashMap<>();
        for (Map.Entry<PrefsSplit.Console, SharedPreferences> e : f.entrySet())
            for (Map.Entry<String, ?> kv : e.getValue().getAll().entrySet())
                if (!(e.getKey() == PrefsSplit.Console.APP && PrefsSplit.FLAG.equals(kv.getKey()))) out.put(PrefsSplit.originalKey(e.getKey(), kv.getKey()), kv.getValue());
        return out;
    }
    @Override public String getString(String key, String d) { return at(key).getString(sk(key), d); }
    @Override public Set<String> getStringSet(String key, Set<String> d) { return at(key).getStringSet(sk(key), d); }
    @Override public int getInt(String key, int d) { return at(key).getInt(sk(key), d); }
    @Override public long getLong(String key, long d) { return at(key).getLong(sk(key), d); }
    @Override public float getFloat(String key, float d) { return at(key).getFloat(sk(key), d); }
    @Override public boolean getBoolean(String key, boolean d) { return at(key).getBoolean(sk(key), d); }
    @Override public boolean contains(String key) { return at(key).contains(sk(key)); }

    @Override public Editor edit() { return new Ed(); }

    private final List<OnSharedPreferenceChangeListener> listeners = new ArrayList<>();
    private final Map<OnSharedPreferenceChangeListener, List<OnSharedPreferenceChangeListener>> inner = new HashMap<>();
    @Override public void registerOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {
        List<OnSharedPreferenceChangeListener> ls = new ArrayList<>();
        for (Map.Entry<PrefsSplit.Console, SharedPreferences> e : f.entrySet()) {
            PrefsSplit.Console k = e.getKey();
            OnSharedPreferenceChangeListener w = (p, key) -> l.onSharedPreferenceChanged(this, key == null ? null : PrefsSplit.originalKey(k, key));
            e.getValue().registerOnSharedPreferenceChangeListener(w); ls.add(w);
        }
        listeners.add(l); inner.put(l, ls);
    }
    @Override public void unregisterOnSharedPreferenceChangeListener(OnSharedPreferenceChangeListener l) {
        List<OnSharedPreferenceChangeListener> ls = inner.remove(l);
        if (ls != null) for (SharedPreferences p : f.values()) for (OnSharedPreferenceChangeListener w : ls) p.unregisterOnSharedPreferenceChangeListener(w);
        listeners.remove(l);
    }

    /** The editor: each key to its file's editor; commit / apply each file touched */
    private final class Ed implements Editor {
        private final Map<PrefsSplit.Console, Editor> e = new EnumMap<>(PrefsSplit.Console.class);
        private boolean clear;
        private Editor ed(String key) { return e.computeIfAbsent(PrefsSplit.consoleOf(key), k -> f.get(k).edit()); }
        @Override public Editor putString(String k, String v) { ed(k).putString(sk(k), v); return this; }
        @Override public Editor putStringSet(String k, Set<String> v) { ed(k).putStringSet(sk(k), v); return this; }
        @Override public Editor putInt(String k, int v) { ed(k).putInt(sk(k), v); return this; }
        @Override public Editor putLong(String k, long v) { ed(k).putLong(sk(k), v); return this; }
        @Override public Editor putFloat(String k, float v) { ed(k).putFloat(sk(k), v); return this; }
        @Override public Editor putBoolean(String k, boolean v) { ed(k).putBoolean(sk(k), v); return this; }
        @Override public Editor remove(String k) { ed(k).remove(sk(k)); return this; }
        @Override public Editor clear() {   // every file, the migration's flag kept (the legacy file is not read again)
            clear = true;
            for (PrefsSplit.Console k : PrefsSplit.Console.values()) e.computeIfAbsent(k, x -> f.get(x).edit()).clear();
            return this;
        }
        @Override public boolean commit() {
            if (clear) e.get(PrefsSplit.Console.APP).putBoolean(PrefsSplit.FLAG, true);
            boolean ok = true; for (Editor x : e.values()) ok &= x.commit(); return ok;
        }
        @Override public void apply() {
            if (clear) e.get(PrefsSplit.Console.APP).putBoolean(PrefsSplit.FLAG, true);
            for (Editor x : e.values()) x.apply();
        }
    }
}
