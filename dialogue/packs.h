#ifndef DND_PACKS_H
#define DND_PACKS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char guid[37];
    char *name;
    bool random;
    char **lines;
    uint32_t *ids;
    size_t count;
    uint32_t fingerprint;
} DndPool;
typedef struct {
    DndPool *pools;
    size_t count;
} DndLibrary;
typedef void (*DndDiagnostic)(const char *source, size_t line, const char *message);

bool dnd_parse(const char *data, size_t length, const char *source, DndLibrary *out, DndDiagnostic diagnostic);
bool dnd_parse_personal(const char *data, size_t length, const DndLibrary *defaults, DndLibrary *out,
    DndDiagnostic diagnostic);
void dnd_free(DndLibrary *library);
bool dnd_merge(DndLibrary *destination, DndLibrary *incoming);
uint32_t dnd_hash(uint32_t hash, const void *bytes, size_t length);
#endif
