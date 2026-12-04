package dev.peanuts.ui;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.net.Uri;
import android.util.Log;
import android.widget.Toast;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.Locale;

import dev.nxnative.android.R;

/**
 * EVOLVED: 289 part F — a Switch 2 game's cover, in this order: the player's own picture (long press › Choose cover image; files/icons/&lt;title ID&gt;.custom.png),
 * the game's file (the control NACP's icon of the dump or .nup in the device's language, else American English: LibraryScanner.icon), Nintendo's own search
 * (searching.nintendo-europe.com, matched by system_names_txt to a Switch 2 entry; Settings › Library › Download covers from the internet, on by default), else the
 * letter tile. Every picture is kept by title ID in files/icons, so each is fetched once. No other online service is used.
 */
public final class CoverArt {
    private CoverArt() {}

    static final int REQ_PICK = 91;
    private static String pendingId;
    private static final String PREFS = "cherry_covers", ONLINE = "online";

    static File customFile(Context c, String titleId) { return new File(dev.peanuts.PeanutsPrefs.iconsDir(c), titleId.toUpperCase(Locale.ROOT) + ".custom.png"); }
    static boolean hasCustom(Context c, String titleId) { File f = customFile(c, titleId); return f.isFile() && f.length() > 0; }

    static boolean online(Context c) { return c.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getBoolean(ONLINE, true); }
    static void online(Context c, boolean on) { c.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putBoolean(ONLINE, on).apply(); }

    /** The NACP language names (icon_&lt;name&gt;.dat) for the device's language, best first; American English is the caller's fallback */
    static String[] nacpLanguages() {
        Locale l = Locale.getDefault(); String lang = l.getLanguage(), country = l.getCountry(), script = l.getScript();
        switch (lang) {
            case "pt": return "BR".equals(country) ? new String[] {"BrazilianPortuguese", "Portuguese"} : new String[] {"Portuguese", "BrazilianPortuguese"};
            case "es": return "ES".equals(country) ? new String[] {"Spanish", "LatinAmericanSpanish"} : new String[] {"LatinAmericanSpanish", "Spanish"};
            case "fr": return "CA".equals(country) ? new String[] {"CanadianFrench", "French"} : new String[] {"French", "CanadianFrench"};
            case "en": return "US".equals(country) || country.isEmpty() ? new String[] {"AmericanEnglish", "BritishEnglish"} : new String[] {"BritishEnglish", "AmericanEnglish"};
            case "zh": return "Hant".equals(script) || "TW".equals(country) || "HK".equals(country) ? new String[] {"TraditionalChinese", "SimplifiedChinese"} : new String[] {"SimplifiedChinese", "TraditionalChinese"};
            case "ja": return new String[] {"Japanese"};
            case "de": return new String[] {"German"};
            case "it": return new String[] {"Italian"};
            case "nl": return new String[] {"Dutch"};
            case "ru": return new String[] {"Russian"};
            case "ko": return new String[] {"Korean"};
            default: return new String[0];
        }
    }

    /**
     * DEF-B B8: the console Nintendo's search must name for a title ID: 0100… "nintendo switch" without the "2" (a Switch 1 game), any other "switch 2". A Switch 1
     * game's entry lists "Nintendo Switch" only; a Switch 2 Edition lists both, so a Switch 1 title never takes a Switch 2 picture
     */
    static boolean consoleMatches(String titleId, java.util.List<String> systems) {
        boolean s1 = titleId != null && titleId.regionMatches(true, 0, "0100", 0, 4), sw = false, sw2 = false;
        for (String s : systems) { String l = s.toLowerCase(Locale.ROOT); sw2 |= l.contains("switch 2"); sw |= l.contains("nintendo switch") && !l.contains("switch 2"); }
        return s1 ? sw && !sw2 : sw2;
    }

    /** DEF-B B8: a cached picture is used only when it decodes; a 0-byte or broken file is deleted (and fetched again by its caller) */
    static boolean validOrDelete(File f) {
        if (f == null || !f.isFile()) return false;
        if (f.length() > 0) {
            BitmapFactory.Options o = new BitmapFactory.Options(); o.inJustDecodeBounds = true;
            BitmapFactory.decodeFile(f.getPath(), o);
            if (o.outWidth > 0 && o.outHeight > 0) return true;
        }
        Log.w("peanuts", "cover cache: " + f.getName() + " does not decode (" + f.length() + " bytes): deleted, fetched again");
        f.delete();
        return false;
    }

