package dev.nxnative.android;

import android.content.SharedPreferences;

import java.util.ArrayList;
import java.util.List;

/**
 * EVOLVED: 279 items 1 and 2 — Ocarina of Time's defaults and the extra options of its two presets, kept as Advanced values of the game (adv:NAME@id).
 * Host switches (OCCLUSION 0, CHUNK_PASS 0, DISPATCH_ORDER barrier, ADPF_SPAN_ANY 1, GMEM_MERGE 2, the 277 options 1, DM_DETAIL full) are the code's
 * own OoT defaults: here only a stored override that would hide them is removed.
 */
final class ZeldaDefaults {
    private ZeldaDefaults() {}

    static final int BASE = 0, PERF60 = 1, FID30 = 2, LOW30 = 3;
    private static final String MARK = "zelda_defaults_279";

    /** The keys the defaults and presets own; an Extra environment line of one of them overrides them (the restore button lists those) */
    static final String[] OWNED = {"DM_OOT_DRAW_DISTANCE", "DM_OOT_FOG_AT_CUT", "DM_OOT_FOLIAGE_DISTANCE", "DM_OOT_LOD_SCALE", "DM_OOT_SHADOW_RANGE",
            "DM_VK_OCCLUSION", "DM_DETAIL", "DM_VK_GMEM_MERGE", "DM_VK_CHUNK_PASS", "DM_VK_ADPF_SPAN_ANY", "DM_VK_FRAMES_IN_FLIGHT", "DM_VK_DISPATCH_ORDER",
            "DM_VK_SUBMIT_MERGE", "DM_VK_FLOW_REORDER", "DM_VK_DISP_STAMP", "DM_VK_DISP_DESC_CACHE", "DM_VK_GPU_FLOOR_MODE", "DM_OOT_AUTO_DISTANCE", "DM_VK_MEM_LEVEL", "DM_VK_FAST_CORES"};

    /** The drawing values and the preset's own options (which: BASE, PERF60, FID30, LOW30) */
    static void extras(SharedPreferences sp, String id, int which) {
        SharedPreferences.Editor e = sp.edit();
        boolean preset = which != BASE;
        // EVOLVED: 281 item 5 — the three presets (docs/BUILD-281.md): Performance 60 100 / 25, Fidelity 30 120 / 35, Low End 30 80 / 25; no preset 150 / 35 (279)
        AdvancedSettings.put(e, "DM_OOT_DRAW_DISTANCE", id, which == PERF60 ? "100" : which == FID30 ? "120" : which == LOW30 ? "80" : "150");
        AdvancedSettings.put(e, "DM_OOT_FOG_AT_CUT", id, "1");
        AdvancedSettings.put(e, "DM_OOT_FOLIAGE_DISTANCE", id, which == PERF60 || which == LOW30 ? "25" : "35");
        AdvancedSettings.put(e, "DM_OOT_LOD_SCALE", id, "0.75");
        AdvancedSettings.put(e, "DM_OOT_SHADOW_RANGE", id, "100");
        AdvancedSettings.put(e, "DM_VK_OCCLUSION", id, which == FID30 ? "1" : null);    // Fidelity: Precisa; the others the code's 0
        AdvancedSettings.put(e, "DM_DETAIL", id, preset ? "reduced" : null);            // every preset: Reduzidas; no preset: full
        AdvancedSettings.put(e, "DM_VK_GMEM_MERGE", id, null);                         // the code's default (0 since 280 item 5)
        AdvancedSettings.put(e, "DM_VK_GPU_FLOOR_MODE", id, null);   // every preset: Automático (the floor on at a cap of 30; 290 item 2: Low End too, it was Sempre desligado)
        AdvancedSettings.put(e, "DM_VK_FRAMES_IN_FLIGHT", id, null);   // 317: one frame in flight (latency)    // every preset: two frames in flight (at 60 too)
        AdvancedSettings.put(e, "DM_OOT_AUTO_DISTANCE", id, which == LOW30 ? "1" : null);
        AdvancedSettings.put(e, "DM_VK_MEM_LEVEL", id, which == LOW30 ? "1" : null);
        AdvancedSettings.put(e, "DM_VK_FAST_CORES", id, null);
        if (which == BASE) {
            for (String k : new String[] {"DM_VK_CHUNK_PASS", "DM_VK_ADPF_SPAN_ANY", "DM_VK_DISPATCH_ORDER",
                    "DM_VK_SUBMIT_MERGE", "DM_VK_FLOW_REORDER", "DM_VK_DISP_STAMP", "DM_VK_DISP_DESC_CACHE"}) AdvancedSettings.put(e, k, id, null);
            e.putString(Prefs.gameKey(GameDisplay.K_MODE, id), GameDisplay.HANDHELD).putString(Prefs.gameKey(GameDisplay.K_FACTOR, id), "1")
                    .putString(Prefs.gameKey(GameDisplay.K_UPSCALER, id), "fsr1").putInt(Prefs.gameKey(GameDisplay.K_VRS, id), 2)
                    .putBoolean(Prefs.gameKey(GameDisplay.K_UPSCALER_MANUAL, id), true);
        }
        e.putBoolean(Prefs.gameKey(MARK, id), true).commit();
    }

    /** First open of OoT with no saved config: the defaults; an existing config stays (only the mark is written) */
    static void firstOpen(SharedPreferences sp, String id) {
        if (!ExperimentalOpts.OOT.equals(id) || sp.getBoolean(Prefs.gameKey(MARK, id), false)) return;
        boolean saved = sp.contains(Prefs.gameKey(GameDisplay.K_MODE, id)) || sp.contains(Prefs.gameKey(GameDisplay.K_FACTOR, id));
        for (String k : sp.getAll().keySet()) if (k.startsWith("adv:") && k.endsWith("@" + id)) saved = true;
        if (saved) sp.edit().putBoolean(Prefs.gameKey(MARK, id), true).commit(); else extras(sp, id, BASE);
    }

    /** The game's Extra environment lines that would override a default (shown before the restore) */
    static List<String> conflicts(String extraEnv) {
        List<String> out = new ArrayList<>();
        if (extraEnv == null) return out;
        for (String l : extraEnv.split("\n")) {
            int i = l.indexOf('='); if (i <= 0) continue;
            String k = l.substring(0, i).trim();
            for (String o : OWNED) if (o.equals(k)) out.add(l.trim());
        }
        return out;
    }

    /** The Extra environment without those lines */
    static String withoutConflicts(String extraEnv) {
        if (extraEnv == null) return null;
        StringBuilder b = new StringBuilder(); List<String> bad = conflicts(extraEnv);
        for (String l : extraEnv.split("\n")) if (!bad.contains(l.trim())) b.append(l).append('\n');
        return b.toString().trim();
    }
}
