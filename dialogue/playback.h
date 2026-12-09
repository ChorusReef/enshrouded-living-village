#ifndef DND_PLAYBACK_H
#define DND_PLAYBACK_H
#include "packs.h"
typedef struct {
    size_t index;
    size_t *order;
    size_t cursor;
    size_t count;
    uint32_t random;
    bool started;
    uint64_t due;
    unsigned changes;
} DndPlayback;
bool dnd_playback_init(DndPlayback *state, size_t count, uint32_t seed);
size_t dnd_next_index(DndPlayback *state, bool random);
void dnd_playback_free(DndPlayback *state);
#endif
