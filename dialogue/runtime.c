#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include "vendor/emf_api.h"
#include "load.h"
#include "playback.h"
#include "layouts.h"

typedef struct {
    uint32_t entity;
    uint32_t text;
} EntityCache;

static const EmfApi *api;
static DndLibrary library;
static DndPlayback *states;
static EntityCache *entities;
static size_t entity_count;
static uint32_t *pending;
static size_t pending_count, pending_capacity, pending_index;
static EmfWorld *last_world;
static uint32_t last_session;
static uint64_t next_scan;
static uint64_t now_ms;
static SRWLOCK state_lock = SRWLOCK_INIT;

static uint32_t read_u32(const void *data, size_t offset) {
    uint32_t result;
    memcpy(&result, (const uint8_t *)data + offset, sizeof result);
    return result;
}
static bool readable(const void *data, size_t length) {
    uintptr_t cursor = (uintptr_t)data;
    if (!cursor || length > UINTPTR_MAX - cursor) return false;
    const uintptr_t end = cursor + length;
    while (cursor < end) {
        MEMORY_BASIC_INFORMATION memory;
        if (!VirtualQuery((const void *)cursor, &memory, sizeof memory) ||
            memory.State != MEM_COMMIT || (memory.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const DWORD protection = memory.Protect & 0xff;
        if (protection != PAGE_READONLY && protection != PAGE_READWRITE &&
            protection != PAGE_WRITECOPY && protection != PAGE_EXECUTE_READ &&
            protection != PAGE_EXECUTE_READWRITE && protection != PAGE_EXECUTE_WRITECOPY) return false;
        uintptr_t next = (uintptr_t)memory.BaseAddress + memory.RegionSize;
        if (next <= cursor) return false;
        cursor = next;
    }
    return true;
}
static uint8_t *blob_data(uint8_t *field, uint32_t count, size_t stride) {
    int32_t relative;
    memcpy(&relative, field, sizeof relative);
    if (!relative || count > 128 || !count) return NULL;
    uintptr_t address = (uintptr_t)field;
    int64_t distance = relative;
    if (distance < -67108864 || distance > 67108864) return NULL;
    if (distance < 0 && address < (uint64_t)-distance) return NULL;
    if (distance > 0 && address > UINTPTR_MAX - (uint64_t)distance) return NULL;
    uint8_t *data = (uint8_t *)(address + distance);
    return readable(data, count * stride) ? data : NULL;
}
static bool pool_contains(const DndPool *pool, uint32_t text) {
    for (size_t i = 0; i < pool->count; i++) {
        if (pool->ids[i] == text) return true;
    }
    return false;
}
static uint32_t *wakeup_text(uint8_t *dialog) {
    if (!readable(dialog, AMBIENT_DIALOG_SIZE)) return NULL;
    const uint32_t count = read_u32(dialog, 76);
    uint8_t *lines = blob_data(dialog + 72, count, 68);
    if (!lines) return NULL;
    uint32_t *result = NULL;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *line = lines + i * 68;
        if (!line[64]) continue;
        if (result || read_u32(line, 48) != 1) return NULL;
        uint8_t *body = blob_data(line + 44, 1, sizeof(uint32_t));
        if (!body) return NULL;
        result = (uint32_t *)body;
    }
    return result;
}
static EntityCache *entity_cache(uint32_t entity) {
    for (size_t i = 0; i < entity_count; i++) {
        if (entities[i].entity == entity) return &entities[i];
    }
    EntityCache *grown = realloc(entities, (entity_count + 1) * sizeof *grown);
    if (!grown) return NULL;
    entities = grown;
    entities[entity_count] = (EntityCache){entity, 0};
    return &entities[entity_count++];
}
static void visit(uint32_t entity, void *user) {
    EmfWorld *world = user;
    uint64_t size = 0;
    const void *identity = api->get_template_component(world, AMBIENT_NPC_HASH, entity, &size);
    if (!identity || size != AMBIENT_NPC_SIZE) return;
    uint8_t *dialog = api->get_template_component(world, AMBIENT_DIALOG_HASH, entity, &size);
    if (!dialog || size != AMBIENT_DIALOG_SIZE) return;
    uint32_t *target = wakeup_text(dialog);
    if (!target) return; /* The asset pool marker must be present. */
    uint32_t current = read_u32(target, 0);
    size_t index = 0;
    while (index < library.count && !pool_contains(&library.pools[index], current)) index++;
    if (index == library.count) return;
    const DndPool *pool = &library.pools[index];
    uint8_t *cache = api->get_component(world, AMBIENT_CACHE_HASH, entity, &size);
    if (!cache || size != AMBIENT_CACHE_SIZE) return;
    DndPlayback *state = &states[index];
    if (!state->started || now_ms >= state->due) {
        DndPlayback next = *state;
        /* A new shuffle bag mutates its array. Keep that work private until
         * the game accepts the text write, so a retry consumes no state. */
        bool new_bag = pool->random && next.cursor == next.count;
        if (new_bag) {
            next.order = malloc(next.count * sizeof *next.order);
            if (!next.order) return;
        }
        uint32_t selected = pool->ids[dnd_next_index(&next, pool->random)];
        if (!api->write_memory(target, &selected, sizeof selected)) {
            if (new_bag) free(next.order);
            return;
        }
        if (new_bag) free(state->order);
        *state = next;
        state->due = now_ms + 45000;
        current = selected;
        state->changes++;
    } else if (current != pool->ids[state->index]) {
        current = pool->ids[state->index];
        if (!api->write_memory(target, &current, sizeof current)) return;
    }
    EntityCache *seen = entity_cache(entity);
    if (!seen || seen->text == current) return;
    uint16_t counter;
    memcpy(&counter, cache, sizeof counter);
    counter ^= 1;
    /* ui_dialog compares this client cache with native knowledge's counter.
     * A mismatch rebuilds its UI text list on the next frame. */
    if (api->write_memory(cache, &counter, sizeof counter)) seen->text = current;
}
static void collect_resident(uint32_t entity, void *user) {
    uint64_t size = 0;
    if (!api->get_template_component(user, AMBIENT_NPC_HASH, entity, &size) || size != AMBIENT_NPC_SIZE) return;
    if (pending_count == pending_capacity) {
        size_t capacity = pending_capacity ? pending_capacity * 2 : 64;
        if (capacity < pending_capacity || capacity > SIZE_MAX / sizeof *pending) return;
        uint32_t *grown = realloc(pending, capacity * sizeof *pending);
        if (!grown) return;
        pending = grown;
        pending_capacity = capacity;
    }
    pending[pending_count++] = entity;
}

static void tick(EmfWorld *world, void *user) {
    (void)user;
    if (api->world_kind(world) != EMF_WORLD_CLIENT || !api->local_player()) return;
    AcquireSRWLockExclusive(&state_lock);
    now_ms = GetTickCount64();
    const uint32_t session = api->server_session();
    if (last_world != world || last_session != session) {
        free(entities); entities = NULL; entity_count = 0;
        for (size_t i = 0; i < library.count; i++) states[i].due = now_ms + 45000;
        last_world = world;
        last_session = session;
        pending_count = pending_index = 0;
        next_scan = 0;
    }
    if (pending_index == pending_count && now_ms >= next_scan) {
        pending_index = pending_count = 0;
        api->for_each_entity(world, collect_resident, world);
        next_scan = now_ms + 500;
    }
    /* A warp can bring the whole village into view in one step. Spread the
     * dialogue writes out, resolving every component again on the current frame. */
    if (pending_index < pending_count) visit(pending[pending_index++], world);
    ReleaseSRWLockExclusive(&state_lock);
}
static void next_command(EmfWorld *world, int argc, const char *const *argv, void *user) {
    (void)world; (void)argc; (void)argv; (void)user;
    AcquireSRWLockExclusive(&state_lock);
    for (size_t i = 0; i < library.count; i++) states[i].due = 0;
    pending_index = pending_count = 0;
    next_scan = 0;
    ReleaseSRWLockExclusive(&state_lock);
    api->command_reply("Next ambient line queued for the loaded residents.");
}
static void status_command(EmfWorld *world, int argc, const char *const *argv, void *user) {
    (void)world; (void)argc; (void)argv; (void)user;
    AcquireSRWLockShared(&state_lock);
    for (size_t i = 0; i < library.count; i++) {
        api->command_reply("%s: %s, line %zu/%zu%s", library.pools[i].name,
            library.pools[i].random ? "random" : "sequential",
            states[i].started ? states[i].index + 1 : 0, library.pools[i].count,
            states[i].started ? "" : " (inactive)");
    }
    ReleaseSRWLockShared(&state_lock);
}
static void diagnostic(const char *source, size_t line, const char *message) {
    api->log("dynamic_npc_dialogue", "%s:%zu: %s", source, line, message);
}

/* Prefix of the public kiln.eml v1 service. Load it dynamically so the same
 * DLL also works with standalone EMF/EML. The state names the paths actually
 * consumed by the runner, including play-once profiles and drop-ins. */
typedef struct { const char *ptr; size_t len; } DndKilnString;
typedef struct {
    uint32_t size, version;
    int32_t (__cdecl *add_mod)(DndKilnString path, DndKilnString source);
    uint32_t (__cdecl *phase)(void);
    int32_t (__cdecl *state_json)(char *buffer, size_t capacity, size_t *out_len);
} DndKilnEml;
typedef const DndKilnEml *(__cdecl *DndKilnEmlService)(uint32_t version);
enum { DND_EML_DONE = 1, DND_EML_ASIDE = 3, DND_KILN_BUFFER_TOO_SMALL = 5 };

static void json_spaces(const wchar_t **cursor) {
    while (**cursor && wcschr(L" \t\r\n", **cursor)) ++*cursor;
}
static bool json_take(const wchar_t **cursor, wchar_t token) {
    json_spaces(cursor);
    if (**cursor != token) return false;
    ++*cursor;
    return true;
}
static bool json_string(const wchar_t **cursor, wchar_t *out, size_t capacity) {
    if (!json_take(cursor, L'"')) return false;
    size_t n = 0;
    while (**cursor && **cursor != L'"') {
        wchar_t value = *(*cursor)++;
        if (value < 32) return false;
        if (value == L'\\') {
            if (!**cursor) return false;
            value = *(*cursor)++;
            if (value == L'u') {
                unsigned code = 0;
                for (unsigned i = 0; i < 4; i++) {
                    wchar_t digit = **cursor;
                    if (digit >= L'0' && digit <= L'9') code = code * 16 + digit - L'0';
                    else if (digit >= L'a' && digit <= L'f') code = code * 16 + digit - L'a' + 10;
                    else if (digit >= L'A' && digit <= L'F') code = code * 16 + digit - L'A' + 10;
                    else return false;
                    ++*cursor;
                }
                if (!code) return false;
                value = (wchar_t)code;
            } else {
                const wchar_t *escapes = L"\"\\/bfnrt";
                const wchar_t *escaped = wcschr(escapes, value);
                if (!escaped) return false;
                value = L"\"\\/\b\f\n\r\t"[escaped - escapes];
            }
        }
        if (out && n + 1 < capacity) out[n] = value;
        n++;
    }
    if (out && capacity) out[n < capacity ? n : 0] = 0;
    return json_take(cursor, L'"');
}
static bool json_skip(const wchar_t **cursor, unsigned depth) {
    json_spaces(cursor);
    wchar_t token = **cursor;
    if (token == L'"') return json_string(cursor, NULL, 0);
    if (token == L'{' || token == L'[') {
        if (depth >= 32) return false;
        ++*cursor;
        wchar_t last = token == L'{' ? L'}' : L']';
        if (json_take(cursor, last)) return true;
        do {
            if (token == L'{' && (!json_string(cursor, NULL, 0) || !json_take(cursor, L':'))) return false;
            if (!json_skip(cursor, depth + 1)) return false;
        } while (json_take(cursor, L','));
        return json_take(cursor, last);
    }
    const wchar_t *start = *cursor;
    while (**cursor && !wcschr(L" \t\r\n,]}", **cursor)) ++*cursor;
    return *cursor != start;
}

static bool dialogue_path_from_eml(const wchar_t *cursor, wchar_t *out, size_t capacity) {
    if (!json_take(&cursor, L'{')) return false;
    wchar_t key[32], path[32768];
    do {
        if (!json_string(&cursor, key, 32) || !json_take(&cursor, L':')) return false;
        if (wcscmp(key, L"mods")) {
            if (!json_skip(&cursor, 0)) return false;
            continue;
        }
        if (!json_take(&cursor, L'[')) return false;
        while (json_take(&cursor, L'{')) {
            wchar_t id[64] = L"", state[16] = L"";
            path[0] = 0;
            do {
                if (!json_string(&cursor, key, 32) || !json_take(&cursor, L':')) return false;
                if (!wcscmp(key, L"id")) {
                    if (!json_string(&cursor, id, 64)) return false;
                } else if (!wcscmp(key, L"state")) {
                    if (!json_string(&cursor, state, 16)) return false;
                } else if (!wcscmp(key, L"path")) {
                    json_spaces(&cursor);
                    if (*cursor == L'"') {
                        if (!json_string(&cursor, path, 32768)) return false;
                    } else if (!json_skip(&cursor, 0)) return false;
                } else if (!json_skip(&cursor, 0)) return false;
            } while (json_take(&cursor, L','));
            if (!json_take(&cursor, L'}')) return false;
            if (!wcscmp(id, L"dynamic-npc-dialogue") && !wcscmp(state, L"loaded") &&
                *path && wcslen(path) < capacity) {
                wcscpy(out, path);
                return true;
            }
            if (!json_take(&cursor, L',')) break;
        }
        return false;
    } while (json_take(&cursor, L','));
    return false;
}

static bool resolve_dialogue_path(wchar_t path[32768]) {
    HMODULE module = GetModuleHandleW(L"kiln-eml.dll");
    if (module) {
        union { FARPROC raw; DndKilnEmlService service; } get;
        get.raw = GetProcAddress(module, "kiln_eml_service");
        const DndKilnEml *eml = get.raw ? get.service(1) : NULL;
        if (!eml || eml->size < sizeof *eml || eml->version < 1 || !eml->phase || !eml->state_json) return false;
        uint32_t phase = eml->phase();
        if (phase != DND_EML_ASIDE) {
            if (phase != DND_EML_DONE) return false;
            size_t capacity = 4096;
            char *json = malloc(capacity);
            if (!json) return false;
            size_t length = 0;
            int32_t result = eml->state_json(json, capacity, &length);
            if (result == DND_KILN_BUFFER_TOO_SMALL && length <= 1024 * 1024) {
                capacity = length + 1;
                char *larger = realloc(json, capacity);
                if (!larger) { free(json); return false; }
                json = larger;
                result = eml->state_json(json, capacity, &length);
            }
            bool found = false;
            if (result == 0 && length < capacity) {
                json[length] = 0;
                int chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json, -1, NULL, 0);
                wchar_t *wide = chars ? malloc((size_t)chars * sizeof *wide) : NULL;
                if (wide && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json, -1, wide, chars))
                    found = dialogue_path_from_eml(wide, path, 32768);
                free(wide);
            }
            free(json);
            return found;
        }
    }
    DWORD length = GetModuleFileNameW(NULL, path, 32768);
    if (!length || length >= 32768) return false;
    wchar_t *separator = wcsrchr(path, L'\\');
    if (!separator) return false;
    *separator = 0;
    static const wchar_t folder[] = L"\\mods\\dynamic-npc-dialogue";
    if (wcslen(path) + sizeof folder / sizeof *folder > 32768) return false;
    wcscat(path, folder);
    return true;
}
static bool load_library(void) {
    wchar_t path[32768];
    if (!resolve_dialogue_path(path)) {
        diagnostic("Dynamic NPC Dialogue", 0, "Could not locate the EML dialogue pack selected for this launch");
        return false;
    }
    if (!dnd_load_library(path, &library, diagnostic)) return false;
    /* The asset patch already ran. Seed only the empty starter for next launch. */
    dnd_create_personal_file(path, diagnostic);
    if (!library.count) return false;
    states = calloc(library.count, sizeof *states);
    if (!states) return false;
    for (size_t i = 0; i < library.count; i++) {
        uint32_t seed = (uint32_t)GetTickCount64() ^ library.pools[i].fingerprint;
        if (!dnd_playback_init(&states[i], library.pools[i].count, seed)) return false;
        for (size_t j = 0; j < i; j++) {
            for (size_t line = 0; line < library.pools[i].count; line++) {
                if (pool_contains(&library.pools[j], library.pools[i].ids[line])) {
                    diagnostic(library.pools[i].guid, 0, "Cross-collection ID collision; refusing the runtime");
                    return false;
                }
            }
        }
    }
    return true;
}
__declspec(dllexport) bool emf_mod_load(const EmfApi *candidate) {
    if (!candidate || candidate->version < 14 ||
        candidate->size < offsetof(EmfApi, game_build) + sizeof candidate->game_build) return false;
    if (!candidate->game_build || !candidate->get_component || !candidate->get_template_component ||
        !candidate->write_memory || !candidate->for_each_entity || !candidate->on_tick ||
        !candidate->server_session || !candidate->world_kind || !candidate->local_player ||
        !candidate->register_command || !candidate->command_reply || !candidate->log) return false;
    EmfGameBuild build = {0};
    build.size = sizeof build;
    if (!candidate->game_build(&build) || build.server) return false;
    if (strcmp(build.sha256, "5d9ef2f140b8ed49e30dbee655841b89d08baec20f799a1817e171a18a850c77") &&
         strcmp(build.sha256, "20f1d447dffba3f027295ce8923296305b3ca7cd3db7e582c6030b958c306e9d") &&
         strcmp(build.sha256, "12360f808cd3116e4169269e7f8ffd012cdb37ed38956c8dbfebf3bc0bb4bc33") &&
         strcmp(build.sha256, "189a2b130a91ebcd87a5735c48e54ec6f6e29f8c91db6d49c3fece672add8478")) {
        candidate->log("dynamic_npc_dialogue", "Unsupported game executable %s; dialogue playback is inactive.", build.sha256);
        return false;
    }
    api = candidate;
    if (!load_library()) {
        if (states) {
            for (size_t i = 0; i < library.count; i++) dnd_playback_free(&states[i]);
            free(states); states = NULL;
        }
        dnd_free(&library);
        api->log("dynamic_npc_dialogue", "No compatible dialogue library loaded; runtime inactive");
        return false;
    }
    if (!api->register_command("dnd.next", ": advance the loaded residents' dialogue", next_command, NULL) ||
        !api->register_command("dnd.status", ": list dialogue collections", status_command, NULL)) return false;
    api->on_tick(tick, NULL);
    api->log("dynamic_npc_dialogue", "%zu collections loaded; independent 45-second playback", library.count);
    return true;
}
