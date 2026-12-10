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
    private static final String MARK = "zelda_defaults_341";   // 341: a new mark, so the Asterwake values are set once on the first open of this build

    /** The keys the defaults and presets own; an Extra environment line of one of them overrides them (the restore button lists those) */
    static final String[] OWNED = {"DM_OOT_DRAW_DISTANCE", "DM_OOT_FOG_AT_CUT", "DM_OOT_FOLIAGE_DISTANCE", "DM_OOT_LOD_SCALE", "DM_OOT_SHADOW_RANGE",
            "DM_VK_OCCLUSION", "DM_DETAIL", "DM_VK_GMEM_MERGE", "DM_VK_CHUNK_PASS", "DM_VK_ADPF_SPAN_ANY", "DM_VK_FRAMES_IN_FLIGHT", "DM_VK_DISPATCH_ORDER",
            "DM_VK_SUBMIT_MERGE", "DM_VK_FLOW_REORDER", "DM_VK_DISP_STAMP", "DM_VK_DISP_DESC_CACHE", "DM_VK_GPU_FLOOR_MODE", "DM_OOT_AUTO_DISTANCE", "DM_VK_MEM_LEVEL", "DM_VK_FAST_CORES"};

    /** The drawing values and the preset's own options (which: BASE, PERF60, FID30, LOW30) */
    static final String[] ASTER_ON = {"DM_VK_RAWLOAD", "DM_OOT_SHORT_YIELD", "DM_VK_REPLAY_HOT", "DM_VK_PUSH_DELTA", "DM_VK_FIRST_EDGES_AFTER_UPLOAD",
            "DM_VK_OOT_LIGHT_ATLAS_PREFETCH", "DM_VK_OCCLUSION", "DM_VK_PROFILE_EDITS", "DM_VK_MESH_PAYLOAD_DIRECT", "DM_QOS_MAP", "DM_VK_IMG_PARK", "DM_VK_PREWARM",
            "DM_VK_PSO_SLOTS", "DM_VK_RC_GPU", "DM_MEM_KEEP_MB", "DM_VK_UNPLACE_ASYNC", "DM_OOT_FPS_UNLOCK"};
    static final String[] ASTER_OFF = {"DM_VK_OQ_SPLIT_PASS", "DM_OOT_MAX_RESOLUTION", "DM_OOT_TEXTURE_POOL_X2"};

    static void extras(SharedPreferences sp, String id, int which) {
        SharedPreferences.Editor e = sp.edit();
        boolean preset = which != BASE;
        // 341 (Asterwake engine, Thor logs): Performance 60 130 m / 40, Fidelity 30 200 / 60, Low End 30 100 / 30 with auto distance; no preset as Fidelity
        boolean perf = which == PERF60, low = which == LOW30;
        AdvancedSettings.put(e, "DM_OOT_DRAW_DISTANCE", id, perf ? "130" : low ? "100" : "200");
        AdvancedSettings.put(e, "DM_OOT_FOG_AT_CUT", id, "1");
        AdvancedSettings.put(e, "DM_OOT_FOLIAGE_DISTANCE", id, perf ? "40" : low ? "30" : "60");
        AdvancedSettings.put(e, "DM_OOT_LOD_SCALE", id, perf ? "0.75" : low ? "0.7" : "0.9");
        AdvancedSettings.put(e, "DM_OOT_SHADOW_RANGE", id, perf ? "100" : low ? "70" : "150");
        AdvancedSettings.put(e, "DM_VK_OCCLUSION", id, "0");                               // every preset: occlusion counts skipped (20-35% GPU on the Thor)
        AdvancedSettings.put(e, "DM_DETAIL", id, perf || low ? "reduced" : null);         // Fidelity and no preset: full
        AdvancedSettings.put(e, "DM_VK_GMEM_MERGE", id, null);
        AdvancedSettings.put(e, "DM_VK_GPU_FLOOR_MODE", id, null);
        AdvancedSettings.put(e, "DM_VK_FRAMES_IN_FLIGHT", id, null);
        AdvancedSettings.put(e, "DM_OOT_AUTO_DISTANCE", id, low ? "1" : null);
        AdvancedSettings.put(e, "DM_VK_MEM_LEVEL", id, null);                              // 341: gone (Asterwake's one RAM saver)
        AdvancedSettings.put(e, "DM_VK_FAST_CORES", id, null);
        // Asterwake 1.0.13's default-on Zelda options (its Thor recommend row), now owned by the presets; off: Keep cave walls, Hidden layers, Max resolution, Texture pool x2
        for (String o : ASTER_ON) e.putBoolean(Prefs.gameKey("opt_" + o, id), true);
        for (String o : ASTER_OFF) e.putBoolean(Prefs.gameKey("opt_" + o, id), false);
        e.putBoolean(Prefs.gameKey("vk_adpf_span_any", id), true)        // Keep GPU clock up
         .putBoolean(Prefs.gameKey("predict_pipelines", id), true)       // Predict unseen pipelines (DM_VK_PREDICT=1)
         .putBoolean(Prefs.gameKey("vk_pso_async", id), true);
        if (which == BASE) {
            for (String k : new String[] {"DM_VK_CHUNK_PASS", "DM_VK_ADPF_SPAN_ANY", "DM_VK_DISPATCH_ORDER",
                    "DM_VK_SUBMIT_MERGE", "DM_VK_FLOW_REORDER", "DM_VK_DISP_STAMP", "DM_VK_DISP_DESC_CACHE"}) AdvancedSettings.put(e, k, id, null);
            e.putString(Prefs.gameKey(GameDisplay.K_MODE, id), GameDisplay.HANDHELD).putString(Prefs.gameKey(GameDisplay.K_FACTOR, id), "1")
                    .putString(Prefs.gameKey(GameDisplay.K_UPSCALER, id), "fsr1").putInt(Prefs.gameKey(GameDisplay.K_VRS, id), 0)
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
