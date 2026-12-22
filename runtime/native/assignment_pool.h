#ifndef SOF_ASSIGNMENT_POOL_H
#define SOF_ASSIGNMENT_POOL_H
#include <stddef.h>
#include "seat_kernel.h"

#define SOF_MAX_ASSIGNMENTS 64u
enum SofAssignmentKind { SOF_KIND_NONE=0, SOF_KIND_SEAT=1 };
enum SofAssignmentStatus {
 SOF_STATUS_EMPTY=0, SOF_STATUS_QUEUED, SOF_STATUS_SUMMON_PENDING,
 SOF_STATUS_SUMMONED, SOF_STATUS_SEAT_PENDING, SOF_STATUS_HOLDING,
 SOF_STATUS_RELEASE_PENDING, SOF_STATUS_RELEASED, SOF_STATUS_BEDTIME,
 SOF_STATUS_FAILED, SOF_STATUS_STALE
};
enum SofAssignmentAction { SOF_ACTION_NONE=0, SOF_ACTION_SEAT=1, SOF_ACTION_RELEASE=2 };
enum SofReleaseTrigger { SOF_RELEASE_TRIGGER_NONE,SOF_RELEASE_TRIGGER_REQUESTED,
 SOF_RELEASE_TRIGGER_BEDTIME,SOF_RELEASE_TRIGGER_TARGET,SOF_RELEASE_TRIGGER_STATE,
 SOF_RELEASE_TRIGGER_UNAVAILABLE,SOF_RELEASE_TRIGGER_OWNER };
enum SofPoolResult { SOF_POOL_OK=0, SOF_POOL_GUARD, SOF_POOL_INVALID,
 SOF_POOL_FULL, SOF_POOL_CHAIR_BUSY, SOF_POOL_NPC_BUSY };
enum SofFailureReason {
 SOF_REASON_NONE=0,SOF_REASON_CHAIR_TEMPLATE_MISSING,SOF_REASON_NOT_SEATING,
 SOF_REASON_CHAIR_DATA_MISSING,SOF_REASON_CHAIR_TRANSFORM_MISSING,
 SOF_REASON_PLAYER_POSITION_MISSING,SOF_REASON_CHAIR_OUT_OF_RANGE,
 SOF_REASON_CHAIR_UNAVAILABLE,SOF_REASON_CHAIR_CLAIMED,
 SOF_REASON_RESIDENT_MISSING,SOF_REASON_RESIDENT_AMBIGUOUS,SOF_REASON_BEDTIME,
 SOF_REASON_TRANSFORM_INVALID,SOF_REASON_SUMMON_TIMEOUT,SOF_REASON_REQUEST_STALE,
 SOF_REASON_NATIVE_REFUSED,SOF_REASON_RELEASE_TIMEOUT,SOF_REASON_HOME_UNAVAILABLE
};
typedef struct {
 bool template_present,seating,dynamic_present,transform_present;
 bool player_position_valid,chair_position_valid;
 uint8_t available;
 uint32_t owner;
 uint64_t offsets;
 double player_distance;
 bool actor_observed;
 uint8_t actor_state;
 uint32_t actor_target;
} SofSeatDiagnostic;

/* Copied observations only. Saved-home reads use the exact-build worker field;
 * the rejected 0.2.9 scratch-origin hypothesis is retained in the Guide. */
typedef struct {
 bool observed;
 uint8_t state;
 uint8_t common_flags;
 bool alignment_pending;
 uint32_t target, saved_home_bits[3];
 int64_t position[3];
} SofWorkerSnapshot;
typedef struct {SofWorkerSnapshot before,after;uint64_t sampled_ms;bool radius_override;float temporary_bed_radius;} SofWorkerSample;
typedef struct {uint64_t calls,changes;bool observed,changed;int64_t current[3],target[3];float original,replacement;} SofAlignmentTrace;

/* Bounded copied evidence for this assignment, not a movement controller.
 * Only complete pairs still Sitting on the assigned chair enter the range.
 * Preserve the first excursion even if later samples return to the start. */
