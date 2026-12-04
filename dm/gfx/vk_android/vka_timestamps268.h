// Evolved268: owned query snapshots. Inspired by BananaNative0.3.14 report history.
// A snapshot outlives physical query-slot reuse and is never evicted while a report owns it.
#ifndef VKA_TIMESTAMPS268_H
#define VKA_TIMESTAMPS268_H
#include <stdint.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <pthread.h>
enum { TS268_COUNT=128 };
typedef struct ts268_batch { pthread_mutex_t mu; _Atomic unsigned refs; unsigned slot, count; int sealed; uint64_t value[TS268_COUNT]; unsigned char valid[TS268_COUNT]; } ts268_batch;
typedef int (*ts268_fetch)(void *,unsigned,unsigned,uint64_t *);
static ts268_batch *ts268_new(unsigned slot) {
    ts268_batch *b=calloc(1,sizeof *b); if(!b)return NULL;
    if(pthread_mutex_init(&b->mu,NULL)){free(b);return NULL;} atomic_init(&b->refs,1);b->slot=slot;return b;
}
static void ts268_hold(ts268_batch *b){if(b)atomic_fetch_add_explicit(&b->refs,1,memory_order_relaxed);}
static void ts268_release(ts268_batch *b){if(b&&atomic_fetch_sub_explicit(&b->refs,1,memory_order_acq_rel)==1){pthread_mutex_destroy(&b->mu);free(b);}}
// Only the recording thread changes count, before this batch's submission is committed.
static void ts268_count(ts268_batch *b,unsigned n){if(b){pthread_mutex_lock(&b->mu);if(!b->sealed&&n<=TS268_COUNT)b->count=n;pthread_mutex_unlock(&b->mu);}}
// Caller must establish physical fence completion, or device failure, before sealing/resetting.
// Fetch is nonblocking; unavailable and genuine zero have separate validity bits.
static void ts268_seal(ts268_batch *b,ts268_fetch fetch,void *ctx){
    if(!b)return;pthread_mutex_lock(&b->mu);
    if(!b->sealed){for(unsigned i=0;i<b->count;i++)b->valid[i]=fetch&&fetch(ctx,b->slot,i,&b->value[i]);b->sealed=1;}
    pthread_mutex_unlock(&b->mu);
}
static int ts268_get(ts268_batch *b,unsigned i,uint64_t *value){
    if(!b)return 0;pthread_mutex_lock(&b->mu);int ok=b->sealed&&i<b->count&&b->valid[i];if(ok)*value=b->value[i];pthread_mutex_unlock(&b->mu);return ok;
}
#endif
