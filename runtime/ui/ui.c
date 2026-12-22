#include "ui.h"
#include "../content/content.h"
#include "../recall_range.h"

#include <stdio.h>
#include <string.h>

#define UI_WIDGETS 256u
#define UI_TEXT 257u

typedef struct ResidentCopy {
    uint32_t id;
    char name[80], status[80];
    bool assigned;
} ResidentCopy;

typedef struct SceneCopy {
    char id[48], name[96];
    size_t assignments;
} SceneCopy;

typedef struct SongCopy {char id[16],name[80];unsigned duration_ms;} SongCopy;
typedef struct GuestCopy {uint32_t id;char name[80];bool included,loaded;} GuestCopy;

#include "../band.h"
typedef struct UiState {
    bool band_only,festival_show;
    uint32_t musician_chair, chair_page;
    bool show_band;
    const EmfApi *api;
    SofUiHost host;
    char id[49], world_label[128], status[257], scene[48];
    char recall_key[48], recall_status[UI_TEXT], recall_short[96];
    char visit_recovery[257];
    EmfWorld *world;
    uint64_t session;
    uintptr_t generation;
    uint32_t selected, capabilities;
    unsigned recall_metres;
    bool initialized, snapshot, open, enabled, schedules, following, arm_available, armed;
    bool show_residents, show_details, show_songs, show_guests, show_legacy, guest_list_valid;
    GuestCopy guests[SOF_UI_MAX_RESIDENTS];
    size_t guest_count, guests_selected;
    char music_artist[80], song[16], music_now_playing[80];
    bool music_ready, music_playing, repeat_song, ignore_bedtimes;
    bool party_active, fireworks_available;
    char party_status[160];
    uint32_t wardrobe_npc;
    bool wardrobe_linked, wardrobe_locked;
    char wardrobe_status[UI_TEXT], wardrobe_key[49];
    SongCopy songs[SOF_UI_MAX_SONGS];
    size_t song_count;
    SceneCopy presets[SOF_UI_PRESET_COUNT];
    size_t preset_count;
    SceneCopy replacing;
    char confirm_key[49];
    char notice[160];
    char hud[5][161];
    uint32_t hud_color[5];
    ResidentCopy residents[SOF_UI_MAX_RESIDENTS];
    size_t resident_count;
    SceneCopy scenes[SOF_UI_MAX_SCENES];
    size_t scene_count;
    EmfUiWidget widgets[UI_WIDGETS];
    char text[UI_WIDGETS][UI_TEXT], keys[UI_WIDGETS][49];
    uint32_t count;
} UiState;

static UiState ui;
static uintptr_t next_generation;
static unsigned next_confirmation;
static unsigned next_wardrobe;
uintptr_t sof_ui_open_generation(void){return ui.open ? ui.generation : 0;}

#define INK 0xE9DFC9FFu
#define GOLD 0xD4B879FFu
#define DIM_INK 0xAFA797FFu
#define WARNING_INK 0xDFB393FFu

void sof_ui_hint(const SofUiHint *hint) {
    char lines[5][161] = {{0}};
    uint32_t colors[5] = {GOLD, INK, INK, GOLD, DIM_INK};
    if (!ui.initialized || !ui.api->hud_set) return;
    if (hint && hint->visible && !ui.open) {
        if (hint->resident_name && *hint->resident_name)
            snprintf(lines[0], sizeof(lines[0]), "%.64s%s%.45s",
                     hint->resident_name, hint->state && *hint->state ? " - " : "",
                     hint->state ? hint->state : "");
        else snprintf(lines[0], sizeof(lines[0]), "Choose a resident");
        snprintf(lines[1], sizeof(lines[1]), "[F7]  Seat at the chair you aim at");
        snprintf(lines[2], sizeof(lines[2]), "[F6]  Release selected resident");
        snprintf(lines[3], sizeof(lines[3]), "[F8] or [Ctrl+Alt+M]  Resident controls");
        if (!hint->enabled) {
            colors[1] = colors[2] = DIM_INK;
            snprintf(lines[4], sizeof(lines[4]), "Controls paused - turn on in Resident Controls");
        } else if (hint->chair && *hint->chair)
            snprintf(lines[4], sizeof(lines[4]), "%.155s", hint->chair);
        else lines[4][0]=0;
        if (hint->assignment) {
            const char *name = hint->resident_name ? hint->resident_name : "resident";
            colors[0] = 0xFFFFFFFFu;
            colors[1] = DIM_INK;
            colors[2] = INK;
            colors[3] = colors[4] = 0xFFFFFFFFu;
            snprintf(lines[0],sizeof lines[0],"%s",hint->chair);
            snprintf(lines[1],sizeof lines[1],"Assigned: %.110s",hint->assignment);
            snprintf(lines[2],sizeof lines[2],"Selected: %.64s",name);
            lines[4][0]=0;
            if (!hint->enabled) snprintf(lines[3],sizeof lines[3],"[F8] or [Ctrl+Alt+M]  Turn on chair controls");
            else {
                colors[3] = DIM_INK;
                if (!hint->available || hint->owner_unknown) snprintf(lines[3],sizeof lines[3],"Choose another chair");
                else if (hint->already_held) snprintf(lines[3],sizeof lines[3],"This is %.64s's chair",name);
                else if (hint->at_bedtime) snprintf(lines[3],sizeof lines[3],"Bedtime for %.64s",name);
                else if (hint->selected_elsewhere) snprintf(lines[3],sizeof lines[3],hint->getting_up ?
                    "Waiting for %.64s to stand" : "Release %.64s from the other chair first",name);
                else if (hint->taking_seat) snprintf(lines[3],sizeof lines[3],"%.64s is taking a seat",name);
                else {
                    colors[3] = 0xFFFFFFFFu;
                    snprintf(lines[3],sizeof lines[3],"[F7]  %s %.64s",hint->replace ? "Replace with" : "Seat",name);
                }
                if (hint->can_release) snprintf(lines[4],sizeof lines[4],hint->taking_seat ?
                    "[F6]  Cancel seating for %.64s" : "[F6]  Release %.64s",name);
            }
        } else if (hint->warning) colors[0] = WARNING_INK;
    }
    for (size_t i = 0; i < 5; ++i) {
        char id[49];
        if (!strcmp(ui.hud[i], lines[i]) && ui.hud_color[i] == colors[i]) continue;
        snprintf(id, sizeof(id), "resident_controls.hint.%u", (unsigned)i);
        if (ui.api->hud_set(id, lines[i], EMF_HUD_BOTTOM_LEFT, colors[i])) {
            snprintf(ui.hud[i], sizeof(ui.hud[i]), "%s", lines[i]);
            ui.hud_color[i] = colors[i];
        }
    }
}

static void copy(char *out, size_t capacity, const char *value) {
    if (capacity) snprintf(out, capacity, "%s", value ? value : "");
}

static bool valid_id(const char *id) {
    size_t n = 0;
    bool dot = false;
    if (!id || !*id) return false;
    for (; id[n]; ++n) {
        unsigned char c = (unsigned char)id[n];
        if (n >= 48) return false;
        if (c == '.') dot = true;
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')) return false;
    }
    return dot;
}

static bool valid_song_id(const char *id) {
    if (!id || !*id || strlen(id)>=sizeof ui.song) return false;
    for (size_t i=0;id[i];i++) {
        unsigned char c=(unsigned char)id[i];
        if (!((c>='a'&&c<='z') || (c>='0'&&c<='9') || c=='-' || c=='_')) return false;
    }
    return true;
}

