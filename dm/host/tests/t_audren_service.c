// Exercise the legacy client wire format through the same HIPC entry points as a game.
#include "../hle.h"
#include <assert.h>
#undef HLE_FORCE
#define HLE_FORCE(mangled, why, ret, name, ...) static ret name(__VA_ARGS__)
#undef HLE_FORCE_BIG
#define HLE_FORCE_BIG HLE_FORCE
#include "../hle_sf.c"
#include "../hle_audren.c"
#include "../hle_audren_svc.c"
#include "../hle_svc.c"

static int sdk, event_ends, events_full;
static _Atomic int outputs, closed, signals, queued;
static int16_t first_block[2*FRAME];
__thread _Atomic int dm_host_work;
static uint8_t original_param[32] = {0x55}; // shorter than the CPU/manual SDK's parameter
static int client_calls, client_with_event;
static size_t client_size(const uint8_t *p) { assert(p == original_param); client_calls++; return 4096; }
static Result client_open(void **h, const uint8_t *p, void *w, size_t sz) {
    assert(!client_with_event && p == original_param && sz == 4096); client_calls++; return RES_OK;
}
static Result client_open_ev(void **h, void *ev, const uint8_t *p, void *w, size_t sz) {
    assert(client_with_event && !ev && p == original_param && sz == 4096); client_calls++; return RES_OK;
}
static void client_close(void *o, void *s) { client_calls++; }
void *guest_sym(const char *name) {
    if (sdk && strstr(name, sdk == 1 ? "AudioRenderSystem29Execute" : "AudioRendererImpl29Execute")) return &sdk;
    if (strstr(name, "GetAudioRendererWorkBufferSize")) return client_size;
    if (strstr(name, "17OpenAudioRenderer")) {
        if (strstr(name, "SystemEvent")) { assert(client_with_event); return client_open_ev; }
        assert(!client_with_event); return client_open;
    }
    if (strstr(name, "18CloseAudioRenderer")) return client_close;
    return NULL;
}
void *objmap_get(const void *key) { abort(); }
void objmap_put(const void *key, void *value) { abort(); }
void *objmap_del(const void *key) { abort(); }
static module_t regions[8];
module_t *g_mod = regions;
int g_nmod;
module_t *module_of(const void *p) {
    for (int i = 0; i < g_nmod; i++)
        if (memory_contains((uintptr_t)regions[i].base, regions[i].size, (uintptr_t)p, 1)) return &regions[i];
    return NULL;
}
static void register_buffer(void *p, size_t n, int writable) {
    assert(g_nmod < sizeof regions / sizeof *regions);
    regions[g_nmod++] = (module_t){.base=p, .size=n, .data_off=writable ? 0 : n, .loaded=1};
}
__thread dm_guest_local_memory dm_guest_local;
struct dm_flags g_flag;
void gate_obs_set(int id, void (*fn)(uint64_t *, int)) {}
void hlecount_svc(int num) {}
void dm_backtrace(uint64_t fp) { abort(); }
uint64_t guest_ticks(void) { abort(); }
uint64_t guest_ns(void) { abort(); }
void guest_clock_read_wait(void) { abort(); }
uint64_t dm_entropy64(void) { abort(); }
int thr_limit_used(void) { abort(); }
int dm_ue_heap_owns(uint64_t addr, uint64_t n) { abort(); }
void dm_ue_heap_why(uint64_t addr, uint64_t n, char *buf, size_t len) { abort(); }
void *dm_guest_thread_spawn(void (*fn)(void *), void *arg, int prio, size_t stack) { abort(); }
void dm_guest_thread_join(void *thread) { abort(); }
void hle_bind_system_event(void *ev, int autoclear) { abort(); }
uint64_t g_t0_ns;
uint32_t hle_new_event(uint32_t *write_end) {
    if (!write_end) { event_ends++; return 43; }
    event_ends += 2;
    *write_end = 41;
    return 40;
}
uint32_t hle_dup_readable_handle(uint32_t h) { assert(h == 40); event_ends++; return 42; }
uint32_t hle_try_new_event(uint32_t *write_end) { return events_full ? 0 : hle_new_event(write_end); }
uint32_t hle_try_dup_readable_handle(uint32_t h) { return events_full ? 0 : hle_dup_readable_handle(h); }
int svc_thread(int num, uint64_t *regs) {
    if (num == 0x16) { assert(regs[0] >= 40 && regs[0] <= 43 && event_ends > 0); event_ends--; }
    else { assert(num == 0x11 && regs[0] == 41); atomic_fetch_add(&signals, 1); }
    return 1;
}
static void *forbidden_prepare;
void dm_guest_write_prepare(void *addr, size_t n) { assert(addr != forbidden_prepare); }
uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec*1000000000ull + t.tv_nsec; }
void *dm_pcmout_open(int ch) { assert(ch == 2); atomic_fetch_add(&outputs, 1); return &outputs; }
void dm_pcmout_start(void *out) { assert(out == &outputs); }
void dm_pcmout_close(void *out) { assert(out == &outputs); atomic_fetch_add(&closed, 1); }
int dm_pcmout_append(void *out, void *block) {
    pcm_block *b = block;
    assert(out == &outputs && b->size == sizeof first_block);
    if (!atomic_load(&queued)) memcpy(first_block, b->ptr, b->size);
    atomic_fetch_add(&queued, 1);
    return 1;
}
void dm_pcmout_wait(void *out, int ms) { usleep(ms * 1000); }
void *dm_pcmout_released(void *out) { return NULL; }

