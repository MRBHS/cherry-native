"""Thor title defaults, explicit choices, and first-import driver installation."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
JAVA = ROOT / 'android/app/src/main/java/dev/nxnative/android'


@unittest.skipUnless(shutil.which('java') and shutil.which('javac'), 'JDK required')
class KirbyDefaults(unittest.TestCase):
    def test_driver_scope_and_user_choices(self):
        thor = (JAVA / 'ThorProfile.java').read_text()
        up = (JAVA / 'GameUpscaler.java').read_text()
        mode = up[up.index('    static int mode(Context c, String titleId)'):up.index('    static void mode(Context c, String titleId')]
        src = thor[thor.index('import java.io.File;'):] + '''
class Log { static void w(String t, String m, Throwable e) {} }
class Context {
    File dir = new File(".");
    File getFilesDir() { return dir; }
    Context getAssets() { return this; }
    InputStream open(String ignored) { return new java.io.ByteArrayInputStream(new byte[0]); }
}
class Build { static String MODEL = "AYN Thor", SOC_MODEL = "QCS8550"; }
class R { static class string { static final int thor_driver_stock = 1, thor_driver_oq = 2, thor_driver_sparse = 3; } }
class Tx { static String s(int id) { return "label" + id; } }
class BuildConfig { static boolean NX_THOR_DRIVER = true, NX_THOR_DRIVER_PLAIN = true, NX_THOR_DRIVER_OQ = true, NX_THOR_DRIVER_SPARSE = true, NX_THOR_DRIVER_R3 = true; static int VERSION_CODE = 391; }
class Prefs extends java.util.HashMap<String,Integer> {
    static Prefs in = new Prefs();
    static Prefs of(Context c) { return in; }
    boolean contains(String s) { return containsKey(s); }
    int getInt(String k, int d) { return getOrDefault(k,d); }
    static String gameKey(String k,String title) { return k+title; }
    static String driverChoice(Context c, String id) { return GpuDriver.driver; }
    static String rec(Context c,String id,String k) { return "040077201BE50000".equals(id) ? "bilinear" : null; }   // game.tsv recommend row on the Adreno 740
    static boolean dlssGame(String id) { return false; }
}
class GpuDriver {
    static String driver = ThorProfile.DRIVER, selected = null;
    static int installs;
    static File root(Context c) { return c.dir; }
    static String choice(Context c,String id) { return selected; }
    static void install(Context c, InputStream in, String name) throws IOException {
        installs++;
        File d = new File(root(c),name); d.mkdir();
        new File(d, "meta.json").createNewFile();
        new File(d, "libvulkan_freedreno.so").createNewFile();
    }
}
class Recommend {
    static final String[] UPSCALERS = {"off","bilinear"};
    static final String UPSCALER = "";
    static int index(String[] l,String v) { return java.util.Arrays.asList(l).indexOf(v); }
}
class Fixture {
    static final int MODE_BILINEAR = 1;
    static final String[] MODES = new String[5];
    static int mode(Context c) { return Prefs.of(c).getInt("ndsr_choice2",4); }
''' + mode + '''
    static void check(boolean b) { if (!b) throw new AssertionError(); }
    public static void main(String[] args) throws Exception {
        Context c = new Context();
        String k = "040077201BE50000", o = "0400486024DEC000";
        File kgsl = new File(c.dir, "kgsl-3d0"); kgsl.createNewFile(); ThorProfile.kgsl = kgsl.getPath();   // an Adreno phone
        GpuDriver.selected = "system"; ThorProfile.ensureDriver(c,k); check(GpuDriver.installs==0);
        GpuDriver.selected = null; Prefs.in.put("gpu_driver",0); ThorProfile.ensureDriver(c,k); check(GpuDriver.installs==0);
        Prefs.in.clear();
        ThorProfile.ensureDriver(c,k); ThorProfile.ensureDriver(c,k); check(GpuDriver.installs==1);
        check(new File(c.dir, ThorProfile.R3).isDirectory() && ThorProfile.driverFor(k).equals(ThorProfile.R3) && ThorProfile.driverFor(o).equals(ThorProfile.OQ));   // Kirby starts on r3, Ocarina on oq
        ThorProfile.ensureBundled(c); ThorProfile.ensureBundled(c); check(GpuDriver.installs==5 && new File(c.dir, ThorProfile.DRIVER).isDirectory() && new File(c.dir, ThorProfile.PLAIN).isDirectory() && new File(c.dir, ThorProfile.OQ).isDirectory() && new File(c.dir, ThorProfile.SPARSE).isDirectory());   // the other builds beside it, once
        check(ThorProfile.bundledSelected(c,k) && ThorProfile.bundledSelected(c,o));
        check(mode(c,k)==1 && mode(c,o)==4);   // Kirby's recommended upscaler, Ocarina the global default
        Prefs.in.put("ndsr_choice2",2); check(mode(c,k)==1 && mode(c,o)==2);   // a recommendation beats the global pick
        Prefs.in.put("ndsr_choice2"+k,3); check(mode(c,k)==3);
        check(ThorProfile.label(ThorProfile.DRIVER) == null && "label1".equals(ThorProfile.label(ThorProfile.PLAIN)) && "label2".equals(ThorProfile.label(ThorProfile.OQ)) && "label3".equals(ThorProfile.label(ThorProfile.SPARSE)));   // aw keeps its own name
        check(!ThorProfile.staleBundled(c)); BuildConfig.VERSION_CODE = 392; check(ThorProfile.staleBundled(c));   // an update: the bundled builds are an older APK's
        ThorProfile.ensureBundled(c); check(GpuDriver.installs==10 && !ThorProfile.staleBundled(c));   // all five installed again, once
        Build.MODEL = "other"; check(!ThorProfile.bundledSelected(c,o) && ThorProfile.driverFor(o).equals(ThorProfile.DRIVER));   // another Adreno phone: no default, oq only on the Thor
        File plainMeta = new File(new File(c.dir, ThorProfile.PLAIN), "meta.json");
        plainMeta.delete(); ThorProfile.ensureBundled(c); check(GpuDriver.installs==11);   // but the picker's builds, a removed one back
        kgsl.delete(); plainMeta.delete(); ThorProfile.ensureBundled(c); check(GpuDriver.installs==11 && !ThorProfile.staleBundled(c));   // phones without an Adreno get none
    }
}'''
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp) / 'Fixture.java'
            file.write_text(src)
            subprocess.run(['javac', file], cwd=tmp, check=True)
            subprocess.run(['java', '-cp', tmp, 'Fixture'], cwd=tmp, check=True)

    def test_only_the_thor_lower_screen_moves_to_the_top(self):
        lower = (JAVA / 'ThorLowerScreen.java').read_text()
        names = lower[lower.index('    private static final String MODEL'):lower.index('    private static final String TOP')]
        rule = lower[lower.index('    static boolean lowerScreen('):lower.index('    private static boolean onLowerScreen(')]
        src = 'class Display { static final int DEFAULT_DISPLAY = 0; }\nclass Lower {\n' + names + rule + '''
    static void check(boolean b) { if (!b) throw new AssertionError(); }
    public static void main(String[] args) {
        check(lowerScreen("AYN Thor", 4, "Screen-2"));
        check(!lowerScreen("AYN Thor", 0, "Screen-2"));
        check(!lowerScreen("AYN Thor", 5, "HDMI Screen"));
        check(!lowerScreen("Pixel 8", 4, "Screen-2"));
    }
}'''
        with tempfile.TemporaryDirectory() as tmp:
            file = Path(tmp) / 'Lower.java'
            file.write_text(src)
            subprocess.run(['javac', file], cwd=tmp, check=True)
            subprocess.run(['java', '-cp', tmp, 'Lower'], cwd=tmp, check=True)
