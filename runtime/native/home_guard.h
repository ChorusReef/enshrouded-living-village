#ifndef SOF_HOME_GUARD_H
#define SOF_HOME_GUARD_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A short-lived claim on exactly the home coordinates our staff Reset changes.
 * No component pointer, roaming flag, sleep state or whole-component backup. */
#define SOF_HOME_WINDOW_MS 2000u
typedef struct {
 bool active;
 uint32_t session,entity,npc_id;
 uint64_t captured_ms,expires_ms;
 float original[3],summoned[3];
} SofHomeGuard;
enum SofHomeResult {
 SOF_HOME_NONE=0,SOF_HOME_WAIT,SOF_HOME_READY,SOF_HOME_RESTORED,
 SOF_HOME_UNCHANGED,SOF_HOME_FOREIGN,SOF_HOME_STALE,SOF_HOME_INVALID
};
bool sof_home_capture(SofHomeGuard*,const void*saved,size_t saved_size,const void*transform,size_t transform_size,
                      uint32_t session,uint32_t entity,uint32_t npc_id,uint64_t now);
enum SofHomeResult sof_home_check(const SofHomeGuard*,const void*saved,size_t saved_size,
                                  uint32_t session,uint32_t entity,uint32_t npc_id,uint64_t now);
/* Only call with a tracked writable component, after a fresh identity/world check.
 * Rechecks the value immediately before copying just twelve home bytes. */
enum SofHomeResult sof_home_apply(SofHomeGuard*,void*saved,size_t saved_size,
                                  uint32_t session,uint32_t entity,uint32_t npc_id,uint64_t now);
#endif
