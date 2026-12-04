package dev.peanuts.ui;

import android.content.Context;

import java.io.File;

/**
 * EVOLVED: 272 — automatic covers: the title's own icon from its control NCA's NACP (icon_&lt;language&gt;.dat, a JPEG) read out of the user's container by the importer
 * (dm/peanuts/import nx_icon.c, Native.icon), as Peanuts Native and Swap2-Native do; nothing is downloaded. Kept as switch1/covers/&lt;title ID&gt;.png. A cover the user
 * picked (the launcher's Covers) wins over this one.
 */
public final class AutoCover {
    private AutoCover() {}

    public static File file(Context c, String titleId) { return new File(SwitchOne.covers(c), titleId + ".png"); }

    /** The cover of a title, extracted from its container the first time; null when the container has no icon or the importer is not in this APK */
    public static File of(Context c, File container, String titleId) {
        File out = file(c, titleId);
        if (out.isFile() && out.length() > 0) return out;
        try {
            int r = dev.peanuts.importer.Native.icon(container.getPath(), titleId, out.getPath());
            return r == 0 && out.isFile() ? out : null;
        } catch (UnsatisfiedLinkError | RuntimeException e) {
            return null;
        }
    }
}