static EmfUiWidget *add(uint32_t type, const char *key, const char *text, uint32_t flags,
                        const char *tooltip) {
    EmfUiWidget *widget;
    uint32_t i = ui.count;
    if (i >= UI_WIDGETS) return NULL;
    ++ui.count;
    widget = &ui.widgets[i];
    memset(widget, 0, sizeof(*widget));
    copy(ui.text[i], sizeof(ui.text[i]), text);
    copy(ui.keys[i], sizeof(ui.keys[i]), key);
    widget->type = type;
    widget->flags = flags;
    widget->key = ui.keys[i];
    widget->text = ui.text[i];
    widget->tooltip = tooltip;
    widget->rgba = flags & (EMF_UI_DIM | EMF_UI_DISABLED) ? DIM_INK : type == EMF_UI_HEADING || flags & EMF_UI_SELECTED ? GOLD : INK;
    return widget;
}

static bool has(uint32_t capability) { return (ui.capabilities & capability) != 0; }

static uint32_t needs_selection(void) {
    return !ui.enabled || !ui.selected ? EMF_UI_DISABLED : 0;
}

static uint32_t needs_enabled(void) { return ui.enabled ? 0 : EMF_UI_DISABLED; }

static const ResidentCopy *selected_resident(void) {
    size_t i;
    for (i = 0; i < ui.resident_count; ++i)
        if (ui.residents[i].id == ui.selected) return &ui.residents[i];
    return NULL;
}

static const SceneCopy *selected_scene(void) {
    size_t i;
    for (i = 0; i < ui.scene_count; ++i)
        if (!strcmp(ui.scenes[i].id, ui.scene)) return &ui.scenes[i];
    for (i = 0; i < ui.preset_count; ++i)
        if (!strcmp(ui.presets[i].id, ui.scene)) return &ui.presets[i];
    return NULL;
}

static const SongCopy *selected_song(void) {
    for (size_t i=0;i<ui.song_count;i++) if (!strcmp(ui.song,ui.songs[i].id)) return &ui.songs[i];
    return NULL;
}

static unsigned preset_number(void) {
    for (size_t i = 0; i < ui.preset_count; ++i)
        if (!strcmp(ui.presets[i].id, ui.scene)) return (unsigned)i + 1;
    return 0;
}

static bool can_edit_seats(void) {
    return ui.enabled && has(SOF_UI_CAP_SCENES) && !ui.festival_show;
}

/* Confirm only the displayed layout. A second capture click, an old
 * confirmation event or a late window callback must never replace it. */
static bool replacing_scene(const SceneCopy *scene) {
    return *ui.confirm_key && can_edit_seats() && scene &&
        !strcmp(scene->id, ui.replacing.id) && !strcmp(scene->name, ui.replacing.name) &&
        scene->assignments == ui.replacing.assignments;
}

static void build_presets(void) {
    char text[UI_TEXT], key[49], title[128], seats[40];
    const SceneCopy *scene = selected_scene();
    unsigned number = preset_number();
    uint32_t disabled = can_edit_seats() ? 0 : EMF_UI_DISABLED;

    add(EMF_UI_HEADING, NULL, "Saved seating", 0, NULL);
    for (size_t i = 0; i < ui.preset_count; ++i) {
        const SceneCopy *preset = &ui.presets[i];
        snprintf(key, sizeof key, "@%s", preset->id);
        snprintf(title, sizeof title, "Preset %zu", i + 1);
        if (preset->assignments)
            snprintf(seats, sizeof seats, "%zu seat%s", preset->assignments, preset->assignments == 1 ? "" : "s");
        else copy(seats, sizeof seats, "Empty");
        if (*preset->name && strcmp(title, preset->name))
            snprintf(text, sizeof text, "%s - %s (%s)", title, preset->name, seats);
        else snprintf(text, sizeof text, "%s (%s)", title, seats);
        add(EMF_UI_ROW, key, text, preset == scene ? EMF_UI_SELECTED : 0, preset->name);
    }
    if (scene) {
        snprintf(text, sizeof text, "Selected seating  /  %s", scene->name);
        add(EMF_UI_TEXT, NULL, text, 0, NULL);
    }
    if (ui.festival_show)
        add(EMF_UI_TEXT, NULL, "Save or switch seating after the Festival.", EMF_UI_DIM, NULL);
    if (*ui.confirm_key) {
        snprintf(text, sizeof text, "Replace %s with the seats held now? Absent residents will lose their saved seats.", scene->name);
        add(EMF_UI_TEXT, NULL, text, 0, NULL);
        add(EMF_UI_BUTTON, "scene.cancel", "Cancel", 0, "Keep the saved layout.");
        add(EMF_UI_BUTTON, ui.confirm_key, "Replace saved seating", EMF_UI_SAME_LINE, NULL);
    } else {
        if (number) snprintf(text, sizeof text, "Load preset %u", number);
        else copy(text, sizeof text, "Load saved seating");
        add(EMF_UI_BUTTON, "scene.recall", text,
            disabled | (scene && scene->assignments ? 0 : EMF_UI_DISABLED),
            "Switch available residents to their saved chairs within range. Blocked seats are skipped.");
        if (number) snprintf(text, sizeof text, "%s preset %u",
            scene->assignments ? "Replace" : "Save to", number);
        else copy(text, sizeof text, scene && scene->assignments ? "Replace seating" : "Save current seating");
        add(EMF_UI_BUTTON, "scene.capture", text, disabled | EMF_UI_SAME_LINE,
            "Save the seats that residents hold now in this world.");
        if (number && ui.host.rename_prompt)
            add(EMF_UI_BUTTON, "preset.rename", "Rename",
                (ui.arm_available || ui.enabled ? 0 : EMF_UI_DISABLED) | EMF_UI_SAME_LINE, NULL);
        if (scene && scene->assignments)
            add(EMF_UI_BUTTON, "scene.save_seat", "Update selected resident's seat", disabled | needs_selection(),
                "Change just this seat. Keep the other residents' saved seats.");
    }
    if (*ui.recall_short && !strcmp(ui.recall_key, ui.scene))
        add(EMF_UI_TEXT, NULL, ui.recall_short, disabled ? EMF_UI_DIM : 0, NULL);
    if (ui.scene_count && ui.preset_count)
        add(EMF_UI_BUTTON, "view.legacy", ui.show_legacy ? "Hide older seating" : "Older seating",
            ui.show_legacy ? EMF_UI_SELECTED : 0, NULL);
    if (ui.show_legacy || !ui.preset_count) {
        for (size_t i = 0; i < ui.scene_count; ++i) {
            snprintf(key, sizeof key, "@%s", ui.scenes[i].id);
            add(EMF_UI_ROW, key, ui.scenes[i].name,
                &ui.scenes[i] == scene ? EMF_UI_SELECTED : 0, NULL);
        }
    }
}

static void build_guest_hours(void) {
    if (!has(SOF_UI_CAP_SCENES)) return;
    add(EMF_UI_TEXT, NULL, ui.ignore_bedtimes ?
        "Invited guests can stay up." : "Guests follow normal bedtimes.", 0,
        "Applies to invited residents during the event. Other residents keep their usual hours.");
    add(EMF_UI_BUTTON, "scene.bedtimes", ui.ignore_bedtimes ?
        "Use normal bedtimes" : "Let invited guests stay up",
        needs_enabled(), ui.enabled ? "Change the rule for this world." : "Turn on resident controls to change this rule.");
}

