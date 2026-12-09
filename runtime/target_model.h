#ifndef SOF_TARGET_MODEL_H
#define SOF_TARGET_MODEL_H
#include "content/content.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A functional chair descriptor, not an extracted mesh/template GUID. We hash
 * only immutable scalar seating data and orientation, never resource pointers. */
#define SOF_CHAIR_DESCRIPTOR "native-chair-v1"
typedef struct {
 uint32_t entity,owner;
 bool available;
 SofSavedTarget saved;
 /* Old captures hashed the unreflected byte at ActiveNpcTarget+7. Retain only
  * the reflected prefix/suffix needed to recognize that one-byte variation. */
 uint64_t legacy_prefix;
 uint8_t legacy_suffix[60];
 bool legacy_ready;
} SofTargetCandidate;
bool sof_chair_descriptor(SofSavedTarget *out,const uint8_t scalar_setup[52],
                          const int64_t xyz[3],const float quaternion[4]);
bool sof_chair_candidate(SofTargetCandidate*,const uint8_t scalar_setup[52],
                         const int64_t xyz[3],const float quaternion[4]);
/* A replacement chair at exactly the same position/rotation with identical
 * native seating setup is deliberately equivalent. Missing or ambiguous fails. */
bool sof_target_resolve(const SofSavedTarget *saved,const SofTargetCandidate *rows,
                        size_t count,uint32_t actor_entity,uint32_t *entity);
typedef enum {SOF_TARGET_OK=0,SOF_TARGET_INVALID,SOF_TARGET_MISSING,
 SOF_TARGET_AMBIGUOUS,SOF_TARGET_UNAVAILABLE,SOF_TARGET_CLAIMED} SofTargetResult;
SofTargetResult sof_target_check(const SofSavedTarget*,const SofTargetCandidate*,size_t,uint32_t,uint32_t*);
/* Structural lookup only: does not grant permission to use an occupied seat. */
SofTargetResult sof_target_locate(const SofSavedTarget*,const SofTargetCandidate*,size_t,uint32_t*);
bool sof_world_header_matches(const uint8_t *header,size_t size,const char *identity);
#endif
