#include <assert.h>
#include <stdio.h>
#include "runtime.c"

static uint8_t fixture[256];
static uint8_t identity[AMBIENT_NPC_SIZE];
static uint16_t counter;
static unsigned written;
static unsigned reject_size;
static uint32_t fixture_session = 1;
static uint8_t client_kind(EmfWorld *world) { (void)world; return EMF_WORLD_CLIENT; }
static uint32_t local_player(void) { return 1; }
static uint32_t session_id(void) { return fixture_session; }
static void discover(EmfWorld *world, EmfEntityCallback callback, void *user) {
    (void)world;
    for (uint32_t i = 1; i <= 40; ++i) callback(fixture_session * 100 + i, user);
}
static void *mock_template(EmfWorld *world, uint32_t hash, uint32_t entity, uint64_t *size) {
    (void)world; (void)entity;
    if (hash == AMBIENT_NPC_HASH) { *size = sizeof identity; return identity; }
    assert(hash == AMBIENT_DIALOG_HASH);
    *size = AMBIENT_DIALOG_SIZE; return fixture;
}
static void *mock_component(EmfWorld *world, uint32_t hash, uint32_t entity, uint64_t *size) {
    (void)world; (void)entity;
    assert(hash == AMBIENT_CACHE_HASH);
    *size = sizeof counter; return &counter;
}
static bool mock_write(void *target, const void *source, uint64_t size) {
    if (size == reject_size) return false;
    written++; memcpy(target, source, (size_t)size); return true;
}
static void mock_log(const char *mod, const char *format, ...) { (void)mod; (void)format; }
static void put(size_t offset, uint32_t value) { memcpy(fixture + offset, &value, 4); }
static void setup(bool random, size_t count) {
    if (states) { dnd_playback_free(states); free(states); }
    free(entities); entities = NULL; entity_count = 0;
    dnd_free(&library);
    library.count = 1; library.pools = calloc(1, sizeof *library.pools); assert(library.pools);
    DndPool *pool = library.pools;
    pool->random = random; pool->count = count;
    pool->ids = malloc(count * sizeof *pool->ids); assert(pool->ids);
    pool->lines = calloc(count, sizeof *pool->lines); assert(pool->lines);
    for (size_t i = 0; i < count; i++) pool->ids[i] = 1000 + (uint32_t)i;
    pool->name = _strdup("Fixture"); assert(pool->name);
    states = calloc(1, sizeof *states); assert(states);
    assert(dnd_playback_init(states, count, 123));
    /* Initialize the exhausted bag too, so a refused refill is byte comparable. */
    memset(states->order, 0, count * sizeof *states->order);
    memset(fixture, 0, sizeof fixture);
    put(72, 56); put(76, 1); /* initLines at 128 */
    put(128 + 44, 52); put(128 + 48, 1); /* one body at 224 */
    fixture[128 + 64] = 1; put(224, pool->ids[0]);
    counter = 18; now_ms = 1000; written = 0; reject_size = 0;
    static EmfApi mock;
    mock.world_kind = client_kind;
    mock.local_player = local_player;
    mock.server_session = session_id;
    mock.for_each_entity = discover;
    mock.get_template_component = mock_template;
    mock.get_component = mock_component;
    mock.write_memory = mock_write; mock.log = mock_log;
    api = &mock;
}
static void refused_retry(void) {
    DndPlayback saved = *states;
    size_t *order = malloc(saved.count * sizeof *order); assert(order);
    memcpy(order, states->order, saved.count * sizeof *order);
    unsigned before = written;
    reject_size = 4; visit(12, NULL);
    assert(written == before && !memcmp(&saved, states, sizeof saved));
    assert(!memcmp(order, states->order, saved.count * sizeof *order));
    reject_size = 0; visit(12, NULL);
    assert(states->changes == saved.changes + 1);
    free(order);
}
static void test_eml_dialogue_path(void) {
    wchar_t path[128];
    assert(dialogue_path_from_eml(
        L"{\"format\":1,\"metadata\":{\"mods\":[]},\"mods\":["
        L"{\"id\":\"dynamic-npc-dialogue\",\"path\":\"C:\\\\stale\",\"state\":\"duplicate\"},"
        L"{\"id\":\"missing\",\"path\":null,\"state\":\"skipped\"},"
        L"{\"path\":\"D:\\\\Kiln Library\\\\\\u5C45\\u6C11\",\"id\":\"dynamic-npc-dialogue\","
        L"\"reason\":null,\"capabilities\":[\"patch\"],\"state\":\"loaded\"}]}",
        path, sizeof path / sizeof *path));
    assert(!wcscmp(path, L"D:\\Kiln Library\\\u5C45\u6C11"));
    assert(!dialogue_path_from_eml(
        L"{\"mods\":[{\"id\":\"dynamic-npc-dialogue\",\"path\":\"C:\\\\old\",\"state\":\"failed\"}]}",
        path, sizeof path / sizeof *path));
    assert(!dialogue_path_from_eml(L"{\"mods\":[{\"id\":", path, sizeof path / sizeof *path));
}

int main(void) {
    test_eml_dialogue_path();
    setup(false, 1001);
    uint8_t before[sizeof fixture]; memcpy(before, fixture, sizeof fixture);
    visit(12, NULL);
    assert(states->started && states->index == 0 && written == 2 && counter == 19);
    memcpy(before + 224, fixture + 224, 4);
    assert(!memcmp(before, fixture, sizeof fixture));
    now_ms += 44999; visit(12, NULL); assert(states->changes == 1);
    now_ms++; refused_retry(); assert(states->index == 1);
    /* Display invalidation can retry independently after a successful text write. */
    now_ms += 45000; reject_size = 2; visit(12, NULL);
    assert(states->index == 2 && entities[0].text != library.pools[0].ids[2]);
    reject_size = 0; visit(12, NULL);
    assert(entities[0].text == library.pools[0].ids[2] && states->changes == 3);
    setup(true, 10); refused_retry();
    for (size_t i = 1; i < 10; i++) { now_ms += 45000; visit(12, NULL); }
    now_ms += 45000; refused_retry(); /* Failed shuffle refill must preserve its array. */
    setup(false, 1); put(224, 123); visit(12, NULL); assert(!written);
    put(224, 1000); put(72, UINT32_MAX); assert(!wakeup_text(fixture));
    put(72, 56); put(76, 129); assert(!wakeup_text(fixture));
    setup(false, 1);
    for (unsigned i = 0; i < 140; i++) visit(i + 1, NULL);
    assert(entity_count == 140 && states->changes == 1);
    setup(false, 3);
    tick(NULL, NULL);
    assert(entity_count == 1 && entities[0].entity == 101);
    tick(NULL, NULL);
    assert(entity_count == 2 && entities[1].entity == 102);
    fixture_session++;
    tick(NULL, NULL);
    assert(entity_count == 1 && entities[0].entity == 201);
    for (size_t i = 1; i < 40; ++i) tick(NULL, NULL);
    assert(entity_count == 40 && entities[39].entity == 240);
    free(pending);
    dnd_playback_free(states); free(states); free(entities); dnd_free(&library);
    puts("PASS runtime adapter: 45-second timing, 1001 lines, refused writes and shuffle refills, cache retry, text-only changes, foreign IDs, blob guards and 140 entities");
    return 0;
}
