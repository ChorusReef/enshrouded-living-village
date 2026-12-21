/* Cosmetic-only, exact-build client adapter. The native renderer resolves a loaded
 * mannequin slot and applies its own model, colour and visibility rules.
 * Nothing from the copied selection is ever written back to an ECS component. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "wardrobe_render.h"
#include "../native/engine_build.h"
#include "clothing_table.h"

enum {
    LV_GREEN_COUNT = sizeof lv_residents / sizeof lv_residents[0],
    LV_SLOT_COUNT = 5,
    LV_WEARABLE_COUNT = sizeof lv_wearables / sizeof lv_wearables[0]
};

bool lv_green(uint32_t npc, uint32_t *preset) {
    for (size_t i = 0; i < LV_GREEN_COUNT; i++) {
        if (npc == lv_residents[i].npc) {
            if (preset) *preset = lv_residents[i].preset;
            return true;
        }
    }
    if (preset) *preset = 0;
    return false;
}

bool lv_clothing(uint32_t item, unsigned slot) {
    if (slot >= LV_SLOT_COUNT || !item) return false;
    size_t lo = 0, hi = LV_WEARABLE_COUNT;
    while (lo < hi) {
        const size_t i = lo + (hi - lo) / 2;
        if (lv_wearables[i].id < item) lo = i + 1;
        else if (item < lv_wearables[i].id) hi = i;
        else return lv_wearables[i].slot == slot;
    }
    return false;
}

typedef struct {
    void *context;
    const void *actor;
    const uint8_t *selection;
    const void *player_state;
    const uint8_t *character;
    const void *tail[14];
} LvRenderInputs;
_Static_assert(sizeof(LvRenderInputs) == 152 && offsetof(LvRenderInputs,selection) == 16 &&
               offsetof(LvRenderInputs,character) == 32, "resident render inputs");
typedef struct {
    uint32_t session;
    size_t count;
    LvOutfit rows[LV_GREEN_COUNT];
} LvProjection;

static SRWLOCK projection_lock = SRWLOCK_INIT;
static LvProjection projection;
static const EmfApi *render_api;
static uint32_t *(*render_entity)(void *, uint32_t *);
static void (*render_original)(const LvRenderInputs *);

void lv_render_clear(void) {
    AcquireSRWLockExclusive(&projection_lock);
    projection = (LvProjection){0};
    ReleaseSRWLockExclusive(&projection_lock);
}

static bool valid_snapshot(const LvOutfit *rows, size_t count) {
    if (!rows || !count || count > LV_GREEN_COUNT) return false;
    for (size_t i = 0; i < count; i++) {
        const LvOutfit a = rows[i];
        uint32_t preset;
        if (!a.actor || !a.owner || a.owner == a.actor || !a.mask || a.mask >= (1u << LV_SLOT_COUNT) ||
            !lv_green(a.npc, &preset) || preset != a.preset) return false;
        for (size_t j = 0; j < i; j++) {
            const LvOutfit b = rows[j];
            if (b.npc == a.npc || b.actor == a.actor || b.owner == a.owner ||
                b.actor == a.owner || b.owner == a.actor) return false;
        }
    }
    return true;
}

void lv_render_publish(uint32_t session, const LvOutfit *rows, size_t count) {
    if (!session || !render_api || !valid_snapshot(rows, count)) {
        lv_render_clear();
        return;
    }
    AcquireSRWLockExclusive(&projection_lock);
    if (session == render_api->server_session()) {
        memcpy(projection.rows, rows, count * sizeof rows[0]);
        projection.count = count;
        projection.session = session;
    } else {
        projection = (LvProjection){0};
    }
    ReleaseSRWLockExclusive(&projection_lock);
}

/* Never retain an engine pointer, look up a component or hold the snapshot
 * lock across a call to the renderer. The client scanner owns validation. */
static void draw_actor(const LvRenderInputs *in) {
    if (in && in->context && in->character && in->selection) {
        uint32_t preset;
        memcpy(&preset, in->character + 8, sizeof preset);
        LvOutfit match = {0};
        AcquireSRWLockShared(&projection_lock);
        const uint32_t session = projection.session;
        for (size_t i = 0; i < projection.count; i++) {
            if (projection.rows[i].preset == preset) {
                match = projection.rows[i];
                break;
            }
        }
        ReleaseSRWLockShared(&projection_lock);
        uint32_t entity = 0;
        if (match.mask && session == render_api->server_session() &&
            render_entity(in->context, &entity) == &entity && entity == match.actor) {
            /* Hannah already wears a vanity wrap. Override occupied vanity
             * only in this stack copy. Original armour and hair stay intact. */
            _Alignas(16) uint8_t selection[216];
            memcpy(selection, in->selection, sizeof selection);
            for (unsigned i = 0; i < LV_SLOT_COUNT; i++) {
                if ((match.mask & (1u << i)) != 0) {
                    const uint64_t ref = match.owner | ((uint64_t)i << 32);
                    memcpy(selection + i * sizeof ref, &ref, sizeof ref);
                }
            }
            LvRenderInputs copy = *in;
            copy.selection = selection;
            render_original(&copy);
            return;
        }
    }
    render_original(in);
}

/* The caller and actor moved together in 1326332. Check the exact client,
 * both instructions and the resolved entity helper before returning a target.
 * A future staff profile does not automatically enable this adapter. */
static const uint8_t *verified_image(const EmfGameBuild *b, const uint8_t *image, const void *entity_fn) {
    static const uint8_t call[] = {0xe8,0xd5,0x06,0,0};
    static const uint8_t entry[] = {0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57};
    const SofEngineProfile *profile = sof_engine_profile(b);
    uint32_t site, actor;
    if (profile == &sof_1326332) {
        site = 0x38de46;
        actor = 0x38e520;
    } else if (profile == &sof_1317040) {
        site = 0x38dd56;
        actor = 0x38e430;
    } else return NULL;
    if (!image || b->module_base != (uintptr_t)image || b->text_rva > site ||
        (uint64_t)b->text_rva + b->text_size <= profile->current_entity ||
        (uintptr_t)entity_fn != b->module_base + profile->current_entity ||
        memcmp(image + site, call, sizeof call) ||
        memcmp(image + actor, entry, sizeof entry)) return NULL;
    return image + actor;
}

bool lv_render_install(const EmfApi *api) {
    if (!api || api->version != EMF_API_VERSION ||
        api->size < offsetof(EmfApi,game_build) + sizeof api->game_build ||
        !api->game_build || !api->resolve || !api->hook_address || !api->server_session) return false;
    if (render_api) return render_api == api;
    EmfGameBuild b = {.size = sizeof b};
    if (!api->game_build(&b)) return false;
    const uint8_t *base = (const uint8_t *)GetModuleHandleW(NULL);
    void *entity_fn = api->resolve("CurrentEntityId");
    const uint8_t *actor = verified_image(&b, base, entity_fn);
    if (!actor) return false;
    render_entity = (uint32_t *(*)(void *,uint32_t *))entity_fn;
    if (!api->hook_address("living_village.mannequin", (void *)actor,
                           (void *)draw_actor, (void **)&render_original)) return false;
    render_api = api;
    return true;
}
