#ifndef SOF_RUNTIME_API_H
#define SOF_RUNTIME_API_H
#include <stddef.h>
#include "vendor/emf_api.h"
#include "assignment_pool.h"
/* All operations enqueue intent under the native lock. Accepted != visibly seated.
 * Staff actions use the SERVER callback. Cosmetic display validation also reads
 * the CLIENT world on its own tick. No live component pointers escape.
 * Only explicitly configured Local worlds are authorized by the bridge. */
typedef struct {
 uint32_t npc_id,entity,chair,kind,status;
 uint64_t origin_tag;
 int result;
 uint32_t failure_reason;
 char name[80];
 double x,y,z,sleep_hour,wake_hour;
 bool gathering_member;
} SofAssignmentView;
typedef struct {
 uint32_t session, selected_npc_id;
 uint64_t load_generation;
 uint64_t manual_generation; /* native hotkey/console intent, not internal API calls */
 uint16_t slot;
 bool armed,authorized;
 double day_hour;
 size_t live_count;
 size_t home_pending_count; /* Short coordinates-only repair claims, separate from seats. */
 uint32_t guest_pending,guest_visiting;
} SofNativeStatus;
typedef struct {
 uint32_t npc_id, entity;
 char name[80];
 double x,y,z,sleep_hour,wake_hour;
 bool spawned;
} SofResidentView;
typedef struct {
 uint32_t entity,owner;
 double x,y,z;
 bool available;
} SofTargetView;
void sof_native_external_tick(EmfWorld*); /* Implemented by the integration bridge. */
bool sof_native_external_text_entry(void);
void sof_native_external_prepare(void);
bool sof_native_external_needs_roster(void);
void sof_native_refresh_inspection(EmfWorld *world);
/* SERVER callback/command only. Copies an explicit manual target into the
 * controller queue; acceptance does not prove a completed native seat. */
bool sof_native_external_request_seat(EmfWorld*,uint32_t npc_id,uint32_t chair);
/* Native controls are already disarmed. Clear copied UI/queued intents;
 * only a new load/session may authorize the controller again. */
void sof_native_external_fault(EmfWorld*w,uint32_t code,const char *stage);
/* Called by the native load callback after releasing its lock. Stops copied
 * playback immediately; it performs no world or component access. */
void sof_native_external_load(void);
const EmfApi* sof_native_api(void);
/* Root bridge supplies the verified full slot/session/world binding. Every load
 * or session reset revokes this latch; authorization alone never arms controls. */
void sof_native_authorize(uint32_t session,uint16_t slot,bool authorized);
bool sof_native_arm(bool enabled);
void sof_native_gathering_bedtime(bool ignore);
void sof_native_mark_gathering(uint32_t npc,uint32_t chair,uint64_t origin,bool invite_from_bed);
bool sof_native_select(uint32_t npc_id);
bool sof_native_seat(uint32_t npc_id,uint32_t chair);
/* Nonzero tags identify scheduler ownership. Existing same-chair assignments
 * remain idempotent without changing their original tag; inspect the snapshot. */
bool sof_native_seat_tagged(uint32_t npc_id,uint32_t chair,uint64_t origin_tag,unsigned recall_metres);
bool sof_native_stage_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range);
/* A temporary location for one worker call. Null clears all Festival marks. */
typedef struct {
 uint32_t npc,actor,session;uint8_t original[20];float point[3],range;
 bool prepare;uint32_t target;uint8_t state,decision;
} SofFestivalMark;
void sof_native_festival_mark(const SofFestivalMark*mark);
bool sof_native_audience_seat(uint32_t npc,uint32_t actor,uint32_t chair,uint64_t tag,unsigned range,bool overnight);
typedef struct {
 uint32_t npc,entity,session;
 uint8_t transform[56];
 float original_home[3],venue_home[3];
 bool returning;
} SofGuestMove;
bool sof_native_move_guest(const SofGuestMove*);
void sof_native_end_visit(uint32_t npc);
bool sof_native_aim_floor(SofPoint*);
void sof_native_release(uint32_t npc_id);
void sof_native_release_all(void);
typedef enum {
 SOF_CURRENT_SEAT_REFUSED=0,
 SOF_CURRENT_SEAT_NONE,
 SOF_CURRENT_SEAT_QUEUED
} SofCurrentSeatReleaseResult;
/* Read-only, SERVER callback only: exact identity, native Sitting, this target
 * and owner=self. A reservation alone is not proof of a completed native seat. */
bool sof_native_is_seated_in_chair(uint32_t npc_id,uint32_t chair);
bool sof_native_observe_seated_in_chair(uint32_t npc_id,uint32_t chair);
/* SERVER external-tick callback only. Explicitly hand off a known awake actor's
 * own native seat (state6/9, seating target, owner=self). QUEUED is asynchronous
 * and expires after three seconds; NONE means idle/roam, with no active seat.
 * No Reset, teleport or foreign reservation clearing is performed. */
SofCurrentSeatReleaseResult sof_native_release_current_seat(uint32_t npc_id);
/* SERVER external-tick callback only. Release this specific seating lease of
 * an awake participant in the caller's preflighted gathering. The native layer
 * independently verifies identity, chair template, ownership and session. If
 * this is an abandoned lease on a different target, its current activity is
 * retained. Same worker/deadline/cancellation path as current-seat handoff.
 * QUEUED is not proof that occupancy has cleared; inspect the next snapshot. */
SofCurrentSeatReleaseResult sof_native_release_chair_lease(uint32_t npc_id,uint32_t chair);
/* Cancel unconsumed handoff requests; completed FinishTask stays native. */
void sof_native_cancel_current_seat_releases(void);
typedef enum {SOF_STALE_SEAT_REFUSED=0,SOF_STALE_SEAT_CLEAR,SOF_STALE_SEAT_QUEUED,SOF_STALE_SEAT_BUSY} SofStaleSeatResult;
/* Reclaims only a redundant lease whose owner is held by this mod in a
 * different verified chair. It never moves that owner or clears its live seat. */
SofStaleSeatResult sof_native_release_stale_seat(uint32_t chair);
size_t sof_native_assignments(SofAssignmentView*out,size_t capacity);
SofNativeStatus sof_native_status(void);
size_t sof_native_residents(SofResidentView*out,size_t capacity);
/* Cursor reads require invocation INSIDE sof_native_external_tick. Entity is a
 * transient hint, NOT a persistent target identity. No template GUID is known. */
bool sof_native_target_at_cursor(SofTargetView*out);
/* Read-only native staff selection signal, inside the SERVER callback only.
 * This is not a promise that the native selection menu itself is open. */
uint32_t sof_native_staff_choice(void);
/* Read-only furniture hint: native chair hover or the exact chair a hovered
 * resident is sitting in. No fallback entity/ray scan.
 * May describe a chair while disarmed, but never without world authorization. */
bool sof_native_hovered_chair(SofTargetView *out);
bool sof_native_seat_at_cursor(uint32_t npc_id);
/* Read-only catalogue for menus/content; no assumption that a resident is spawned. */
size_t sof_native_resident_count(void);
uint32_t sof_native_resident_id(size_t index);
const char* sof_native_resident_name(uint32_t npc_id);
/* Stable, plain-language reason; result retains the last raw native/pool outcome
 * after logging so a failed request cannot disappear into a generic Free row. */
const char* sof_native_failure_reason(uint32_t reason);
#endif
