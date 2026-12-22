#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Offline tests invoke the REAL module's EMF event callback through a fake API.
 * No game process, ECS memory, disk saves, runtime DLL or input hooks are used. */
static EmfUiCallback callback;
static void *callback_user;
static char hud[5][161];
static uint32_t hud_colors[5];
static unsigned hud_calls;

static EmfUiWidget rows[256];
static char keys[256][49], texts[256][257];
static uint32_t count;
static int opens, closes, dispatches;
static SofUiRequest last;
static char last_key[64];
static bool accept = true;
static unsigned renamed_slot;
static char rename_current[SOF_UI_PRESET_NAME_BYTES];
static uint32_t window_flags;
static bool contains_text(const char*text){for(uint32_t i=0;i<count;i++)if(strstr(texts[i],text))return true;return false;}
static EmfWorld *world = (EmfWorld *)(uintptr_t)0x1234;

static bool record(const EmfWindowDef *def) {
    uint32_t i;
    assert(def->size == sizeof(*def));
    assert(def->widget_size == sizeof(EmfUiWidget));
    assert(def->count <= 256);
    assert(def->world_kind == EMF_WORLD_SERVER);
    assert(def->place == EMF_UI_PLACE_CENTRE && def->width == 46.0f && (!strcmp(def->title, "Resident Controls") || !strcmp(def->title, "Musician's Chair")));
    count = def->count;
    window_flags = def->flags;
    for (i = 0; i < count; ++i) {
        rows[i] = def->widgets[i];
        snprintf(keys[i], sizeof(keys[i]), "%s", rows[i].key ? rows[i].key : "");
        snprintf(texts[i], sizeof(texts[i]), "%s", rows[i].text ? rows[i].text : "");
        rows[i].key = keys[i]; rows[i].text = texts[i];
    }
    return true;
}
static bool open_window(const EmfWindowDef *def) {
    ++opens; callback = def->cb; callback_user = def->user; return record(def);
}
static bool update_window(const EmfWindowDef *def) { return record(def); }
static bool close_window(const char *id) { assert(!strcmp(id, "staffonlyfans.menu")); ++closes; return true; }
static bool set_hud(const char *id, const char *text, uint32_t place, uint32_t rgba) {
    unsigned index = 99;
    assert(sscanf(id, "resident_controls.hint.%u", &index) == 1 && index < 5);
    assert(place == EMF_HUD_BOTTOM_LEFT && strlen(text) <= 160);
    snprintf(hud[index], sizeof(hud[index]), "%s", text);
    hud_colors[index] = rgba;
    ++hud_calls;
    return true;
}
static bool dispatch(EmfWorld *w, const SofUiRequest *request, void *user) {
    assert(w == world); assert(user == (void *)(uintptr_t)42);
    ++dispatches; last = *request;
    snprintf(last_key, sizeof(last_key), "%s", request->key);
    last.key = last_key; return accept;
}
static const char *status(void *user) { (void)user; return "Host feedback"; }
static bool rename_prompt(unsigned slot, const char *current, void *user) {
    assert(user == (void *)(uintptr_t)42);
    renamed_slot = slot;
    snprintf(rename_current, sizeof rename_current, "%s", current);
    return true;
}
static int find(const char *key) {
    uint32_t i;
    for (i = 0; i < count; ++i) if (!strcmp(rows[i].key, key)) return (int)i;
    return -1;
}
static void confirmation_key(char key[49]) {
    for (uint32_t i = 0; i < count; ++i) {
        if (strncmp(keys[i], "scene.confirm.", 14)) continue;
        snprintf(key, 49, "%s", keys[i]);
        return;
    }
    assert(0 && "Missing confirmation button");
}
static void click(const char *key) {
    EmfUiEvent event;
    memset(&event, 0, sizeof(event)); event.size = sizeof(event);
    event.kind = EMF_UI_CLICK; event.key = key;
    callback(world, &event, callback_user);
}

static int wardrobe_button(void) {
    int button = -1;
    for (uint32_t i = 0; i < count; ++i) if (!strncmp(keys[i], "wardrobe.", 9)) {
        assert(button == -1 && rows[i].type == EMF_UI_BUTTON);
        button = (int)i;
    }
    return button;
}

