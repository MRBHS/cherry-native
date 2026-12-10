package dev.nxnative.android;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.Log;

import java.io.InputStream;

/**
 * The GPU drivers the APK carries (assets/gpu_drivers/*.zip, put there at build time by -PnxBundledDrivers=<folder>; build.gradle): the Turnip autotuner, so a
 * freshly installed Cherry Native has it in the driver list without a download. Each zip is installed once through GpuDriver.install (the same checks as an
 * import: meta.json, an arm64 library), off the UI thread, at the launcher process's start. A player who deletes it keeps it deleted until the APK carries a
 * zip of another name (or, stored uncompressed, of another size). Nothing is picked for any game: "System" stays the default.
 */
final class BundledDrivers {
    private BundledDrivers() {}
    private static final String DIR = "gpu_drivers";

    static void installInBackground(Context c) {
        final Context app = c.getApplicationContext();
        new Thread(() -> {
            try {
                String[] names = app.getAssets().list(DIR);
                if (names == null) return;
                SharedPreferences p = app.getSharedPreferences("bundled_drivers", Context.MODE_PRIVATE);
                for (String n : names) {
                    if (!n.endsWith(".zip")) continue;
                    long size; try (android.content.res.AssetFileDescriptor fd = app.getAssets().openFd(DIR + "/" + n)) { size = fd.getLength(); } catch (Exception e) { size = -1; }
                    String key = n + ":" + size;
                    if (p.getBoolean(key, false)) continue;
                    try (InputStream in = app.getAssets().open(DIR + "/" + n)) {
                        GpuDriver.Info d = GpuDriver.install(app, in, n.replaceAll("\\.zip$", ""));
                        Log.i("nxnative", "[nxlaunch] bundled GPU driver " + n + " installed: " + d.label());
                        // 341: Asterwake's Turnip 944ddb8 is the default on the AYN Thor (as Asterwake's ThorProfile); other Adrenos may pick it in the driver list
                        if (n.startsWith("Turnip-944ddb8") && "AYN Thor".equals(android.os.Build.MODEL) && android.os.Build.VERSION.SDK_INT >= 31
                                && ("QCS8550".equalsIgnoreCase(android.os.Build.SOC_MODEL) || "SM8550".equalsIgnoreCase(android.os.Build.SOC_MODEL))) {
                            SharedPreferences sp = Prefs.of(app);
                            if (sp.getString("gpu_driver", "").isEmpty()) { sp.edit().putString("gpu_driver", d.dir.getName()).commit(); Log.i("nxnative", "[nxlaunch] AYN Thor: " + n + " is the default driver"); }
                        }
                    } catch (Exception e) {
                        Log.w("nxnative", "[nxlaunch] bundled GPU driver " + n + " not installed: " + e.getMessage());
                    }
                    p.edit().putBoolean(key, true).apply();   // (tried once: a broken zip is not retried at every start)
                }
            } catch (Exception e) {
                Log.w("nxnative", "[nxlaunch] bundled GPU drivers: " + e.getMessage());
            }
        }, "bundled-drivers").start();
    }
}
