// Client-side audio libraries send a complete renderer configuration each update.
// Only the wave queue, decoder/filter histories and playback counters persist between them.
#include "audren_service.h"
#include <math.h>
#include <time.h>

enum { REV1 = 0x31564552, REV4 = 0x34564552, NO_MIX = 0x7fffffff,
       LANES = 24, CHANNELS = 6, WAVES = 4, FRAME = 240, BLOCKS = PLAT_APPLE ? 4 : 8,
       KERNEL_OUT_OF_RESOURCE = 0xce01 };
typedef struct {
    uint32_t rate, samples, buffers, submixes, voices, sinks, effects, perf;
    uint8_t voice_drop, pad[3];
    uint32_t splitters, destinations, mode, revision;
} renderer_param;
typedef struct {
    uint32_t revision, behavior, pools, voices, resources, effects, mixes, sinks, perf, splitter, reserved[5], total;
} update_header;
typedef struct { uint64_t addr, size; uint32_t state, pad[3]; } pool_in;
typedef struct { uint32_t id; float gain[LANES]; uint8_t used, pad[11]; } resource_in;
typedef struct { uint8_t on, pad; int16_t k[5]; } biquad;
typedef struct {
    uint64_t addr, size;
    int32_t start, end;
    uint8_t loop, eos, sent, pad[5];
    uint64_t context, context_size, reserved;
} wave_in;
typedef struct {
    uint32_t id, node;
    uint8_t fresh, used, play, format;
    uint32_t rate, priority, order, channels;
    float pitch, volume;
    biquad filters[2];
    uint32_t count;
    uint16_t head, pad;
    uint32_t reserved;
    uint64_t coef, coef_size;
    uint32_t dest, splitter;
    wave_in wave[WAVES];
    uint32_t resource[CHANNELS], tail[6];
} voice_in;
typedef struct {
    float volume;
    uint32_t rate, count;
    uint8_t used, pad[3];
    uint32_t id, reserved[4];
    float gain[LANES][LANES];
    uint32_t dest, splitter, tail;
} mix_in;
typedef struct {
    uint8_t type, fresh, enabled, pad;
    uint32_t mix;
    uint64_t work, work_size;
    uint32_t order, node;
    uint8_t source[LANES], dest[LANES];
    float gain[LANES];
    uint32_t count, tail[3];
} effect_in;
typedef struct {
    uint8_t type, used, reserved[30];
    char name[256];
    uint32_t count;
    uint8_t lane[CHANNELS], pad, custom;
    float downmix[4];
    uint8_t tail[4];
} sink_in;
_Static_assert(sizeof(renderer_param) == 0x34 && sizeof(update_header) == 0x40, "renderer header layout");
_Static_assert(sizeof(pool_in) == 0x20 && sizeof(resource_in) == 0x70, "renderer resource layout");
_Static_assert(sizeof(voice_in) == 0x170 && sizeof(wave_in) == 0x38, "renderer voice layout");
_Static_assert(sizeof(effect_in) == 0xc0, "renderer effect layout");
_Static_assert(sizeof(mix_in) == 0x930 && sizeof(sink_in) == 0x140, "renderer mix layout");

typedef struct {
    update_header *header;
    uint8_t *behavior;
    pool_in *pool;
    resource_in *resource;
    voice_in *voice;
    effect_in *effect;
    mix_in *mix;
    sink_in *sink;
    int16_t mix_index[256], resource_index[1024];
    unsigned offset[256], order[256], nmix;
    // Effects chained by processing order on each mix. Zero is the end of a chain.
    unsigned first_effect[256], next_effect[256];
} render_config;

// Own just the playable slice of each submitted wave. The audio thread never dereferences
// guest addresses, including after a pool detach or a failed subsequent update.
typedef struct {
    size_t bytes;
    uint32_t length, skip;
    uint8_t loop, eos, has_context, midstream;
    int16_t context[3];
    uint8_t data[];
} wave;
typedef struct {
    wave *queue[WAVES];
    unsigned head;
    int looping;
    uint32_t consumed;
    uint64_t played;
    double pos;
    int next;                         // ADPCM samples decoded in this slice, including the lookahead
    int16_t h1, h2, coef[16], loop_h1, loop_h2;
    float history[2][CHANNELS][4];
} voice_state;
typedef struct { void *ptr; uint64_t cap, size; } pcm_block;
struct aud_renderer {
    renderer_param p;
    update_header input, output;
    render_config config[2], *active, *next;
    voice_state *voice;
    wave **pending;
    int16_t (*coef)[16];
    uint8_t *status;
    float (*mix)[FRAME], last[2];
    size_t wave_bytes;
    uint32_t read_event, write_event, limit;
    pthread_mutex_t lock;
    pthread_t thread;
    _Atomic int open, started;
};
static unsigned renderers;            // service commands and closes are serialized by the session table