static void test_wardrobe(void) {
    const uint32_t hannah = 3865858997u, hugo = 210448717u;
    const SofUiResident roster[] = {{hannah,"Hannah Reed","Free",false},{hugo,"Hugo Vanderhall","Free",false}};
    char status_line[] = "Hannah wears her own outfit.";
    SofUiSummary s = {.session=500, .controls_enabled=true, .residents=roster, .resident_count=2,
                      .wardrobe_status=status_line};
    sof_ui_update(world,hannah,&s);
    assert(sof_ui_toggle(world) && wardrobe_button()<0 && !contains_text("Hannah wears"));
    s.wardrobe_supported=true;
    sof_ui_update(world,hannah,&s);
    int button=wardrobe_button();
    assert(button>=0 && !strncmp(keys[button],"wardrobe.link.",14));
    assert(contains_text("Appearance only.") && contains_text("Items stay on the armour mannequin."));
    assert(contains_text("3 m of a single dressed mannequin") && contains_text("Wear nearby mannequin's outfit"));
    char wear[49], clear[49];
    strcpy(wear,keys[button]);
    status_line[0]='X'; click("view.residents");
    assert(contains_text("Hannah wears her own outfit.")); /* host strings are borrowed */
    int n=dispatches;
    click("npc.210448717");
    assert(dispatches==n+1 && last.action==SOF_UI_SELECT && last.npc_id==hugo);
    assert(wardrobe_button()<0 && !contains_text("Hannah wears"));
    click(wear); s.wardrobe_status=NULL; sof_ui_update(world,hugo,&s); click(wear);
    assert(dispatches==n+1 && wardrobe_button()>=0);
    sof_ui_update(world,hannah,&s); click(wear); assert(dispatches==n+1);
    strcpy(wear,keys[wardrobe_button()]);
    sof_ui_update(world,hannah,&s); click(wear); click(wear);
    assert(dispatches==n+2 && last.action==SOF_UI_WARDROBE_LINK && last.npc_id==hannah);
    s.wardrobe_linked=true; s.wardrobe_status="Hannah wears the mannequin outfit.";
    sof_ui_update(world,hannah,&s);
    button=wardrobe_button(); assert(button>=0 && !strncmp(keys[button],"wardrobe.clear.",15));
    assert(contains_text("Restore normal outfit") && !contains_text("Wear nearby") && !contains_text("3 m of"));
    strcpy(clear,keys[button]); click(wear);
    assert(dispatches==n+2);
    s.controls_enabled=false; sof_ui_update(world,hannah,&s);
    assert(rows[wardrobe_button()].flags & EMF_UI_DISABLED); click(keys[wardrobe_button()]);
    s.controls_enabled=true; s.party_active=true; sof_ui_update(world,hannah,&s);
    assert(rows[wardrobe_button()].flags & EMF_UI_DISABLED); click(keys[wardrobe_button()]);
    s.party_active=false; s.festival_show=true; sof_ui_update(world,hannah,&s);
    assert(rows[wardrobe_button()].flags & EMF_UI_DISABLED); click(keys[wardrobe_button()]);
    s.festival_show=false; s.wardrobe_busy=true; sof_ui_update(world,hannah,&s);
    assert(rows[wardrobe_button()].flags & EMF_UI_DISABLED); click(keys[wardrobe_button()]);
    s.wardrobe_busy=false; sof_ui_update(world,hannah,&s); click(clear);
    assert(dispatches==n+2);
    strcpy(clear,keys[wardrobe_button()]);
    sof_ui_close(); assert(sof_ui_toggle(world)); click(clear); assert(dispatches==n+2);
    strcpy(clear,keys[wardrobe_button()]);
    ++s.session; sof_ui_update(world,hannah,&s);
    assert(!sof_ui_is_open() && sof_ui_toggle(world)); click(clear); assert(dispatches==n+2);
    strcpy(clear,keys[wardrobe_button()]); click(clear); click(clear);
    assert(dispatches==n+3 && last.action==SOF_UI_WARDROBE_CLEAR && last.npc_id==hannah);
    sof_ui_update(world,0,&s); assert(wardrobe_button()<0);
    sof_ui_update(world,123,&s); assert(wardrobe_button()<0);
    s.wardrobe_supported=false; sof_ui_update(world,hannah,&s);
    assert(wardrobe_button()<0 && !contains_text("mannequin"));
    sof_ui_close();
}

