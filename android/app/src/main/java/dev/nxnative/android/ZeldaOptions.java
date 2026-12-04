package dev.nxnative.android;

import android.content.Context;

/**
 * EVOLVED: 280 item 1 — Ocarina of Time's options of 277-280 in one place, for the game panel (SidePanel) and Game settings (GameSettings): each a list of values with
 * a line of text under each. The 279 dialogs set a message and the list together, and an AlertDialog with a message shows no list: only the text and Cancel. The dialogs
 * here (SidePanel.radio / GameSettings.radio) put each option's text under its name in the list itself and set no message.
 */
final class ZeldaOptions {
    private ZeldaOptions() {}

    static final class Opt {
        final String key, title; final String[] vals, names, descs; final boolean live;
        Opt(String key, String title, boolean live, String[] vals, String[] names, String[] descs) { this.key = key; this.title = title; this.live = live; this.vals = vals; this.names = names; this.descs = descs; }
        /** The list's rows: the name, and its text under it */
        String[] items() { String[] o = new String[names.length]; for (int i = 0; i < o.length; i++) o[i] = descs[i].isEmpty() ? names[i] : names[i] + "\n" + descs[i]; return o; }
        int at(Context c, String id) { return pick(vals, AdvancedSettings.effective(c, key, id)); }
        /** The row's value line: the option chosen, its text, and when it applies */
        String line(Context c, String id) { return lineAt(at(c, id)); }
        String lineAt(int i) { return names[i] + (descs[i].isEmpty() ? "" : " — " + descs[i]) + (live ? "" : Words.s("z_next_start_dot", " · applies at the next start")); }
        /** What choice w stores (null: the default, nothing stored) */
        String valueOf(int w) { return w == 0 ? null : vals[w]; }
        /** Store choice w (index 0: the default, nothing stored); the value to send to a running game ("" = the default) */
        String set(Context c, String id, int w) { String v = valueOf(w); AdvancedSettings.set(c, key, id, v); return v == null ? "" : v; }
    }

    static int pick(String[] vals, String v) { int i = java.util.Arrays.asList(vals).indexOf(v == null ? "" : v); return Math.max(0, i); }

    static final Opt OCCLUSION = new Opt("DM_VK_OCCLUSION", Words.s("z_occlusion", "Occlusion"), true, new String[] {"", "1"}, new String[] {Words.s("z_off_default_f", "Off (default)"), Words.s("z_precise", "Precise")},
            new String[] {Words.s("z_occ_off_line", "Best performance. Link may flash with light now and then."),
                    Words.s("z_occ_on_line", "Lower performance: about 25–35% less FPS in heavy areas such as central Kokiri; almost no difference indoors. Use only if there are many graphical errors.")});
    static final Opt DETAIL = new Opt("DM_DETAIL", Words.s("z_detail", "Ground plants and stones"), false, new String[] {"", "reduced", "lowest"},
            new String[] {Words.s("z_full_default", "Full (default)"), Words.s("z_reduced", "Reduced"), Words.s("z_minimal", "Minimal")},
            new String[] {Words.s("z_detail_full_line", "Every plant and stone of the game."), Words.s("z_detail_reduced_line", "No moss or small stones."), Words.s("z_detail_min_line", "Also removes ground vegetation; cutting those plants may no longer drop items.")});
    static final Opt GMEM = new Opt("DM_VK_GMEM_MERGE", Words.s("z_gmem", "Optimize the game's computes"), false, new String[] {"", "2"}, new String[] {Words.s("z_off_default", "Off (default)"), Words.s("z_on", "On")},
            new String[] {Words.s("z_gmem_off_line", "The shader library already merges these reads."), Words.s("z_gmem_on_line", "Tries to merge the memory reads of the game's computes (the log says why each module was refused).")});
    static final Opt FRAMES = new Opt("DM_VK_FRAMES_IN_FLIGHT", Words.s("z_frames", "Two frames in flight at 60 (experimental)"), true, new String[] {"", "2"}, new String[] {Words.s("z_off_default", "Off (default)"), Words.s("z_on", "On")},
            new String[] {Words.s("z_frames_off_line", "One frame in flight at 60."), Words.s("z_frames_on_line", "May raise FPS when the CPU and GPU are at their limit. Adds one frame of delay.")});
    static final Opt FLOOR = new Opt("DM_VK_GPU_FLOOR_MODE", Words.s("z_floor", "GPU clock floor"), true, new String[] {"", "1", "2"},
            new String[] {Words.s("z_auto_default", "Automatic (default)"), Words.s("z_always_on", "Always on"), Words.s("z_always_off", "Always off")},
            new String[] {Words.s("z_floor_auto_line", "On at the 30 cap and off at 60: at 60 the driver's governor picks the clock (runs cooler)."),
                    Words.s("z_floor_on_line", "GPU at its highest clock at any cap (the 279 behaviour)."), Words.s("z_floor_off_line", "The driver's governor at any cap.")});
    static final Opt AUTO_DISTANCE = new Opt("DM_OOT_AUTO_DISTANCE", Words.s("z_auto_distance", "Automatic distance"), true, new String[] {"", "1"}, new String[] {Words.s("z_off_default_f", "Off (default)"), Words.s("z_on_f", "On")},
            new String[] {Words.s("z_autodist_off_line", "The draw distance stays as chosen."),
                    Words.s("z_autodist_on_line", "When frames run over the cap for 30 frames, the distance drops one step (down to 80); with 20% headroom for 120 frames, it rises back to the one chosen.")});

    // EVOLVED: 281 item 6
    static final Opt MEMORY = new Opt("DM_VK_MEM_LEVEL", Words.s("z_memory", "Memory use"), false, new String[] {"", "1"}, new String[] {Words.s("z_normal_default", "Normal (default)"), "Low End"},
            new String[] {Words.s("z_memory_normal_line", "The image cache follows the free RAM."), Words.s("z_memory_low_line", "Image cache up to 2,048 MiB (or 25% of the RAM), strong RAM saver and smaller staging: for 8 GB phones.")});

    // EVOLVED: 282 item 1 — DM_VK_BUSY_WAIT (live): Automático is the code's default on Ocarina of Time
    static final String BUSY_TEXT = Words.s("z_busy_line", "Keeps the system from lowering the CPU clock when the GPU is at its limit. Runs a little warmer.");
    static final Opt BUSY = new Opt("DM_VK_BUSY_WAIT", Words.s("z_busy", "Keep the CPU awake"), true, new String[] {"", "0", "2"}, new String[] {Words.s("z_auto_default", "Automatic (default)"), Words.s("z_off", "Off"), Words.s("z_always", "Always")},
            new String[] {BUSY_TEXT + Words.s("z_busy_auto_line", " On only when the GPU runs past the cap's period."), Words.s("z_busy_off_line", "The recording thread sleeps while it waits for the GPU (as in 281)."), BUSY_TEXT + Words.s("z_busy_always_line", " On in every scene.")});

    /** Every option of the panel and of Game settings, in the order they show */
    static final Opt[] ALL = {OCCLUSION, DETAIL, GMEM, FRAMES, FLOOR, AUTO_DISTANCE, MEMORY, BUSY};
}
