package dev.nxnative.android;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * EVOLVED: 271 — the overlay's measurement item (Overlay, item "measure"): short lines from Native.measureStatus, the host's "pace route" fields
 * ("mesh compute; driver Qualcomm Technologies Inc. Adreno Vulkan Driver 0x80320040; hold 2 vsyncs; GPU p50/p95 18.2/22.0 ms (300 frames); thermal 1", vka_perf.c).
 * EVOLVED: 276 item 7 — one block, in this order (the FPS line comes first from Overlay): frame p50/worst, GPU p50/p95, CPU recording ms, OQ a frame, thermal (and the
 * temperature, Overlay), GPU MHz, CPU MHz of the prime and the largest middle cluster, RAM, mesh route and driver. No Android classes: the JVM test runs it.
 */
final class MeasureText {
    private MeasureText() {}

    static Map<String, String> fields(String st) {
        Map<String, String> m = new HashMap<>();
        if (st == null || st.isEmpty()) return m;
        for (String f : st.split(";\\s*")) {
            f = f.trim();
            for (String k : new String[]{"mesh ", "driver ", "hold ", "GPU p50/p95 ", "frame p50/worst ", "frame worst/p95 ", "recording ", "occlusion ", "thermal ", "GPU MHz ", "CPU MHz ", "RAM "})
                if (f.startsWith(k)) { m.put(k.trim(), f.substring(k.length())); break; }
        }
        return m;
    }

    static List<String> lines(String st) {
        List<String> out = new ArrayList<>();
        Map<String, String> m = fields(st);
        if (m.isEmpty()) return out;
        String v;
        if ((v = m.get("frame p50/worst")) != null) out.add("Frame " + v);
        if ((v = m.get("GPU p50/p95")) != null) { int p = v.indexOf(" ("); out.add("GPU " + (p > 0 ? v.substring(0, p) : v)); }
        if ((v = m.get("recording")) != null) out.add("CPU " + v);
        if ((v = m.get("occlusion")) != null) out.add("OQ " + v);
        if ((v = m.get("thermal")) != null) out.add("Therm " + v);
        if ((v = m.get("GPU MHz")) != null) out.add("GPU " + v + " MHz");
        if ((v = m.get("CPU MHz")) != null) {   // the clusters' now / cap, slowest first: the prime (last) and the largest middle one (the one before)
            String[] c = v.split(" ");
            out.add("CPU " + c[c.length - 1] + " MHz");
            if (c.length >= 2) out.add("Mid " + c[c.length - 2] + " MHz");
        }
        if ((v = m.get("RAM")) != null) out.add("RAM " + v);
        if ((v = m.get("mesh")) != null) out.add("Mesh " + v);
        if ((v = m.get("driver")) != null) out.add(driver(v));
        return out;
    }

    /** "Qualcomm 0x80320040", "Turnip 0x...", a custom driver marked with " *" */
    static String driver(String d) {
        String ver = "", tail = "";
        if (d.endsWith(" (custom)")) { tail = " *"; d = d.substring(0, d.length() - 9); }
        int sp = d.lastIndexOf(' ');
        if (sp > 0 && d.startsWith("0x", sp + 1)) { ver = d.substring(sp + 1); d = d.substring(0, sp); }
        String low = d.toLowerCase(java.util.Locale.ROOT);
        String name = low.contains("qualcomm") ? "Qualcomm" : low.contains("turnip") ? "Turnip" : d.length() > 12 ? d.substring(0, 12) : d;
        return name + (ver.isEmpty() ? "" : " " + ver) + tail;
    }
}
