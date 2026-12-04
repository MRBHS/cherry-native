package dev.peanuts.folders;

import android.app.Activity;
import android.content.Context;

import dev.peanuts.PeanutsPrefs;
import dev.peanuts.launch.FrontendFolder;
import dev.peanuts.ui.PUi;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/**
 * Every kind of folder, in the order Settings › Library lists them (issue #546: several of each). The picker's request codes are the ones these folders had
 * before (LibrarySettings: 61 the game folder, 62 the update folder, 68 a build folder), so a picker still open across an app update lands where it did.
 */
public final class FolderKinds {
    private FolderKinds() {}

    public static final FolderKind GAMES = new FolderKind("games", dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_game_folder), dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_games), "folder-games",
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_nsp_nsz_xci_xcz_nup_files),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_the_app_shows_every_game_inside),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_pick_a_folder_with_your_games), 61, 0, false,
            new FolderKind.Store() {
                @Override public List<String> read(android.content.Context c) { return PeanutsPrefs.gameDirs(c); }
                @Override public void write(android.content.Context c, List<String> dirs) { PeanutsPrefs.gameDirs(c, dirs); }
            }, null);

    public static final FolderKind ADDONS = new FolderKind("addons", dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_update_and_dlc_folder), dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_updates_and_dlc), "addons",
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_matched_to_their_games_by_title),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_updates_and_dlc_inside_are_matched),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_pick_a_folder_with_updates_or), 62, 0, false,
            new FolderKind.Store() {
                @Override public List<String> read(android.content.Context c) { return PeanutsPrefs.addonDirs(c); }
                @Override public void write(android.content.Context c, List<String> dirs) { PeanutsPrefs.addonDirs(c, dirs); }
            }, null);

    public static final FolderKind BUILDS = new FolderKind("builds", dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_build_folder), dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_builds), "folder-build",
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_where_new_builds_go_one_folder),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_new_builds_go_to_the_default),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_pick_a_build_folder), 68, 0, true,
            new FolderKind.Store() {
                @Override public List<String> read(android.content.Context c) { return PeanutsPrefs.buildDirs(c); }
                @Override public void write(android.content.Context c, List<String> dirs) { PeanutsPrefs.buildDirs(c, dirs); }
            }, null);

    /** A frontend's pictures (ES-DE, Cocoon: FrontendMedia): each game's cover and banner come from here, Game options › Pictures can still choose others */
    public static final FolderKind MEDIA = new FolderKind("media", dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_frontend_pictures), dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_frontend_pictures), "picture",
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_covers_and_banners_from_es_de),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_each_game_takes_its_cover_and),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_pick_your_frontend_s_downloaded_media), 75, 0, false,
            new FolderKind.Store() {
                @Override public List<String> read(android.content.Context c) { return PeanutsPrefs.mediaDirs(c); }
                @Override public void write(android.content.Context c, List<String> dirs) { PeanutsPrefs.mediaDirs(c, dirs); }
            },
            new FolderKind.Hooks() {
                @Override public CharSequence state(android.content.Context c, String path) {
                    String l = FrontendMedia.layout(FrontendMedia.systemDir(new java.io.File(path)));
                    if (l != null) return l;
                    return android.os.Environment.isExternalStorageManager() ? dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_no_es_de_or_cocoon_pictures) : dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_allow_all_files_access_to_read);
                }
            });

    /**
     * The Frontend folder (issue #475, FrontendFolder): one folder where the app keeps a small entry file per game that is ready to play, which frontends
     * such as Cocoon list and start. Its store is FrontendFolder.set, so the entries move with Pick another and leave with Turn off (later, when that cannot
     * be done now); the row's line is what the last run did, and it follows each run.
     */
    public static final FolderKind FRONTEND = new FolderKind("frontend", dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_frontend_folder), dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_frontend), "external",
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_each_game_ready_to_play_gets),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_each_game_ready_to_play_has),
            dev.nxnative.android.Tx.s(dev.nxnative.android.R.string.ui296_pick_a_folder_your_frontend_lists), 74, 1, false,
            new FolderKind.Store() {
                @Override public List<String> read(Context c) {
                    String d = PeanutsPrefs.frontendDir(c);
                    List<String> dirs = new ArrayList<>();
                    if (d != null) dirs.add(d);
                    return dirs;
                }
                @Override public void write(Context c, List<String> dirs) { FrontendFolder.set(c, dirs.isEmpty() ? null : dirs.get(0), null); }
            },
            new FolderKind.Hooks() {
                @Override public void removing(Activity a, String path, Runnable remove) {
                    PUi.confirmDanger(a, "Turn off the frontend folder?", "The app removes the files it wrote in " + path + ", so frontends no longer list these games after their next rescan. Your games, builds and saves stay.",
                            "Turn off", remove);
                }
                @Override public CharSequence state(Context c, String path) { return FrontendFolder.state(c); }
                @Override public String removeLabel() { return "Turn off"; }
                @Override public CharSequence removeNote() { return "Turn off takes the files the app wrote out of this folder. Your games, builds and saves stay."; }
                @Override public CharSequence sheetLine(Context c, String path) { return FRONTEND.about; }   // not what the library found in it
                @Override public void rows(Activity a, Runnable refresh) { FrontendFolder.onRun(refresh); }
                @Override public void resumed(Activity a) { FrontendFolder.resumed(a); }
                @Override public CharSequence accessNeed(String path) { return "The app needs All files access to write the games' files into " + path + ". Allow it, then come back."; }
            });

    public static final List<FolderKind> ALL = Collections.unmodifiableList(Arrays.asList(GAMES, ADDONS, BUILDS, MEDIA, FRONTEND));

    /** The kind of this key, else null */
    public static FolderKind of(String key) {
        for (FolderKind k : ALL) if (k.key.equals(key)) return k;
        return null;
    }

    /** The kind whose picker this request code is, else null */
    public static FolderKind ofRequest(int request) {
        for (FolderKind k : ALL) if (k.request == request) return k;
        return null;
    }
}
