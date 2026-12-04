package dev.nxnative.android;

/** DEF-B B8: a game's profile name by title ID (dev.nxnative.android.Profile is package-private), for the cover search; null when the app has no profile */
public final class ProfileName {
    private ProfileName() {}
    public static String of(String titleId) {
        if (titleId == null) return null;
        try { Profile p = Profile.of(titleId); return p == null || p.name == null || p.name.trim().isEmpty() ? null : p.name; } catch (RuntimeException e) { return null; }
    }
}