static void build_gathering(void) {
    static const unsigned ranges[] = {SOF_F7_RANGE_METRES, SOF_RECALL_DEFAULT_METRES};
    char text[UI_TEXT], key[49];
    uint32_t disabled = needs_enabled();
    add(EMF_UI_HEADING, NULL, "Gathering", 0, NULL);
    if (has(SOF_UI_CAP_PARTY)) {
        add(EMF_UI_BUTTON, ui.party_active ? "party.end" : "party.start",
            ui.festival_show ? "End Festival" : ui.party_active ? "End gathering" : "Gather",
            (ui.arm_available || ui.enabled) ? 0 : EMF_UI_DISABLED,
            ui.festival_show ? "End the show and return available guests to their previous places." :
            ui.party_active ? "End this gathering and release guests." : "Meet at nearby chairs for music and conversation.");
        if (ui.fireworks_available) add(EMF_UI_BUTTON, "party.fireworks", "Barrel effects", EMF_UI_SAME_LINE,
            "Choose confetti, rockets or silence.");
        if (!ui.party_active) add(EMF_UI_BUTTON, "party.banquet", "Seat a banquet here",
            (ui.arm_available || ui.enabled) ? EMF_UI_SAME_LINE : EMF_UI_DISABLED, "Seat the available guests together.");
        if (ui.festival_show)
            add(EMF_UI_TEXT, NULL, "Festival guests visit temporarily and return after the show.", EMF_UI_DIM, NULL);
        if (*ui.party_status) add(EMF_UI_TEXT, NULL, ui.party_status, 0, NULL);
        if (ui.musician_chair)
            add(EMF_UI_BUTTON, "chair.open", "Open Musician's Chair", 0, "Choose a solo, the band or a Festival.");
        else
            add(EMF_UI_TEXT, NULL, "No Musician's Chair Detected", EMF_UI_DIM, "Craft one at the Workbench with one twig. Stand within six metres of it.");
    }
    snprintf(text, sizeof text, "Chair search range  /  %u m from you", ui.recall_metres);
    add(EMF_UI_TEXT, NULL, text, disabled ? EMF_UI_DIM : 0, NULL);
    for (size_t i = 0; i < sizeof ranges / sizeof ranges[0]; ++i) {
        unsigned range = ranges[i];
        snprintf(key, sizeof key, "recall.range.%u", range);
        snprintf(text, sizeof text, "%u m%s", range, range == SOF_RECALL_EXPERIMENTAL_METRES ? " (experimental)" : "");
        add(EMF_UI_BUTTON, key, text, disabled | (i ? EMF_UI_SAME_LINE : 0) |
            (range == ui.recall_metres ? EMF_UI_SELECTED : 0), NULL);
    }
    if (has(SOF_UI_CAP_AUTO_SEAT)) {
        const SceneCopy *scene = selected_scene();
        uint32_t gather_flags = can_edit_seats() && ui.guest_list_valid && ui.guests_selected ? 0 : EMF_UI_DISABLED;
        unsigned number = preset_number();
        if (number) snprintf(text, sizeof text, "Preview seating for preset %u", number);
        else copy(text, sizeof text, "Preview new seating");
        add(EMF_UI_BUTTON, number ? "scene.auto_update" : "scene.auto_seat", text,
            gather_flags | (!number && ui.scene_count >= SOF_CONTENT_LEGACY_SCENES ? EMF_UI_DISABLED : 0),
            "Aim near chairs and press F9 to seat the guests and save confirmed seats. F8 cancels.");
        if (!number && scene && sof_auto_venue_key(scene->id))
            add(EMF_UI_BUTTON, "scene.auto_update", "Add to saved seating", gather_flags | EMF_UI_SAME_LINE,
                "Aim near chairs and press F9. Existing seats stay where possible.");
        snprintf(text, sizeof text, "%s guests (%zu)", ui.show_guests ? "Hide" : "Choose", ui.guests_selected);
        add(EMF_UI_BUTTON, "view.guests", text,
            disabled | EMF_UI_SAME_LINE | (ui.show_guests ? EMF_UI_SELECTED : 0), NULL);
        if (!ui.guest_list_valid)
            add(EMF_UI_TEXT, NULL, "Choose guests and select all or clear the list to reset it.", disabled ? EMF_UI_DIM : 0, NULL);
        else if (!ui.guests_selected)
            add(EMF_UI_TEXT, NULL, "Choose at least one guest to preview seating.", disabled ? EMF_UI_DIM : 0, NULL);
        else
            add(EMF_UI_TEXT, NULL, "In preview, aim near chairs. F9 seats and saves. F8 cancels.", EMF_UI_DIM, NULL);
    }
    if (has(SOF_UI_CAP_RELEASE))
        add(EMF_UI_BUTTON, "release.all", "Release everyone", disabled, "Allows seated residents to return to their routines.");
    build_guest_hours();
    if (ui.show_guests && has(SOF_UI_CAP_AUTO_SEAT)) {
        add(EMF_UI_BUTTON, "guests.all", "Select all", disabled, NULL);
        add(EMF_UI_BUTTON, "guests.clear", "Clear all", disabled | EMF_UI_SAME_LINE, NULL);
        for (size_t i = 0; i < ui.guest_count; ++i) {
            const GuestCopy *resident = &ui.guests[i];
            snprintf(key, sizeof key, "guest.%u", resident->id);
            snprintf(text, sizeof text, "%s%s", resident->name, resident->loaded ? "" : " (Away)");
            add(EMF_UI_ROW, key, text, disabled | (ui.guest_list_valid ? 0 : EMF_UI_DISABLED) |
                (resident->included ? EMF_UI_SELECTED : 0), NULL);
        }
    }
}

