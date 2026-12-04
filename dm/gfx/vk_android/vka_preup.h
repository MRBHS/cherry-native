// EVOLVED: 286 item 2 — background texture pre-uploads (vka_tex.c "Pre-uploads"), the decisions free of Vulkan for the host test t_android_preup.
// A texture the game registers (treg) whose content is already in its storage is queued for the vk-preup thread, which makes its image as the first use would
// (img_create_, dense from level 0), takes the dirty tracker's stamp and write-protects the storage (as upload_tracked does: stamp, protect, then read), deswizzles it
// into staging of its own and submits the copy (with the layout change from UNDEFINED to GENERAL and a barrier after it) on the queue, signalling a timeline semaphore.
// At the texture's first use the recording (vka_tex_get) adopts that image instead of making one and uploading, when everything the 285 path would decide matches:
//   - the first use's mode is ST_TRACK (content from the storage), the image is not soft, not from a coarser base, not scaled: the 285 path would make the same image;
//   - the pre-upload was submitted (pu_decide PU_USE); still queued or deswizzling: PU_LATE (the 285 path, the pre-upload cancelled);
//   - no write to the storage since the stamp (nvn_dirty_since), the same storage, descriptor and pool generation: else PU_CHANGED (the 285 path);
// The adopted image's first use records the same barrier the 285 upload leaves behind (vka_barrier: every command before it in submission order, the pre-upload's
// copy on the same queue included, before every command after it), so it is never read before the copy; the timeline semaphore tells the thread when the staging
// and a cancelled pre-upload's image may be freed
#pragma once
#include <stdint.h>
enum { PU_QUEUED, PU_BUSY, PU_READY, PU_DEAD };          // a pre-upload's state
enum { PU_NONE, PU_USE, PU_LATE, PU_CHANGED, PU_NOTFIT }; // pu_decide
typedef struct { int state; uint64_t serial, mem, size, desc_h, pgen, stamp; } pu_key;
// The decision at the first use. k: the pre-upload of this serial (NULL: none); the first use's own: mem, size, descriptor hash, pool generation; fits: the 285 path
// would make this image and upload it from the storage (ST_TRACK, not soft, base 0, not scaled, a command buffer to record into); written: the storage was written since
// k's stamp (nvn_dirty_since)
static inline int pu_decide(const pu_key *k, uint64_t mem, uint64_t size, uint64_t desc_h, uint64_t pgen, int fits, int written) {
    if (!k || k->state == PU_DEAD) return PU_NONE;
    if (!fits) return PU_NOTFIT;
    if (k->state != PU_READY) return PU_LATE;
    if (k->mem != mem || k->size != size || k->desc_h != desc_h || k->pgen != pgen || written) return PU_CHANGED;
    return PU_USE;
}
// Whether a registration is queued: the staging budget (bytes in flight, DM_VK_TEX_PREUPLOAD_MB 256) and the size floor (256 KiB: a small texture's upload costs less
// than its queueing)
static inline int pu_admit(uint64_t size, uint64_t inflight, uint64_t budget) { return size >= (256u << 10) && budget && inflight + size <= budget; }
// EVOLVED: 287 item 4 — why the thread did not pre-upload a job (counted by reason in "[m] upload:"). 286 also asked the storage's start and size to be multiples of the
// dirty tracker's block (64 KiB once blocks start): almost no NVN storage is, so 4,025 of 4,027 were refused, all counted as "failed". The rule is gone: the protection
// covers the texture's pages as upload_tracked's does (nvn_dirty_protect widens to pages / blocks; a write to a shared edge page after the stamp reads as written, and the
// first use takes the 285 path). PU_R_UNALIGNED stays in the line and is never counted now
enum { PU_R_OK, PU_R_UNALIGNED, PU_R_CANCEL, PU_R_HAS_IMAGE, PU_R_UNMAPPED, PU_R_SPARSE, PU_R_SOFT, PU_R_SCALED, PU_R_UNTRACKED, PU_R_POOL, PU_R_VIDEO, PU_R_GW, PU_R_IMAGE,
       PU_R_ALLOC, PU_R_DECODE, PU_R_RECORD, PU_R_SUBMIT, PU_R_N };
static const char *const pu_r_name[PU_R_N] = {"ok", "unaligned", "cancelled", "has image", "unmapped", "sparse", "soft", "scaled", "untracked", "pool changed", "video", "gw",
                                              "image", "alloc", "decode", "record", "submit"};
typedef struct { int cancel, has_image, unmapped, sparse, soft, scaled, tracked, pool_same, video, gw; } pu_facts;
static inline int pu_check(const pu_facts *f) {
    return f->cancel ? PU_R_CANCEL : f->has_image ? PU_R_HAS_IMAGE : f->unmapped ? PU_R_UNMAPPED : f->sparse ? PU_R_SPARSE : f->soft ? PU_R_SOFT : f->scaled ? PU_R_SCALED
         : !f->tracked ? PU_R_UNTRACKED : !f->pool_same ? PU_R_POOL : f->video ? PU_R_VIDEO : f->gw ? PU_R_GW : PU_R_OK;
}
static inline uint64_t pu_hash(const void *p, unsigned n) { const uint8_t *b = (const uint8_t *)p; uint64_t h = 1469598103934665603ull; for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } return h; }
