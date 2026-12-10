package dev.nxnative.android;

import android.app.Application;

/** Runs first in every process of the app (the launcher, :game, :pack, :readiness, :selftest): a .nup picked in place opens there as any .nup (PickedNup); the shader layer's fallback folder is known (ShaderLibs.appFiles) */
public final class NxApp extends Application {
    /** The Application, for Tx (text from resources where no Context is at hand) */
    static Application app;

    @Override public void onCreate() {
        super.onCreate();
        app = this;
        Compat.app = this;   // (Compat.allFiles on Android 10)
        if (getPackageName().equals(Application.getProcessName())) EvolvedMigration.apply(Prefs.of(this));
        Words.source = new Words.Source() {   // the pure classes' text (Words) reads the same resources as Tx
            @Override public String string(String key) {
                int id = getResources().getIdentifier(key, "string", getPackageName());
                return id == 0 ? null : getResources().getString(id);
            }
            @Override public String plural(String key, int count) {
                int id = getResources().getIdentifier(key, "plurals", getPackageName());
                return id == 0 ? null : getResources().getQuantityText(id, count).toString();
            }
        };
        PickedNup.install(this);
        ShaderLibs.appFiles = getExternalFilesDir(null);   // where the games' temporary folders are: the shader layer's fallback (ShaderLibs.layerWritable)
        Readiness.minSdk = BuildConfig.NX_MIN_SDK;
        UpdateCheck.android12 = BuildConfig.NX_MIN_SDK < 33 && "standard".equals(BuildConfig.NX_FLAVOR);   // Mali and Legacy are Android 10 builds by flavor, not the android12 asset
        if (!"standard".equals(BuildConfig.NX_FLAVOR)) UpdateCheck.flavor.add(BuildConfig.NX_FLAVOR);   // Cherry flavors: updates stay in this flavor
        if (!BuildConfig.NX_SPOOF.isEmpty()) UpdateCheck.flavor.add(BuildConfig.NX_SPOOF);
        applyTheme(this);
        if (getPackageName().equals(Application.getProcessName())) BundledDrivers.installInBackground(this);   // the GPU drivers the APK carries (Turnip autotuner): installed once, selectable
    }

    /** The theme the user picked (Prefs.theme): the app's night mode, for every screen of the launcher (minSdk 33: UiModeManager.setApplicationNightMode) */
    static void applyTheme(android.content.Context c) {
        if (android.os.Build.VERSION.SDK_INT < 31) return;   // Cherry Native Mali / Legacy on Android 10-11: no per-app night mode there; the system's theme applies
        android.app.UiModeManager m = c.getSystemService(android.app.UiModeManager.class);
        if (m == null) return;
        int t = Prefs.theme(c);
        m.setApplicationNightMode(t == 1 ? android.app.UiModeManager.MODE_NIGHT_NO : t == 2 ? android.app.UiModeManager.MODE_NIGHT_YES : android.app.UiModeManager.MODE_NIGHT_AUTO);
    }
}