static uint32_t msg[128];
static void put_alias(uint32_t *p, aud_buffer b) {
    p[0] = (uint32_t)b.size; p[1] = (uint32_t)b.addr;
    p[2] = (uint32_t)(b.addr >> 32 & 15) << 28 | (uint32_t)(b.addr >> 36) << 2 | (uint32_t)(b.size >> 32) << 24;
}
static Result call(uint32_t h, unsigned obj, unsigned cmd, const void *raw, size_t n, unsigned copies, aud_buffer in, aud_buffer out) {
    memset(msg, 0, sizeof msg);
    msg[0] = 4 | (!!in.addr << 20) | (!!out.addr << 24);
    size_t pos = 2;
    if (copies) {
        msg[1] = 1u << 31;
        msg[pos++] = 1 | copies << 1;
        pos += 2; // PID
        for (unsigned i = 0; i < copies; i++) msg[pos++] = 0x1000+i;
    }
    if (in.addr) { put_alias(msg + pos, in); pos += 3; }
    if (out.addr) { put_alias(msg + pos, out); pos += 3; }
    size_t data = pos;
    pos = (pos + 3) & ~(size_t)3;
    if (obj) { msg[pos] = 1 | (16 + (unsigned)n) << 16; msg[pos+1] = obj; pos += 4; }
    msg[pos] = 0x49434653; msg[pos+2] = cmd; pos += 4;
    if (n) memcpy(msg + pos, raw, n);
    msg[1] |= pos + (n+3)/4 - data;
    assert(h_sf_Send(h, msg, sizeof msg) == 0);
    pos = obj ? 8 : 4;
    assert(msg[pos] == 0x4f434653);
    return msg[pos+2];
}
static Result simple(uint32_t h, unsigned obj, unsigned cmd) {
    return call(h, obj, cmd, NULL, 0, 0, (aud_buffer){0}, (aud_buffer){0});
}
static uint64_t value(unsigned obj) { uint64_t n; memcpy(&n, msg + (obj ? 12 : 8), 8); return n; }
static void u32(void *dst, unsigned v) { memcpy(dst, &v, 4); }
static void f32(void *dst, float v) { memcpy(dst, &v, 4); }
static void u64(void *dst, uint64_t v) { memcpy(dst, &v, 8); }
static uint32_t get32(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t get64(const void *p) { uint64_t v; memcpy(&v, p, 8); return v; }

static void guest_ranges(void) {
    enum { PAGE = 4096 };
    static uint8_t pages[3*PAGE], copy[sizeof pages];
    uintptr_t addr = (uintptr_t)pages;
    _Atomic uint64_t mapped = 5;   // an inaccessible middle page between two readable pages
    g_alias = pages; g_alias_cap = sizeof pages; g_alias_bits = &mapped;
    forbidden_prepare = pages;
    assert(dm_guest_read_checked(addr, copy, sizeof copy));
    assert(dm_guest_write_checked(addr, copy, sizeof copy));
    forbidden_prepare = NULL;
    mapped = 7;
    assert(!dm_guest_write_checked(addr, copy, sizeof copy));
    g_alias = NULL; g_alias_bits = NULL; g_alias_cap = 0;

    g_heap = pages; g_heap_cur = PAGE;
    map_add(addr + PAGE, PAGE, addr, 0x0b);
    assert(dm_guest_read_checked(addr, copy, 1)); // borrowed source is inaccessible
    assert(!dm_guest_write_checked(addr + PAGE, copy, PAGE));
    assert(dm_guest_write_checked(addr + PAGE, copy, PAGE + 1));
    map_del(0); g_heap = NULL; g_heap_cur = 0;

    dm_guest_local.main_stack = (dm_guest_span){addr, sizeof pages};
    dm_guest_local.caller_sp = addr + PAGE;
    assert(!dm_guest_read_checked(addr + PAGE, copy, PAGE));
    assert(dm_guest_read_checked(addr + PAGE - 1, copy, 2));
    assert(dm_guest_read_checked(addr + sizeof pages - 1, copy, 2));
    dm_guest_local.main_stack = (dm_guest_span){0}; dm_guest_local.caller_sp = 0;
}

enum { POOLS = 9, RESOURCE = 0x50 + 0x20*POOLS, VOICE = RESOURCE + 2*0x70, EFFECT = VOICE + 2*0x170,
       MIX = EFFECT + 0xc0, SINK = MIX + 3*0x930, IN_SIZE = SINK+0x140+0x10,
       VOICE_STATUS = 0x40 + POOLS*0x10, OUT_SIZE = VOICE_STATUS + 2*0x10 + 0x10 + 0x20 + 0x10 + 0xb0 };
static uint8_t input[IN_SIZE], status[OUT_SIZE];
static int16_t pcm[240];
static uint8_t adpcm[8] = {0x12, 0x1f, 0x27, 0xe8, 0, 0, 0, 0};
static int16_t coef[16];
static aud_buffer ib, ob;
static uint32_t renderer, object;
static Result update(void) { return call(renderer, object, 4, NULL, 0, 0, ib, ob); }
static void fixture(int format) {
    memset(input, 0, sizeof input);
    uint32_t header[16] = {0x32564552, 16, POOLS*0x20, 2*0x170, 2*0x70, 0xc0, 3*0x930, 0x140, 16};
    header[15] = IN_SIZE;
    memcpy(input, header, 64); u32(input+0x40, header[0]);
    uint8_t *res = input+RESOURCE, *v = input+VOICE, *w = v+0x60, *s = input+SINK;
    res[0x64] = 1; f32(res+4, 0.5f);
    v[8] = v[9] = 1; v[11] = format; u32(v+12, 48000); u32(v+0x18, 1);
    f32(v+0x1c, 1); f32(v+0x20, 0.5f); u32(v+0x3c, 1); u32(v+0x58, 2);
    void *samples = format == 2 ? (void *)pcm : adpcm;
    size_t bytes = format == 2 ? sizeof pcm : sizeof adpcm;
    u64(input+0x50, (uintptr_t)samples); u64(input+0x58, bytes); u32(input+0x60, 4);
    u64(w, (uintptr_t)samples); u64(w+8, bytes); u32(w+0x14, format == 2 ? FRAME : 14);
    if (format == 6) {
        u64(v+0x48, (uintptr_t)coef); u64(v+0x50, sizeof coef);
        u64(input+0x70, (uintptr_t)coef); u64(input+0x78, sizeof coef); u32(input+0x80, 4);
    }
    for (int i = 0; i < 3; i++) {
        uint8_t *m = input+MIX+i*0x930;
        f32(m, 1); u32(m+4, 48000); u32(m+8, i ? 1 : 2); m[12] = 1; u32(m+16, i);
        u32(m+0x924, i ? i-1 : 0x7fffffff); f32(m+0x24, 1);
        if (i == 1) f32(m+0x28, -0.5f);
    }
    s[0] = s[1] = 1; u32(s+0x120, 2); s[0x125] = 1;
}
static void malformed(void) {
    uint8_t *v = input+VOICE, *w = v+0x60;
    memset(status, 0xa7, sizeof status);
    const unsigned sections[] = {1,2,3,4,5,6,7,8,9,15};
    for (size_t k = 0; k < sizeof sections / sizeof *sections; k++) {
        uint8_t *p = input + 4*sections[k]; unsigned good = get32(p);
        u32(p, UINT32_MAX); assert(update() == AUD_BAD_UPDATE); u32(p, good);
    }
    u32(v+0x18, 0x80000000); assert(update() == AUD_BAD_UPDATE); u32(v+0x18, 1);
    f32(v+0x1c, NAN); assert(update() == AUD_BAD_UPDATE); f32(v+0x1c, 1);
    u32(w+0x14, 241); assert(update() == AUD_BAD_ADDRESS); u32(w+0x14, FRAME);
    u64(w, 1); assert(update() == AUD_BAD_ADDRESS); u64(w, (uintptr_t)pcm);
    input[EFFECT] = input[EFFECT+2] = 1; u32(input+EFFECT+0xb0, 25);
    assert(update() == AUD_BAD_UPDATE); input[EFFECT] = 0;
    u32(input+MIX+0x930+0x924, 2); assert(update() == AUD_BAD_GRAPH); u32(input+MIX+0x930+0x924, 0);
    input[SINK+0x124] = 2; assert(update() == AUD_BAD_UPDATE); input[SINK+0x124] = 0;
    ib.size--; assert(update() == AUD_BAD_UPDATE); ib.size++;
    ob.size--; assert(update() == AUD_BAD_UPDATE); ob.size++;
    ob.addr = 1; assert(update() == AUD_BAD_ADDRESS); ob.addr = (uintptr_t)status;
    module_t *out = module_of(status), *in = module_of(input), *samples = module_of(pcm);
    forbidden_prepare = status;
    out->size--; assert(update() == AUD_BAD_ADDRESS); out->size++;
    out->data_off = out->size; assert(update() == AUD_BAD_ADDRESS); out->data_off = 0;
    out->loaded = 0; assert(update() == AUD_BAD_ADDRESS); out->loaded = 1;
    forbidden_prepare = NULL;
    in->loaded = 0; assert(update() == AUD_BAD_ADDRESS); in->loaded = 1;
    samples->loaded = 0; assert(update() == AUD_BAD_ADDRESS);
    input[0x48] = 1; assert(update() == AUD_BAD_ADDRESS); input[0x48] = 0;
    samples->loaded = 1;
    for (size_t j = 0; j < sizeof status; j++) assert(status[j] == 0xa7);
}
static void play(aud_renderer *r) {
    int16_t out[2*FRAME];
    for (int i = 0; i < FRAME; i++) pcm[i] = (int16_t)(8*i-800);
    fixture(2);
    assert(!update() && get32(status+0x3c) == OUT_SIZE && get32(status+0x40) == 5);
    malformed();  // the previous frame must survive even a failure after a new wave was copied
    render_frame(r, out);
    for (int j = 0; j < FRAME; j++) { assert(out[2*j] == pcm[j]/4); assert(out[2*j+1] == -pcm[j]/8); }
    input[VOICE+8] = 0; input[VOICE+0x60+0x1a] = 1;
    assert(!update() && get64(status+VOICE_STATUS) == FRAME && get32(status+VOICE_STATUS+8) == 1);

    fixture(2);
    input[EFFECT] = input[EFFECT+2] = 1;
    input[EFFECT+0x38] = 1; f32(input+EFFECT+0x50, 0.75f); u32(input+EFFECT+0xb0, 1);
    assert(!update() && status[VOICE_STATUS + 32] == 3);
    render_frame(r, out);
    assert(out[0] == -200 && out[1] == -50);
    input[EFFECT+2] = 0;
    assert(!update() && status[VOICE_STATUS + 32] == 4);
    input[EFFECT] = 5; input[EFFECT+2] = 1;
    assert(!update() && status[VOICE_STATUS + 32] == 4);
    assert(get32(status+OUT_SIZE-0xb0) == AUD_UNSUPPORTED && get32(status+OUT_SIZE-0x10) == 1);
    render_frame(r, out);
    assert(out[0] == -200 && out[1] == 100);
    fixture(6);
    // Predictor 1 uses half the previous sample. Nibbles +1,-1,+2,+7,-2,-8 at scale 4.
    coef[2] = 1024;
    f32(input+VOICE+0x20, 1); f32(input+RESOURCE+4, 1);
    module_t *coefficients = module_of(coef);
    coefficients->size--; assert(update() == AUD_BAD_ADDRESS); coefficients->size++;
    int16_t context[3] = {0};
    register_buffer(context, sizeof context - 1, 0);
    u64(input+VOICE+0x60+0x20, (uintptr_t)context);
    u64(input+VOICE+0x60+0x28, 6);
    input[0x48] = 1; // bypassing pool membership still requires readable context bytes
    assert(update() == AUD_BAD_ADDRESS);
    regions[g_nmod-1].size++;
    assert(!update());
    g_nmod--;
    render_frame(r, out);
    int expected[] = {4,-2,7,32,8,-28};
    for (unsigned k = 0; k < sizeof expected / sizeof *expected; k++) assert(out[2*k] == expected[k]);
    for (int j = 14; j < FRAME; j++) assert(!out[2*j] && !out[2*j+1]);

    fixture(2);
    uint8_t *v = input+VOICE;
    v[0x24] = 1; int16_t b0 = 8192; memcpy(v+0x26, &b0, 2); // half-gain biquad
    v[0x60+0x18] = 1; f32(v+0x1c, 0.5f);
    assert(!update()); render_frame(r, out);
    assert(out[0] == -100 && out[2] == -99 && out[4] == -99);
    v[8] = 0; v[10] = 2; v[0x60+0x1a] = 1;
    assert(!update() && get64(status+VOICE_STATUS) == 120);
    render_frame(r, out);
    assert(!update() && get64(status+VOICE_STATUS) == 120 && !get32(status+VOICE_STATUS+8));
    v[10] = 1;
    assert(!update() && get64(status+VOICE_STATUS) == 0 && get32(status+VOICE_STATUS+8) == 1);
}
static void stereo_ring(aud_renderer *r) {
    fixture(2);
    uint8_t *v = input+VOICE, *a = v+0x60, *b = a+3*0x38;
    uint8_t *res = input+RESOURCE, *other = res+0x70;
    int16_t out[2*FRAME];
    u32(v+0x3c, 0); // a fresh, empty ring still has the previous descriptor's bytes
    assert(!update()); render_frame(r, out);
    for (int i = 0; i < 2*FRAME; i++) assert(!out[i]);
    uint16_t head = 3;
    memcpy(v+0x40, &head, 2); u32(v+0x3c, 2);
    u32(v+0x18, 2); u32(v+0x144, 1); u32(v+0x58, 0); f32(v+0x20, 1);
    f32(res+4, 1); u32(other, 1); other[0x64] = 1; f32(other+8, 1);
    memcpy(b, a, 0x38); u32(b+0x14, 32); u32(a+0x10, 32); u32(a+0x14, 120);
    u32(a + 2*0x38 + 0x14, UINT32_MAX); // stale slot outside the wrapped submission
    assert(!update());
    v[8] = 0; u32(v+0x3c, 0);
    assert(!update()); // leave both queued waves alone, even with unsent descriptors
    render_frame(r, out);
    assert(!memcmp(pcm, out, sizeof pcm));
    for (int i = 240; i < 2*FRAME; i++) assert(!out[i]);
    v[8] = 0; a[0x1a] = b[0x1a] = 1;
    assert(!update() && get64(status+VOICE_STATUS) == 120 && get32(status+VOICE_STATUS+8) == 2);
    // The pool remains attached when a client omits a transition in its next update.
    memset(input+0x50, 0, 0x20); memcpy(a+0x38, b, 0x38); a[0x38+0x1a] = 0;
    head = 1; memcpy(v+0x40, &head, 2); u32(v+0x3c, 1);
    assert(!update()); render_frame(r, out);
    assert(!memcmp(out, pcm, 32*4));
}
static void bad_ipc(uint32_t h) {
    memset(msg, 0, sizeof msg);
    msg[0] = 4 | 15u << 16 | 15u << 20 | 15u << 24; msg[1] = 0x800003ff; msg[2] = 0x1ff;
    assert(h_sf_Send(h, msg, 64) == 0xe401);
    msg[0] = 4; msg[1] = 0;
    assert(h_sf_Send(h, msg, sizeof msg) == 0xe401);
    msg[1] = 8; msg[4] = 0x49434653;
    dm_guest_local.tlr.size--;
    assert(h_sf_Send(h, msg, sizeof msg) == 0xe401 && msg[4] == 0x49434653);
    dm_guest_local.tlr.size = 0;
    register_buffer(msg, sizeof msg, 0);
    forbidden_prepare = msg;
    assert(h_sf_Send(h, msg, sizeof msg) == 0xe401 && msg[4] == 0x49434653);
    forbidden_prepare = NULL;
    g_nmod--; dm_guest_local.tlr.size = sizeof msg;
}
static void session(int domain) {
    uint32_t manager, root = 0, dup;
    assert(!h_sf_Connect(&manager, "audren:u"));
    bad_ipc(manager);
    if (domain) assert(!h_sf_ToDomain(&root, manager) && root == 1);
    uint32_t raw[18] = {48000,240,4,2,2,1,1};
    raw[12] = 0x32564552;
    assert(!call(manager, root, 1, raw, 0x34, 0, (aud_buffer){0}, (aud_buffer){0}));
    uint64_t work = value(root);
    assert(work && !(work & 4095) && atomic_load(&outputs) == domain);
    assert(call(manager, root, 0, raw, sizeof raw, 2, (aud_buffer){0}, (aud_buffer){0}) == AUD_SMALL_WORK);
    memcpy(raw+14, &work, 8);
    events_full = 1;
    assert(call(manager, root, 0, raw, sizeof raw, 2, (aud_buffer){0}, (aud_buffer){0}) == 0xce01);
    assert(!(msg[1] >> 31) && !event_ends && !renderers);
    events_full = 0;
    assert(!call(manager, root, 0, raw, sizeof raw, 2, (aud_buffer){0}, (aud_buffer){0}));
    if (domain) { assert(msg[4] == 1); renderer = manager; object = msg[12]; assert(object != root); }
    else { assert(msg[2] == 1u<<5); renderer = msg[3]; object = 0; h_sf_Close(manager); }
    assert(!h_sf_Dup(&dup, renderer));
    h_sf_Close(renderer); renderer = dup;
    assert(!simple(renderer, object, 0) && value(object) == 48000);
    assert(!simple(renderer, object, 3) && value(object) == 1);
    assert(!simple(renderer, object, 7) && msg[2] == 2 && msg[3] == 42);
    aud_service_close_event(msg[3]);
    events_full = 1;
    assert(simple(renderer, object, 7) == 0xce01 && !(msg[1] >> 31));
    events_full = 0;
    assert(simple(renderer, object, 0x10000) == SF_UNKNOWN_COMMAND);
    if (domain) assert(simple(renderer, 123, 0) == SF_NO_OBJECT);
    sf_audio *session = g_sf[sf_slot(renderer)].audio;
    aud_renderer *r = session->objects[domain ? 1 : 0].object.renderer;
    play(r);
    stereo_ring(r);
    fixture(2);
    input[VOICE+0x60+0x18] = 1;
    assert(!update());
    atomic_store(&queued, 0); atomic_store(&signals, 0);
    assert(!simple(renderer, object, 5));
    for (int i = 0; i < 1000 && !atomic_load(&signals); i++) usleep(1000);
    assert(atomic_load(&signals) && atomic_load(&queued));
    assert(!simple(renderer, object, 6));
    for (int j = 0; j < FRAME; j++) assert(first_block[j*2] == pcm[j]/4);
    if (domain) {
        memset(msg, 0, sizeof msg); msg[0] = 4; msg[1] = 8; msg[4] = 2; msg[5] = object;
        assert(!h_sf_Send(renderer, msg, sizeof msg));
        assert(simple(renderer, object, 3) == SF_NO_OBJECT);
    }
    h_sf_Close(renderer);
    assert(!event_ends && !renderers && atomic_load(&outputs) == atomic_load(&closed));
}
static void rev2_startup(void) {
    enum { voices = 128, pools = 512, reply_size = 0x2920 };
    uint32_t manager, raw[18] = {48000, 240, 2, 0, voices, 1};
    const uint32_t revision = 0x32564552;
    raw[12] = revision;
    assert(!h_sf_Connect(&manager, "audren:u"));
    assert(!call(manager, 0, 1, raw, 0x34, 0, (aud_buffer){0}, (aud_buffer){0}));
    u64(raw+14, value(0));
    assert(!call(manager, 0, 0, raw, sizeof raw, 2, (aud_buffer){0}, (aud_buffer){0}));
    uint32_t handle = msg[3];
    uint32_t header[16] = {revision, 16, pools*0x20, voices*0x170, voices*0x70, 0, 0x930, 0x140, 16};
    unsigned size = sizeof header;
    for (unsigned i = 1; i <= 8; i++) size += header[i];
    header[15] = size;
    uint8_t *in = calloc(1, size), *out = calloc(1, reply_size);
    assert(in && out);
    register_buffer(in, size, 0);
    register_buffer(out, reply_size, 1);
    memcpy(in, header, sizeof header); u32(in+0x40, revision);
    assert(!call(handle, 0, 4, NULL, 0, 0, (aud_buffer){(uintptr_t)in, size}, (aud_buffer){(uintptr_t)out, reply_size}));
    assert(get32(out) == revision && get32(out+8) == pools*0x10 &&
           get32(out+12) == voices*0x10 && get32(out+0x3c) == reply_size);
    g_nmod -= 2;
    free(in); free(out);
    h_sf_Close(handle); h_sf_Close(manager);
}
static void lower_rate(void) {
    uint32_t manager, raw[18] = {32000,160,4,2,2,1,1};
    raw[12] = REV1;
    assert(!h_sf_Connect(&manager, "audren:u"));
    assert(!call(manager, 0, 1, raw, 0x34, 0, (aud_buffer){0}, (aud_buffer){0}));
    u64(raw+14, value(0));
    assert(!call(manager, 0, 0, raw, sizeof raw, 2, (aud_buffer){0}, (aud_buffer){0}));
    renderer = msg[3]; object = 0;
    aud_renderer *r = g_sf[sf_slot(renderer)].audio->objects[0].object.renderer;
    fixture(2);
    u32(input, REV1); u32(input+0x40, REV1); u32(input+VOICE+12, 32000);
    for (int i = 0; i < 3; i++) u32(input+MIX+i*0x930+4, 32000);
    assert(!update());
    int16_t block[FRAME*2]; render_frame(r, block);
    assert(block[0] == 0 && block[2] == -133 && block[6] == pcm[1]/4);
    render_frame(r, block);
    assert(block[0] == pcm[159]/4 && block[6] == pcm[161]/4);
    h_sf_Close(renderer); h_sf_Close(manager);
}
static void device(void) {
    uint32_t manager, h;
    uint64_t aruid = 1;
    assert(!h_sf_Connect(&manager, "audren:u"));
    assert(!call(manager, 0, 2, &aruid, 8, 0, (aud_buffer){0}, (aud_buffer){0}));
    h = msg[3]; h_sf_Close(manager);
    char name[256] = {0};
    register_buffer(name, sizeof name, 1);
    assert(!call(h, 0, 0, NULL, 0, 0, (aud_buffer){0}, (aud_buffer){(uintptr_t)name, sizeof name}));
    assert(!strcmp(name, "AudioBuiltInSpeakerOutput") && value(0) == 1);
    assert(!simple(h, 0, 5) && value(0) == 2);
    const unsigned event_commands[] = {4, 11, 12};
    for (unsigned i = 0; i < 3; i++) {
        events_full = 1;
        assert(simple(h, 0, event_commands[i]) == 0xce01 && !(msg[1] >> 31));
        events_full = 0;
        assert(!simple(h, 0, event_commands[i]) && msg[2] == 2 && msg[3] == 43);
        aud_service_close_event(msg[3]);
    }
    // If a copied handle cannot be delivered, the service releases it.
    dm_guest_local.tlr.size = 0; register_buffer(msg, sizeof msg, 0);
    memset(msg, 0, sizeof msg); msg[0] = 4; msg[1] = 8; msg[4] = 0x49434653; msg[6] = 4;
    assert(h_sf_Send(h, msg, sizeof msg) == 0xe401 && !event_ends);
    g_nmod--; dm_guest_local.tlr.size = sizeof msg;
    float volume = 0.75f, got;
    aud_buffer device_name = {(uintptr_t)name, sizeof name};
    assert(!call(h, 0, 1, &volume, 4, 0, device_name, (aud_buffer){0}));
    assert(!call(h, 0, 2, NULL, 0, 0, device_name, (aud_buffer){0}));
    memcpy(&got, msg+8, 4); assert(got == volume);
    assert(simple(h, 0, 99) == SF_UNKNOWN_COMMAND);
    // Auto-select C descriptor with an empty B descriptor.
    memset(msg, 0, sizeof msg); memset(name, 0, sizeof name);
    msg[0] = 4 | 1u<<24; msg[1] = 8 | 3u<<10;
    msg[8] = 0x49434653; msg[10] = 10;
    uintptr_t addr = (uintptr_t)name;
    msg[13] = (uint32_t)addr; msg[14] = (uint32_t)(addr >> 32) | sizeof name << 16;
    assert(!h_sf_Send(h, msg, sizeof msg) && !msg[6] && !strcmp(name, "AudioBuiltInSpeakerOutput"));
    assert(h_sf_Send(h, (void *)(uintptr_t)1, 256) == 0xe401);
    g_nmod--;
    h_sf_Close(h);
}
int main(void) {
    guest_ranges();
    dm_guest_local.tlr = (dm_guest_span){(uintptr_t)msg, sizeof msg};
    register_buffer(input, sizeof input, 0);
    register_buffer(status, sizeof status, 1);
    register_buffer(pcm, sizeof pcm, 0);
    register_buffer(adpcm, sizeof adpcm, 0);
    register_buffer(coef, sizeof coef, 0);
    ib = (aud_buffer){(uintptr_t)input, sizeof input}; ob = (aud_buffer){(uintptr_t)status, sizeof status};
    sdk = 1; detect_sdk_renderer(); assert(sdk_renderer_present);
    sdk = 2; detect_sdk_renderer(); assert(sdk_renderer_present);
    sdk = 0; assert(!sdk_has_renderer());
    assert(h_ar_WorkSize(original_param) == 4096);
    assert(!h_ar_Open0(NULL, original_param, NULL, 4096));
    client_with_event = 1;
    assert(!h_ar_Open(NULL, NULL, original_param, NULL, 4096));
    h_ar_Close(NULL, NULL); assert(client_calls == 4 && !atomic_load(&outputs));
    device(); session(0); session(1); lower_rate(); rev2_startup();
    puts("audren service: IPC sessions and domains, output and events, PCM16, ADPCM, filter, submixes and rejected updates passed");
}