static void build_music(void) {
    char text[UI_TEXT], key[49];
    uint32_t disabled = needs_enabled();
    if (has(SOF_UI_CAP_MUSIC)) {
        add(EMF_UI_HEADING, NULL, "Music", 0, NULL);
        if (ui.music_playing) snprintf(text, sizeof(text), "%s is playing %s", *ui.music_artist ? ui.music_artist : "The musician", *ui.music_now_playing ? ui.music_now_playing : "a lute tune");
        else if (ui.music_ready) snprintf(text, sizeof(text), "%s is ready to play", *ui.music_artist ? ui.music_artist : "The musician");
        else if (!ui.arm_available && !ui.enabled) snprintf(text, sizeof(text), "Music is unavailable in this world.");
        else snprintf(text, sizeof(text), "Seat %s to play lute music.", *ui.music_artist ? ui.music_artist : "the musician");
        add(EMF_UI_TEXT, NULL, text, EMF_UI_DIM, NULL);
        const SongCopy *song=selected_song();
        if (song) {
            unsigned seconds=(song->duration_ms+999)/1000;
            snprintf(text,sizeof text,"Selected: %s - %u:%02u",song->name,seconds/60,seconds%60);
            add(EMF_UI_TEXT,NULL,text,0,NULL);
        } else add(EMF_UI_TEXT,NULL,"No lute songs are installed.",EMF_UI_DIM,NULL);
        if(ui.chair_page) add(EMF_UI_BUTTON, "chair.solo", "▶ Play Valory's solo", song && (ui.arm_available || ui.enabled) && !ui.party_active ? 0 : EMF_UI_DISABLED, "Valory comes to this chair and repeats the selected lute tune.");
        else add(EMF_UI_BUTTON, "music.play", "Play", ui.enabled && ui.music_ready && song ? 0 : EMF_UI_DISABLED, "Quieter at a distance.");
        if(!ui.festival_show) add(EMF_UI_BUTTON, "music.stop", ui.chair_page ? "■ Stop" : "Stop", ((ui.music_playing || ui.band_only) ? 0 : EMF_UI_DISABLED) | EMF_UI_SAME_LINE, NULL);
        if (!ui.chair_page) {
            add(EMF_UI_TEXT, NULL, ui.repeat_song ? "Song repeats." : "Song plays once.", EMF_UI_DIM, NULL);
            add(EMF_UI_BUTTON, "music.repeat", ui.repeat_song ? "Play once" : "Repeat song", needs_enabled(), NULL);
        }
        if (song) {
            add(EMF_UI_BUTTON,"music.choose",ui.show_songs ? "Hide songs" : "Choose song",
                (ui.chair_page ? 0 : disabled) | EMF_UI_SAME_LINE | (ui.show_songs ? EMF_UI_SELECTED : 0), NULL);
            if (ui.show_songs) for (size_t i=0;i<ui.song_count;i++) {
                unsigned duration=(ui.songs[i].duration_ms+999)/1000;
                snprintf(key,sizeof key,"song.%s",ui.songs[i].id);
                snprintf(text,sizeof text,"%s - %u:%02u",ui.songs[i].name,duration/60,duration%60);
                add(EMF_UI_ROW,key,text,(ui.chair_page ? 0 : disabled) | (!strcmp(ui.song,ui.songs[i].id) ? EMF_UI_SELECTED : 0), NULL);
            }
        }
        add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
    }
}

static void build_band(void) {
    if (ui.festival_show) {
        add(EMF_UI_BUTTON, "party.end", "End Festival", 0, "Stop the performance and release guests.");
        add(EMF_UI_TEXT, NULL, "Festival guests visit temporarily and return after the show.", EMF_UI_DIM, NULL);
    }
    else {
        bool ready=ui.song_count==15 || ui.song_count==16;
        add(EMF_UI_BUTTON,"chair.festival","▶ Festival Show", (!ui.party_active||ui.band_only) && ready && (ui.enabled||ui.arm_available) ? 0 : EMF_UI_DISABLED,
            ui.song_count==16 ? "Gather the band and guests for 16 songs including The Borrowed Stars. Leave open floor facing the stage." :
            "Gather the band and guests for the original 15 songs. Leave open floor facing the stage.");
        if (!ready)
            add(EMF_UI_TEXT, NULL, "Prepare the Festival music first. See music setup in START HERE.md.", EMF_UI_DIM, NULL);
    }
    add(EMF_UI_BUTTON,"chair.band","Invite the band", !ui.party_active && selected_song() && (ui.enabled || ui.arm_available) ? 0 : EMF_UI_DISABLED, "Summon the band for the selected song. Only Valory uses the chair.");
    add(EMF_UI_BUTTON,"band.open","Band members",0,NULL);
    if (!ui.show_band) return;
    for (unsigned i=0;i<SOF_BAND_COUNT;i++){
        char text[UI_TEXT];
        snprintf(text,sizeof text,"%s - %s",sof_band_defaults[i].instrument,sof_band_defaults[i].name);
        add(EMF_UI_TEXT,NULL,text,0,NULL);
    }
}

/* A wardrobe button belongs to one authoritative selection and operation.
 * Retire it on a control or party transition so a queued click cannot act
 * on a later selection, even if the player selects the same resident again. */
static void renew_wardrobe_key(void) {
    if (!ui.wardrobe_npc) ui.wardrobe_key[0] = 0;
    else snprintf(ui.wardrobe_key, sizeof ui.wardrobe_key, "wardrobe.%s.%u.%u",
                  ui.wardrobe_linked ? "clear" : "link", (unsigned)ui.wardrobe_npc, ++next_wardrobe);
}

static void update_wardrobe(const SofUiSummary *summary) {
    uint32_t npc = summary->wardrobe_supported && selected_resident() ? ui.selected : 0;
    bool locked = !ui.enabled || summary->wardrobe_busy || ui.party_active || ui.band_only || ui.festival_show;
    bool changed = ui.wardrobe_npc != npc || ui.wardrobe_linked != summary->wardrobe_linked ||
                   ui.wardrobe_locked != locked;
    ui.wardrobe_npc = npc;
    ui.wardrobe_linked = summary->wardrobe_linked;
    ui.wardrobe_locked = locked;
    if (changed) renew_wardrobe_key();
    copy(ui.wardrobe_status, sizeof ui.wardrobe_status, npc ? summary->wardrobe_status : NULL);
}

static void build_wardrobe(void) {
    if (!ui.wardrobe_npc || ui.wardrobe_npc != ui.selected || !*ui.wardrobe_key) return;
    if (*ui.wardrobe_status) add(EMF_UI_TEXT, NULL, ui.wardrobe_status, 0, NULL);
    add(EMF_UI_TEXT, NULL, "Appearance only. Items stay on the armour mannequin.", EMF_UI_DIM, NULL);
    if (ui.party_active || ui.band_only || ui.festival_show)
        add(EMF_UI_TEXT, NULL, "Change outfits after the gathering ends.", EMF_UI_DIM, NULL);
    else if (ui.wardrobe_locked)
        add(EMF_UI_TEXT, NULL, "Finish the seating change before changing outfits.", EMF_UI_DIM, NULL);
    else if (!ui.wardrobe_linked)
        add(EMF_UI_TEXT, NULL, "Stand within 3 m of a single dressed mannequin.", EMF_UI_DIM, NULL);
    add(EMF_UI_BUTTON, ui.wardrobe_key, ui.wardrobe_linked ?
        "Restore normal outfit" : "Wear nearby mannequin's outfit",
        ui.wardrobe_locked ? EMF_UI_DISABLED : 0, NULL);
}

