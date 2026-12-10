// Install a fixup against a synthetic main image and observe whether its constructor gate is armed.
#include "../hle_uemalloc.c"
#include <assert.h>

static module_t main_module;
module_t *g_mod = &main_module;
int g_nmod = 1;
static int installed;
int gate_obs_present(int id) { return id == OBS_UE_MALLOC; }
void gate_obs_set(int id, void (*fn)(uint64_t *, int)) { assert(id == OBS_UE_MALLOC && fn); installed++; }
int dm_guest_as_contains(uintptr_t a) { return 0; }
int dm_map_source_overlap(uint64_t a, uint64_t n, uint64_t *start, uint64_t *size) { return 0; }

int main(void) {
    uint64_t words[64] = {0};
    main_module = (module_t){.name="main", .base=(uint8_t *)words, .size=sizeof words, .data_off=32, .ue_malloc_vt=48};
    const unsigned layouts[][2] = {{19, 21}, {22, 26}, {26, 32}};
    for (int i = 0; i < 3; i++) {
        main_module.ue_malloc_slot = layouts[i][0];
        uint64_t end = main_module.ue_malloc_vt + layouts[i][1] * sizeof words[0];
        for (int front = 0; front <= 1; front++) {
            main_module.patch_off = front ? -0x4000 : 0x4000;
            main_module.file_image_len = front ? end : 0;
            main_module.key_page_off = front ? sizeof words : end;
            uint64_t *limit = front ? &main_module.file_image_len : &main_module.key_page_off;
            installed = 0;
            --*limit;
            dm_ue_malloc_install();
            assert(!installed);
            ++*limit;
            main_module.size = end - 1;
            dm_ue_malloc_install();
            assert(!installed);
            main_module.size = sizeof words;
            dm_ue_malloc_install();
            assert(installed == 1);
        }
    }
}
