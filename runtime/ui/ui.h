#ifndef SOF_UI_H
#define SOF_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../native/vendor/emf_api.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOF_UI_MAX_RESIDENTS 64u
#define SOF_UI_MAX_SCENES 24u
#define SOF_UI_PRESET_COUNT 10u
#define SOF_UI_PRESET_NAME_BYTES 64u
#define SOF_UI_MAX_SONGS 16u
#define SOF_UI_DEFAULT_KEY 0x77u /* F8: the root registers its foreground edge */
/* Optional exact-tag EMF companion-window extension. Default 0 remains the
 * ordinary supported EMF window. Never assume an unmodified core honors these. */
#define SOF_UI_WINDOW_COMPACT 1u
#define SOF_UI_WINDOW_STAFF_INPUT 2u

/* Set a capability only when the host actually handles its action. Unavailable
 * features have no buttons. These flags describe this build, not game promises. */
enum SofUiCapability {
    SOF_UI_CAP_SEAT      = 1u << 0,
    SOF_UI_CAP_RELEASE   = 1u << 1,
    SOF_UI_CAP_SCENES    = 1u << 2,
    SOF_UI_CAP_DIALOGUE  = 1u << 3,
    SOF_UI_CAP_SCHEDULES = 1u << 4,
    SOF_UI_CAP_GATHER    = 1u << 5,
    SOF_UI_CAP_FOLLOW    = 1u << 6,
    SOF_UI_CAP_ARM       = 1u << 7,
    SOF_UI_CAP_MUSIC     = 1u << 8,
    SOF_UI_CAP_VISITS    = 1u << 9,
    SOF_UI_CAP_AUTO_SEAT = 1u << 10,
    SOF_UI_CAP_PARTY     = 1u << 11
};

typedef enum SofUiAction {
    SOF_UI_SELECT = 1,
    SOF_UI_SEAT_AT_TARGET,
    SOF_UI_RELEASE,
    SOF_UI_RELEASE_ALL,
    SOF_UI_SCENE_CAPTURE,
    SOF_UI_SCENE_RECALL,
    SOF_UI_DIALOGUE_TRIGGER,
    SOF_UI_DIALOGUE_RELOAD,
    SOF_UI_SET_SCHEDULES,
    SOF_UI_GATHER,
    SOF_UI_FOLLOW,
    SOF_UI_STOP_FOLLOW,
    SOF_UI_SET_ARMED,
    SOF_UI_SCENE_SAVE_SEAT,
    SOF_UI_SET_RECALL_RANGE,
    SOF_UI_VISIT_HERE,
    SOF_UI_RETURN_GUEST,
    SOF_UI_AUTO_SEAT,
    SOF_UI_SET_AUTO_GUEST,
    SOF_UI_SCENE_RENAME,
    SOF_UI_MUSIC_START = 1001,
    SOF_UI_MUSIC_STOP,
    SOF_UI_MUSIC_REPEAT,
    SOF_UI_GATHERING_BEDTIME,
    SOF_UI_PARTY_START,
    SOF_UI_BANQUET,
    SOF_UI_PARTY_END,
    SOF_UI_PARTY_FIREWORKS,
    SOF_UI_INVITE_BAND,
    SOF_UI_CHAIR_SOLO,
    SOF_UI_FESTIVAL_SHOW,
    SOF_UI_WARDROBE_LINK,
    SOF_UI_WARDROBE_CLEAR
} SofUiAction;

typedef struct SofUiRequest {
    SofUiAction action;
    uint32_t npc_id;       /* stable resident ID, never a cached ECS entity */
    const char *key;       /* scene/song ID or dialogue category; valid in dispatch */
    bool enabled;         /* requested value for SET_SCHEDULES / SET_ARMED */
    unsigned recall_metres;
    uint32_t chair_entity;
    const char *name;      /* new preset name; valid in dispatch */
} SofUiRequest;