static void build(void) {
    char text[UI_TEXT], key[49];
    const ResidentCopy *selected = selected_resident();
    uint32_t disabled = needs_enabled();
    ui.count = 0;
    if (*ui.confirm_key && !replacing_scene(selected_scene())) ui.confirm_key[0] = 0;
    if (ui.chair_page) {
        build_music();
        build_band();
        if (ui.party_active && !ui.band_only)
            add(EMF_UI_TEXT, NULL, "End the gathering in Village controls to start Festival.", 0, NULL);
        else if (ui.band_only && *ui.party_status) add(EMF_UI_TEXT, NULL, ui.party_status, 0, NULL);
        build_guest_hours();
        if (*ui.status) add(EMF_UI_TEXT, NULL, ui.status, 0, NULL);
        add(EMF_UI_BUTTON, "chair.back", "Village controls", 0, NULL);
        return;
    }
    if (has(SOF_UI_CAP_PARTY)) {
        build_gathering();
        add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
    }
    add(EMF_UI_HEADING, NULL, ui.enabled ? "Chair controls are active" :
        ui.armed ? "Chair controls are paused" : "Chair controls are off", ui.enabled ? 0 : EMF_UI_DIM, NULL);
    if (has(SOF_UI_CAP_ARM))
        add(EMF_UI_BUTTON, "arm.toggle", ui.armed ? "Release seats and turn off" : "Turn on chair controls",
            ui.arm_available || ui.armed ? 0 : EMF_UI_DISABLED,
            ui.armed ? "Release seated residents. Keep your saved layouts." : "Enable seating in this world.");
    if (!ui.arm_available && !ui.armed && !ui.enabled)
        add(EMF_UI_TEXT, NULL, "Unavailable in this world.", EMF_UI_DIM, NULL);
    if (*ui.notice) add(EMF_UI_TEXT, NULL, ui.notice, 0, NULL);
    add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
    add(EMF_UI_HEADING, NULL, "Residents", 0, NULL);
    if (selected) {
        const char *state = selected->status;
        if (strcmp(state, "Seated") && strcmp(state, "Taking a seat") && strcmp(state, "Releasing"))
            state = selected->assigned ? "Assigned a chair" : "";
        snprintf(text, sizeof text, "%s%s%s", selected->name, *state ? "  /  " : "", state);
    } else copy(text, sizeof text, "Choose a resident");
    add(EMF_UI_TEXT, NULL, text, disabled ? EMF_UI_DIM : 0, NULL);
    if (has(SOF_UI_CAP_SEAT))
        add(EMF_UI_TEXT, NULL, "Aim the Summoning Staff at a chair. F7 seats the selected resident. F6 releases their seat.",
            EMF_UI_DIM, NULL);
    if (has(SOF_UI_CAP_SEAT))
        add(EMF_UI_BUTTON, "seat", "Seat at aimed chair", needs_selection(),
            "Aim at a chair before opening this menu. In the world, use F7.");
    if (has(SOF_UI_CAP_RELEASE))
        add(EMF_UI_BUTTON, "release", "Release seat",
            needs_selection() | (has(SOF_UI_CAP_SEAT) ? EMF_UI_SAME_LINE : 0),
            "Allows the selected resident to return to their routine. In the world, use F6 to release.");
    add(EMF_UI_BUTTON, "view.residents", ui.show_residents ? "Hide residents" : "Choose resident",
        disabled | ((has(SOF_UI_CAP_SEAT) || has(SOF_UI_CAP_RELEASE)) ? EMF_UI_SAME_LINE : 0) |
        (ui.show_residents ? EMF_UI_SELECTED : 0), NULL);
    build_wardrobe();
    if (has(SOF_UI_CAP_VISITS)) {
        add(EMF_UI_BUTTON, "visit.here", "Invite here", needs_selection(), "Stand on clear, level ground.");
        add(EMF_UI_BUTTON, "visit.return", "Return home", needs_selection() | EMF_UI_SAME_LINE, "Ends the selected resident's visit.");
    }
    if (ui.show_residents) for (size_t i = 0; i < ui.resident_count; ++i) {
        const ResidentCopy *resident = &ui.residents[i];
        snprintf(text, sizeof text, "%s%s", resident->name, resident->assigned ? " (Has a chair)" : "");
        snprintf(key, sizeof key, "npc.%u", (unsigned)resident->id);
        add(EMF_UI_ROW, key, text, disabled | (resident->id == ui.selected ? EMF_UI_SELECTED : 0), NULL);
    }
    if (has(SOF_UI_CAP_SCENES)) {
        add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
        if (!has(SOF_UI_CAP_PARTY)) {
            build_gathering();
            add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
        }
        build_presets();
    } else if (has(SOF_UI_CAP_RELEASE))
        add(EMF_UI_BUTTON, "release.all", "Release everyone", disabled, NULL);
    add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
    if (!ui.party_active || !has(SOF_UI_CAP_PARTY)) build_music();
    add(EMF_UI_BUTTON, "view.details", ui.show_details ? "Hide details & settings" : "Details & settings",
        ui.show_details ? EMF_UI_SELECTED : 0, "World eligibility, diagnostics and optional experimental settings.");
    if (ui.show_details) {
    add(EMF_UI_HEADING, NULL, "Details & settings", 0, NULL);
    if (*ui.world_label) add(EMF_UI_TEXT, NULL, ui.world_label, EMF_UI_DIM, NULL);
    add(EMF_UI_TEXT, NULL, *ui.status ? ui.status : "Ready.", 0, NULL);
    if (*ui.visit_recovery) add(EMF_UI_TEXT, NULL, ui.visit_recovery, 0, NULL);
    if (*ui.recall_status && !strcmp(ui.recall_key, ui.scene))
        add(EMF_UI_TEXT, NULL, ui.recall_status, 0, NULL);
    if (selected && *selected->status) add(EMF_UI_TEXT, NULL, selected->status, EMF_UI_DIM, NULL);
    if (has(SOF_UI_CAP_DIALOGUE)) {
        add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
        add(EMF_UI_HEADING, NULL, "Dialogue captions", 0, NULL);
        add(EMF_UI_TEXT, NULL, "External text captions; native voices and lip sync are unverified.", EMF_UI_DIM, NULL);
        add(EMF_UI_BUTTON, "dialogue.say", "Selected resident: say a line", needs_selection(),
            "Requests an idle line from the resident's external dialogue library.");
        add(EMF_UI_BUTTON, "dialogue.reload", "Reload dialogue / scenes", needs_enabled() | EMF_UI_SAME_LINE,
            "Loads the edited external content file. Invalid input must leave the previous valid library active.");
    }
    if (has(SOF_UI_CAP_SCHEDULES)) {
        add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
        add(EMF_UI_HEADING, NULL, ui.schedules ? "Daily seating is active" : "Daily seating is off", 0, NULL);
        add(EMF_UI_BUTTON, "schedule.toggle", ui.schedules ? "Stop using schedule" : "Use saved schedule",
            needs_enabled(), "Recall saved seating at scheduled times. Residents still follow their bedtimes.");
    }
    if (has(SOF_UI_CAP_GATHER))
        add(EMF_UI_BUTTON, "gather", "Gather at aimed position (experimental)", needs_selection(),
            "Available only when the host provides a bounded native movement implementation.");
    if (has(SOF_UI_CAP_FOLLOW))
        add(EMF_UI_BUTTON, "follow", ui.following ? "Stop following" : "Follow me (experimental)",
            needs_selection(), "Available only when the host supplies and validates survivor following.");
    }
    add(EMF_UI_SEPARATOR, NULL, NULL, 0, NULL);
    add(EMF_UI_BUTTON, "close", "Close  [F8]", 0, "Escape or Ctrl+Alt+M also closes this menu.");
}

static void on_event(EmfWorld *world, const EmfUiEvent *event, void *user);

static EmfWindowDef definition(void) {
    EmfWindowDef def;
    memset(&def, 0, sizeof(def));
    def.size = sizeof(def);
    /* Keep hotbar keys and native-pointer clicks available when leaving the
     * staff. Requiring the staff to be selected can block switching back. */
    def.flags = ui.host.window_features & (SOF_UI_WINDOW_COMPACT | SOF_UI_WINDOW_STAFF_INPUT);
    def.id = ui.id;
    def.title = ui.chair_page ? "Musician's Chair" : "Resident Controls";
    def.widgets = ui.widgets;
    def.count = ui.count;
    def.widget_size = sizeof(EmfUiWidget);
    def.close_key = ui.host.close_key;
    def.place = EMF_UI_PLACE_CENTRE;
    def.width = 46.0f;
    def.world_kind = EMF_WORLD_SERVER;
    def.cb = on_event;
    def.user = (void *)ui.generation;
    return def;
}