    /** Nintendo's search for a game: by its profile's name (else name), on its console (consoleMatches), its square picture as a PNG at out; false when off, not found or unreachable (off the main thread) */
    static boolean fetchOnline(Context c, String titleId, String name, File out) {
        String prof = dev.nxnative.android.ProfileName.of(titleId);
        if (prof != null) name = prof;   // DEF-B B8: the profile's name, the one Nintendo lists
        String filter = titleId != null && titleId.regionMatches(true, 0, "0100", 0, 4) ? "nintendo switch" : "switch 2";
        if (name == null || name.trim().isEmpty()) { attempt(c, titleId, name, filter, "-", 0, 0, "no name", out); return false; }
        if (!online(c)) { attempt(c, titleId, name, filter, "-", 0, 0, "online covers turned off in settings", out); return false; }
        String url = "?";
        try {
            String q = URLEncoder.encode(name.trim(), "UTF-8");
            url = "https://searching.nintendo-europe.com/en/select?wt=json&rows=30&fl=title,image_url_sq_s,system_names_txt&fq=type:GAME&q=" + q;
            int[] code = new int[1];
            byte[] js = get(c, url, 1 << 20, code);
            if (js == null) { attempt(c, titleId, name, filter, url, code[0], 0, "search failed", out); return false; }
            JSONArray docs = new JSONObject(new String(js, StandardCharsets.UTF_8)).getJSONObject("response").getJSONArray("docs");
            String want = norm(name), best = null; int bestScore = 0;
            for (int i = 0; i < docs.length(); i++) {
                JSONObject d = docs.getJSONObject(i);
                JSONArray sys = d.optJSONArray("system_names_txt"); java.util.List<String> systems = new java.util.ArrayList<>();
                for (int k = 0; sys != null && k < sys.length(); k++) systems.add(sys.optString(k));
                String img = d.optString("image_url_sq_s", "");
                if (!consoleMatches(titleId, systems) || img.isEmpty()) continue;
                String t = norm(d.optString("title", ""));
                int score = t.equals(want) ? 3 : t.startsWith(want) || want.startsWith(t) ? 2 : t.contains(want) || want.contains(t) ? 1 : 0;
                if (score > bestScore) { bestScore = score; best = img; }
            }
            if (best == null) { attempt(c, titleId, name, filter, url, code[0], docs.length(), "no result on this console with a picture", out); return false; }
            if (best.startsWith("//")) best = "https:" + best;
            if (!best.startsWith("https://")) { attempt(c, titleId, name, filter, url, code[0], docs.length(), "picture not https: " + best, out); return false; }
            int[] ic = new int[1];
            byte[] im = get(c, best, 8 << 20, ic);
            Bitmap bm = im == null ? null : BitmapFactory.decodeByteArray(im, 0, im.length);
            if (bm == null) { attempt(c, titleId, name, filter, best, ic[0], docs.length(), im == null ? "picture download failed" : "picture does not decode", out); return false; }
            boolean ok = writePng(bm, out);
            attempt(c, titleId, name, filter, url, code[0], docs.length(), ok ? "ok" : "cache write failed", out);
            return ok;
        } catch (Exception e) { attempt(c, titleId, name, filter, url, 0, 0, "error: " + e, out); return false; }
    }

    private static String norm(String s) { return s.toLowerCase(Locale.ROOT).replaceAll("[^\\p{L}\\p{N}]+", " ").trim(); }

    /** The file each cover attempt is appended to (item 19); the run log's Share sends it too. Null without shared storage */
    public static File attemptLog(Context c) {
        File ext = c.getExternalFilesDir(null);
        return ext == null ? null : new File(new File(ext, "logs"), "covers.txt");
    }

    /** One line per attempt: time, title ID, name searched, console filter, query, HTTP status, results, reason, cache file */
    static synchronized void attempt(Context c, String titleId, String name, String filter, String url, int http, int results, String reason, File out) {
        String line = String.format(Locale.ROOT, "%tF %<tT cover tid=%s name=\"%s\" filter=\"%s\" query=%s http=%d results=%d reason=%s cache=%s%n",
                System.currentTimeMillis(), titleId, name, filter, url, http, results, reason, out == null ? "-" : out.getPath());
        Log.i("peanuts", line.trim());
        File f = attemptLog(c);
        if (f == null) return;
        f.getParentFile().mkdirs();
        if (f.length() > (256 << 10)) f.delete();
        try (FileOutputStream o = new FileOutputStream(f, true)) { o.write(line.getBytes(StandardCharsets.UTF_8)); } catch (IOException e) { Log.w("peanuts", "cover log: " + e); }
    }

