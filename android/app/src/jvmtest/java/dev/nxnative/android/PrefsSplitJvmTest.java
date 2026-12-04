package dev.nxnative.android;

import java.util.HashMap;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Set;
import java.util.TreeSet;

/**
 * DEF-B B1: the one-time migration of the "launcher" file into settings_s2 / settings_s1 / settings_app (PrefsSplit). Key by key: every legacy entry lands in exactly
 * one file, and read back through originalKey (as SplitPrefs.getAll does) gives the same key and the same value. Run by dm/tools/tests/test_android_prefssplit.py.
 * Exit 0 and "ok N" when it holds; a message and exit 1 when it does not.
 */
public final class PrefsSplitJvmTest {
    static int n;
    static void eq(Object want, Object got, String what) {
        n++;
        if (want == null ? got != null : !want.equals(got)) { System.err.println("FAIL " + what + ": want " + want + ", got " + got); System.exit(1); }
    }

    /** A legacy file as a 290 install has it: every kind of key the launcher writes */
    static Map<String, Object> legacy() {
        Map<String, Object> m = new LinkedHashMap<>();
        m.put("gpu_driver", "turnip-25.1"); m.put("res_factor", "1.5"); m.put("op_mode", "docked"); m.put("fps_cap", 60); m.put("drs2", true);
        m.put("overlay", "fps"); m.put("overlay_shaders", true); m.put("layer_label", false); m.put("tester_rows", true); m.put("pin_threads", true);
        m.put("time_override", 0L); m.put("auto_shader_update", true); m.put("present_fsr_sharp", 0.25f);
        m.put("s1_op_mode", "handheld"); m.put("s1_res_factor", "2"); m.put("s1_upscaler", "fsr"); m.put("s1_vrs_rate", "1x1");
        m.put("preset@040074A01BF12000", "fidelity"); m.put("fps_cap@0100F2C0115B6000", 30); m.put("res_factor@0400C3F00006E000", "1");
        m.put("ui_theme", "cherry"); m.put("language", "pt-BR"); m.put("pad_map", "A=B"); m.put("xbox_buttons", true); m.put("touch_mode", "auto");
        m.put("panel_look", "glass"); m.put("user_avatar_1", "cherry.png"); m.put("last_pick", "x"); m.put("setup_done", true); m.put("rumble", false);
        m.put("game_order", "a,b"); m.put("motion_sens", 50);
        Set<String> set = new TreeSet<>(); set.add("/sdcard/Games"); m.put("build_dirs_extra", set);
        return m;
    }

    public static void main(String[] a) {
        Map<String, Object> before = legacy();
        Map<PrefsSplit.Console, Map<String, Object>> parts = PrefsSplit.split(before);

        // each key once, back to itself with its value
        Map<String, Object> after = new HashMap<>();
        int total = 0;
        for (Map.Entry<PrefsSplit.Console, Map<String, Object>> p : parts.entrySet())
            for (Map.Entry<String, Object> kv : p.getValue().entrySet()) {
                total++;
                String k = PrefsSplit.originalKey(p.getKey(), kv.getKey());
                eq(null, after.put(k, kv.getValue()), "key twice: " + k);
            }
        eq(before.size(), total, "entries");
        for (Map.Entry<String, Object> kv : before.entrySet()) eq(kv.getValue(), after.get(kv.getKey()), "value of " + kv.getKey());
        eq(before.keySet(), after.keySet(), "keys");

        // the files
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("gpu_driver"), "gpu_driver");
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("overlay"), "overlay (an engine switch: DM_OVERLAY)");
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("overlay_shaders"), "overlay_shaders");
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("layer_label"), "layer_label");
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("tester_rows"), "tester_rows");
        eq(PrefsSplit.Console.S1, PrefsSplit.consoleOf("s1_op_mode"), "s1_op_mode");
        eq("op_mode", parts.get(PrefsSplit.Console.S1).containsKey("op_mode") ? "op_mode" : null, "s1_ without its prefix in settings_s1");
        eq(PrefsSplit.Console.S1, PrefsSplit.consoleOf("fps_cap@0100F2C0115B6000"), "a Switch 1 game's key");
        eq(PrefsSplit.Console.S2, PrefsSplit.consoleOf("preset@040074A01BF12000"), "a Switch 2 game's key");
        eq(PrefsSplit.Console.APP, PrefsSplit.consoleOf("ui_theme"), "ui_theme");
        eq(PrefsSplit.Console.APP, PrefsSplit.consoleOf("user_avatar_3"), "user_avatar_");
        eq(PrefsSplit.Console.APP, PrefsSplit.consoleOf(PrefsSplit.FLAG), "the flag");
        eq("fps_cap@0100F2C0115B6000", PrefsSplit.storedKey("fps_cap@0100F2C0115B6000"), "a game's key unchanged");
        eq("s1_x@0100F2C0115B6000", PrefsSplit.originalKey(PrefsSplit.Console.S1, PrefsSplit.storedKey("s1_x@0100F2C0115B6000")), "an s1_ game key round trip");

        // the migration is pure: a second split of the same file gives the same files
        eq(parts, PrefsSplit.split(before), "split twice");
        System.out.println("ok " + n);
    }
}
