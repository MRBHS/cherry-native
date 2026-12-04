// SPDX-License-Identifier: MIT
package dev.peanuts.ui;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.net.Uri;
import android.provider.DocumentsContract;

import java.io.File;

import dev.nxnative.android.R;
import dev.nxnative.android.Tx;
import dev.peanuts.PeanutsPrefs;
import dev.peanuts.folders.FolderKinds;

/**
 * 296: Home's "+" for Switch 1 (MainActivity.addGame), on Peanuts 0.1.11's own library: a game file (.nsp, .nsz, .xci, .xcz or .nup) or a folder of them
 * goes in as a game folder (LibraryFolders, the same list as Settings › 1 › Library), and the library lists the game; its page builds it with Peanuts'
 * importer (dev.peanuts.importer) and the keys and firmware installed in the app. An encrypted NSP is the importer's to open with those keys: nothing here
 * looks inside the file. Missing keys or firmware: a notice with Install, which opens their pickers (LibrarySettings).
 */
public final class AddSwitch1 {
    private AddSwitch1() {}

    /** The request of the file picker (MainActivity.onActivityResult hands it back through {@link #result}) */
    public static final int REQ_FILE = 296;
    private static final String[] TYPES = {".nsp", ".nsz", ".xci", ".xcz", ".nup"};

    /** A Switch 1 game file: keys and firmware first, then the system's file picker */
    public static void file(Activity a) {
        if (!ready(a)) return;
        Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*");
        i.putExtra(DocumentsContract.EXTRA_INITIAL_URI, Uri.parse("content://com.android.externalstorage.documents/document/primary%3A"));
        a.startActivityForResult(i, REQ_FILE);
    }

    /** A folder of Switch 1 games: keys and firmware first, then the library's own folder picker */
    public static void folder(Activity a) {
        if (!ready(a)) return;
        LibraryFolders.pick(a, FolderKinds.GAMES, false);
    }

    /** The picker's answer: the file's folder into the game folders, a new scan. false: not this request */
    public static boolean result(Activity a, int request, int result, Intent data) {
        if (request != REQ_FILE) return false;
        if (result != Activity.RESULT_OK || data == null || data.getData() == null) return true;
        String path = documentPath(data.getData());
        if (path == null) { LibrarySettings.error(a, Tx.s(R.string.ui296_add_s1_not_on_storage)); return true; }
        String lower = path.toLowerCase(java.util.Locale.ROOT);
        boolean game = false;
        for (String t : TYPES) game |= lower.endsWith(t);
        if (!game) { LibrarySettings.error(a, Tx.s(R.string.ui296_add_s1_not_a_game, new File(path).getName())); return true; }
        File parent = new File(path).getParentFile();
        if (parent == null) return true;
        LibraryFolders.picked(a, FolderKinds.GAMES, parent.getPath(), false);   // its rows and a new scan
        return true;
    }

    /** Keys and firmware in the app; else the notice with Install (keys first: the firmware is read with them) */
    static boolean ready(Activity a) {
        boolean keys = PeanutsPrefs.hasKeys(a), fw = PeanutsPrefs.hasFonts(a);
        if (keys && fw) return true;
        String what = !keys && !fw ? Tx.s(R.string.ui296_add_s1_missing_both) : !keys ? Tx.s(R.string.ui296_add_s1_missing_keys) : Tx.s(R.string.ui296_add_s1_missing_firmware);
        new AlertDialog.Builder(a).setTitle(Tx.s(R.string.ui296_add_s1_missing_title)).setMessage(what)
                .setPositiveButton(Tx.s(R.string.ui296_add_s1_install), (d, w) -> { if (!keys) LibrarySettings.pickKeys(a); else LibrarySettings.pickFirmwareSource(a); })
                .setNegativeButton(Tx.s(R.string.common_cancel), null).show();
        return false;
    }

    /** The /storage path of a picked document on the phone or its SD card (the external storage provider's id "primary:dir/file"); null elsewhere */
    static String documentPath(Uri u) {
        try {
            if (!"com.android.externalstorage.documents".equals(u.getAuthority())) {
                String id = DocumentsContract.getDocumentId(u);
                return id != null && id.startsWith("raw:") ? id.substring(4) : null;   // Downloads gives its file's path this way
            }
            String id = DocumentsContract.getDocumentId(u);
            int c = id.indexOf(':');
            if (c < 0) return null;
            String vol = id.substring(0, c), rest = id.substring(c + 1);
            String root = "primary".equalsIgnoreCase(vol) ? android.os.Environment.getExternalStorageDirectory().getPath() : "/storage/" + vol;
            return rest.isEmpty() ? root : root + "/" + rest;
        } catch (RuntimeException e) {
            return null;
        }
    }
}