typedef struct {
 uint64_t calls,seated_pairs,missing_pairs,off_seat_pairs,first_ms,last_ms;
 bool has_position,has_excursion;
 int64_t minimum[3],maximum[3];
 SofWorkerSample first_excursion;
} SofWorkerMotion;
void sof_worker_motion_record(SofWorkerMotion*,const SofWorkerSample*,uint32_t chair);
typedef struct {
 bool used, bedtime_release, gathering_member, invite_from_bed;
 uint32_t npc_id, session;
 unsigned recall_metres; /* 0 for individual and routine requests */
 uint32_t summon_entity; /* Freshly verified source actor, before Reset binds request.npc. */
 uint32_t audience_actor,stage_actor; /* Optional actor pins for spectator and musician summons. */
 uint64_t origin_tag;
 unsigned kind, status, action;
 SofSeatRequest request;
 /* Captured only from the same actor's native seat before an explicit summon.
  * Worker cleanup may release this lease after the actor targets its new seat. */
 SofSeatRequest former_seat;
 uint64_t former_cleanup_deadline_ms;
 bool former_cleanup_pending;
 bool former_cleanup_external;
 bool current_seat_release;
 uint64_t current_seat_release_deadline_ms;
 uint64_t created_ms, since_ms, last_seen_ms, deadline_ms, trace_at;
 int result,last_result;
 uint32_t failure_reason;
 SofSeatDiagnostic diagnostic;
 SofAvailabilityTrace availability_trace;
 SofAlignmentTrace alignment_trace;
 SofReleaseTrace release_trace;
 SofReleaseTrace release_before_worker;
 SofWorkerSample worker_sample;
 SofWorkerMotion worker_motion;
 uint64_t worker_observation_epoch;
 unsigned release_trigger;
 uint8_t transform[56], native_state, trace_state;
 SofPoint position;
 double sleep_hour, wake_hour;
} SofAssignment;
typedef struct {
 uint32_t session;
 uint16_t slot,bound_slot;
 bool armed, ignore_gathering_bedtime;
 SofAssignment items[SOF_MAX_ASSIGNMENTS];
} SofAssignmentPool;

void sof_pool_reset(SofAssignmentPool*,uint32_t session,uint16_t slot,uint16_t bound_slot,bool armed);
bool sof_pool_allowed(const SofAssignmentPool*);
bool sof_pool_world_bound(const SofAssignmentPool*);
bool sof_assignment_live(const SofAssignment*);
SofAssignment* sof_pool_find(SofAssignmentPool*,uint32_t npc_id);
SofAssignment* sof_pool_actor(SofAssignmentPool*,uint32_t entity,uint32_t npc_id);
enum SofPoolResult sof_pool_request(SofAssignmentPool*,uint32_t npc_id,uint32_t chair,uint64_t now);
enum SofPoolResult sof_pool_request_tagged(SofAssignmentPool*,uint32_t npc_id,uint32_t chair,uint64_t now,uint64_t origin_tag,unsigned recall_metres);
void sof_pool_release(SofAssignmentPool*,uint32_t npc_id,bool bedtime);
void sof_pool_release_all(SofAssignmentPool*);
void sof_pool_finish(SofAssignment*,unsigned status);
bool sof_pool_bind(SofAssignmentPool*,SofAssignment*,uint32_t entity,uint32_t identity,uint64_t now);
void sof_pool_observe(SofAssignmentPool*,SofAssignment*,uint32_t entity,uint32_t identity,uint64_t now,
                     bool target_valid,uint32_t current_target,uint8_t native_state,
                     double sleep_hour,double wake_hour,double day_hour);
bool sof_assignment_at_bedtime(const SofAssignmentPool*,const SofAssignment*,double hour,double sleep,double wake);
void sof_pool_expire(SofAssignmentPool*,uint64_t now);
const char* sof_status_name(unsigned status);
const char* sof_release_trigger_name(unsigned trigger);
#endif
