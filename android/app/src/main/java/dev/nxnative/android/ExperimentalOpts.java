package dev.nxnative.android;

import android.content.Context;
import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.List;
import java.util.function.Consumer;

/**
 * EVOLVED: 273 — the game page's "Otimizações experimentais" (Ocarina of Time): one row per switch ported from erickmendes22/Swap2-Native@dbdc11c and
 * seedds/nxnative, each passed to the host at start (restart). Off by default except the dispatch order, whose default (barrier) t_android_dorder's
 * independence test proved. The stored choice is per game ({@code key@titleId}); the environment is pure on SharedPreferences (Evolved273Test).
 */
final class ExperimentalOpts {
    private ExperimentalOpts() { }

    static final String OOT = "0400486024DEC000";

    /** One row: its preference key, the host switch, the values it cycles through (the first is the default) and their labels */
    static final class Opt {
        final String key, env, emoji, title, note; final String[] values, labels;
        Opt(String key, String env, String emoji, String title, String note, String[] values, String[] labels) {
            this.key = key; this.env = env; this.emoji = emoji; this.title = title; this.note = note; this.values = values; this.labels = labels;
        }
    }
    private static final String[] OFF_ON = {"0", "1"};
    private static final String[] OFF_ON_L = {Words.s("z_off", "Off"), Words.s("z_on", "On")};
    static final Opt[] OPTS = {
        new Opt("xo_dispatch", "DM_VK_DISPATCH_ORDER", "🧮", Words.s("xo_dispatch_title", "Dispatch order"), Words.s("xo_dispatch_note", "barrier: overlaps dispatches with no game barrier between them; erick: the same order closed by a compute barrier; serial: a barrier after each one"),
                new String[]{"barrier", "erick", "serial"}, new String[]{"barrier", "erick", "serial"}),
        // (278 item 5: "Otimizar vegetação", DM_VK_MEMU_PLANE_LUT, left: this translator already writes each plane with one store)
        new Opt("xo_cs_retile", "DM_VK_OOT_CS_RETILE", "🧱", Words.s("xo_retile_title", "Compute 9e6b as 8x4x2"), Words.s("xo_retile_note", "one 64-lane wave per group on Adreno; the same original IDs"), OFF_ON, OFF_ON_L),
        new Opt("xo_direct_payload", "DM_VK_MEMU_DIRECT_PAYLOAD", "📦", Words.s("xo_payload_title", "Mesh: direct payload"), Words.s("xo_payload_note", "reads the task payload in the arena, with no copy or barrier"),
                new String[]{"0", "1", "2"}, new String[]{Words.s("z_off", "Off"), Words.s("xo_payload_large", "Large payloads"), Words.s("xo_all", "All")}),
        new Opt("xo_gmem_pidx", "DM_VK_GMEM_PIDX", "🗂️", Words.s("xo_pidx_title", "Memory page index"), Words.s("xo_pidx_note", "the index only applies to shaders built with DMSH_GMEM_PIDX=1"), OFF_ON, OFF_ON_L),
        new Opt("xo_unused_color", "DM_VK_UNUSED_COLOR", "🎨", Words.s("xo_color_title", "Depth-only passes without colour"), Words.s("xo_color_note", "does not bind the colour targets of a pass that does not write them"), OFF_ON, OFF_ON_L),
        new Opt("xo_att_parts", "DM_VK_ATTACHMENT_PARTS", "🔗", Words.s("xo_att_title", "Barriers by attachment"), Words.s("xo_att_note", "the end of an attachments-only pass waits for the graphics stages only"), OFF_ON, OFF_ON_L),
        new Opt("xo_retire_dead", "DM_VK_RETIRE_DEAD_IMAGES", "♻️", Words.s("xo_retire_title", "Free images of finalized pools"), Words.s("xo_retire_note", "images nothing reaches any more, after their fences"), OFF_ON, OFF_ON_L),
        new Opt("xo_gsr2", "DM_VK_OOT_GSR2", "🌀", Words.s("xo_gsr2_title", "Temporal GSR2 (Qualcomm)"), Words.s("xo_gsr2_note", "temporal reconstruction from 640x360/960x540 to 1280x720; falls back to SGSR if something is missing"), OFF_ON, OFF_ON_L),
    };

    static boolean on(String titleId) { return OOT.equals(titleId); }
    static String gk(String key, String id) { return key + "@" + id; }

    static String value(SharedPreferences sp, Opt o, String id) {
        String v = sp.getString(gk(o.key, id), o.values[0]);
        for (String x : o.values) if (x.equals(v)) return v;
        return o.values[0];
    }
    static String label(SharedPreferences sp, Opt o, String id) {
        String v = value(sp, o, id);
        for (int k = 0; k < o.values.length; k++) if (o.values[k].equals(v)) return o.labels[k];
        return o.labels[0];
    }
    /** The next value of a row (a tap cycles them) */
    static String next(SharedPreferences sp, Opt o, String id) {
        String v = value(sp, o, id);
        for (int k = 0; k < o.values.length; k++) if (o.values[k].equals(v)) return o.values[(k + 1) % o.values.length];
        return o.values[0];
    }
    /** The host switches at start: every row, its stored or default value (the dispatch order always, the others only when not off) */
    static List<String> env(SharedPreferences sp, String id) {
        List<String> out = new ArrayList<>();
        if (!on(id)) return out;
        for (Opt o : OPTS) {
            String v = value(sp, o, id);
            if (o.env.equals("DM_VK_DISPATCH_ORDER") || !"0".equals(v)) out.add(o.env + "=" + v);
        }
        return out;
    }
    static void env(Context c, String id, List<String> out) { out.addAll(env(Prefs.of(c), id)); }

    /** The section's rows (GameSettings): a tap moves a row to its next value and redraws the page */
    static void rows(MainActivity a, String id, Consumer<Ui.Setting> add, Runnable again) {
        SharedPreferences sp = Prefs.of(a);
        for (Opt o : OPTS) {
            Ui.Setting s = new Ui.Setting(a, o.emoji, o.title, v -> { sp.edit().putString(gk(o.key, id), next(sp, o, id)).apply(); again.run(); });
            s.value(label(sp, o, id)).note(o.note).badge("Experimental");
            add.accept(s);
        }
    }
}