int main(void) {
    EmfApi api;
    SofUiHost host;
    SofUiSummary summary;
    SofUiResident residents[] = {{7,"Gabrielle","Seated",true},{9,"Oswald","Free",false}};
    SofUiScene scenes[] = {{"banquet","Banquet",2},{"workday","Workday",1}};
    EmfUiCallback stale_callback;
    void *stale_user;
    EmfUiEvent event;
    int n;
    memset(&api, 0, sizeof(api)); api.size = sizeof(api);
    api.window_open = open_window; api.window_update = update_window; api.window_close = close_window;
    api.hud_set = set_hud;

    memset(&host, 0, sizeof(host)); host.user = (void *)(uintptr_t)42;
    host.dispatch = dispatch; host.status = status;
    host.rename_prompt = rename_prompt;
    assert(sof_ui_init(&api, &host));

    assert(!sof_ui_toggle(world)); /* no bound host snapshot */
    memset(&summary, 0, sizeof(summary)); summary.session = 1;
    summary.world_label = "LOCAL8 the disposable test world"; summary.status = "Native runtime ready";
    summary.controls_enabled = true;
    summary.capabilities = SOF_UI_CAP_SEAT | SOF_UI_CAP_RELEASE | SOF_UI_CAP_SCENES |
                           SOF_UI_CAP_DIALOGUE | SOF_UI_CAP_SCHEDULES;
    summary.residents = residents; summary.resident_count = 2;
    summary.scenes = scenes; summary.scene_count = 2;
    summary.recall_key = "banquet";
    summary.recall_status = "Recall: 1 seated, 0 skipped for bedtime, 1 unsuccessful";
    sof_ui_update(world, 7, &summary);
    assert(sof_ui_toggle(world) && sof_ui_is_open() && opens == 1);
    assert(window_flags==0); /* stock core remains unchanged */
    assert(find("gather") == -1 && find("follow") == -1); /* research-only features hidden */
    assert(find("seat") >= 0 && !(rows[find("seat")].flags & EMF_UI_DISABLED));
    assert(find("npc.9") == -1 && find("dialogue.say") == -1 && count <= 30);
    assert(rows[0].type == EMF_UI_HEADING && contains_text("Chair controls are active"));
    assert(contains_text("Chair search range  /  25 m from you"));
    assert(find("scene.recall") >= 0 && find("release.all") >= 0);
    assert(!contains_text("chair assignments") && !contains_text("1 unsuccessful"));
    assert(find("recall.range.10") >= 0 && (rows[find("recall.range.25")].flags & EMF_UI_SELECTED));
    assert(find("recall.range.50") == -1);
    n=dispatches;click("recall.range.50");assert(dispatches == n);
    n=dispatches;click("recall.range.30");assert(dispatches == n);
    assert(!contains_text("1 unsuccessful"));
    n=dispatches;click("view.residents");assert(dispatches == n && find("npc.9") >= 0);
    assert(find("@banquet") >= 0);
    click("npc.9"); assert(last.action == SOF_UI_SELECT && last.npc_id == 9);
    click("seat"); assert(last.action == SOF_UI_SEAT_AT_TARGET && last.npc_id == 9);
    click("release"); assert(last.action == SOF_UI_RELEASE && last.npc_id == 9);
    click("release.all"); assert(last.action == SOF_UI_RELEASE_ALL);
    char confirm[49], old_confirm[49];
    n=dispatches; click("@workday"); click("scene.capture");
    assert(dispatches == n && contains_text("Replace Workday") && find("scene.cancel") >= 0);
    confirmation_key(confirm); click(confirm);
    assert(!contains_text("1 unsuccessful")); /* feedback is for the arrangement recalled */
    assert(last.action == SOF_UI_SCENE_CAPTURE && !strcmp(last.key, "workday"));
    assert(contains_text("Replace seating"));
    click("scene.save_seat");
    assert(last.action == SOF_UI_SCENE_SAVE_SEAT && last.npc_id == 9 && !strcmp(last.key, "workday"));
    click("scene.recall"); assert(last.action == SOF_UI_SCENE_RECALL && !strcmp(last.key, "workday"));
    n=dispatches;click("view.details");assert(dispatches == n && find("dialogue.say") >= 0);
    click("dialogue.say"); assert(last.action == SOF_UI_DIALOGUE_TRIGGER && !strcmp(last.key, "idle"));
    click("dialogue.reload"); assert(last.action == SOF_UI_DIALOGUE_RELOAD);
    assert(contains_text("Daily seating is off") && contains_text("Use saved schedule"));
    click("schedule.toggle"); assert(last.action == SOF_UI_SET_SCHEDULES && last.enabled);
    click("schedule.toggle"); assert(last.enabled); /* queued request cannot fake applied state */
    summary.schedules_enabled = true;
    sof_ui_update(world, 9, &summary); click("schedule.toggle"); assert(!last.enabled);
    assert(contains_text("Daily seating is active") && contains_text("Stop using schedule"));
    /* Reordered scene rows retain their semantic IDs, not their old indexes. */
    scenes[0].id = "workday"; scenes[1].id = "banquet";
    sof_ui_update(world, 9, &summary); click("@banquet"); click("scene.recall");
    assert(!strcmp(last.key, "banquet"));
    n = dispatches;
    click("npc.999"); click("npc.42949672960"); click("gather"); click("@removed");
    assert(dispatches == n); /* stale/forged keys cannot dispatch absent capabilities */
    summary.controls_enabled = false;
    sof_ui_update(world, 9, &summary); click("release.all"); assert(dispatches == n);
    assert(rows[find("release.all")].flags & EMF_UI_DISABLED);
    summary.controls_enabled = true; summary.scene_count = 0;
    sof_ui_update(world, 0, &summary);
    assert(rows[find("seat")].flags & EMF_UI_DISABLED);
    assert(rows[find("scene.recall")].flags & EMF_UI_DISABLED);
    assert(find("scene.save_seat") == -1);
    click("seat"); assert(dispatches == n);
    click("scene.capture"); assert(!strcmp(last.key, "quick"));
    /* Arming is explicitly allowed while ordinary controls are disabled, only
     * when the host reports a verified eligible world/build. Never self-enables. */
    summary.capabilities |= SOF_UI_CAP_ARM;
    summary.controls_enabled = false; summary.arm_available = true; summary.armed = false;
    sof_ui_update(world, 7, &summary); click("arm.toggle");
    assert(last.action == SOF_UI_SET_ARMED && last.enabled);
    click("arm.toggle"); assert(last.enabled); /* no optimistic applied state */
    summary.arm_available = false;
    sof_ui_update(world, 7, &summary); n = dispatches; click("arm.toggle");
    assert(dispatches == n && (rows[find("arm.toggle")].flags & EMF_UI_DISABLED));
    summary.armed = true;
    sof_ui_update(world, 7, &summary); click("arm.toggle");
    assert(last.action == SOF_UI_SET_ARMED && !last.enabled); /* disarm remains possible */
    summary.capabilities &= ~SOF_UI_CAP_DIALOGUE;
    sof_ui_update(world, 7, &summary);
    assert(find("dialogue.say") == -1 && find("dialogue.reload") == -1);
    summary.controls_enabled = true;
    sof_ui_update(world, 7, &summary);
    stale_callback = callback; stale_user = callback_user;
    summary.session = 2; sof_ui_update(world, 7, &summary);
    assert(!sof_ui_is_open() && closes == 1);
    assert(sof_ui_toggle(world));
    memset(&event, 0, sizeof(event)); event.kind = EMF_UI_CLICK; event.key = "release.all";
    n = dispatches; stale_callback(world, &event, stale_user); assert(dispatches == n);
    event.kind = EMF_UI_CLOSED; event.flags = EMF_UI_NO_WORLD;
    stale_callback(NULL, &event, stale_user); assert(sof_ui_is_open());
    callback(NULL, &event, callback_user); assert(!sof_ui_is_open());
    sof_ui_update(NULL, 0, NULL); assert(!sof_ui_toggle(world));
    summary.controls_enabled = true; summary.armed = true; summary.arm_available = true;
    sof_ui_update(world, 7, &summary);
    SofUiHint hint = {.visible=true,.enabled=true,.resident_name="Valory",.state="Seated",.chair="Valory - assigned chair"};
    n = dispatches; int old_opens = opens;
    sof_ui_hint(&hint);
    assert(strstr(hud[0], "Valory - Seated") && strstr(hud[1], "[F7]") && strstr(hud[1], "Seat"));
    for(unsigned i=0;i<5;i++)assert(!strstr(hud[i],"Only Staff Fans"));
    assert(strstr(hud[2], "[F6]") && strstr(hud[2], "Release") && strstr(hud[3], "[F8]"));
    assert(!strcmp(hud[4], "Valory - assigned chair"));
    assert(dispatches == n && opens == old_opens); /* passive hints never take input or command residents */
    unsigned previous_calls = hud_calls;
    sof_ui_hint(&hint); assert(hud_calls == previous_calls); /* no every-tick redraw */
    hint.enabled = false; sof_ui_hint(&hint);
    assert(strstr(hud[4], "Controls paused") && hud_colors[1] != hud_colors[3]);
    hint.warning = true; sof_ui_hint(&hint); assert(hud_colors[0] != hud_colors[3]);
    assert(sof_ui_toggle(world));
    for (unsigned i=0;i<5;i++) assert(!*hud[i]); /* advanced temporarily hides compact hints */
    sof_ui_hint(&hint); for (unsigned i=0;i<5;i++) assert(!*hud[i]);
    assert(find("seat") >= 0 && find("scene.recall") >= 0 && find("release.all") >= 0);
    sof_ui_close();
    hint.enabled = true; hint.warning = false; sof_ui_hint(&hint);
    ++summary.session; sof_ui_update(world, 7, &summary);
    for (unsigned i=0;i<5;i++) assert(!*hud[i]); /* no hint survives a session transition */
    hint.visible = false; sof_ui_hint(&hint); assert(!*hud[0]);
    summary.capabilities |= SOF_UI_CAP_MUSIC;
    summary.music_artist = "Valory"; summary.music_ready = summary.music_playing = false;
    char first_title[]="Lute tune 01";
    SofUiSong songs[]={{"lute-01",first_title,25000},{"lute-09","Lute tune 09 (default)",31509}};
    summary.songs=songs;summary.song_count=2;summary.music_default_id="lute-09";
    sof_ui_update(world,7,&summary);assert(sof_ui_toggle(world));
    assert(find("music.play")>=0&&find("music.stop")>=0&&contains_text("Seat Valory"));
    assert(contains_text("Selected: Lute tune 09 (default) - 0:32")&&find("song.lute-01")==-1);
    n=dispatches;click("music.play");click("music.stop");assert(dispatches==n);
    summary.music_ready=true;sof_ui_update(world,7,&summary);click("music.play");assert(last.action==SOF_UI_MUSIC_START&&!strcmp(last.key,"lute-09"));
    assert(rows[find("music.stop")].flags&EMF_UI_DISABLED); /* accepted command is not proof of playing */
    n=dispatches;click("music.choose");assert(find("song.lute-01")>=0);
    assert(find("music.play")<find("music.choose")&&find("music.stop")<find("song.lute-01")); /* expanding the list never pushes Stop below its rows */
    first_title[0]='X';click("song.lute-01");
    assert(dispatches==n&&contains_text("Selected: Lute tune 01 - 0:25")); /* copied strings, selection never auto-plays */
    click("song.../other");assert(dispatches==n);click("music.play");assert(last.action==SOF_UI_MUSIC_START&&!strcmp(last.key,"lute-01"));
    first_title[0]='L';summary.music_playing=true;summary.music_now_playing="Lute tune 09 (default)";sof_ui_update(world,7,&summary);
    assert(contains_text("Valory is playing Lute tune 09")&&contains_text("Selected: Lute tune 01"));
    click("music.repeat");assert(last.action==SOF_UI_MUSIC_REPEAT&&last.enabled);
    summary.repeat_song=true;sof_ui_update(world,7,&summary);
    assert(contains_text("Song repeats.") && contains_text("Play once"));
    click("music.repeat");assert(last.action==SOF_UI_MUSIC_REPEAT&&!last.enabled);
    click("music.stop");assert(last.action==SOF_UI_MUSIC_STOP);
    summary.songs=songs+1;summary.song_count=1;sof_ui_update(world,7,&summary);
    click("music.play");assert(!strcmp(last.key,"lute-09")); /* removed selection falls back to available default */
    summary.songs=NULL;summary.song_count=0;sof_ui_update(world,7,&summary);n=dispatches;
    assert(contains_text("No lute songs are installed."));click("music.play");assert(dispatches==n);
    click("music.stop");assert(dispatches==n+1&&last.action==SOF_UI_MUSIC_STOP);
    summary.songs=songs;summary.song_count=2;sof_ui_update(world,7,&summary);
    summary.controls_enabled=false;summary.armed=false;sof_ui_update(world,7,&summary);
    assert(contains_text("Chair controls are off") && contains_text("Turn on chair controls"));
    n=dispatches;click("music.play");assert(dispatches==n);
    click("music.stop");assert(dispatches==n+1&&last.action==SOF_UI_MUSIC_STOP); /* emergency stop stays usable */
    summary.capabilities&=~SOF_UI_CAP_MUSIC;sof_ui_update(world,7,&summary);n=dispatches;
    assert(find("music.play")==-1&&find("music.stop")==-1);click("music.play");click("music.stop");click("song.lute-01");assert(dispatches==n);
    summary.controls_enabled=true;summary.armed=true;sof_ui_close();
    host.window_features=SOF_UI_WINDOW_COMPACT|SOF_UI_WINDOW_STAFF_INPUT;
    assert(sof_ui_init(&api,&host));sof_ui_update(world,7,&summary);assert(sof_ui_toggle(world));
    assert(window_flags==(SOF_UI_WINDOW_COMPACT|SOF_UI_WINDOW_STAFF_INPUT));
    sof_ui_update(world,0,&summary); /* keep routing available even after selection is cleared */
    assert(window_flags==(SOF_UI_WINDOW_COMPACT|SOF_UI_WINDOW_STAFF_INPUT));
    sof_ui_update(NULL,0,NULL);assert(!sof_ui_is_open());
    host.window_features=0;
    api.hud_set = NULL; assert(sof_ui_init(&api, &host)); sof_ui_hint(&hint); /* optional API degrades quietly */
    /* Older EMF still gets a usable text-only manager, without reading v26 fields. */

    api.size=(uint32_t)offsetof(EmfApi,image_load);
    assert(sof_ui_init(&api,&host));
    sof_ui_update(world,7,&summary);assert(sof_ui_toggle(world));
    assert(rows[0].type == EMF_UI_HEADING && find("scene.recall") >= 0);
    summary.capabilities|=SOF_UI_CAP_VISITS|SOF_UI_CAP_AUTO_SEAT;
    SofUiGuest guests[]={{7,"Valory",true,true},{9,"Oswald",true,false}};
    summary.guests=guests;summary.guest_count=2;summary.guest_list_valid=true;
    summary.visit_recovery="Pending returns (1). Valory: resident unavailable.";
    sof_ui_update(world,7,&summary);
    assert(!contains_text(summary.visit_recovery));
    click("view.details"); assert(contains_text(summary.visit_recovery));
    assert(contains_text("Guests follow normal bedtimes.")&&contains_text("Let invited guests stay up"));
    click("scene.bedtimes");assert(last.action==SOF_UI_GATHERING_BEDTIME&&last.enabled);
    summary.ignore_bedtimes=true;sof_ui_update(world,7,&summary);
    assert(contains_text("Invited guests can stay up.")&&contains_text("Use normal bedtimes"));
    summary.capabilities|=SOF_UI_CAP_PARTY;sof_ui_update(world,7,&summary);
    assert(contains_text("No Musician's Chair Detected"));
    assert(find("band.open")<0 && find("music.play")<0 && find("chair.open")<0);
    summary.musician_chair=83;sof_ui_update(world,7,&summary);
    assert(find("chair.open")>=0);click("chair.open");assert(find("party.start")<0);
    summary.controls_enabled=false;summary.armed=false;summary.arm_available=true;
    summary.capabilities|=SOF_UI_CAP_MUSIC;summary.songs=songs;summary.song_count=2;
    sof_ui_update(world,7,&summary);click("chair.solo");
    assert(last.action==SOF_UI_CHAIR_SOLO&&last.chair_entity==83);
    summary.controls_enabled=true;summary.armed=true;sof_ui_update(world,7,&summary);
    /* The five fixed parts and Festival share this panel. The old mutable
     * instrument picker is gone. An active or closing show cannot restart. */
    click("band.open");
    assert(contains_text("Lute - Valory") && contains_text("Flute - Hannah Reed"));
    assert(contains_text("Handpan - Hugo Vanderhall") && contains_text("Hand drum - Marianne Reed"));
    assert(contains_text("Harp - Lady Leclair") && find("band.slot.2")<0);
    n=dispatches;click("chair.festival");assert(dispatches==n); /* just two songs */
    SofUiSong concert[16];
    char ids[15][16];
    for (unsigned i=0;i<15;i++) {
        snprintf(ids[i], sizeof ids[i], "lute-%02u", i+1);
        concert[i]=(SofUiSong){ids[i],i==14?"The Crown":"Lute",29235};
    }
    summary.songs=concert;summary.song_count=14;sof_ui_update(world,7,&summary);
    assert(contains_text("Prepare the Festival music first"));
    click("chair.festival");assert(dispatches==n);
    summary.song_count=15;sof_ui_update(world,7,&summary);
    assert(!contains_text("Prepare the Festival music first"));
    click("chair.festival");
    assert(dispatches==n+1 && last.action==SOF_UI_FESTIVAL_SHOW && last.chair_entity==83);
    concert[15]=(SofUiSong){"lute-16","The Borrowed Stars",60000};
    summary.song_count=16;sof_ui_update(world,7,&summary);
    click("chair.festival");
    assert(dispatches==n+2 && last.action==SOF_UI_FESTIVAL_SHOW && last.chair_entity==83);
    summary.festival_show=summary.party_active=summary.band_only=true;
    summary.party_status="Audience 8 invited, 3 seated, 2 socializing. Song cheers 1.";
    sof_ui_update(world,7,&summary);
    assert(contains_text("Song cheers 1.") && contains_text("return after the show"));
    assert(contains_text("Invited guests can stay up.") && contains_text("Use normal bedtimes"));
    click("scene.bedtimes");assert(last.action==SOF_UI_GATHERING_BEDTIME&&!last.enabled);
    n=dispatches;click("chair.festival");click("chair.band");assert(dispatches==n);
    summary.party_status="Final applause. Song cheers 15 of 15.";
    sof_ui_update(world,7,&summary);
    assert(contains_text("Final applause."));
    click("chair.festival");assert(dispatches==n);
    assert(contains_text("End Festival"));
    click("party.end");assert(dispatches==n+1 && last.action==SOF_UI_PARTY_END);
    summary.party_status=NULL;summary.festival_show=summary.party_active=summary.band_only=false;
    summary.songs=songs;summary.song_count=2;
    summary.musician_chair=0;sof_ui_update(world,7,&summary);
    assert(find("band.open")<0 && find("music.play")>=0 && contains_text("No Musician's Chair Detected"));
    summary.capabilities &= ~SOF_UI_CAP_PARTY;sof_ui_update(world,7,&summary);
    click("scene.bedtimes");assert(last.action==SOF_UI_GATHERING_BEDTIME&&!last.enabled);
    summary.visit_recovery=NULL;
    sof_ui_update(world,7,&summary);
    assert(!contains_text("resident unavailable"));
    click("visit.here");assert(last.action==SOF_UI_VISIT_HERE&&last.npc_id==7);
    click("visit.return");assert(last.action==SOF_UI_RETURN_GUEST&&last.npc_id==7);
    assert(find("guest.9")==-1);
    click("view.guests");assert(find("scene.auto_seat")<find("guest.7"));
    assert(contains_text("Oswald (Away)"));
    click("guest.9");assert(last.action==SOF_UI_SET_AUTO_GUEST&&last.npc_id==9&&!last.enabled);
    click("guests.clear");assert(last.action==SOF_UI_SET_AUTO_GUEST&&!last.npc_id&&!last.enabled);
    guests[0].included=guests[1].included=false;sof_ui_update(world,7,&summary);
    n=dispatches;click("scene.auto_seat");assert(dispatches==n&&sof_ui_is_open());
    click("guests.all");assert(last.action==SOF_UI_SET_AUTO_GUEST&&!last.npc_id&&last.enabled);
    guests[0].included=guests[1].included=true;sof_ui_update(world,7,&summary);
    n=dispatches;click("scene.auto_update");assert(dispatches==n&&sof_ui_is_open());
    click("scene.auto_seat");assert(last.action==SOF_UI_AUTO_SEAT&&!*last.key&&!sof_ui_is_open());
    SofUiScene venues[]={{"auto-banquet","Auto Banquet",2},{"auto-banquet-1","Auto Banquet 1",1}};
    summary.scenes=venues;summary.scene_count=2;sof_ui_update(world,7,&summary);
    assert(sof_ui_toggle(world)&&find("scene.auto_update")>=0);
    click("@auto-banquet-1");click("scene.auto_update");
    assert(last.action==SOF_UI_AUTO_SEAT&&!strcmp(last.key,"auto-banquet-1")&&!sof_ui_is_open());
    /* Every numbered slot is directly selectable and survives a title change. */
    SofUiScene presets[SOF_UI_PRESET_COUNT];
    char preset_ids[SOF_UI_PRESET_COUNT][16], preset_names[SOF_UI_PRESET_COUNT][24];
    for (unsigned i = 0; i < SOF_UI_PRESET_COUNT; ++i) {
        snprintf(preset_ids[i],sizeof preset_ids[i],"preset-%u",i + 1);
        snprintf(preset_names[i],sizeof preset_names[i],"Preset %u",i + 1);
        presets[i] = (SofUiScene){preset_ids[i],preset_names[i],0};
    }
    summary.presets = presets;
    summary.preset_count = SOF_UI_PRESET_COUNT;
    ++summary.session;
    sof_ui_update(world,7,&summary);
    assert(sof_ui_toggle(world));
    for (unsigned i = 0; i < SOF_UI_PRESET_COUNT; ++i) {
        char key[24], number[40];
        snprintf(key,sizeof key,"@preset-%u",i + 1);
        snprintf(number,sizeof number,"Preset %u (Empty)",i + 1);
        assert(find(key) >= 0 && rows[find(key)].type == EMF_UI_ROW);
        assert(find(key) >= 0 && !strcmp(texts[find(key)],number));
    }
    assert(find("release.all") < find("@preset-1") && find("@auto-banquet") == -1);
    click("@preset-10");
    assert(rows[find("@preset-10")].flags & EMF_UI_SELECTED);
    assert(rows[find("scene.recall")].flags & EMF_UI_DISABLED);
    click("scene.capture");
    assert(last.action == SOF_UI_SCENE_CAPTURE && !strcmp(last.key,"preset-10"));
    n=dispatches; click("preset.rename");
    assert(renamed_slot == 10 && !strcmp(rename_current,"Preset 10") && n == dispatches && sof_ui_is_open());
    presets[9].name = "Council";
    presets[9].assignment_count = 2;
    sof_ui_update(world,7,&summary);
    assert(!strcmp(texts[find("@preset-10")],"Preset 10 - Council (2 seats)"));
    assert(contains_text("Load preset 10") && contains_text("Preview seating for preset 10"));
    assert(contains_text("Choose guests (2)") && contains_text("F9 seats and saves"));
    /* Replace must name this layout and survive only unchanged snapshots. */
    n=dispatches;
    click("scene.capture"); confirmation_key(old_confirm);
    click("scene.capture"); click("scene.cancel"); click(old_confirm);
    assert(dispatches == n && find("scene.cancel") == -1);
    click("scene.capture"); confirmation_key(confirm);
    click(old_confirm); assert(dispatches == n && find("scene.cancel") >= 0);
    sof_ui_update(world,7,&summary); click(confirm); click(confirm);
    assert(dispatches == n+1 && last.action == SOF_UI_SCENE_CAPTURE && !strcmp(last.key,"preset-10"));
    n=dispatches;
    click("scene.capture"); confirmation_key(confirm); click("@preset-2"); click(confirm);
    assert(dispatches == n && find("scene.cancel") == -1);
    click("@preset-10"); click("scene.capture"); confirmation_key(confirm);
    presets[9].assignment_count = 1;
    sof_ui_update(world,7,&summary); click(confirm);
    assert(dispatches == n && contains_text("Council (1 seat)") && find("scene.cancel") == -1);
    click("scene.capture"); confirmation_key(confirm); presets[9].name = "Market";
    sof_ui_update(world,7,&summary); click(confirm);
    assert(dispatches == n && find("scene.cancel") == -1);
    click("scene.capture"); confirmation_key(confirm); sof_ui_close();
    assert(sof_ui_toggle(world)); click(confirm);
    assert(dispatches == n && find("scene.cancel") == -1);
    click("scene.capture"); confirmation_key(confirm);
    ++summary.session; sof_ui_update(world,7,&summary); assert(!sof_ui_is_open());
    assert(sof_ui_toggle(world)); click("@preset-10"); click(confirm);
    assert(dispatches == n && find("scene.cancel") == -1);
    /* A running Festival may have temporary chairs. No capture, switch or preview. */
    click("scene.capture"); confirmation_key(confirm);
    summary.capabilities |= SOF_UI_CAP_PARTY;
    summary.festival_show = summary.party_active = summary.band_only = true;
    sof_ui_update(world,7,&summary); click(confirm);
    assert(contains_text("return after the show") && find("scene.cancel") == -1);
    click("scene.capture"); click("scene.save_seat"); click("scene.recall"); click("scene.auto_update");
    assert(sof_ui_is_open() && dispatches == n && (rows[find("scene.capture")].flags & EMF_UI_DISABLED));
    summary.festival_show = summary.party_active = summary.band_only = false;
    summary.capabilities &= ~SOF_UI_CAP_PARTY;
    sof_ui_update(world,7,&summary); click(confirm); assert(dispatches == n);
    click("scene.recall");
    assert(last.action == SOF_UI_SCENE_RECALL && !strcmp(last.key,"preset-10"));
    summary.recall_key = "preset-10";
    summary.recall_short = "Seated 1  /  Unavailable 1";
    sof_ui_update(world,7,&summary);
    assert(contains_text(summary.recall_short));
    summary.controls_enabled = false;
    sof_ui_update(world,7,&summary);
    assert(rows[find("scene.recall")].flags & EMF_UI_DISABLED);
    assert(rows[find("scene.auto_update")].flags & EMF_UI_DISABLED);
    assert(rows[find("recall.range.25")].flags & EMF_UI_DISABLED);
    n=dispatches; click("scene.auto_update"); click("scene.recall"); assert(n == dispatches);
    click("@preset-3"); click("preset.rename"); assert(renamed_slot == 3);
    assert(!contains_text(summary.recall_short));
    summary.controls_enabled = true;
    sof_ui_update(world,7,&summary);
    click("@preset-10");
    click("scene.auto_update");
    assert(last.action == SOF_UI_AUTO_SEAT && !strcmp(last.key,"preset-10") && !sof_ui_is_open());
    for (unsigned i = 0; i < 5; ++i) {
        assert(sof_ui_toggle(world) && sof_ui_is_open());
        assert(sof_ui_toggle(world) && !sof_ui_is_open());
    }
    /* Maximum roster and legacy scene lists must leave room for every
     * numbered layout, confirmation, detailed controls and the close button. */
    SofUiResident full_roster[SOF_UI_MAX_RESIDENTS];
    SofUiGuest full_guests[SOF_UI_MAX_RESIDENTS];
    SofUiScene legacy[SOF_UI_MAX_SCENES];
    char legacy_ids[SOF_UI_MAX_SCENES][24];
    for (unsigned i=0; i<SOF_UI_MAX_RESIDENTS; ++i) {
        full_roster[i]=(SofUiResident){i+1,"Resident","Free",false};
        full_guests[i]=(SofUiGuest){i+1,"Resident",true,true};
    }
    for (unsigned i=0; i<SOF_UI_MAX_SCENES; ++i) {
        snprintf(legacy_ids[i],sizeof legacy_ids[i],"legacy-%u",i+1);
        legacy[i]=(SofUiScene){legacy_ids[i],"Earlier gathering",1};
    }
    summary.residents=full_roster; summary.resident_count=SOF_UI_MAX_RESIDENTS;
    summary.guests=full_guests; summary.guest_count=SOF_UI_MAX_RESIDENTS;
    summary.scenes=legacy; summary.scene_count=SOF_UI_MAX_SCENES;
    summary.capabilities|=SOF_UI_CAP_MUSIC|SOF_UI_CAP_DIALOGUE;
    ++summary.session; sof_ui_update(world,7,&summary);
    assert(sof_ui_toggle(world));
    click("view.details"); click("view.legacy"); click("music.choose"); click("view.guests");
    assert(find("guest.64")>=0 && find("@legacy-24")>=0 && find("@preset-10")>=0);
    click("view.residents"); click("@preset-10"); click("scene.capture");
    assert(find("npc.64")>=0 && find("guest.64")==-1 && find("scene.cancel")>=0);
    assert(find("close")==(int)count-1 && count<256);
    sof_ui_close();
    test_wardrobe();
    /* Older API tables must be refused before a later field is dereferenced. */
    api.size = (uint32_t)offsetof(EmfApi, window_open);
    assert(!sof_ui_init(&api, &host));
    api.size = sizeof(api); host.window_id = "invalid id";
    assert(!sof_ui_init(&api, &host));
    puts("UI tests passed: advanced dispatch, gates, stable keys, passive hints, change-only HUD, session cleanup, API guards.");
    return 0;
}