static void refresh(void) {
    EmfWindowDef def;
    if (!ui.open) return;
    build();
    def = definition();
    if (!ui.api->window_update(&def)) ui.open = false;
}

static bool deliver(EmfWorld *world, const SofUiRequest *request) {
    bool accepted = ui.host.dispatch(world, request, ui.host.user);
    if (accepted && request->action == SOF_UI_SELECT) ui.selected = request->npc_id;
    if (accepted && (ui.wardrobe_npc != ui.selected || request->action == SOF_UI_WARDROBE_LINK ||
                     request->action == SOF_UI_WARDROBE_CLEAR)) {
        ui.wardrobe_npc = 0; /* wait for the next host snapshot */
        ui.wardrobe_key[0] = ui.wardrobe_status[0] = 0;
    }
    copy(ui.notice, sizeof(ui.notice), accepted ? "" : "Action unavailable. See Details & settings.");
    /* The host's applied state is authoritative: accepting a queued command is
     * not proof that the engine applied it. No optimistic arm/schedule changes. */
    if (ui.host.status) copy(ui.status, sizeof(ui.status), ui.host.status(ui.host.user));
    else copy(ui.status, sizeof(ui.status), accepted ? "Request accepted." : "Request refused; see the host log.");
    refresh();
    return accepted;
}

static bool parse_uint(const char *text, uint32_t *value) {
    uint32_t result = 0;
    if (!text || !*text) return false;
    while (*text) {
        uint32_t digit;
        if (*text < '0' || *text > '9') return false;
        digit = (uint32_t)(*text++ - '0');
        if (result > (UINT32_MAX - digit) / 10u) return false;
        result = result * 10u + digit;
    }
    *value = result;
    return true;
}

static bool button_available(const char *key) {
    for (uint32_t i = 0; i < ui.count; ++i)
        if (!strcmp(ui.widgets[i].key, key))
            return !(ui.widgets[i].flags & EMF_UI_DISABLED);
    return false;
}

