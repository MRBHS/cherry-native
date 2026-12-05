package dev.nxnative.android;

/**
 * EVOLVED: 280 item 1 — the options' selectors: every option of the panel and Game settings (ZeldaOptions.ALL) offers a list of more than one value, each row its name
 * with its text under it; choosing another value stores it, and the row's line then names that value (the round trip the dialogs make: set -> AdvancedSettings -> at).
 * Also item 4's presets (0.67x in both) and the factor list.
 */
public class Evolved280Test {
    static void check(boolean ok, String what) { if (!ok) throw new AssertionError(what); }

    public static void main(String[] args) {
        int n = 0;
        for (ZeldaOptions.Opt o : ZeldaOptions.ALL) {
            String[] it = o.items();
            check(it.length > 1 && it.length == o.vals.length && o.names.length == o.vals.length && o.descs.length == o.vals.length, o.title + ": a list of values");
            for (int i = 0; i < it.length; i++) {
                check(it[i].startsWith(o.names[i]) && (o.descs[i].isEmpty() || it[i].endsWith("\n" + o.descs[i])), o.title + ": row " + i + " is its name with its text under it");
                // choose value i: what is stored, read back, gives the same row, and the line names it
                String stored = o.valueOf(i);
                int back = ZeldaOptions.pick(o.vals, stored);
                check(back == i, o.title + ": value " + i + " read back as " + back);
                check(o.lineAt(back).startsWith(o.names[i]), o.title + ": the line names the value chosen");
                check(o.live || o.lineAt(back).endsWith("vale no próximo início"), o.title + ": a next-start option says so");
                n++;
            }
        }
        check(ZeldaOptions.OCCLUSION.vals.length == 2 && "1".equals(ZeldaOptions.OCCLUSION.vals[1]), "occlusion: Desligada and Precisa only (no mode 2)");
        check(ZeldaOptions.FLOOR.vals.length == 3, "GPU floor: Automático, Sempre ligado, Sempre desligado");
        check(GameDisplay.PERFORMANCE_60.factor.equals("0.5") && GameDisplay.FIDELITY_30.factor.equals("0.75"), "326: Performance 0.5x, Fidelity Handheld 0.75x");
        check(GameDisplay.overlayName("0.67").equals("fixed_067"), "0.67x uses fixed_067");
        // (281 item 5: Low End 30, Handheld 0.5x, mesh off, 30 fps, RAM saver; item 6: the Uso de memória option)
        check(GameDisplay.LOW_END_30.factor.equals("0.5") && GameDisplay.LOW_END_30.cap == 30 && GameDisplay.LOW_END_30.meshOff && GameDisplay.LOW_END_30.ramSaver, "Low End 30");
        check(ZeldaOptions.MEMORY.vals.length == 2 && "1".equals(ZeldaOptions.MEMORY.vals[1]), "Uso de memória: Normal, Low End");
        System.out.println("Evolved280Test: " + n + " option values round-tripped; presets and 0.67x checked");
    }
}
