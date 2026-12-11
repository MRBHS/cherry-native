package dev.peanuts.ui;

import android.content.Context;
import android.widget.Toast;

/** Cherry (Wave 4): Peanuts 0.2.0's Toasts call sites (the on-screen controls' colours page) on the system toast; 0.2.0's own note is drawn by its theme system,
 *  which Cherry does not carry */
public final class Toasts {
    private Toasts() {}
    public static Toast makeText(Context c, CharSequence text, int duration) { return Toast.makeText(c, text, duration); }
    public static Toast makeText(Context c, int text, int duration) { return Toast.makeText(c, text, duration); }
}