static void on_event(EmfWorld *world, const EmfUiEvent *event, void *user) {
    SofUiRequest request;
    const char *key;
    uint32_t index;
    size_t i;
    if (!event || (uintptr_t)user != ui.generation) return;
    if (event->kind == EMF_UI_CLOSED) {
        ui.confirm_key[0] = 0;
        ui.chair_page = 0;
        ui.open = false;
        if (event->reason == EMF_UI_BY_PLAYER && ui.host.player_closed) ui.host.player_closed();
        return;
    }
    if (!ui.open || event->kind != EMF_UI_CLICK || !world || world != ui.world) return;
    key = event->key;
    if (!key || !*key || !button_available(key)) return;
    bool replace = replacing_scene(selected_scene()) && !strcmp(key, ui.confirm_key);
    ui.confirm_key[0] = 0; /* any other action dismisses the prompt */
    if (!strcmp(key, "scene.cancel")) { refresh(); return; }
    if (!strcmp(key, "close")) { sof_ui_close(); return; }
    if (!strcmp(key, "chair.open") || !strcmp(key, "chair.back")) {
        ui.chair_page = !strcmp(key, "chair.open") ? ui.musician_chair : 0;
        ui.show_band = ui.show_songs = false;
        refresh(); return;
    }
    if (!strcmp(key, "view.residents")) {
        ui.show_residents = !ui.show_residents;
        if (ui.show_residents) ui.show_guests = false;
        refresh();
        return;
    }
    if (!strcmp(key, "view.details")) { ui.show_details = !ui.show_details; refresh(); return; }
    if (!strcmp(key, "view.legacy")) { ui.show_legacy = !ui.show_legacy; refresh(); return; }
    if (!strcmp(key, "preset.rename")) {
        unsigned number = preset_number();
        if (number && ui.host.rename_prompt && !ui.host.rename_prompt(number, ui.presets[number - 1].name, ui.host.user)) {
            copy(ui.notice, sizeof ui.notice, "Could not open the preset name editor.");
            refresh();
        }
        return;
    }
    if (!strcmp(key, "view.guests") && has(SOF_UI_CAP_AUTO_SEAT)) {
        ui.show_guests = !ui.show_guests;
        if (ui.show_guests) ui.show_residents = false;
        refresh();
        return;
    }
    if (!strcmp(key, "music.choose") && has(SOF_UI_CAP_MUSIC) && ui.song_count) { ui.show_songs = !ui.show_songs; refresh(); return; }
    if (!strncmp(key,"song.",5) && has(SOF_UI_CAP_MUSIC)) {
        for (i=0;i<ui.song_count && strcmp(key+5,ui.songs[i].id);i++) {}
        if (i==ui.song_count) return;
        copy(ui.song,sizeof ui.song,ui.songs[i].id);refresh();return;
    }
    memset(&request, 0, sizeof(request));
    request.npc_id = ui.selected;
    request.key = "";
    if (!strcmp(key, "chair.solo") && ui.chair_page) {
        request.action = SOF_UI_CHAIR_SOLO;
        request.chair_entity = ui.chair_page;
        request.key = ui.song;
    } else if (!strcmp(key,"band.open")&&has(SOF_UI_CAP_PARTY)){
        ui.show_band=!ui.show_band;refresh();return;
    } else if (!strcmp(key,"chair.festival") && ui.chair_page && !ui.festival_show && (!ui.party_active||ui.band_only)) {
        request.action=SOF_UI_FESTIVAL_SHOW;request.chair_entity=ui.chair_page;request.key=ui.song;
    } else if (!strcmp(key,"chair.band") && ui.chair_page && !ui.party_active) {
        request.action=SOF_UI_INVITE_BAND;request.chair_entity=ui.chair_page;request.key=ui.song;
    } else if (!strcmp(key, "arm.toggle") && has(SOF_UI_CAP_ARM) && (ui.arm_available || ui.armed)) {
        request.action = SOF_UI_SET_ARMED;
        request.enabled = !ui.armed;
    } else if ((!strcmp(key, "party.start") || !strcmp(key, "party.banquet")) && has(SOF_UI_CAP_PARTY) && !ui.party_active) {
        request.action = !strcmp(key, "party.start") ? SOF_UI_PARTY_START : SOF_UI_BANQUET;
        request.key = ui.song;
    } else if (!strcmp(key, "party.fireworks") && ui.party_active && ui.fireworks_available) {
        request.action = SOF_UI_PARTY_FIREWORKS;
    } else if (!strcmp(key, "party.end") && has(SOF_UI_CAP_PARTY) && ui.party_active) {
        request.action = SOF_UI_PARTY_END;
    } else if (*ui.wardrobe_key && !strcmp(key, ui.wardrobe_key) && !ui.wardrobe_locked &&
               ui.selected && ui.wardrobe_npc == ui.selected) {
        request.action = ui.wardrobe_linked ? SOF_UI_WARDROBE_CLEAR : SOF_UI_WARDROBE_LINK;
    } else if (!strncmp(key, "npc.", 4) && parse_uint(key + 4, &index)) {
        for (i = 0; i < ui.resident_count && ui.residents[i].id != index; ++i) {}
        if (i == ui.resident_count) return;
        request.action = SOF_UI_SELECT;
        request.npc_id = index;
    } else if (key[0] == '@') {
        copy(ui.scene, sizeof(ui.scene), key + 1);
        ui.notice[0] = 0;
        refresh();
        return;
    } else if (!strcmp(key, "seat") && has(SOF_UI_CAP_SEAT) && ui.selected)
        request.action = SOF_UI_SEAT_AT_TARGET;
    else if (!strcmp(key, "release") && has(SOF_UI_CAP_RELEASE) && ui.selected)
        request.action = SOF_UI_RELEASE;
    else if (!strcmp(key, "release.all") && has(SOF_UI_CAP_RELEASE))
        request.action = SOF_UI_RELEASE_ALL;
    else if (!strcmp(key,"scene.bedtimes") && has(SOF_UI_CAP_SCENES) && ui.enabled){request.action=SOF_UI_GATHERING_BEDTIME;request.enabled=!ui.ignore_bedtimes;}
    else if (!strcmp(key, "visit.here") && has(SOF_UI_CAP_VISITS) && ui.selected)
        request.action = SOF_UI_VISIT_HERE;
    else if (!strcmp(key, "visit.return") && has(SOF_UI_CAP_VISITS) && ui.selected)
        request.action = SOF_UI_RETURN_GUEST;
    else if (has(SOF_UI_CAP_AUTO_SEAT) && ui.show_guests && (ui.arm_available || ui.enabled) &&
            (!strcmp(key,"guests.all") || !strcmp(key,"guests.clear"))) {
        request.action=SOF_UI_SET_AUTO_GUEST;
        request.npc_id=0;
        request.enabled=!strcmp(key,"guests.all");
    } else if (has(SOF_UI_CAP_AUTO_SEAT) && ui.show_guests && ui.guest_list_valid &&
               (ui.arm_available || ui.enabled) && !strncmp(key,"guest.",6) && parse_uint(key+6,&index)) {
        for (i=0;i<ui.guest_count && ui.guests[i].id!=index;i++) {}
        if (i==ui.guest_count) return;
        request.action=SOF_UI_SET_AUTO_GUEST;
        request.npc_id=index;
        request.enabled=!ui.guests[i].included;
    } else if (!strcmp(key,"scene.auto_seat")||!strcmp(key,"scene.auto_update")) {
        if (!has(SOF_UI_CAP_AUTO_SEAT)||!ui.enabled||!ui.guest_list_valid||!ui.guests_selected) return;
        const SceneCopy *venue=selected_scene();
        bool update=!strcmp(key,"scene.auto_update");
        if (update ? (!venue || (!preset_number() && !sof_auto_venue_key(venue->id)))
                   : ui.scene_count >= SOF_CONTENT_LEGACY_SCENES) return;
        request.action = SOF_UI_AUTO_SEAT;
        request.key = update?venue->id:"";
        if (deliver(world,&request)) sof_ui_close();
        return;
    }
    else if ((replace || !strcmp(key, "scene.capture")) && can_edit_seats()) {
        const SceneCopy *scene = selected_scene();
        if (scene && scene->assignments && !replace) {
            ui.replacing = *scene;
            snprintf(ui.confirm_key, sizeof ui.confirm_key, "scene.confirm.%u", ++next_confirmation);
            refresh();
            return;
        }
        request.action = SOF_UI_SCENE_CAPTURE;
        request.key = *ui.scene ? ui.scene : "quick";
    } else if (!strcmp(key, "scene.recall") && has(SOF_UI_CAP_SCENES) && selected_scene()) {
        request.action = SOF_UI_SCENE_RECALL;
        request.key = ui.scene;
    } else if (!strncmp(key, "recall.range.", 13) && has(SOF_UI_CAP_SCENES) &&
               (ui.enabled || ui.arm_available) && parse_uint(key + 13, &index) && index <= SOF_RECALL_DEFAULT_METRES && sof_recall_range_valid(index)) {
        request.action = SOF_UI_SET_RECALL_RANGE;
        request.recall_metres = index;
    } else if (!strcmp(key, "scene.save_seat") && has(SOF_UI_CAP_SCENES) && selected_scene() && ui.selected) {
        request.action = SOF_UI_SCENE_SAVE_SEAT;
        request.key = ui.scene;
    } else if (!strcmp(key, "dialogue.say") && has(SOF_UI_CAP_DIALOGUE) && ui.selected) {
        request.action = SOF_UI_DIALOGUE_TRIGGER;
        request.key = "idle";
    } else if (!strcmp(key, "dialogue.reload") && has(SOF_UI_CAP_DIALOGUE))
        request.action = SOF_UI_DIALOGUE_RELOAD;
    else if (!strcmp(key, "music.repeat") && has(SOF_UI_CAP_MUSIC) && ui.enabled) {
        request.action = SOF_UI_MUSIC_REPEAT;
        request.enabled = !ui.repeat_song;
    }
    else if (!strcmp(key, "music.play") && has(SOF_UI_CAP_MUSIC) && ui.music_ready && selected_song()) {
        request.action = SOF_UI_MUSIC_START;
        request.key = ui.song;
    }
    else if (!strcmp(key, "music.stop") && has(SOF_UI_CAP_MUSIC) && ui.music_playing)
        request.action = SOF_UI_MUSIC_STOP;
    else if (!strcmp(key, "schedule.toggle") && has(SOF_UI_CAP_SCHEDULES)) {
        request.action = SOF_UI_SET_SCHEDULES;
        request.enabled = !ui.schedules;
    } else if (!strcmp(key, "gather") && has(SOF_UI_CAP_GATHER) && ui.selected)
        request.action = SOF_UI_GATHER;
    else if (!strcmp(key, "follow") && has(SOF_UI_CAP_FOLLOW) && ui.selected)
        request.action = ui.following ? SOF_UI_STOP_FOLLOW : SOF_UI_FOLLOW;
    else return;
    if (!ui.enabled && request.action != SOF_UI_SET_ARMED && request.action != SOF_UI_MUSIC_STOP &&
        request.action != SOF_UI_CHAIR_SOLO && request.action != SOF_UI_INVITE_BAND && request.action != SOF_UI_FESTIVAL_SHOW &&
        request.action != SOF_UI_BANQUET && request.action != SOF_UI_PARTY_START && request.action != SOF_UI_PARTY_END) return;
    deliver(world, &request);
}

bool sof_ui_init(const EmfApi *api, const SofUiHost *host) {
    const char *id;
    if (ui.initialized) sof_ui_close();
    memset(&ui, 0, sizeof(ui));
    if (!api || api->size < offsetof(EmfApi, window_close) + sizeof(api->window_close) ||
        !api->window_open || !api->window_update || !api->window_close || !host || !host->dispatch) return false;
    id = host->window_id ? host->window_id : "staffonlyfans.menu";
    if (!valid_id(id)) return false;
    ui.api = api;
    ui.host = *host;
    copy(ui.id, sizeof(ui.id), id);
    ui.host.window_id = ui.id;
    ui.generation = ++next_generation;
    ui.initialized = true;
    return true;
}

bool sof_ui_toggle(EmfWorld *world) {
    EmfWindowDef def;
    if (!ui.initialized) return false;
    if (ui.open) { sof_ui_close(); return true; }
    if (!world || world != ui.world || !ui.snapshot) return false;
    ui.confirm_key[0] = 0;
    renew_wardrobe_key();
    ui.generation = ++next_generation;
    build();
    def = definition();
    ui.open = true;
    sof_ui_hint(NULL);
    if (!ui.api->window_open(&def)) {
        ui.chair_page = 0;
        ui.open = false;
        copy(ui.status, sizeof(ui.status), "Cannot open panel: close the other EMF window or wheel.");
        return false;
    }
    return true;
}

