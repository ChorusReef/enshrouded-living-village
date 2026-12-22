#ifndef SOF_AUDIENCE_STATE_H
#define SOF_AUDIENCE_STATE_H
/* Fourteen modular spectators and seven quiet spectators. */
#define AUDIENCE_CAPACITY 21u
typedef struct {
 SofFestivalMark mark;
 int64_t spawn;
 float yaw;
 SofPoint origin,turn_sample;
 uint64_t expires;
 uintptr_t token;
 uint64_t retry,look_after,prepare_after,report_after;
 unsigned turned,corrections;
 bool quiet,stationary,away,inherited,arrived,returning,done,blocked;
 unsigned attempts;
} FestivalTrip;
typedef struct {
 FestivalTrip rows[28];size_t count;
 PartyGuest conductors[2];unsigned conducting;
 uint64_t next,deadline;
 unsigned cursor;
} FestivalTravel;
#define AUDIENCE_CHAIRS 48u
typedef struct {
 uint64_t rest_until, seat_since, route_until, last_cheer;
 uint32_t last_chair, route_token;
 int64_t spawn;
 SofPoint goal;
 bool watching,clock_changed;
} AudienceHistory;
typedef struct {
 bool active,away;
 uint32_t seed, last_voice, chairs[AUDIENCE_CHAIRS];
 size_t count,chair_count;
 PartyGuest guest[AUDIENCE_CAPACITY];
 AudienceHistory history[AUDIENCE_CAPACITY];
 SofPoint forward;
 uint64_t scan_after,admit_after,choose_after,invite_after,away_since,tail,observe_after;
 uint64_t track_end,accent_due,applause_due,reply_due,expires,answered_at,retry,withdraw_after;
 unsigned track,applause_song,held,talking,present;
 bool requested_ending,requested_reply;
 SofAudienceReaction ticket;
 unsigned reactions,cheers,replies,walks,invitations,seats,stands,encounters,misses;
 unsigned paused_samples,eligible_samples,attempted,queued;
} FestivalAudience;
#endif
