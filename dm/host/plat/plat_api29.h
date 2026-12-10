// Android 10 (API 29) builds (Cherry Native Mali and Legacy, minSdk 29): the few bionic calls the host makes that the NDK declares only from API 30. Each has its
// API 29 form here; an API 30+ build uses bionic's own. memfd_create: the kernel's syscall (Android 10 kernels have it); sem_clockwait and pthread_cond_clockwait on
// CLOCK_MONOTONIC: the monotonic deadline turned into a realtime one at the call (a wall-clock change during the wait moves it; the waits here are short)
#ifndef PLAT_API29_H
#define PLAT_API29_H
#if defined(__ANDROID__) && __ANDROID_API__ < 30
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>
#ifndef MFD_CLOEXEC
#define MFD_CLOEXEC 0x0001U
#endif
static inline int plat29_memfd_create(const char *name, unsigned flags) { return (int)syscall(__NR_memfd_create, name, flags); }
static inline struct timespec plat29_to_realtime(clockid_t clock, const struct timespec *abs) {
    if (clock == CLOCK_REALTIME) return *abs;
    struct timespec now_c, now_r; clock_gettime(clock, &now_c); clock_gettime(CLOCK_REALTIME, &now_r);
    long long left = (long long)(abs->tv_sec - now_c.tv_sec) * 1000000000ll + (abs->tv_nsec - now_c.tv_nsec); if (left < 0) left = 0;
    long long t = (long long)now_r.tv_sec * 1000000000ll + now_r.tv_nsec + left;
    struct timespec r = {(time_t)(t / 1000000000ll), (long)(t % 1000000000ll)}; return r;
}
static inline int plat29_sem_clockwait(sem_t *s, clockid_t clock, const struct timespec *abs) { struct timespec r = plat29_to_realtime(clock, abs); return sem_timedwait(s, &r); }
static inline int plat29_pthread_cond_clockwait(pthread_cond_t *cv, pthread_mutex_t *mu, clockid_t clock, const struct timespec *abs) { struct timespec r = plat29_to_realtime(clock, abs); return pthread_cond_timedwait(cv, mu, &r); }
#define memfd_create plat29_memfd_create
#define sem_clockwait plat29_sem_clockwait
#define pthread_cond_clockwait plat29_pthread_cond_clockwait
#endif
#endif