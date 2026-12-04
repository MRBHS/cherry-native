package dev.nxnative.android;

import java.util.List;

/** EVOLVED: 271 — the overlay's measurement lines (MeasureText) from the host's "pace route" fields; no Android classes. */
public final class Evolved271Test {
    static void check(boolean result, String what) { if (!result) throw new AssertionError(what); }

    public static void main(String[] args) {
        List<String> l = MeasureText.lines("mesh compute; driver Qualcomm Technologies Inc. Adreno Vulkan Driver 0x80320040; hold 2 vsyncs; GPU p50/p95 18.2/22.0 ms (300 frames); thermal 1");
        check(l.equals(List.of("Mesh compute", "Qualcomm 0x80320040", "Hold 2", "GPU 18.2/22.0 ms", "Therm 1")), "full line: " + l);
        l = MeasureText.lines("mesh native; driver turnip Mesa driver 0x6400000 (custom); hold -; GPU p50/p95 none; thermal -1");
        check(l.equals(List.of("Mesh native", "Turnip 0x6400000 *", "Hold -", "GPU none", "Therm -1")), "custom driver, no samples: " + l);
        l = MeasureText.lines("mesh off; driver not started; hold 0 vsyncs; GPU p50/p95 none; thermal 0");
        check(l.get(0).equals("Mesh off") && l.get(1).equals("not started") && l.get(2).equals("Hold 0"), "before the device: " + l);
        check(MeasureText.lines(null).isEmpty() && MeasureText.lines("").isEmpty(), "a host without it");
        System.out.println("271 measurement overlay lines passed: route, driver and version, hold, GPU p50/p95, thermal, host without it");
    }
}
