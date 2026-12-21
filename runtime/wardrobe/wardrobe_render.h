#ifndef LV_WARDROBE_RENDER_H
#define LV_WARDROBE_RENDER_H

#include "../native/runtime_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Client ids are local to a hosted session. The mannequin owns the actual
 * clothes. Bit i authorizes its slot i to replace vanity slot i for drawing. */
typedef struct {
    uint32_t npc, actor, owner, preset;
    uint8_t mask;
} LvOutfit;

bool lv_green(uint32_t npc, uint32_t *preset);
bool lv_clothing(uint32_t item, unsigned slot);
bool lv_render_install(const EmfApi *api);
void lv_render_clear(void);

/* Replace the entire snapshot. Pass only nonempty outfits checked on the
 * bound world's current client read, including mannequin and stock category.
 * Empty, ambiguous or stale snapshots remove all projections. */
void lv_render_publish(uint32_t session, const LvOutfit *rows, size_t count);

#ifdef __cplusplus
}
#endif
#endif
