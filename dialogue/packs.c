#include "packs.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint32_t dnd_hash(uint32_t hash, const void *bytes, size_t length) {
    const uint8_t *data = bytes;
    for (size_t i = 0; i < length; i++) hash = (hash ^ data[i]) * 16777619u;
    return hash;
}
static char *copy(const char *text) {
    size_t size = strlen(text) + 1;
    char *result = malloc(size);
    if (result) memcpy(result, text, size);
    return result;
}
static void free_pool(DndPool *pool) {
    free(pool->name);
    for (size_t i = 0; i < pool->count; i++) free(pool->lines[i]);
    free(pool->lines);
    free(pool->ids);
    memset(pool, 0, sizeof *pool);
}
void dnd_free(DndLibrary *library) {
    for (size_t i = 0; i < library->count; i++) free_pool(&library->pools[i]);
    free(library->pools);
    memset(library, 0, sizeof *library);
}
static bool guid_valid(const char *guid) {
    if (strlen(guid) != 36) return false;
    for (size_t i = 0; i < 36; i++) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (guid[i] != '-') return false;
        } else if (!isxdigit((unsigned char)guid[i])) return false;
    }
    return true;
}
static char *trim(char *line) {
    while (*line == ' ' || *line == '\t' || *line == '\r') line++;
    size_t length = strlen(line);
    while (length && (line[length - 1] == ' ' || line[length - 1] == '\t' || line[length - 1] == '\r')) line[--length] = 0;
    return line;
}
static bool valid_utf8(const unsigned char *text, size_t length, size_t *characters) {
    *characters = 0;
    for (size_t i = 0; i < length;) {
        uint32_t value = text[i++];
        unsigned extra;
        uint32_t minimum;
        if (value < 0x80) { extra = 0; minimum = 0; }
        else if (value >= 0xc2 && value <= 0xdf) { extra = 1; value &= 31; minimum = 0x80; }
        else if (value >= 0xe0 && value <= 0xef) { extra = 2; value &= 15; minimum = 0x800; }
        else if (value >= 0xf0 && value <= 0xf4) { extra = 3; value &= 7; minimum = 0x10000; }
        else return false;
        if (length - i < extra) return false;
        for (unsigned j = 0; j < extra; j++) {
            if ((text[i] & 0xc0) != 0x80) return false;
            value = (value << 6) | (text[i++] & 63);
        }
        if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff) || !value) return false;
        (*characters)++;
    }
    return true;
}
static bool add_line(DndPool *pool, const char *text) {
    char *owned = copy(text);
    if (!owned) return false;
    char **grown = realloc(pool->lines, (pool->count + 1) * sizeof *grown);
    if (!grown) { free(owned); return false; }
    pool->lines = grown;
    pool->lines[pool->count++] = owned;
    return true;
}
static const char *line_error(const char *text) {
    size_t count;
    if (!*text || !valid_utf8((const unsigned char *)text, strlen(text), &count) || count > 200)
        return "Dialogue must contain 1 to 200 Unicode characters";
    for (const unsigned char *c = (const unsigned char *)text; *c; c++) {
        if (*c < 32 || *c == 127 || *c == '<' || *c == '>')
            return "Dialogue contains a control character or markup";
    }
    return NULL;
}
static bool finish_pool(DndPool *pool) {
    if (!pool->count) return false;
    if (!pool->name) pool->name = copy(pool->guid);
    if (!pool->name || pool->count > SIZE_MAX / sizeof *pool->ids) return false;
    uint32_t fingerprint = dnd_hash(2166136261u, pool->guid, 36);
    const char mode = pool->random ? 'R' : 'S';
    fingerprint = dnd_hash(fingerprint, &mode, 1);
    for (size_t i = 0; i < pool->count; i++) {
        fingerprint = dnd_hash(fingerprint, pool->lines[i], strlen(pool->lines[i]));
        fingerprint = dnd_hash(fingerprint, "\n", 1);
    }
    pool->fingerprint = fingerprint;
    pool->ids = calloc(pool->count, sizeof *pool->ids);
    if (!pool->ids) return false;
    for (size_t i = 0; i < pool->count; i++) {
        char identity[128];
        int size = snprintf(identity, sizeof identity, "dynamic-npc-dialogue/v1/%s/%u/%zu", pool->guid, fingerprint, i);
        if (size < 0 || (size_t)size >= sizeof identity) return false;
        pool->ids[i] = dnd_hash(2166136261u, identity, (size_t)size);
        if (!pool->ids[i]) return false;
        for (size_t j = 0; j < i; j++) if (pool->ids[j] == pool->ids[i]) return false;
    }
    return true;
}
bool dnd_parse(const char *data, size_t length, const char *source, DndLibrary *out, DndDiagnostic diagnostic) {
    DndLibrary parsed = {0};
    size_t characters = 0, line_number = 0;
    const char *error = "Invalid UTF-8 or embedded NUL";
    char *buffer = NULL;
    if (length > 16u * 1024u * 1024u || !valid_utf8((const unsigned char *)data, length, &characters)) goto fail;
    buffer = malloc(length + 1);
    if (!buffer) { error = "Out of memory"; goto fail; }
    memcpy(buffer, data, length); buffer[length] = 0;
    char *cursor = buffer;
    if (length >= 3 && !memcmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    bool header = false, mode_set = false, name_set = false;
    DndPool *pool = NULL;
    while (*cursor) {
        line_number++;
        char *line = cursor;
        char *newline = strchr(cursor, '\n');
        if (newline) { *newline = 0; cursor = newline + 1; } else cursor += strlen(cursor);
        line = trim(line);
        if (!*line || *line == '#') continue;
        if (!header) {
            if (strcmp(line, "dynamic-npc-dialogue 1")) { error = "Expected dynamic-npc-dialogue 1"; goto fail; }
            header = true;
            continue;
        }
        if (!strncmp(line, "[npc ", 5)) {
            size_t size = strlen(line);
            if (size != 42 || line[41] != ']') { error = "Expected [npc template-guid]"; goto fail; }
            line[41] = 0;
            if (!guid_valid(line + 5)) { error = "Invalid NPC template GUID"; goto fail; }
            for (char *c = line + 5; *c; c++) *c = (char)tolower((unsigned char)*c);
            for (size_t i = 0; i < parsed.count; i++) {
                if (!strcmp(parsed.pools[i].guid, line + 5)) { error = "Duplicate NPC section in one file"; goto fail; }
            }
            DndPool *grown = realloc(parsed.pools, (parsed.count + 1) * sizeof *grown);
            if (!grown) { error = "Out of memory"; goto fail; }
            parsed.pools = grown;
            pool = &grown[parsed.count++];
            memset(pool, 0, sizeof *pool);
            memcpy(pool->guid, line + 5, 37);
            mode_set = name_set = false;
            continue;
        }
        if (!pool) { error = "Expected an NPC section"; goto fail; }
        if (!strncmp(line, "mode=", 5) && !pool->count && !mode_set) {
            if (!strcmp(line + 5, "random")) pool->random = true;
            else if (strcmp(line + 5, "sequential")) { error = "Mode must be sequential or random"; goto fail; }
            mode_set = true;
        } else if (!strncmp(line, "name=", 5) && !pool->count && !name_set) {
            const char *name = trim(line + 5);
            if (!*name || strlen(name) > 256) { error = "Name must contain 1 to 256 UTF-8 bytes"; goto fail; }
            pool->name = copy(name);
            if (!pool->name) { error = "Out of memory"; goto fail; }
            name_set = true;
        } else if (*line == '>') {
            char *text = trim(line + 1);
            error = line_error(text);
            if (error) goto fail;
            if (!add_line(pool, text)) { error = "Out of memory"; goto fail; }
        } else { error = "Expected name=, mode=, or a dialogue line starting with >"; goto fail; }
    }
    if (!header || !parsed.count) { error = "The pack has no NPC sections"; goto fail; }
    for (size_t i = 0; i < parsed.count; i++) {
        if (!finish_pool(&parsed.pools[i])) { error = "Empty NPC section, ID collision, or allocation failure"; goto fail; }
    }
    free(buffer);
    *out = parsed;
    return true;
fail:
    if (diagnostic) diagnostic(source, line_number, error);
    free(buffer);
    dnd_free(&parsed);
    return false;
}

static bool same_name(const char *a, const char *b) {
    while (*a && *b) {
        unsigned char x = (unsigned char)*a++, y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y) return false;
    }
    return *a == *b;
}

