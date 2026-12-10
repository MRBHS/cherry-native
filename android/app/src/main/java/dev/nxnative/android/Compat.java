package dev.nxnative.android;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.graphics.Insets;
import android.graphics.Point;
import android.graphics.Rect;
import android.os.Build;
import android.view.Display;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;

/**
 * The few platform calls newer than Android 10 (API 29) that the launcher makes everywhere, each with its Android 10 form. Cherry Native Mali and Legacy run from
 * API 29 (minSdk 29); on Android 11 and later every method here is the platform's own call, so Standard (Android 13+) behaves exactly as before.
 */
public final class Compat {
    private Compat() {}

    /** Set by NxApp in every process: the context allFiles() checks the storage permission against */
    static Context app;

    public static final int REQ_STORAGE = 7301;

    private static boolean r() { return Build.VERSION.SDK_INT >= 30; }

    // ---- Storage: All files access (Android 11+); on Android 10 the legacy storage permission (requestLegacyExternalStorage), which reaches /storage the same way ----
    public static boolean allFiles() {
        if (r()) return android.os.Environment.isExternalStorageManager();
        Context c = app;
        return c != null && c.checkSelfPermission(android.Manifest.permission.READ_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED
                && c.checkSelfPermission(android.Manifest.permission.WRITE_EXTERNAL_STORAGE) == PackageManager.PERMISSION_GRANTED;
    }

    /** Android 10: asks the storage permission in place of opening All files access's settings page; false on Android 11+ (the caller opens that page) */
    public static boolean askStorage(Activity a) {
        if (r()) return false;
        a.requestPermissions(new String[] {android.Manifest.permission.READ_EXTERNAL_STORAGE, android.Manifest.permission.WRITE_EXTERNAL_STORAGE}, REQ_STORAGE);
        return true;
    }

    // ---- Window insets ----
    /** The system bars and the display cutout */
    public static Insets barsCutout(WindowInsets in) {
        if (r()) return in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
        Insets s = in.getStableInsets(), w = in.getSystemWindowInsets();
        android.view.DisplayCutout dc = in.getDisplayCutout();
        Insets c = dc == null ? Insets.NONE : Insets.of(dc.getSafeInsetLeft(), dc.getSafeInsetTop(), dc.getSafeInsetRight(), dc.getSafeInsetBottom());
        return Insets.max(Insets.max(s, Insets.of(w.left, w.top, w.right, Math.min(w.bottom, s.bottom))), c);
    }

    /** The system bars alone */
    public static Insets bars(WindowInsets in) {
        if (r()) return in.getInsets(WindowInsets.Type.systemBars());
        return in.getStableInsets();
    }

    /** The keyboard's height (0 when it is hidden) */
    public static Insets ime(WindowInsets in) {
        if (r()) return in.getInsets(WindowInsets.Type.ime());
        int b = in.getSystemWindowInsetBottom() - in.getStableInsetBottom();
        return Insets.of(0, 0, 0, Math.max(0, b));
    }

    /** Insets used up (WindowInsets.CONSUMED) */
    public static WindowInsets consumed(WindowInsets in) {
        if (r()) return WindowInsets.CONSUMED;
        return in.consumeSystemWindowInsets().consumeStableInsets().consumeDisplayCutout();
    }

    // ---- Edge to edge and immersive ----
    @SuppressWarnings("deprecation")
    public static void edgeToEdge(Window w) {
        if (w == null) return;
        if (r()) { w.setDecorFitsSystemWindows(false); return; }
        View d = w.getDecorView();
        d.setSystemUiVisibility(d.getSystemUiVisibility() | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    /** The system bars hidden, shown again for a while by a swipe */
    @SuppressWarnings("deprecation")
    public static void hideBars(Window w) {
        if (w == null) return;
        if (r()) {
            android.view.WindowInsetsController c = w.getInsetsController();
            if (c != null) { c.setSystemBarsBehavior(android.view.WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE); c.hide(WindowInsets.Type.systemBars()); }
            return;
        }
        View d = w.getDecorView();
        d.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    // ---- Displays and window size ----
    @SuppressWarnings("deprecation")
    public static Display display(Activity a) {
        if (a == null) return null;
        if (r()) return a.getDisplay();
        return a.getWindowManager().getDefaultDisplay();
    }

    /** The window's bounds (WindowManager.getCurrentWindowMetrics) */
    @SuppressWarnings("deprecation")
    public static Rect windowBounds(Activity a) {
        if (r()) return a.getWindowManager().getCurrentWindowMetrics().getBounds();
        View d = a.getWindow().getDecorView();
        if (d.getWidth() > 0 && d.getHeight() > 0) return new Rect(0, 0, d.getWidth(), d.getHeight());
        Point p = new Point(); a.getWindowManager().getDefaultDisplay().getSize(p);
        return new Rect(0, 0, p.x, p.y);
    }

    /** The largest the window can be (WindowManager.getMaximumWindowMetrics) */
    @SuppressWarnings("deprecation")
    public static Rect maxBounds(Activity a) {
        if (r()) return a.getWindowManager().getMaximumWindowMetrics().getBounds();
        Point p = new Point(); a.getWindowManager().getDefaultDisplay().getRealSize(p);
        return new Rect(0, 0, p.x, p.y);
    }

    // ---- Vibrators ----
    /** The phone's vibrator (VibratorManager on Android 12+) */
    @SuppressWarnings("deprecation")
    public static android.os.Vibrator vibrator(Context c) {
        if (Build.VERSION.SDK_INT >= 31) { android.os.VibratorManager m = c.getSystemService(android.os.VibratorManager.class); return m != null ? m.getDefaultVibrator() : null; }
        return (android.os.Vibrator) c.getSystemService(Context.VIBRATOR_SERVICE);
    }

    /** A controller's own vibrator, null when it has none */
    @SuppressWarnings("deprecation")
    public static android.os.Vibrator padVibrator(android.view.InputDevice d) {
        if (Build.VERSION.SDK_INT >= 31) { android.os.VibratorManager m = d.getVibratorManager(); return m.getVibratorIds().length > 0 ? m.getDefaultVibrator() : null; }
        android.os.Vibrator v = d.getVibrator(); return v != null && v.hasVibrator() ? v : null;
    }

    /** A storage volume's folder (StorageVolume.getDirectory, Android 11+; before it the volume's path) */
    public static java.io.File volumeDir(android.os.storage.StorageVolume v) {
        if (r()) return v.getDirectory();
        try { Object p = v.getClass().getMethod("getPathFile").invoke(v); return p instanceof java.io.File ? (java.io.File) p : null; } catch (ReflectiveOperationException | RuntimeException e) { return null; }
    }

    /** PowerManager.getThermalHeadroom; NaN (none given) before Android 11 */
    public static float headroom(android.os.PowerManager pm, int seconds) {
        return r() && pm != null ? pm.getThermalHeadroom(seconds) : Float.NaN;
    }
}
