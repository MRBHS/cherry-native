package dev.nxnative.android;

import android.app.Activity;

/**
 * DEF-B B2: a Switch 1 game (title ID 0100…) opened from Home says "Switch 1 coming soon" and does not start: its engine, settings panel (gear "1") and covers are
 * in place, its launch is not part of this build. Every Play path asks here first (MainActivity.launch, Library.play).
 */
public final class Switch1Soon {
    private Switch1Soon() {}

    /** True (and the notice shown) when the title is a Switch 1 game */
    public static boolean stop(Activity a, String titleId) {
        if (titleId == null || PrefsSplit.consoleOfTitle(titleId) != PrefsSplit.Console.S1) return false;
        if (Chains.s1(titleId)) return false;   // 297 S2: a game of the Switch 1 catalog (Peanuts 0.1.11's 153) plays on the S1 engine; only the others are coming soon
        new PadFocus.Builder(a).setTitle(Tx.s(R.string.defb_s1_soon)).setMessage(Tx.s(R.string.defb_s1_soon_note))
                .setPositiveButton(android.R.string.ok, null).show();
        return true;
    }
}
