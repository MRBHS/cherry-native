// Peanuts Native: the host's small services for the launcher (igawa6/peanuts-native peanuts_services.c, reduced for Evolved 274 §2: no companion runtime, so no
// add-on content or frame totals for it):
//   Bridge.battery  the battery level and charging state the app pushes from Android's sticky broadcast (kept for the stats page)
//   Bridge.opMode   the console mode the game sees now, for the launcher's stats page (dev.peanuts.ui.StatsView), -1 until the game has shown a frame
#if defined(__ANDROID__)
#include <jni.h>
#include <stdatomic.h>
#include <stdint.h>
#include <time.h>
#include "peanuts_frametime.h"   // pn_ft_read: whether the game has shown a frame (Bridge.opMode)

static _Atomic int g_bat_pct = -2, g_bat_chg;   // -2: never pushed
static _Atomic uint64_t g_bat_t;
static uint64_t mono_ns(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec; }

void pn_host_battery_set(int percent, int charging) {
    atomic_store(&g_bat_pct, percent < 0 ? -1 : percent > 100 ? 100 : percent); atomic_store(&g_bat_chg, charging != 0); atomic_store(&g_bat_t, mono_ns());
}
JNIEXPORT void JNICALL Java_dev_peanuts_Bridge_battery(JNIEnv *env, jclass cls, jint percent, jboolean charging) { (void)env; (void)cls; pn_host_battery_set(percent, charging); }

// What oe::GetOperationMode answers the game now (dm/host/hle_oe.c): 1 docked, 0 handheld; -1 until the game has shown a frame (an earlier ask would fix the mode
// dm_opmode keeps at a profile not loaded yet)
int dm_opmode(void);
JNIEXPORT jint JNICALL Java_dev_peanuts_Bridge_opMode(JNIEnv *env, jclass cls) {
    (void)env; (void)cls;
    float last;
    return pn_ft_read(&last, 1) > 0 ? dm_opmode() : -1;
}
#endif
