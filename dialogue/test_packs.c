#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "packs.h"
#include "playback.h"
#include "load.h"

static unsigned errors;
static void diagnostic(const char *source, size_t line, const char *message) {
    (void)source; (void)line; (void)message; errors++;
}
static const char *header =
    "dynamic-npc-dialogue 1\n[npc 23a61977-ae52-443d-ab6f-23826a2cda5a]\nname=Valory\n";
static void rejected(const char *text) {
    DndLibrary library = {0};
    assert(!dnd_parse(text, strlen(text), "bad", &library, diagnostic));
    assert(!library.count && !library.pools);
}
static void print_library(const DndLibrary *library, bool full) {
    for (size_t i = 0; i < library->count; i++) {
        const DndPool *pool = &library->pools[i];
        printf("%s\t%u\t%zu\t%s\t%u\n", pool->guid, pool->fingerprint, pool->count,
            pool->random ? "random" : "sequential", pool->ids[0]);
        if (full) for (size_t j = 0; j < pool->count; j++) printf("text\t%u\t%s\n", pool->ids[j], pool->lines[j]);
    }
}
static void inspect(const char *file, bool full) {
    FILE *input = fopen(file, "rb"); assert(input);
    assert(!fseek(input, 0, SEEK_END)); long size = ftell(input); assert(size >= 0);
    rewind(input);
    char *bytes = malloc((size_t)size + 1); assert(bytes);
    assert(fread(bytes, 1, (size_t)size, input) == (size_t)size); fclose(input);
    DndLibrary library = {0};
    assert(dnd_parse(bytes, (size_t)size, file, &library, diagnostic));
    print_library(&library, full);
    dnd_free(&library); free(bytes);
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--seed")) {
        return dnd_create_personal_file(L".", diagnostic) ? 0 : 1;
    }
    if (argc == 2 && !strcmp(argv[1], "--library")) {
        DndLibrary library = {0};
        assert(dnd_load_library(L".", &library, diagnostic));
        print_library(&library, true);
        dnd_free(&library);
        return 0;
    }
    if (argc == 2) { inspect(argv[1], false); return 0; }
    if (argc == 3 && !strcmp(argv[1], "--dump")) { inspect(argv[2], true); return 0; }
    for (size_t count = 1; count <= 1001; count += count == 1 ? 9 : count == 10 ? 990 : 1) {
        size_t capacity = count * 40 + strlen(header) + 1;
        char *text = calloc(capacity, 1); assert(text);
        strcpy(text, header);
        for (size_t i = 0; i < count; i++) {
            char line[40]; snprintf(line, sizeof line, "> Dialogue number %zu\n", i + 1); strcat(text, line);
        }
        DndLibrary library = {0};
        assert(dnd_parse(text, strlen(text), "large", &library, diagnostic));
        assert(library.count == 1 && library.pools[0].count == count);
        DndPlayback sequential;
        assert(dnd_playback_init(&sequential, count, 1));
        for (size_t i = 0; i < 3 * count; i++) assert(dnd_next_index(&sequential, false) == i % count);
        dnd_playback_free(&sequential);
        DndPlayback random;
        assert(dnd_playback_init(&random, count, 99));
        size_t previous = SIZE_MAX;
        for (size_t cycle = 0; cycle < 5; cycle++) {
            bool *seen = calloc(count, sizeof *seen); assert(seen);
            for (size_t i = 0; i < count; i++) {
                size_t index = dnd_next_index(&random, true);
                assert(index < count && !seen[index] && (count == 1 || index != previous));
                seen[index] = true; previous = index;
            }
            free(seen);
        }
        dnd_playback_free(&random);
        dnd_free(&library); free(text);
    }
    char text[2048];
    snprintf(text, sizeof text, "\xef\xbb\xbf%s%s", header, "mode=random\r\n> Zoë — café. 你好。 🎵\r\n> A second line.\r\n");
    DndLibrary library = {0};
    assert(dnd_parse(text, strlen(text), "unicode", &library, diagnostic));
    assert(library.pools[0].random && library.pools[0].count == 2);
    uint32_t old = library.pools[0].fingerprint;
    DndLibrary override = {0};
    snprintf(text, sizeof text, "%s> Replacement\n", header);
    assert(dnd_parse(text, strlen(text), "override", &override, diagnostic));
    assert(dnd_merge(&library, &override));
    assert(library.count == 1 && !library.pools[0].random && library.pools[0].count == 1);
    assert(library.pools[0].fingerprint != old);
    dnd_free(&library);
    rejected("dynamic-npc-dialogue 2\n");
    snprintf(text, sizeof text, "%smode=surprise\n> Text\n", header); rejected(text);
    snprintf(text, sizeof text, "%s> Text\nmode=random\n", header); rejected(text);
    snprintf(text, sizeof text, "%s> Text\n[npc 23a61977-ae52-443d-ab6f-23826a2cda5a]\n> duplicate\n", header); rejected(text);
    snprintf(text, sizeof text, "%s> \xc0\xaf\n", header); rejected(text);
    snprintf(text, sizeof text, "%s", header); rejected(text);
    snprintf(text, sizeof text, "%s> <markup>\n", header); rejected(text);
    assert(errors == 7);
    snprintf(text, sizeof text, "%smode=random\n> First\n> Second\n", header);
    assert(dnd_parse(text, strlen(text), "base", &library, diagnostic));
    old = library.pools[0].fingerprint;
    DndLibrary added = {0};
    const char *empty = "[Valory]\n# No dialogue yet.\n";
    assert(dnd_parse_personal(empty, strlen(empty), &library, &added, diagnostic));
    assert(dnd_merge(&library, &added) && !added.count && library.pools[0].fingerprint == old);
    const char *personal = "\xef\xbb\xbf[VALORY]\r\nHello, café!\r\n[Valory]\r\nA second line.";
    assert(dnd_parse_personal(personal, strlen(personal), &library, &added, diagnostic));
    assert(dnd_merge(&library, &added));
    assert(library.pools[0].random && library.pools[0].count == 4);
    assert(!strcmp(library.pools[0].lines[0], "First") && !strcmp(library.pools[0].lines[1], "Second"));
    assert(!strcmp(library.pools[0].lines[2], "Hello, café!") &&
        !strcmp(library.pools[0].lines[3], "A second line."));
    const char *invalid = "[Valory]\nDo not apply this one.\n[Valroy]\nTypo.";
    assert(!dnd_parse_personal(invalid, strlen(invalid), &library, &added, diagnostic));
    assert(!added.count && library.pools[0].count == 4 && errors == 8);
    dnd_free(&library);
    puts("PASS empty personal sections, preserved mode and original order, UTF-8/BOM/CRLF, repeated heading and atomic rejection");
    puts("PASS collections of 1, 10, 1000 and 1001 lines, exact sequential wrap, shuffle coverage, Unicode, overrides and invalid-pack rejection");
    return 0;
}