    private static byte[] get(Context c, String u, int max, int[] code) throws IOException {
        HttpURLConnection h = (HttpURLConnection) new URL(u).openConnection();
        h.setConnectTimeout(8000); h.setReadTimeout(10000); h.setInstanceFollowRedirects(true);
        h.setRequestProperty("User-Agent", "Mozilla/5.0 (Linux; Android) CherryNative");
        h.setRequestProperty("Accept", "*/*");
        try {
            code[0] = h.getResponseCode();
            if (code[0] != 200) return null;
            try (InputStream in = h.getInputStream()) { ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[16384]; int k; while ((k = in.read(b)) > 0) { o.write(b, 0, k); if (o.size() > max) return null; } return o.toByteArray(); }
        } finally { h.disconnect(); }
    }

    static boolean writePng(Bitmap bm, File out) {
        out.getParentFile().mkdirs(); File tmp = new File(out.getPath() + ".tmp");
        try (FileOutputStream o = new FileOutputStream(tmp)) { if (!bm.compress(Bitmap.CompressFormat.PNG, 100, o)) return false; }
        catch (IOException e) { tmp.delete(); return false; }
        if (!tmp.renameTo(out)) { tmp.delete(); return false; }
        return true;
    }

    // ---- The long press menu ----

    /** A game's long press: its own action first (more), then Choose cover image and, when it has one, Remove custom cover */
    static void menu(Activity a, String titleId, Runnable more) {
        if (titleId == null || titleId.isEmpty()) { more.run(); return; }
        boolean has = hasCustom(a, titleId);
        String[] items = has ? new String[] {a.getString(R.string.cover_game_options), a.getString(R.string.cover_choose), a.getString(R.string.cover_remove)}
                             : new String[] {a.getString(R.string.cover_game_options), a.getString(R.string.cover_choose)};
        new AlertDialog.Builder(a).setItems(items, (d, w) -> {
            if (w == 0) more.run();
            else if (w == 1) pick(a, titleId);
            else remove(a, titleId);
        }).show();
    }

    static void pick(Activity a, String titleId) {
        pendingId = titleId;
        try { a.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("image/*"), REQ_PICK); }
        catch (android.content.ActivityNotFoundException e) { pendingId = null; Toast.makeText(a, a.getString(R.string.cover_no_picker), Toast.LENGTH_LONG).show(); }
    }

    static void remove(Activity a, String titleId) {
        File f = customFile(a, titleId); if (f.exists()) f.delete();
        File own = new File(dev.peanuts.PeanutsPrefs.iconsDir(a), titleId.toUpperCase(Locale.ROOT) + ".png");
        Library.coverChanged(titleId, own.isFile() ? BitmapFactory.decodeFile(own.getPath()) : null);
    }

    /** LibrarySettings.result: the picked picture, centre-cropped square and at most 1024 px, as the game's custom cover */
    static boolean result(Activity a, int request, int result, Intent data) {
        if (request != REQ_PICK) return false;
        String id = pendingId; pendingId = null;
        Uri u = result == Activity.RESULT_OK && data != null ? data.getData() : null;
        if (id == null || u == null) return true;
        new Thread(() -> {
            Bitmap b = null;
            try (InputStream in = a.getContentResolver().openInputStream(u)) { b = in == null ? null : BitmapFactory.decodeStream(in); } catch (IOException | RuntimeException e) { Log.w("peanuts", "cover pick: " + e); }
            if (b != null) {
                int s = Math.min(b.getWidth(), b.getHeight());
                Bitmap sq = Bitmap.createBitmap(b, (b.getWidth() - s) / 2, (b.getHeight() - s) / 2, s, s);
                if (s > 1024) sq = Bitmap.createScaledBitmap(sq, 1024, 1024, true);
                b = writePng(sq, customFile(a, id)) ? sq : null;
            }
            final Bitmap done = b;
            a.runOnUiThread(() -> { if (done != null) Library.coverChanged(id, done); else Toast.makeText(a, a.getString(R.string.cover_unreadable), Toast.LENGTH_LONG).show(); });
        }, "cherry-cover").start();
        return true;
    }
}
