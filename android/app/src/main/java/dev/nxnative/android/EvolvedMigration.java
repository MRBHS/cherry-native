package dev.nxnative.android;
import java.util.List;
import java.util.ArrayList;
import java.io.File;
import android.content.Context;

import android.content.SharedPreferences;
import java.util.Map;

/** Translate the explicit choices from the previous launcher's active policy once. */
final class EvolvedMigration {
    private static final String ZELDA = "0400486024DEC000";
    static void apply(SharedPreferences prefs) {
        if (prefs.getBoolean("migration270", false)) return;
        Map<String, ?> old = prefs.getAll();
        SharedPreferences.Editor out = prefs.edit();
        String suffix = "@" + ZELDA;
        Object scene = old.get("evo261.scene" + suffix);
        if (scene == null) scene = old.get("evo218.scene" + suffix);
        if (scene instanceof String name && !old.containsKey("res_preset" + suffix)) {
            String preset = switch (name) {
                case "720p" -> "medium";
                case "360p", "480p", "540p", "1080p" -> "fixed" + name.substring(0, name.length()-1);
                case "auto" -> "quality";
                case "original", "1440p" -> "advanced";
                default -> null;
            };
            boolean rollback = "legacy260".equals(old.get("evo261.resolution_policy" + suffix));
            String window = name.equals("1440p") ? "2560x1440" : "original";
            if (rollback && (name.equals("720p") || name.equals("1080p"))) {
                preset = "advanced";
                window = name.equals("720p") ? "1280x720" : "1920x1080";
                out.putString("scene_res" + suffix, "");
            }
            if (rollback && name.equals("360p")) preset = "quality";
            if (preset != null) out.putString("res_preset" + suffix, preset);
            if ("advanced".equals(preset)) out.putString("window" + suffix, window);
        }
        for (var entry : old.entrySet()) {
            String key = entry.getKey();
            String replay = "evo218.DM_VK_MESH_REPLAY@";
            if (key.startsWith(replay) && entry.getValue() instanceof Boolean enabled) {
                String policy = "mesh_replay_policy@" + key.substring(replay.length());
                if (!old.containsKey(policy)) out.putInt(policy, enabled ? 0 : 1);
            }
            if ((key.equals("ndsr_internal_sharp") || key.startsWith("ndsr_internal_sharp@")) && entry.getValue() instanceof Float value)
                out.putFloat("ndsr_sharp" + key.substring("ndsr_internal_sharp".length()), value);
        }
        Object ndsr = old.get("evo218.ndsr" + suffix);
        int[] upscale = {3, 2, 1, 4, 3};
        if (ndsr instanceof Integer mode && mode >= 0 && mode < upscale.length) {
            out.putInt("ndsr_choice2" + suffix, upscale[mode]);
            if (mode == 4) out.putBoolean("native_nearest" + suffix, true);
        }
        for (String id : new String[]{ZELDA, "0400C3F00006E000"}) {
            String key = "fps_cap@" + id;
            Object cap = old.get("fps260.cap@" + id);
            if (cap == null) cap = old.get("fps260.cap");
            if (cap == null) cap = old.get(key);
            if (cap == null) cap = old.get("fps_cap");
            if (old.get("fps260.hold60@" + id) instanceof Boolean hold)
                out.putBoolean("hold60@" + id, hold && Integer.valueOf(60).equals(cap));
            if (cap instanceof Integer fps)
                out.putInt(key, fps == 40 || fps == 45 ? 30 : fps);
        }
        out.putBoolean("migration270", true).commit();
    }
    // EVOLVED: 273 — §14: the 272 install's state carried into the Peanuts UI, once. Every launcher preference stays in the "launcher" preferences the new pages
    // read; the Peanuts library's own ("peanuts") gets the game folder, the build folders and setup done from the 272 games, without overwriting what is set
    static final String KEY_273 = "evolved_migrated_273";

    static void run273(Context c) {
        SharedPreferences launcher = Prefs.of(c);
        if (!launcher.getBoolean(KEY_273, false)) {
            try {
                List<Game> games = Game.load(c);
                apply273(c, games);
            } catch (RuntimeException e) {
                android.util.Log.w("evolved", "273 migration", e);
            }
            launcher.edit().putBoolean(KEY_273, true).apply();
        }
        run291(c);   // DEF-A A4: MainActivity calls run273 only; the 291 step rides on it, once
    }

    static void apply273(Context c, List<Game> games) {
        String gameRoot = null; List<String> builds = new ArrayList<>(dev.peanuts.PeanutsPrefs.buildDirs(c));
        for (Game g : games) {
            File dump = g.gameDir == null ? null : new File(g.gameDir).getParentFile();
            if (gameRoot == null && dump != null) gameRoot = dump.getPath();
            File packs = buildRootOf(g);   // DEF-A A4: was the pack's parent, which is the <title ID>-work folder: never adopt that as a build folder
            if (packs != null && !builds.contains(packs.getPath())) builds.add(packs.getPath());
        }
        if (dev.peanuts.PeanutsPrefs.gameDir(c) == null && gameRoot != null) dev.peanuts.PeanutsPrefs.gameDirs(c, java.util.Collections.singletonList(gameRoot));
        if (!builds.isEmpty()) dev.peanuts.PeanutsPrefs.buildDirs(c, builds);
        if (!games.isEmpty() && !dev.peanuts.PeanutsPrefs.setupDone(c)) dev.peanuts.PeanutsPrefs.setupDone(c, true);
    }