void *dm_pcmout_open(int channels);
void dm_pcmout_close(void *out);
void dm_pcmout_start(void *out);
int dm_pcmout_append(void *out, void *block);
void *dm_pcmout_released(void *out);
void dm_pcmout_wait(void *out, int ms);
int svc_thread(int num, uint64_t *regs);

static void event_svc(int cmd, uint32_t handle) {
    uint64_t regs[32] = {handle};
    svc_thread(cmd, regs);
}
void aud_service_close_event(uint32_t handle) { event_svc(0x16, handle); }
static int buffer_fits(aud_buffer b, uint64_t n) {
    return b.addr && b.size >= n && b.size <= UINTPTR_MAX - b.addr;
}
static Result write_buffer(aud_buffer b, const void *src, size_t n) {
    if (!buffer_fits(b, n)) return AUD_BAD_ADDRESS;
    return dm_guest_write_checked(b.addr, src, n) ? AUD_BAD_ADDRESS : RES_OK;
}
static Result parameter(const aud_request *req, renderer_param *p, uint64_t *work) {
    if (req->size < sizeof *p) return AUD_FAILED;
    memcpy(p, req->raw, sizeof *p);
    if ((p->revision & 0xffffff) != (REV1 & 0xffffff) || p->revision < REV1 || p->revision > REV4 ||
        p->splitters || p->destinations || p->mode) return AUD_UNSUPPORTED;
    if ((p->rate != 48000 && p->rate != 32000) || p->samples != p->rate / 200 ||
        !p->voices || p->voices > 1024 || !p->buffers || p->buffers > 256 ||
        p->submixes >= 256 || !p->sinks || p->sinks > 256 || p->effects > 256 || p->perf > 256) return AUD_FAILED;
    // The public SDK structure has separate device and execution-mode fields.
    uint32_t sdk[16] = {0};
    memcpy(sdk, p, 0x2c);
    sdk[0x34/4] = p->revision;
    *work = ar_service_work_size((const uint8_t *)sdk);
    return RES_OK;
}
static void layout(aud_renderer *r) {
    const renderer_param *p = &r->p;
    unsigned pools = 4 * p->voices + p->effects;
    r->input = (update_header){p->revision, 0x10, pools * sizeof(pool_in), p->voices * sizeof(voice_in),
        p->voices * sizeof(resource_in), p->effects * sizeof(effect_in), (1 + p->submixes) * sizeof(mix_in), p->sinks * sizeof(sink_in), 0x10};
    r->output = (update_header){p->revision, 0xb0, pools * 16, p->voices * 16, 0, p->effects * 16, 0, p->sinks * 32, 16};
    update_header *h = &r->input;
    h->total = sizeof *h + h->behavior + h->pools + h->resources + h->voices + h->effects + h->mixes + h->sinks + h->perf;
    h = &r->output;
    h->total = sizeof *h + h->pools + h->voices + h->effects + h->sinks + h->perf + h->behavior;
}
static int config_alloc(render_config *c, const update_header *h) {
    c->header = calloc(1, h->total);
    if (!c->header) return 0;
    c->behavior = (uint8_t *)(c->header + 1);
    c->pool = (void *)(c->behavior + h->behavior);
    c->resource = (void *)((uint8_t *)c->pool + h->pools);
    c->voice = (void *)((uint8_t *)c->resource + h->resources);
    c->effect = (void *)((uint8_t *)c->voice + h->voices);
    c->mix = (void *)((uint8_t *)c->effect + h->effects);
    c->sink = (void *)((uint8_t *)c->mix + h->mixes);
    return 1;
}
static int gains_valid(const float *g, unsigned n) {
    for (unsigned i = 0; i < n; i++) if (!isfinite(g[i])) return 0;
    return 1;
}
static Result validate_mix(aud_renderer *r, render_config *c) {
    unsigned nm = r->p.submixes + 1, used = 0, offset = 0, incoming[256] = {0};
    memset(c->mix_index, -1, nm * sizeof *c->mix_index);
    for (unsigned i = 0; i < nm; i++) {
        const mix_in *m = &c->mix[i];
        if (!m->used) continue;
        if (m->id >= nm || c->mix_index[m->id] >= 0) return AUD_BAD_GRAPH;
        c->mix_index[m->id] = (int16_t)i;
    }
    for (unsigned i = 0; i < nm; i++) {
        const mix_in *m = &c->mix[i];
        if (!m->used) continue;
        if (m->count > LANES || offset + m->count > r->p.buffers ||
            !isfinite(m->volume)) return AUD_BAD_UPDATE;
        if (m->rate != r->p.rate) return AUD_UNSUPPORTED;
        c->offset[i] = offset;
        offset += m->count;
        used++;
        if (!m->id || m->dest == NO_MIX) continue;
        if (m->dest >= nm || c->mix_index[m->dest] < 0) return AUD_BAD_GRAPH;
        const mix_in *d = &c->mix[c->mix_index[m->dest]];
        if (d->count > LANES) return AUD_BAD_UPDATE;
        for (unsigned j = 0; j < m->count; j++) if (!gains_valid(m->gain[j], d->count)) return AUD_BAD_UPDATE;
        incoming[c->mix_index[m->dest]]++;
    }
    c->nmix = 0;
    for (unsigned i = 0; i < nm; i++) if (c->mix[i].used && !incoming[i]) c->order[c->nmix++] = i;
    for (unsigned k = 0; k < c->nmix; k++) {
        unsigned i = c->order[k], d = c->mix[i].dest;
        if (c->mix[i].id && d != NO_MIX) {
            unsigned dest = c->mix_index[d];
            if (!--incoming[dest]) c->order[c->nmix++] = dest;
        }
    }
    if (c->nmix != used) return AUD_BAD_GRAPH;
    for (unsigned i = 0; i < r->p.sinks; i++) {
        const sink_in *s = &c->sink[i];
        if (!s->used) continue;
        if (s->type != 1) return AUD_UNSUPPORTED;
        if (s->count > CHANNELS || (s->custom && !gains_valid(s->downmix, 4))) return AUD_BAD_UPDATE;
        for (unsigned j = 0; j < s->count; j++)
            if (c->mix_index[0] < 0 || s->lane[j] >= c->mix[c->mix_index[0]].count) return AUD_BAD_UPDATE;
    }
    return RES_OK;
}
static void wave_free(aud_renderer *r, wave **slot) {
    if (*slot) { r->wave_bytes -= (*slot)->bytes; free(*slot); *slot = NULL; }
}
static int sample_range(const aud_renderer *r, aud_buffer b, size_t used) {
    if (!buffer_fits(b, used)) return 0;
    const render_config *c = r->next;
    if (c->behavior[8] & 1) return 1;  // client permits mapping waves without an attached pool
    for (unsigned i = 0; i < r->input.pools / sizeof(pool_in); i++) {
        const pool_in *p = &c->pool[i];
        if ((p->state == 4 || p->state == 5) && b.size <= p->size &&
            b.addr >= p->addr && b.addr - p->addr <= p->size - b.size) return 1;
    }
    return 0;
}
static Result load_wave(aud_renderer *r, const voice_in *v, const wave_in *in, wave **slot) {
    if (in->start < 0 || in->end <= in->start) return AUD_BAD_UPDATE;
    uint64_t start = (unsigned)in->start, end = (unsigned)in->end;
    uint64_t stride = 2 * v->channels;
    uint64_t first = v->format == 6 ? start / 14 * 8 : start * stride;
    uint64_t after = v->format == 6 ? (end + 13) / 14 * 8 : end * stride;
    if (!sample_range(r, (aud_buffer){in->addr, in->size}, after)) return AUD_BAD_ADDRESS;
    size_t bytes = after - first;
    // Bound private copies across all live and incoming buffers before allocating.
    if (bytes > (128u << 20) - r->wave_bytes) return AUD_FAILED;
    wave *w = calloc(1, sizeof *w + bytes);
    if (!w) return AUD_FAILED;
    *slot = w;
    w->bytes = bytes;
    r->wave_bytes += bytes;
    if (dm_guest_read_checked(in->addr + first, w->data, bytes)) return AUD_BAD_ADDRESS;
    w->length = end - start;
    w->loop = in->loop; w->eos = in->eos;
    if (v->format == 6) {
        w->skip = start % 14; w->midstream = start > 0;
        for (size_t i = 0; i < bytes; i += 8) if ((w->data[i] >> 4) >= 8) return AUD_BAD_UPDATE;
        if (in->context || in->context_size) {
            if (!sample_range(r, (aud_buffer){in->context, in->context_size}, 6) ||
                dm_guest_read_checked(in->context, w->context, 6)) return AUD_BAD_ADDRESS;
            if ((uint16_t)w->context[0] > 0x7f) return AUD_BAD_UPDATE;
            w->has_context = 1;
        }
    }
    return RES_OK;
}
static Result stage_voice(aud_renderer *r, unsigned i) {
    const voice_in *v = &r->next->voice[i], *old = &r->active->voice[i];
    if (!v->used) return RES_OK;
    if (v->format != 2 && v->format != 6) return AUD_UNSUPPORTED;
    if (!v->channels || v->channels > CHANNELS || (v->format == 6 && v->channels != 1) ||
        v->count > WAVES || v->head >= WAVES || v->play > 2 || !v->rate || v->rate > 384000 ||
        !isfinite(v->pitch) || v->pitch < 0 || v->pitch > 16 || !isfinite(v->volume)) return AUD_BAD_UPDATE;
    if (old->used && !v->fresh && (v->channels != old->channels || v->format != old->format)) return AUD_BAD_UPDATE;
    if (v->dest != NO_MIX && (v->dest > r->p.submixes || r->next->mix_index[v->dest] < 0)) return AUD_BAD_GRAPH;
    for (unsigned j = 0; j < v->channels; j++) if (v->resource[j] >= r->p.voices) return AUD_BAD_UPDATE;
    if (v->format == 6 && (v->coef || v->coef_size) &&
        (v->fresh || !old->used || v->coef != old->coef || v->coef_size != old->coef_size)) {
        if (!sample_range(r, (aud_buffer){v->coef, v->coef_size}, 32) || dm_guest_read_checked(v->coef, r->coef[i], 32)) return AUD_BAD_ADDRESS;
    } else memcpy(r->coef[i], r->voice[i].coef, 32);
    for (unsigned n = 0; n < v->count; n++) {
        unsigned k = (v->head + n) % WAVES;
        const wave_in *w = &v->wave[k];
        if (w->sent || (!w->addr && !w->size && !w->end)) continue;
        if (v->format == 6 && (!v->coef || v->coef_size < 32)) return AUD_BAD_ADDRESS;
        if (!v->fresh && r->voice[i].queue[k]) return AUD_BAD_UPDATE;
        Result rc = load_wave(r, v, w, &r->pending[i * WAVES + k]);
        if (rc) return rc;
    }
    return RES_OK;
}
static Result stage_update(aud_renderer *r) {
    render_config *c = r->next;
    // Fixed section sizes come from the negotiated counts. Check all of them before
    // interpreting a record, including sections the client allocated but left idle.
    if (memcmp(c->header, &r->input, offsetof(update_header, reserved)) || c->header->total != r->input.total ||
        memcmp(c->behavior, &r->p.revision, 4)) return AUD_BAD_UPDATE;
    Result rc = validate_mix(r, c);
    if (rc) return rc;
    uint8_t *status = r->status + sizeof(update_header);
    for (unsigned i = 0; i < r->input.pools / sizeof(pool_in); i++, status += 16) {
        pool_in *p = &c->pool[i];
        if (p->state > 6) return AUD_BAD_UPDATE;
        if (!p->state) { *p = r->active->pool[i]; memset(status, 0, 4); continue; }
        if ((p->state == 4 || p->state == 5) && (!p->size || !buffer_fits((aud_buffer){p->addr, p->size}, 1))) return AUD_BAD_ADDRESS;
        uint32_t state = p->state == 4 ? 5 : p->state == 2 ? 3 : 0;
        memcpy(status, &state, 4);
        if (state) p->state = state;
    }
    memset(c->resource_index, -1, r->p.voices * sizeof *c->resource_index);
    for (unsigned i = 0; i < r->p.voices; i++, status += 16) {
        resource_in *res = &c->resource[i];
        if (res->used) {
            if (res->id >= r->p.voices || c->resource_index[res->id] >= 0 || !gains_valid(res->gain, LANES)) return AUD_BAD_UPDATE;
            c->resource_index[res->id] = (int16_t)i;
        }
        rc = stage_voice(r, i);
        if (rc) return rc;
        voice_in *v = &c->voice[i];
        voice_state *s = &r->voice[i];
        uint64_t played = 0;
        uint32_t consumed = 0;
        if (v->used) {
            if (!v->fresh) { played = s->played; consumed = s->consumed; }
            if (v->play == 1) {
                played = 0;
                for (unsigned k = 0; k < WAVES; k++)
                    consumed += !!(r->pending[i * WAVES + k] || (!v->fresh && s->queue[k]));
            }
        }
        memcpy(status, &played, 8);
        memcpy(status + 8, &consumed, 4);
    }
    // Per-effect failures are returned in the behavior error list. The remaining
    // voices and mixes can still be installed and the client can disable that effect.
    uint8_t *behavior = r->status + r->output.total - r->output.behavior;
    memset(behavior, 0, r->output.behavior);
    unsigned errors = 0;
    memset(c->first_effect, 0, sizeof c->first_effect);
    for (unsigned i = 0; i < r->p.effects; i++, status += 16) {
        const effect_in *e = &c->effect[i];
        status[0] = !e->type ? 0 : e->enabled ? 3 : 4;
        if (!e->type || !e->enabled) continue;
        if (e->type != 1) {
            uint32_t code = AUD_UNSUPPORTED;
            if (errors < 10) memcpy(behavior + 16 * errors++, &code, sizeof code);
            status[0] = 4;
            continue;
        }
        if (e->mix > r->p.submixes || c->mix_index[e->mix] < 0 || e->count > LANES) return AUD_BAD_UPDATE;
        unsigned count = c->mix[c->mix_index[e->mix]].count;
        for (unsigned k = 0; k < e->count; k++)
            if (e->source[k] >= count || e->dest[k] >= count || !isfinite(e->gain[k])) return AUD_BAD_UPDATE;
        unsigned *link = &c->first_effect[e->mix];
        while (*link && c->effect[*link-1].order <= e->order) link = &c->next_effect[*link-1];
        c->next_effect[i] = *link;
        *link = i+1;
    }
    memcpy(behavior + 0xa0, &errors, 4);
    return RES_OK;
}
static void commit_voice(aud_renderer *r, unsigned i) {
    voice_in *v = &r->next->voice[i];
    voice_state *s = &r->voice[i];
    if (!v->used || v->fresh || !r->active->voice[i].used) {
        for (unsigned k = 0; k < WAVES; k++) wave_free(r, &s->queue[k]);
        memset(s, 0, sizeof *s);
        if (!v->used) return;
        s->head = v->head;
    }
    memcpy(s->coef, r->coef[i], sizeof s->coef);
    for (unsigned f = 0; f < 2; f++)
        if (!v->filters[f].on) memset(s->history[f], 0, sizeof s->history[f]);
    for (unsigned k = 0; k < WAVES; k++) {
        wave **w = &r->pending[i * WAVES + k];
        if (*w) { s->queue[k] = *w; *w = NULL; }
        if (s->queue[k] && v->play == 1) { wave_free(r, &s->queue[k]); s->consumed++; }
    }
    if (v->play == 1) { s->pos = 0; s->next = s->looping = 0; s->played = 0; s->h1 = s->h2 = 0; }
    else if (!s->queue[s->head]) {
        // A stopped voice may have returned several slots at once. Resume at the
        // first submitted buffer in the client's ring order.
        for (unsigned n = 0; n < WAVES; n++) {
            unsigned k = (v->head + n) % WAVES;
            if (s->queue[k]) { s->head = k; break; }
        }
    }
}
static Result request_update(aud_renderer *r, const aud_request *req) {
    if (!buffer_fits(req->input, r->input.total) || !buffer_fits(req->output, r->output.total)) return AUD_BAD_UPDATE;
    if (dm_guest_read_checked(req->input.addr, r->next->header, r->input.total)) return AUD_BAD_ADDRESS;
    pthread_mutex_lock(&r->lock);
    Result rc = stage_update(r);
    if (!rc) rc = write_buffer(req->output, r->status, r->output.total);
    if (!rc) {
        for (unsigned i = 0; i < r->p.voices; i++) commit_voice(r, i);
        // Rotate the wire buffers and their precomputed routing tables.
        render_config *tmp = r->active; r->active = r->next; r->next = tmp;
    } else {
        for (unsigned i = 0; i < r->p.voices * WAVES; i++) wave_free(r, &r->pending[i]);
    }
    pthread_mutex_unlock(&r->lock);
    return rc;
}