typedef struct SofUiHost {
    void *user;
    /* Dispatch executes on EMF's server-world callback thread. Return true only
     * when accepted. Host checks world binding and resolves all ECS data anew. */
    bool (*dispatch)(EmfWorld *world, const SofUiRequest *request, void *user);
    /* Optional current feedback, copied after dispatch. No ECS work here. */
    const char *(*status)(void *user);
    /* Start with the loaded mod's ID, e.g. "staffonlyfans.menu". Copied at init. */
    const char *window_id;
    uint32_t close_key;    /* generic VK code of host shortcut, 0 = Esc only */
    uint32_t window_features; /* discovered opt-in support, 0 on stock EMF */
    bool (*rename_prompt)(unsigned slot,const char *current,void *user);
    void (*player_closed)(void);
} SofUiHost;

typedef struct SofUiResident {
    uint32_t npc_id;
    const char *name;
    const char *status;    /* e.g. "Seated", "Free", "Waiting for chair" */
    bool assigned;
} SofUiResident;

typedef struct SofUiScene {
    const char *id;
    const char *name;
    size_t assignment_count;
} SofUiScene;

typedef struct SofUiSong {
    const char *id, *name;
    unsigned duration_ms;
} SofUiSong;
typedef struct SofUiGuest {
    uint32_t npc_id;
    const char *name;
    bool included, loaded;
} SofUiGuest;

typedef struct SofUiSummary {
    bool band_only,festival_show;
    uint64_t session;      /* change on EVERY world/session transition */
    const char *world_label;
    const char *status;
    uint32_t capabilities;
    bool controls_enabled; /* false in unbound/unsupported worlds */
    bool schedules_enabled;
    bool following;
    const SofUiResident *residents;
    size_t resident_count;
    const SofUiScene *scenes;
    size_t scene_count;
    const SofUiScene *presets; /* Numbered slots, including those with no seating. */
    size_t preset_count;
    bool arm_available;   /* host verified the current world AND native build */
    bool armed;           /* authoritative applied state, never guessed by UI */
    const char *music_artist;
    bool music_ready, music_playing, repeat_song, ignore_bedtimes;
    bool party_active, fireworks_available;
    uint32_t musician_chair;
    const char *party_status;
    const SofUiSong *songs;
    size_t song_count;
    const char *music_default_id, *music_now_playing;
    const char *recall_key, *recall_status, *recall_short;
    unsigned recall_metres;
    const SofUiGuest *guests;
    size_t guest_count;
    bool guest_list_valid;
    const char *visit_recovery;
    /* Host checked this selected resident against the supported roster. */
    bool wardrobe_supported, wardrobe_linked, wardrobe_busy;
    const char *wardrobe_status;
} SofUiSummary;

/* Single overlay panel. Call update from the host server on_tick before opening.
 * Every string/row is copied before update returns. No game/save/file mutation is
 * performed here: only a UI request is sent to the host. Register /sof.menu (and
 * optionally a shortcut) in the root module and call toggle from that callback. */
bool sof_ui_init(const EmfApi *api, const SofUiHost *host);
bool sof_ui_toggle(EmfWorld *world);
bool sof_ui_open_chair(EmfWorld *world, uint32_t chair);
typedef struct SofUiHint {
    bool visible, enabled, warning;
    const char *resident_name;
    const char *state;       /* friendly native result, not queued == success */
    const char *chair;       /* optional current held-chair assignment */
    const char *assignment; /* Current mod assignment on the aimed chair. */
    bool replace, can_release, already_held, available;
    bool selected_elsewhere, taking_seat, getting_up, at_bedtime, owner_unknown;
} SofUiHint;
/* Noninteractive, change-only EMF HUD. Never takes input or opens a window.
 * NULL hides it. Advanced management temporarily hides these five lines. */
void sof_ui_hint(const SofUiHint *hint);
void sof_ui_update(EmfWorld *world, uint32_t selected_npc, const SofUiSummary *summary);
void sof_ui_close(void);
bool sof_ui_is_open(void);
uintptr_t sof_ui_open_generation(void);

#ifdef __cplusplus
}
#endif
#endif