    // DEF-A A4 begin
    /** BuildRoots.root of the game's pack, as a File */
    static File buildRootOf(Game g) {
        String r = BuildRoots.root(g.packDir, g.titleId);
        return r == null ? null : new File(r);
    }

    static final String KEY_291 = "evolved_migrated_291";

    /**
     * Once: every build folder the 273 migration adopted that is a "-work" folder is dropped (its packs are found from their real root). Each game's pack is
     * remembered under its build folder (chosenBuildDir), so it stays where it is: the Zelda pack never moves. Another game's &lt;root&gt;/&lt;id&gt;/ folder moves to
     * &lt;root&gt;/SWITCHn/&lt;id&gt;/ by one rename when nothing of it is running and the rename succeeds; its saved paths (the game list, its job) follow. Any
     * failure leaves it where it is, remembered.
     */
    static void run291(Context c) {
        SharedPreferences launcher = Prefs.of(c);
        if (launcher.getBoolean(KEY_291, false)) return;
        try {
            List<Game> games = Game.load(c);
            List<String> builds = new ArrayList<>();
            for (String b : dev.peanuts.PeanutsPrefs.buildDirs(c)) if (!new File(b).getName().endsWith("-work") && !builds.contains(b)) builds.add(b);
            boolean changed = false;
            List<Game> out = new ArrayList<>();
            for (Game g : games) {
                File root = buildRootOf(g);
                if (root != null && !builds.contains(root.getPath())) builds.add(root.getPath());
                Game moved = root == null || ZELDA.equalsIgnoreCase(g.titleId) ? null : move(root, g);
                if (moved != null) { out.add(moved); changed = true; android.util.Log.i("evolved", "[migration291] " + g.titleId + ": moved to " + moved.packDir); }
                else {
                    out.add(g);
                    if (root != null && dev.peanuts.PeanutsPrefs.chosenBuildDir(c, g.titleId) == null) {
                        dev.peanuts.PeanutsPrefs.buildDirs(c, builds);
                        dev.peanuts.PeanutsPrefs.chosenBuildDir(c, g.titleId, root.getPath());
                    }
                    if (root != null) android.util.Log.i("evolved", "[migration291] " + g.titleId + ": stays in " + g.packDir);
                }
            }
            dev.peanuts.PeanutsPrefs.buildDirs(c, builds);
            if (changed) Game.save(c, out);
        } catch (RuntimeException e) {
            android.util.Log.w("evolved", "291 migration", e);
        }
        launcher.edit().putBoolean(KEY_291, true).apply();
    }

    /** &lt;root&gt;/&lt;id&gt;/ → &lt;root&gt;/SWITCHn/&lt;id&gt;/ by rename; the game with its paths moved, or null when it stays (not that layout, a job running, the rename failed) */
    static Game move(File root, Game g) {
        String id = g.titleId.toUpperCase(java.util.Locale.ROOT);
        File from = new File(root, id), console = dev.peanuts.PeanutsPrefs.buildDir(root.getPath(), dev.peanuts.PeanutsPrefs.console(id)), to = new File(console, id);
        String fp = from.getPath() + "/";
        if (!from.isDirectory() || to.exists() || g.packDir == null || !g.packDir.startsWith(fp)) return null;
        File job = new File(new File(new File(from, id + "-work"), "ondevice"), "job.json");
        String json = null;
        try {
            if (job.isFile()) {
                json = new String(java.nio.file.Files.readAllBytes(job.toPath()), java.nio.charset.StandardCharsets.UTF_8);
                if (json.contains("\"state\":\"running\"") || json.contains("\"state\": \"running\"")) return null;
            }
            if (!console.isDirectory() && !console.mkdirs()) return null;
            if (!from.renameTo(to)) return null;
            if (json != null) {
                File moved = new File(new File(new File(to, id + "-work"), "ondevice"), "job.json");
                try { java.nio.file.Files.write(moved.toPath(), BuildRoots.moved(json, from.getPath(), to.getPath()).getBytes(java.nio.charset.StandardCharsets.UTF_8)); }
                catch (java.io.IOException e) { to.renameTo(from); return null; }   // its job could not follow: everything goes back, the game stays where it was
            }
        } catch (java.io.IOException | RuntimeException e) {
            return null;
        }
        String gd = g.gameDir != null && g.gameDir.startsWith(fp) ? to.getPath() + "/" + g.gameDir.substring(fp.length()) : g.gameDir;
        return new Game(g.titleId, g.name, gd, to.getPath() + "/" + g.packDir.substring(fp.length()), g.used);
    }
    // DEF-A A4 end
}