static void adpcm_decode(voice_state *s, const wave *w, unsigned through) {
    int context = w->has_context && (s->looping || w->midstream);
    if (!s->next) {
        if (context) {
            s->h1 = w->context[1]; s->h2 = w->context[2];
            s->next = w->skip;
        }
        s->loop_h1 = s->h1; s->loop_h2 = s->h2;
    }
    while ((unsigned)s->next <= through) {
        unsigned ix = (unsigned)s->next++, k = ix % 14;
        const uint8_t *frame = w->data + ix / 14 * 8;
        uint8_t hdr = context && ix < 14 ? (uint8_t)w->context[0] : frame[0];
        int nibble = frame[1 + k / 2];
        nibble = k & 1 ? nibble & 15 : nibble >> 4;
        if (nibble >= 8) nibble -= 16;
        const int16_t *coef = &s->coef[2 * (hdr >> 4)];
        int64_t x = (int64_t)nibble * (1 << (hdr & 15)) * 2048 + 1024 +
                    (int64_t)s->h1 * coef[0] + (int64_t)s->h2 * coef[1];
        x >>= 11;
        s->h2 = s->h1; s->h1 = x < -32768 ? -32768 : x > 32767 ? 32767 : (int16_t)x;
    }
}
static float filter_sample(const voice_in *v, voice_state *s, unsigned ch, float x) {
    for (unsigned i = 0; i < 2; i++) {
        const biquad *b = &v->filters[i];
        if (!b->on) continue;
        float *h = s->history[i][ch];
        float y = (b->k[0]*x + b->k[1]*h[0] + b->k[2]*h[1] + b->k[3]*h[2] + b->k[4]*h[3]) / 16384.0f;
        if (!isfinite(y)) { memset(h, 0, 4 * sizeof *h); continue; }
        h[1] = h[0]; h[0] = x; h[3] = h[2]; h[2] = y;
        x = y;
    }
    return x;
}
static void mix_voice(aud_renderer *r, unsigned i) {
    const render_config *c = r->active;
    const voice_in *v = &c->voice[i];
    if (!v->used || v->play) return;
    voice_state *s = &r->voice[i];
    double step = (double)v->rate / r->p.rate * v->pitch;
    const mix_in *m = v->dest == NO_MIX ? NULL : &c->mix[c->mix_index[v->dest]];
    for (unsigned j = 0; j < r->p.samples; j++) {
        wave *w = s->queue[s->head];
        if (!w) break;
        unsigned at = (unsigned)s->pos, look = at + (at + 1 < w->length);
        float fraction = (float)(s->pos - at);
        if (v->format == 6) adpcm_decode(s, w, w->skip + look);
        for (unsigned ch = 0; ch < v->channels; ch++) {
            int a, b;
            if (v->format == 6) { a = at == look ? s->h1 : s->h2; b = s->h1; }
            else {
                const int16_t *pcm = (const int16_t *)w->data;
                a = pcm[at * v->channels + ch]; b = pcm[look * v->channels + ch];
            }
            float x = v->volume * filter_sample(v, s, ch, a + (b-a) * fraction);
            int res = c->resource_index[v->resource[ch]];
            if (m && res >= 0) for (unsigned lane = 0; lane < m->count; lane++)
                r->mix[c->offset[c->mix_index[v->dest]] + lane][j] += x * c->resource[res].gain[lane];
        }
        s->pos += step;
        s->played += (uint64_t)s->pos - at;
        while (w && s->pos >= w->length) {
            if (v->format == 6) adpcm_decode(s, w, w->skip + w->length - 1);
            s->pos -= w->length; s->next = 0;
            s->looping = w->loop;
            if (w->loop) {
                s->h1 = s->loop_h1; s->h2 = s->loop_h2;
            } else {
                if (w->eos) s->played = (uint64_t)s->pos;
                wave_free(r, &s->queue[s->head]);
                s->consumed++;
                s->head = (s->head + 1) % WAVES;
                w = s->queue[s->head];
            }
        }
        if (!w) { s->played -= (uint64_t)s->pos; s->pos = 0; }
    }
}
static int16_t pcm16(float x) {
    if (isnan(x)) return 0;
    return x >= 32767 ? 32767 : x <= -32768 ? -32768 : (int16_t)x;
}
static void render_frame(aud_renderer *r, int16_t *out) {
    render_config *c = r->active;
    memset(r->mix, 0, r->p.buffers * sizeof *r->mix);
    for (unsigned i = 0; i < r->p.voices; i++) mix_voice(r, i);
    for (unsigned k = 0; k < c->nmix; k++) {
        unsigned i = c->order[k];
        const mix_in *m = &c->mix[i];
        for (unsigned fx = c->first_effect[m->id]; fx; fx = c->next_effect[fx-1]) {
            const effect_in *e = &c->effect[fx-1];
            for (unsigned n = 0; n < e->count; n++) {
                const float *src = r->mix[c->offset[i] + e->source[n]];
                float *dst = r->mix[c->offset[i] + e->dest[n]];
                for (unsigned j = 0; j < r->p.samples; j++) dst[j] += src[j] * e->gain[n];
            }
        }
        if (!m->id || m->dest == NO_MIX) continue;
        unsigned dest = c->mix_index[m->dest];
        for (unsigned a = 0; a < m->count; a++) for (unsigned b = 0; b < c->mix[dest].count; b++) {
            float gain = m->volume * m->gain[a][b];
            if (!gain) continue;
            for (unsigned j = 0; j < r->p.samples; j++)
                r->mix[c->offset[dest]+b][j] += gain * r->mix[c->offset[i]+a][j];
        }
    }
    float stereo[FRAME][2] = {0};
    for (unsigned i = 0; i < r->p.sinks; i++) {
        const sink_in *s = &c->sink[i];
        if (!s->used || !s->count) continue;
        unsigned final = c->mix_index[0];
        static const float standard[] = {1, 0.70710678f, 0, 0.70710678f};
        const float *g = s->custom ? s->downmix : standard;
        for (unsigned j = 0; j < r->p.samples; j++) {
            float ch[CHANNELS] = {0};
            for (unsigned k = 0; k < s->count; k++) ch[k] = r->mix[c->offset[final]+s->lane[k]][j];
            float center = ch[2] * g[1] + ch[3] * g[2];
            stereo[j][0] += c->mix[final].volume * (ch[0]*g[0] + center + ch[4]*g[3]);
            stereo[j][1] += c->mix[final].volume * ((s->count == 1 ? ch[0] : ch[1])*g[0] + center + ch[5]*g[3]);
        }
    }
    for (unsigned j = 0; j < FRAME; j++) {
        if (r->p.samples == FRAME) {
            out[2*j] = pcm16(stereo[j][0]); out[2*j+1] = pcm16(stereo[j][1]);
        } else {
            // 32 kHz: interpolate from the preceding sample, also across block boundaries.
            unsigned at = j * 2 / 3;
            float frac = (float)(j * 2 % 3) / 3;
            const float *prev = at ? stereo[at-1] : r->last;
            for (unsigned ch = 0; ch < 2; ch++)
                out[2*j+ch] = pcm16(prev[ch] + frac * (stereo[at][ch] - prev[ch]));
        }
    }
    memcpy(r->last, stereo[r->p.samples-1], sizeof r->last);
}
static void *render_thread(void *arg) {
    aud_renderer *r = arg;
    int16_t samples[BLOCKS][2 * FRAME];
    pcm_block blocks[BLOCKS], *available[BLOCKS];
    unsigned count = BLOCKS;
    void *output = dm_pcmout_open(2);
    for (unsigned i = 0; i < BLOCKS; i++) {
        blocks[i] = (pcm_block){samples[i], sizeof samples[i], sizeof samples[i]};
        available[i] = &blocks[i];
    }
    dm_pcmout_start(output);
    uint64_t next = now_ns();
    while (atomic_load(&r->open)) {
        if (!atomic_load(&r->started)) {
            nanosleep(&(struct timespec){0, 5000000}, NULL);
            next = now_ns();
            continue;
        }
        if (!count) {
            pcm_block *released = dm_pcmout_released(output);
            if (!released) { dm_pcmout_wait(output, 5); continue; }
            available[count++] = released;
        }
        uint64_t now = now_ns();
        if (next > now) nanosleep(&(struct timespec){0, (long)(next - now)}, NULL);
        if (now > next + BLOCKS * 5000000) next = now;
        next += 5000000 - 25000;   // keep enough queued for a burst from the 48 kHz output
        pthread_mutex_lock(&r->lock);
        if (atomic_load(&r->started)) {
            pcm_block *block = available[count-1];
            render_frame(r, block->ptr);
            if (dm_pcmout_append(output, block)) count--;
            event_svc(0x11, r->write_event);
        }
        pthread_mutex_unlock(&r->lock);
    }
    dm_pcmout_close(output);  // releases all outstanding pointers into samples
    return NULL;
}
static void renderer_free(aud_renderer *r) {
    if (r->voice) for (unsigned i = 0; i < r->p.voices; i++)
        for (unsigned k = 0; k < WAVES; k++) wave_free(r, &r->voice[i].queue[k]);
    if (r->write_event) aud_service_close_event(r->write_event);
    if (r->read_event) aud_service_close_event(r->read_event);
    pthread_mutex_destroy(&r->lock);
    free(r->active->header); free(r->next->header); free(r->status);
    free(r->coef); free(r->pending); free(r->voice); free(r->mix); free(r);
}
static Result open_renderer(const renderer_param *p, aud_reply *reply) {
    if (renderers >= 2) return AUD_FAILED;
    aud_renderer *r = calloc(1, sizeof *r);
    if (!r) return AUD_FAILED;
    r->p = *p; r->limit = 100;
    r->active = &r->config[0]; r->next = &r->config[1];
    if (pthread_mutex_init(&r->lock, NULL)) { free(r); return AUD_FAILED; }
    layout(r);
    r->voice = calloc(p->voices, sizeof *r->voice);
    r->pending = calloc(p->voices * WAVES, sizeof *r->pending);
    r->coef = calloc(p->voices, sizeof *r->coef);
    r->mix = calloc(p->buffers, sizeof *r->mix);
    r->status = calloc(1, r->output.total);
    if (!r->voice || !r->pending || !r->coef || !r->mix || !r->status ||
        !config_alloc(r->active, &r->input) || !config_alloc(r->next, &r->input)) {
        renderer_free(r); return AUD_FAILED;
    }
    memcpy(r->status, &r->output, sizeof r->output);
    r->read_event = hle_try_new_event(&r->write_event);
    if (!r->read_event) { renderer_free(r); return KERNEL_OUT_OF_RESOURCE; }
    atomic_init(&r->started, 0); atomic_init(&r->open, 1);
    if (pthread_create(&r->thread, NULL, render_thread, r)) { renderer_free(r); return AUD_FAILED; }
    renderers++;
    reply->child = (aud_object){AUD_RENDERER, r};
    LOGQ(audio, "audren:u opened at %u Hz with %u voices and %u mixes", p->rate, p->voices, p->submixes + 1);
    return RES_OK;
}
void aud_service_close(aud_object object) {
    if (object.kind != AUD_RENDERER) return;
    aud_renderer *r = object.renderer;
    atomic_store(&r->open, 0);
    dm_host_thread_join(r->thread, NULL);
    renderer_free(r);
    renderers--;
}
static Result reply_u32(aud_reply *reply, uint32_t value) {
    reply->value = value;
    reply->value_size = 4;
    return RES_OK;
}
static Result device_command(unsigned cmd, const aud_request *req, aud_reply *reply) {
    static const char name[256] = AUD_BUILTIN_SPEAKER;
    switch (cmd) {
    case 0: case 6:
        reply_u32(reply, 1);
        if (req->output.size < sizeof name) return RES_OK;
        return write_buffer(req->output, name, sizeof name);
    case 3: case 10: return write_buffer(req->output, name, sizeof name);
    case 1: case 7: {
        float v;
        if (req->size < sizeof v) return AUD_FAILED;
        memcpy(&v, req->raw, sizeof v);
        if (!isfinite(v) || v < 0 || v > 1) return AUD_FAILED;
        atomic_store(&dm_audio_device_volume, v);
        return RES_OK;
    }
    case 2: case 8: {
        float v = atomic_load(&dm_audio_device_volume);
        memcpy(&reply->value, &v, sizeof v); reply->value_size = sizeof v; return RES_OK;
    }
    case 4: case 11: case 12:
        reply->copy = hle_try_new_event(NULL); return reply->copy ? RES_OK : KERNEL_OUT_OF_RESOURCE;
    case 5: return reply_u32(reply, 2);
    default: return SF_UNKNOWN_COMMAND;
    }
}
Result aud_service_command(aud_object object, unsigned cmd, const aud_request *req, aud_reply *reply) {
    if (object.kind == AUD_DEVICE) return device_command(cmd, req, reply);
    if (object.kind == AUD_MANAGER) {
        if (cmd == 2 || cmd == 4) {
            if (req->size < (cmd == 2 ? 8 : 16)) return AUD_FAILED;
            reply->child.kind = AUD_DEVICE;
            return RES_OK;
        }
        if (cmd == 3) return AUD_UNSUPPORTED;  // manual execution
        if (cmd != 0 && cmd != 1) return SF_UNKNOWN_COMMAND;
        renderer_param p;
        uint64_t work;
        Result rc = parameter(req, &p, &work);
        if (rc) return rc;
        if (cmd == 1) { reply->value = work; reply->value_size = sizeof work; return RES_OK; }
        if (req->size < 0x48 || req->copies != 2) return AUD_FAILED;
        uint64_t size;
        memcpy(&size, req->raw + 0x38, 8);
        if (size < work) return AUD_SMALL_WORK;
        return open_renderer(&p, reply);
    }
    aud_renderer *r = object.renderer;
    switch (cmd) {
    case 0: return reply_u32(reply, r->p.rate);
    case 1: return reply_u32(reply, r->p.samples);
    case 2: return reply_u32(reply, r->p.buffers);
    case 3: return reply_u32(reply, !atomic_load(&r->started));
    case 4: case 10: return request_update(r, req);
    case 5: case 6:
        pthread_mutex_lock(&r->lock);
        atomic_store(&r->started, cmd == 5);
        pthread_mutex_unlock(&r->lock);
        return RES_OK;
    case 7: reply->copy = hle_try_dup_readable_handle(r->read_event); return reply->copy ? RES_OK : KERNEL_OUT_OF_RESOURCE;
    case 8: {
        uint32_t limit;
        if (req->size < 4) return AUD_FAILED;
        memcpy(&limit, req->raw, 4);
        if (limit > 100) return AUD_FAILED;
        r->limit = limit;
        return RES_OK;
    }
    case 9: return reply_u32(reply, r->limit);
    default: return SF_UNKNOWN_COMMAND;
    }
}
