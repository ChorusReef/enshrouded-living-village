#ifndef SOF_CONTENT_H
#define SOF_CONTENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define SOF_CONTENT_MAX_BYTES 524288u
#define SOF_CONTENT_ACTORS 48
#define SOF_CONTENT_LINES 512
#define SOF_CONTENT_LEGACY_SCENES 24u
#define SOF_PRESET_COUNT 10u
#define SOF_CONTENT_SCENES (SOF_CONTENT_LEGACY_SCENES + SOF_PRESET_COUNT)
#define SOF_SCENE_ASSIGNMENTS 48
#define SOF_MAX_AUTO_GUESTS 64u
#define SOF_CONTENT_SCHEDULES 16
#define SOF_AUTO_VENUE_KEY "auto-banquet"

/* Recognize the original Auto Banquet slot and the numbered venue slots. */
static inline bool sof_auto_venue_key(const char *key) {
 if(!key||strncmp(key,SOF_AUTO_VENUE_KEY,sizeof SOF_AUTO_VENUE_KEY-1))return false;
 const char *suffix=key+sizeof SOF_AUTO_VENUE_KEY-1;
 return !*suffix||(suffix[0]=='-'&&suffix[1]>='1'&&suffix[1]<='9'&&
                   !suffix[1+strspn(suffix+1,"0123456789")]);
}

typedef struct { float master,effects,instruments; } SofAudioLevels;
#define SOF_AUDIO_PREFERENCES_MAX_BYTES 1048576u
/* Read the pinned game's v13 preferences. No writes and no music-volume factor.
 * Missing/malformed input clears the output so callers can mute safely. */
bool sof_audio_levels_parse(SofAudioLevels*,const char *json,size_t bytes,char *error,size_t error_size);
float sof_audio_levels_gain(const SofAudioLevels*);

typedef struct { char provider[16],identity[96]; uint16_t slot; } SofWorldBinding;
typedef struct {
 SofWorldBinding world;
 uint32_t npc;
 int64_t position[3],venue[3];
 float rotation[4],home[3],roaming_range;
 bool override_range;
} SofVisitOrigin;
bool sof_visit_origin_parse(SofVisitOrigin*,const char *json,size_t bytes);
typedef struct {
 bool all;
 size_t count;
 uint32_t ids[SOF_MAX_AUTO_GUESTS];
} SofAutoGuests;
bool sof_auto_guests_parse(SofAutoGuests*,const char *json,size_t bytes);
typedef enum { SOF_TARGET_CHAIR=1,SOF_TARGET_MARK=2,SOF_TARGET_STATION=3 } SofTargetKind;
typedef struct {
 SofTargetKind kind;
 char template_id[40],fingerprint[96];
 double position[3],radius;
} SofSavedTarget;
typedef struct { uint32_t npc_id; SofSavedTarget target; } SofSavedAssignment;
typedef struct {
 char id[48],name[96];
 size_t assignment_count;
 SofSavedAssignment assignments[SOF_SCENE_ASSIGNMENTS];
} SofScene;
typedef struct { char id[48],scene_id[48]; double start_hour,end_hour; } SofSchedule;
typedef struct { char key[48],speaker[80]; uint32_t npc_id; } SofContentActor;
typedef struct { char id[80],category[32],text[512]; uint16_t actor_index; } SofDialogueLine;
typedef struct {
 SofWorldBinding world;
 bool idle_enabled,schedule_enabled;
 uint32_t actor_cooldown_seconds,global_cooldown_seconds;
 size_t actor_count,line_count,scene_count,schedule_count;
 SofContentActor actors[SOF_CONTENT_ACTORS];
 SofDialogueLine lines[SOF_CONTENT_LINES];
 SofScene scenes[SOF_CONTENT_SCENES];
 SofSchedule schedule[SOF_CONTENT_SCHEDULES];
 /* Runtime-only dialogue history: never serialized. */
 uint64_t last_actor_ms[SOF_CONTENT_ACTORS],last_global_ms;
 int16_t last_line[SOF_CONTENT_ACTORS];
 bool actor_spoke[SOF_CONTENT_ACTORS],global_spoke;
 uint32_t sequence;
} SofContent;

/* Init before first parse. Failed loads/parses retain the entire previous value. */
void sof_content_init(SofContent *content);
bool sof_content_parse(SofContent *content,const char *json,size_t bytes,char *error,size_t error_size);
bool sof_content_load(SofContent *content,const char *path,char *error,size_t error_size);
bool sof_content_encode(const SofContent *content,char *json,size_t capacity,size_t *written,char *error,size_t error_size);
bool sof_content_save(const SofContent *content,const char *path,char *error,size_t error_size);

bool sof_content_world_matches(const SofContent*,const char *provider,uint16_t slot,const char *identity);
const SofContentActor *sof_content_actor(const SofContent*,uint32_t npc_id,const char *actor_key);
/* manual=true ignores time cooldowns, but still avoids an immediate repeat when alternatives exist.
 * npc_id=0 + actor_key permits a label-only rehearsal speaker; this spawns nothing.
 * Automatic picks require idle_enabled; manual picks do not. */
const SofDialogueLine *sof_dialogue_pick(SofContent*,uint32_t npc_id,const char *actor_key,const char *category,uint64_t now_ms,bool manual);
const SofScene *sof_scene_find(const SofContent*,const char *scene_id);
/* Numbered keys are stable even when their names or assignments change. */
unsigned sof_preset_number(const char *key);
size_t sof_scene_legacy_count(const SofContent*);
/* Transactional in-memory upsert; validates world-independent stable target data. */
bool sof_scene_put(SofContent*,const SofScene*,char *error,size_t error_size);
/* Returns an intended scene only. Caller must explicitly enable a scheduler and apply it.
 * No engine calls, file writes, save migration, NPC creation or automatic recall occur here.
 * Native bedtime always wins; invalid clock/sleep data returns NULL. */
const SofScene *sof_schedule_scene(const SofContent*,double hour,double sleep_hour,double wake_hour);
bool sof_content_is_bedtime(double hour,double sleep_hour,double wake_hour);
#endif
