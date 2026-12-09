#ifndef SOF_SEAT_KERNEL_H
#define SOF_SEAT_KERNEL_H
#include <stdbool.h>
#include <stdint.h>

/* Worker-context layout is restricted to the one statically checked executable.
 * See native-build.json and the retained EMF MIT notice. Never reuse on an update.
 * No component pointer is retained across callbacks. */
typedef struct { double x,y,z; } SofPoint;
static inline double sof_distance_squared(SofPoint a,SofPoint b){
 double x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
 return x*x+y*y+z*z;
}
typedef struct {
 uint32_t session,npc,npc_id,chair;
 uint64_t posted_ms;
 SofPoint chair_position;
 bool seating,available,direct_sit;
 uint64_t valid_offsets;
 uint32_t owner;
} SofSeatRequest;
typedef struct {
 uint32_t (*current_entity)(void *ctx);
 bool (*reserve)(void *ctx,uint32_t npc,uint32_t chair);
 void (*set_target)(void *ctx,const uint32_t *chair);
 void (*set_decision)(void *ctx,uint8_t decision);
 void (*set_state)(void *ctx,uint8_t state);
 bool (*is_available)(void *ctx,const uint32_t *chair);
 void (*refresh_sit_timer)(void *ctx);
} SofNative;
enum SofResult { SOF_OK,SOF_WRONG_SESSION,SOF_STALE,SOF_INVALID,SOF_BUSY,SOF_OUT_OF_RANGE,SOF_RESERVE_FAILED,SOF_NATIVE_UNAVAILABLE };

/* Read-only values copied at the actual native availability call. The general
 * chair scan may be older; missing/changed evidence must stay distinguishable. */
typedef struct {
 bool observed,template_present,dynamic_present,cache_current;
 uint8_t template_enabled,available;
 uint32_t owner;
 uint64_t offsets;
 int64_t offset_stamp_ns;
} SofAvailabilitySnapshot;
typedef struct {uint32_t actor;bool called,accepted;SofAvailabilitySnapshot before,after;} SofAvailabilityTrace;
enum SofAvailabilityReason {SOF_AVAIL_UNOBSERVED,SOF_AVAIL_ACCEPTED,SOF_AVAIL_CHANGED,
 SOF_AVAIL_TEMPLATE_DISABLED,SOF_AVAIL_DYNAMIC_MISSING,SOF_AVAIL_UNAVAILABLE,
 SOF_AVAIL_FOREIGN_OWNER,SOF_AVAIL_EMPTY_CURRENT_CACHE,SOF_AVAIL_UNEXPLAINED};
unsigned sof_availability_reason(const SofAvailabilityTrace*);
const char* sof_availability_reason_name(unsigned);
/* Optional diagnostic experiment, not a general movement/physics policy. */
bool sof_alignment_trial_tolerance(SofPoint current,SofPoint target,float original,float*out);

/* Scalars copied at the release decision, never pointers retained across ticks.
 * A refused release may mean the actor is already doing something else. */
enum SofReleaseCheck { SOF_RELEASE_UNCHECKED,SOF_RELEASE_INVALID_CONTEXT,
 SOF_RELEASE_SESSION_CHANGED,SOF_RELEASE_ACTOR_CHANGED,SOF_RELEASE_COMPONENT_MISSING,
 SOF_RELEASE_IDENTITY_CHANGED,SOF_RELEASE_OTHER_ACTIVITY,SOF_RELEASE_OTHER_TARGET,
 SOF_RELEASE_FINISH_TASK };
typedef struct { bool observed;uint8_t state;uint32_t target;unsigned reason; } SofReleaseTrace;
enum SofResult sof_begin_seat(void *ctx,const SofSeatRequest *request,uint32_t session,uint64_t now,const SofNative *native);
bool sof_release_seat(void *ctx,const SofSeatRequest *request,uint32_t session,const SofNative *native);
bool sof_release_seat_traced(void *ctx,const SofSeatRequest *request,uint32_t session,const SofNative *native,SofReleaseTrace *trace);
const char* sof_release_check_name(unsigned reason);
bool sof_hold_seat(void *ctx,const SofSeatRequest *request,uint32_t session,bool bedtime,const SofNative *native);
bool sof_sleep_window(double hour,double sleep_hour,double wake_hour);
bool sof_cursor_override(void *ctx,const SofSeatRequest *request,uint32_t session,uint16_t world_slot,uint16_t bound_slot,bool enabled,const SofNative *native);
/* Compute an optional per-call radius for an already verified owned Sitting
 * update. No native data is written here. Invalid/nearby inputs return false. */
bool sof_seat_leash_radius(SofPoint position,SofPoint home,float target_radius,float bed_radius,float *out);
#endif