bool dnd_parse_personal(const char *data, size_t length, const DndLibrary *defaults, DndLibrary *out,
    DndDiagnostic diagnostic) {
    DndLibrary staged = {0};
    char *buffer = NULL;
    size_t characters, line_number = 0;
    const char *error = "File exceeds 16 MiB";
    if (length > 16u * 1024u * 1024u) goto fail;
    error = "Save this file as UTF-8 in Notepad";
    if (!valid_utf8((const unsigned char *)data, length, &characters)) goto fail;
    buffer = malloc(length + 1);
    if (!buffer) { error = "Out of memory"; goto fail; }
    memcpy(buffer, data, length);
    buffer[length] = 0;
    char *cursor = buffer;
    if (length >= 3 && !memcmp(cursor, "\xef\xbb\xbf", 3)) cursor += 3;
    const DndPool *base = NULL;
    DndPool *pool = NULL;
    while (*cursor) {
        line_number++;
        char *line = cursor;
        char *newline = strchr(cursor, '\n');
        if (newline) { *newline = 0; cursor = newline + 1; } else cursor += strlen(cursor);
        line = trim(line);
        if (!*line || *line == '#') continue;
        if (*line == '[') {
            size_t size = strlen(line);
            error = "Use a character heading such as [Valory]";
            if (size < 3 || line[size - 1] != ']') goto fail;
            line[size - 1] = 0;
            char *name = trim(line + 1);
            base = NULL;
            pool = NULL;
            for (size_t i = 0; i < defaults->count; i++) {
                if (same_name(name, defaults->pools[i].name)) {
                    if (base) { error = "Ambiguous character name"; goto fail; }
                    base = &defaults->pools[i];
                }
            }
            if (!base) { error = "Unknown character name; use a heading from the supplied file"; goto fail; }
            for (size_t i = 0; i < staged.count; i++) {
                if (!strcmp(staged.pools[i].guid, base->guid)) pool = &staged.pools[i];
            }
            continue;
        }
        if (!base) { error = "Put this line beneath a character heading such as [Valory]"; goto fail; }
        error = line_error(line);
        if (error) goto fail;
        error = "Out of memory";
        if (!pool) {
            DndPool *grown = realloc(staged.pools, (staged.count + 1) * sizeof *grown);
            if (!grown) goto fail;
            staged.pools = grown;
            pool = &grown[staged.count++];
            *pool = (DndPool){.random = base->random};
            memcpy(pool->guid, base->guid, sizeof pool->guid);
            pool->name = copy(base->name);
            if (!pool->name) goto fail;
            for (size_t i = 0; i < base->count; i++) if (!add_line(pool, base->lines[i])) goto fail;
        }
        if (!add_line(pool, line)) goto fail;
    }
    for (size_t i = 0; i < staged.count; i++) {
        if (!finish_pool(&staged.pools[i])) {
            error = "Could not assign text IDs to this collection";
            goto fail;
        }
    }
    free(buffer);
    *out = staged;
    return true;
fail:
    if (diagnostic) diagnostic("MY_DIALOGUE.txt", line_number, error);
    free(buffer);
    dnd_free(&staged);
    return false;
}
bool dnd_merge(DndLibrary *destination, DndLibrary *incoming) {
    if (!incoming->count) return true;
    if (incoming->count > SIZE_MAX / sizeof(DndPool) - destination->count) return false;
    DndPool *grown = realloc(destination->pools, (destination->count + incoming->count) * sizeof *grown);
    if (!grown) return false;
    destination->pools = grown;
    for (size_t i = 0; i < incoming->count; i++) {
        DndPool *pool = &incoming->pools[i];
        size_t index = 0;
        while (index < destination->count && strcmp(destination->pools[index].guid, pool->guid)) index++;
        if (index < destination->count) free_pool(&destination->pools[index]);
        else destination->count++;
        destination->pools[index] = *pool;
        memset(pool, 0, sizeof *pool);
    }
    dnd_free(incoming);
    return true;
}
