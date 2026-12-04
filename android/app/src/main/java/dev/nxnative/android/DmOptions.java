package dev.nxnative.android;

import android.content.Context;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/**
 * DEF-B B2: Front A's generic host options as per-game switches of Game settings › Options (Switch 2 panel), off by default. Each passes DM_OPT_&lt;NAME&gt;=1, which
 * the host reads through ZELDA_OR_OPT (dm/gfx/vk_android/vka.h): on the Zelda the condition is decided before the option is read, so its rows are not offered there and
 * its env never gets one (ZELDA). Stored as "dm_opt_&lt;NAME&gt;@TID" in settings_s2 (a Switch 2 game's key).
 */
final class DmOptions {
    private DmOptions() {}

    static final String ZELDA = "0400486024DEC000";

    static final class Opt {
        final String name; final int title, note;
        Opt(String name, int title, int note) { this.name = name; this.title = title; this.note = note; }
        String key(String id) { return Prefs.gameKey("dm_opt_" + name, id); }
    }

    static final List<Opt> ALL = Collections.unmodifiableList(Arrays.asList(
            new Opt("PUSH_DELTA", R.string.defb_opt_push_delta, R.string.defb_opt_push_delta_note),
            new Opt("OCCLUSION_OFF", R.string.defb_opt_occlusion_off, R.string.defb_opt_occlusion_off_note),
            new Opt("CHUNK_PASS0", R.string.defb_opt_chunk_pass0, R.string.defb_opt_chunk_pass0_note),
            new Opt("FLOOR_AUTO", R.string.defb_opt_floor_auto, R.string.defb_opt_floor_auto_note),
            new Opt("BUSY_WAIT", R.string.defb_opt_busy_wait, R.string.defb_opt_busy_wait_note),
            new Opt("GPUPROF_SPIKE", R.string.defb_opt_gpuprof_spike, R.string.defb_opt_gpuprof_spike_note),
            new Opt("NAN_GUARD", R.string.defb_opt_nan_guard, R.string.defb_opt_nan_guard_note),
            new Opt("FIF2_AT30", R.string.defb_opt_fif2_at30, R.string.defb_opt_fif2_at30_note)));

    static boolean on(Context c, String id, Opt o) { return Prefs.of(c).getBoolean(o.key(id), false); }
    static void set(Context c, String id, Opt o, boolean on) {
        if (on) Prefs.of(c).edit().putBoolean(o.key(id), true).commit(); else Prefs.of(c).edit().remove(o.key(id)).commit();   // commit: the game's process reads it at start
    }

    /** The game's DM_OPT_* lines (none on the Zelda: its options are its preset's) */
    static void env(Context c, String id, List<String> env) {
        if (id == null || ZELDA.equalsIgnoreCase(id)) return;
        for (Opt o : ALL) if (on(c, id, o)) env.add("DM_OPT_" + o.name + "=1");
    }
}
