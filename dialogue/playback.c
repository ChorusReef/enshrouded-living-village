#include "playback.h"
#include <stdlib.h>
#include <string.h>

bool dnd_playback_init(DndPlayback *state, size_t count, uint32_t seed) {
    if (!count || count > SIZE_MAX / sizeof(size_t)) return false;
    memset(state, 0, sizeof *state);
    state->order = malloc(count * sizeof *state->order);
    if (!state->order) return false;
    state->count = count;
    state->cursor = count;
    state->random = seed ? seed : 1;
    return true;
}
void dnd_playback_free(DndPlayback *state) {
    free(state->order);
    memset(state, 0, sizeof *state);
}
static uint32_t draw(DndPlayback *state) {
    uint32_t value = state->random;
    value ^= value << 13; value ^= value >> 17; value ^= value << 5;
    state->random = value;
    return value;
}
size_t dnd_next_index(DndPlayback *state, bool random) {
    if (!random) {
        state->index = state->started ? (state->index + 1) % state->count : 0;
    } else {
        if (state->cursor == state->count) {
            for (size_t i = 0; i < state->count; i++) state->order[i] = i;
            for (size_t i = state->count - 1; i; i--) {
                size_t j = draw(state) % (i + 1);
                size_t saved = state->order[i]; state->order[i] = state->order[j]; state->order[j] = saved;
            }
            if (state->started && state->count > 1 && state->order[0] == state->index) {
                size_t saved = state->order[0]; state->order[0] = state->order[1]; state->order[1] = saved;
            }
            state->cursor = 0;
        }
        state->index = state->order[state->cursor++];
    }
    state->started = true;
    return state->index;
}