bool sof_ui_open_chair(EmfWorld *world, uint32_t chair) {
    if (ui.open || !chair || !ui.snapshot || world != ui.world) return false;
    ui.chair_page = ui.musician_chair = chair;
    if (sof_ui_toggle(world)) return true;
    ui.chair_page = 0;
    return false;
}

void sof_ui_update(EmfWorld *world, uint32_t selected_npc, const SofUiSummary *summary) {
    size_t i;
    if (!ui.initialized) return;
    if (!world || !summary) {
        sof_ui_hint(NULL);
        sof_ui_close();
        ui.world = NULL;
        ui.snapshot = false;
        ui.selected = 0;
        ui.resident_count = ui.scene_count = ui.preset_count = 0;
        ui.music_ready = ui.music_playing = false;
        ui.music_artist[0] = 0;
        ui.song[0] = ui.music_now_playing[0] = 0;
        ui.song_count = 0;ui.show_songs = false;
        ui.guest_count = ui.guests_selected = 0;ui.show_guests = false;
        ui.scene[0] = 0;
        return;
    }
    if (ui.snapshot && (world != ui.world || summary->session != ui.session)) {
        sof_ui_close();
        ui.scene[0] = 0;
        ui.show_residents = ui.show_details = ui.show_songs = ui.show_guests = ui.show_legacy = false;
        ui.song[0] = 0;
        ui.notice[0] = 0;
    }
    ui.world = world;
    ui.session = summary->session;
    ui.snapshot = true;
    ui.selected = selected_npc;
    ui.capabilities = summary->capabilities;
    ui.band_only=summary->band_only;ui.festival_show=summary->festival_show;
    ui.enabled = summary->controls_enabled;
    ui.schedules = summary->schedules_enabled;
    ui.following = summary->following;
    ui.arm_available = summary->arm_available;
    ui.armed = summary->armed;
    ui.music_ready = summary->music_ready;
    ui.music_playing = summary->music_playing;
    ui.repeat_song = summary->repeat_song;
    ui.ignore_bedtimes = summary->ignore_bedtimes;
    ui.musician_chair = summary->musician_chair;
    if (ui.chair_page && ui.chair_page != ui.musician_chair) ui.chair_page = 0;
    ui.party_active = summary->party_active;
    ui.fireworks_available = summary->fireworks_available;
    copy(ui.party_status, sizeof ui.party_status, summary->party_status);
    copy(ui.music_artist, sizeof(ui.music_artist), summary->music_artist);
    copy(ui.music_now_playing, sizeof(ui.music_now_playing), summary->music_now_playing);
    ui.song_count = 0;
    if (has(SOF_UI_CAP_MUSIC) && summary->songs) {
        size_t n=summary->song_count>SOF_UI_MAX_SONGS ? SOF_UI_MAX_SONGS : summary->song_count;
        for (i=0;i<n;i++) {
            const SofUiSong *song=&summary->songs[i];
            if (!valid_song_id(song->id) || !song->duration_ms || song->duration_ms>60000) continue;
            SongCopy *row=&ui.songs[ui.song_count++];
            copy(row->id,sizeof row->id,song->id);copy(row->name,sizeof row->name,song->name);row->duration_ms=song->duration_ms;
        }
    }
    if (!selected_song()) {
        ui.song[0]=0;
        for(i=0;i<ui.song_count;i++)if(summary->music_default_id && !strcmp(summary->music_default_id,ui.songs[i].id))copy(ui.song,sizeof ui.song,ui.songs[i].id);
        if (!*ui.song && ui.song_count) copy(ui.song,sizeof ui.song,ui.songs[0].id);
    }
    copy(ui.world_label, sizeof(ui.world_label), summary->world_label);
    copy(ui.status, sizeof(ui.status), summary->status);
    copy(ui.visit_recovery, sizeof(ui.visit_recovery), summary->visit_recovery);
    copy(ui.recall_key, sizeof(ui.recall_key), summary->recall_key);
    copy(ui.recall_status, sizeof(ui.recall_status), summary->recall_status);
    copy(ui.recall_short, sizeof(ui.recall_short), summary->recall_short);
    ui.recall_metres = sof_recall_range_valid(summary->recall_metres) ? summary->recall_metres : SOF_RECALL_DEFAULT_METRES;
    ui.guest_list_valid=summary->guest_list_valid;
    ui.guest_count=summary->guests?summary->guest_count:0;
    if(ui.guest_count>SOF_UI_MAX_RESIDENTS)ui.guest_count=SOF_UI_MAX_RESIDENTS;
    ui.guests_selected=0;
    for(i=0;i<ui.guest_count;i++) {
        const SofUiGuest *g=&summary->guests[i];
        ui.guests[i].id=g->npc_id;ui.guests[i].included=g->included;ui.guests[i].loaded=g->loaded;
        copy(ui.guests[i].name,sizeof ui.guests[i].name,g->name);
        if(g->included)ui.guests_selected++;
    }
    ui.resident_count = summary->residents ? summary->resident_count : 0;
    if (ui.resident_count > SOF_UI_MAX_RESIDENTS) ui.resident_count = SOF_UI_MAX_RESIDENTS;
    for (i = 0; i < ui.resident_count; ++i) {
        ui.residents[i].id = summary->residents[i].npc_id;
        ui.residents[i].assigned = summary->residents[i].assigned;
        copy(ui.residents[i].name, sizeof(ui.residents[i].name), summary->residents[i].name);
        copy(ui.residents[i].status, sizeof(ui.residents[i].status), summary->residents[i].status);
    }
    update_wardrobe(summary);
    ui.scene_count = summary->scenes ? summary->scene_count : 0;
    if (ui.scene_count > SOF_UI_MAX_SCENES) ui.scene_count = SOF_UI_MAX_SCENES;
    for (i = 0; i < ui.scene_count; ++i) {
        copy(ui.scenes[i].id, sizeof(ui.scenes[i].id), summary->scenes[i].id);
        copy(ui.scenes[i].name, sizeof(ui.scenes[i].name), summary->scenes[i].name);
        ui.scenes[i].assignments = summary->scenes[i].assignment_count;
    }
    ui.preset_count = summary->presets ? summary->preset_count : 0;
    if (ui.preset_count > sizeof ui.presets / sizeof ui.presets[0])
        ui.preset_count = sizeof ui.presets / sizeof ui.presets[0];
    for (i = 0; i < ui.preset_count; ++i) {
        copy(ui.presets[i].id, sizeof ui.presets[i].id, summary->presets[i].id);
        copy(ui.presets[i].name, sizeof ui.presets[i].name, summary->presets[i].name);
        ui.presets[i].assignments = summary->presets[i].assignment_count;
    }
    if (!selected_scene())
        copy(ui.scene, sizeof(ui.scene), ui.preset_count ? ui.presets[0].id : ui.scene_count ? ui.scenes[0].id : "quick");
    refresh();
}

void sof_ui_close(void) {
    bool was_open = ui.open;
    ui.confirm_key[0] = 0;
    ui.chair_page = 0;
    ui.open = false;
    sof_ui_hint(NULL);
    ui.generation = ++next_generation; /* queued events from the old window are stale */
    if (ui.initialized && was_open) ui.api->window_close(ui.id);
}

bool sof_ui_is_open(void) { return ui.open; }
