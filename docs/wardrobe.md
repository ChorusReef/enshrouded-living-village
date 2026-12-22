# Change Outfit

Dress an armour mannequin, walk up to a rescued resident and choose **Change Outfit** in their conversation. You can use real cosmetic items or compatible ordinary armour. The resident takes on the look. The mannequin keeps the items and continues to show them. The wardrobe creates no extra items, changes no stats and offers no weapons.

## Who can change outfits?

These 13 residents have compatible bodies and equipment records on game data 1326332 and 1317040.

- Anton Godwin
- Captain Melville Fontane
- Gabrielle Fairburn
- Gunther Galeforth
- Hannah Reed
- Hugo Vanderhall
- Kaori Conway
- Loraine Crim
- Marianne Reed
- Mei-Yin Chen
- Oscar Godwin
- Ramone Jones
- Robert Gibson

Seven other modular residents have weaker evidence for equipment storage. Eight have dedicated bodies. This release leaves both groups alone. A compatible body does not guarantee a clean fit with every hat or hairstyle.

**Whisper is an extra resident with a fixed outfit.** Equip the Summoning Staff, select **Whisper** by name and place her in your base. Her staff icon uses Hannah's portrait. She has her own identity and needs no mannequin. You won't see **Change Outfit** in her conversation.

### Give Whisper a name

1. Close the game. In the game's `mods/lv-whisper/` folder, create a plain UTF-8 text file named `name.txt` beside `mod.json`.
2. Put just the name on one line, for example **Lyra**. Use 1–32 characters without markup or braces. Save the file and restart the game.
3. Look for that name on the Summoning Staff and in her conversation heading in English. If she already lives in your village, leave her in place. Her identity, suit and saved equipment stay the same.

The name applies to every world on this installation using the included Whisper patch. To go back to **Whisper**, move `name.txt` out of the folder with the game closed and restart. A blank or invalid file also restores the default. Keep a copy of your file when upgrading.

## Try the Jester Hat

1. Follow [the installation steps](../START%20HERE.md) for a private offline Local world. Leave the chair controls off. Place a normal armour mannequin near Hannah Reed and put the Jester Hat on it using the game's inventory screen.
2. Talk to Hannah and choose **Change Outfit**. A silent “What should I wear?” reply and a small EMF panel appear. The panel uses the resident in front of you. There is no separate rotating preview. Stay within 5 m while choosing.
3. If several mannequins are available, use **Previous** and **Next outfit**. Check the item names and distance. The panel lists up to 16 loaded, dressed stands within 48 m of Hannah. It shows her current stand first when available, then the nearest free ones. Each resident uses one stand. You cannot combine pieces from different stands or share one between residents.
4. Select **Head** if the hat is marked **Not selected**. **Wear all** selects the full outfit. Click a filled row to toggle it. The five rows are **Head**, **Chest**, **Hands**, **Legs** and **Feet**. Empty and unselected rows leave the resident's usual appearance in place.
5. Check the rows marked **Selected** and choose **Apply and close**. The panel saves the link and closes. Advance the reply to return to the conversation. To leave without saving, use **Cancel**, Back or the close button.

### Change, remove or reclaim pieces

| What you want | What to do |
| --- | --- |
| Keep the outfit but show the resident's normal head | Open **Change Outfit**, deselect **Head** and choose **Apply and close**. |
| Swap one item | Replace it on the mannequin. If the slot is excluded, select it in **Change Outfit** and apply. |
| Take an item back | Move it from the stand into your bag. Its visual contribution goes away. Emptying the display keeps its link. |
| Free the stand or restore the resident | Choose **Restore defaults → Apply and close**. This clears the link even if the display is gone. Applying with no pieces selected also unlinks. |
| Move the display or change its pose | Restore defaults first, move the display, then link it again. |

### If the outfit disappears

The resident and mannequin must both be loaded. Return near both and allow about 15 seconds for the game and mod to find them again. Saved outfits can return with chair controls off. If a piece clips, deselect that row or try another item. Individual dyes and customisations have limited test coverage. Some items use a generic label such as **Headwear** when the game cannot provide a name.

If the conversation choice is missing, check the resident's rescue status and the two installation directories in [START HERE](../START%20HERE.md). The added text is in English. If the panel will not open, close F8, finish any seating changes and stand close to the resident. An **Outfit unchanged** message means the game could not confirm the requested change. Check the stand and reopen the conversation before trying again.

### The F8 alternative

For a whole outfit, turn on chair controls in **F8**, stand within 3 m of exactly one armour mannequin and choose a spawned resident using **Choose resident**. Select **Wear nearby mannequin's outfit** to link the dressed stand or **Restore normal outfit** to unlink. This route applies the change directly. The **Active** status means the client accepted the resident and display data. Inspect the character to check the fit.

## Read the implementation in four steps

### 1. Identify the resident and the exact menu choice

The [conversation patch](../wardrobe-talk/mod/src/mod.lua) appends a choice to each supported resident's dialogue using their existing rescue condition. Each choice has its own ID. The [listener](../runtime/wardrobe/wardrobe_talk.h) checks a fresh selection against the [roster](../runtime/wardrobe/talk_roster.h), including actor, preset and option. A greeting alone never opens the panel. The host verifies the current world, session and distance again when applying. It also checks that the chosen stand and clothes still match what the player saw.

For F8, follow `update_wardrobe`, `renew_wardrobe_key` and `build_wardrobe` in [ui.c](../runtime/ui/ui.c). The widget key identifies a resident, an operation and a generation. A click submitted while Hannah was selected must never change Hugo's appearance. The [controller](../runtime/controller.c) queues the request and checks session, world and selection again before delivery. See `test_wardrobe` in [test_ui.c](../runtime/ui/test_ui.c) for stale-click cases.

### 2. Resolve a real display and validate the stack

[wardrobe_links.h](../runtime/wardrobe/wardrobe_links.h) keeps three sets of data separate.

| Lifetime | Data | Why |
| --- | --- | --- |
| Saved link | World identity, slot, authored NPC ID, display pose, three fixed-point coordinates and excluded slots | Rebuild the outfit when entity numbers change. |
| Host session | Current actor, display and checked stacks | Reject an ambiguous display, wrong item category or broken item. |
| Client draw | Matching local actor, preset, display and a five-bit mask | Make a short-lived selection copy. No component pointer survives a tick. |

Check `lv_stand` before reading the display. A collection identifier alone can also identify unrelated furniture. The additional hierarchy, model flag, pose and slot count narrow the match. `lv_stack_set` checks the native inventory. An emptied stack may retain its item type. Quantity determines whether the position is occupied. Where an item instance exists, verify that its recorded owner, slot and type agree with the inventory. Some genuine cosmetics have no independent instance.

The pinned [compatibility table](../runtime/wardrobe/clothing_table.h) contains numeric identities. A new build needs fresh checks of the item categories, model hierarchy, resident templates, presets, display and engine layouts. The native vanity flag was checked separately. Missing armour stats alone would misclassify another 25 records.

| Display index | Native item category | Selection field | Compatible IDs | Flagged cosmetics |
| --- | --- | --- | ---: | ---: |
| 0 | Armour_Head | vanityHead | 171 | 51 |
| 1 | Armour_UpperBody | vanityUpperBody | 164 | 45 |
| 2 | Armour_Arms | vanityArms | 159 | 37 |
| 3 | Armour_LowerBody | vanityLowerBody | 162 | 39 |
| 4 | Armour_Feet | vanityFeet | 162 | 40 |

### 3. Change one draw

Hannah already has a head covering. Adding a separate hat mesh can leave the old covering in place. The game already knows how to choose between vanity and armour layers. Give it a new *reference* for one drawing call and let it make that choice.

Read `lv_view_tick` and then `draw_actor` in [wardrobe_render.c](../runtime/wardrobe/wardrobe_render.c). The client validates the current session, preset, actor, display and stacks. A renderer lock protects a short copy of the checked values. The lock is released before calling the original renderer.

On this build a slot reference contains the **display entity** in its low 32 bits and the **index in the display inventory** in its high 32 bits. Putting the item type ID in that field would address the wrong thing. The following is the essential operation once the inputs have passed all the guards.

```c
// Windows x64, builds 1326332 and 1317040. The first five references are vanity slots.
_Alignas(16) unsigned char selection[216];
memcpy(selection, in->selection, sizeof selection);
for (unsigned i = 0; i < 5; ++i) {
    if (!(mask & (1u << i))) continue;
    uint64_t ref = (uint64_t)display_entity | ((uint64_t)i << 32);
    memcpy(selection + i * sizeof ref, &ref, sizeof ref);
}
LvRenderInputs draw = *in;
draw.selection = selection;
render_original(&draw);
```

The resident's armour references, hair, face, inventory and saved preset remain untouched. On the next normal draw the original selection is available again. A visual refresh can depend on the engine. No global hair-hiding change or forced model rebuild is needed in the tested renderer.

### 4. Recover safely

The controller stores the links and excluded slots beside the world's staff configuration in `residents.json.outfits-<identity>.v2`. It verifies the world and previous contents, writes through a temporary file and reads it back. The checksum catches accidental corruption. Keep these files with the matching world's backup.

If there is no `.v2` file, the controller can read an earlier `.v1` file. Only a deliberate outfit edit writes the new version. The old file stays intact. A broken `.v2` blocks changes to prevent an old link from reappearing. Restore the matching backup with the game closed. An older controller reads its earlier choices and cannot recover later slot selections.

The host recognises a display by pose and position, including the exact truncation the game uses when saving. The client handles its lower position precision separately after entity matching. Two displays at merely similar positions must never count as a match. A replacement of the same pose at the exact stored position does count as the same wardrobe.

For an offline exercise, set only bit 0 and compare every byte of the copied and original selections outside bytes 0–7. Repeat for all 31 non-empty masks. Change the actor ID, then change the world session. Both changes must prevent projection. For a reload test preserve the link file, give the display and actor new entity numbers and re-resolve them from their durable identities. Try a second matching actor and require an ambiguous match to suspend the preview.

## How Whisper's fitted suit works

In [Whisper's Lua patch](../festival/mods/lv-whisper/src/mod.lua), `display_name` supplies text for two localisation keys. The staff item, resident record and dialogue heading share the key ending in `3a04`. The summon description uses `3a11`. Keep these keys and the actor, staff and preset IDs fixed when changing the text.

Follow `sections` in the same file. The patch makes local copies of six fitted models covering the collar, chest, waist, hips and legs. Each copy points to one new material. The installed game supplies the geometry, skeleton and animation. Chorus Reef drew the charcoal and gold pattern, baked it onto the fitted surfaces and derived the raised trim from the pattern. The [CC0 artwork](../festival/mods/lv-whisper/assets) contains four maps and their small streaming tails. The maps control colour, surface relief, material properties and tint.

Two details matter when you try this yourself.

1. **Give the game a lower-body item.** An empty slot can bring back starter trousers. Whisper's leggings use the fitted hip model and hide the matching body section so the game draws it once. Sage gloves and Rogue boots complete the outfit.
2. **Test an already placed resident.** A saved inventory can keep earlier item IDs even after you change the preset. The `legacy` loop maps four earlier Whisper items to the current appearance. Keep those IDs stable and give each item a matching UI texture. The staff needs the texture when it opens the menu.

### Try a glove colour variant

In a separate test copy, edit the existing `dye.color0` assignment in `lv-whisper/src/mod.lua`. Keep the assignment before the `legacy` loop so both versions of the gloves receive it. These values switch the two accent channels to white while retaining the dark centre channel.

```lua
local dye = gloves.itemColorCombinationSetup
assert(dye.isSet, 'Sage glove dye unavailable')
dye.color0, dye.color1, dye.color2 = 4294967295, 4280952102, 4294967295
```

Run the content patch again with just one copy of Whisper installed. **Offline check on 1326332.** We read the patched data back and confirmed both Whisper glove IDs received the new values. The original Sage gloves stayed unchanged. The result under in-game lighting still needs a visual check.

## What the checks establish

**CODE VERIFIED.** The compatibility table recognises 818 clothing IDs. Stock data on each checked build contained 812 of them, including all 212 native vanity items. Some IDs are internal. The counts do not establish that every item is obtainable.

**SIMULATED.** All 13 residents passed 31 slot masks each. Separate CPU emulation on Hannah, repeated on 1326332, tested all 212 vanity IDs individually against the game's selection and visibility code with synthetic world and scene services. Each unlink restored all 788 bytes of the render record. Jester Hat hid hair, Noble Diadem allowed hair, and a complete five-piece Noble outfit rendered in the fixture. Host/client fixtures covered removal, replacement, cold restart with changed entity IDs, disarming and invalid records. The development fixtures using installed game data stay separate from this source package.

**SIMULATED on 1326332.** We also ran the native clothing selector and actor routines with synthetic scene services for each of the 13 presets and all 212 vanity items. All 2,756 apply and remove pairs restored the visible layers and models. Four residents without hats (Ramone, Gabrielle, Mei-Yin and Gunther) kept a colour value in the empty head slot. A second hat produced the same result as a fresh renderer. These tests cannot detect clipping on the screen.

**TESTED offline.** The patched game data retained the original 56 dialogue choices and three crafting entries across these residents. All 13 gained **Change Outfit**. Simulated selections covered Apply, Cancel, removing a hat, restoring defaults and reloading with chair controls off. Fixtures also exercised importing an older outfit file and rejecting a changed display.

**ENGINE/LIVE and VISUALLY VERIFIED in an earlier pilot.** Hannah and Gabrielle displayed the native choice and opened the matching panel. Hannah's original head covering returned after restoring defaults. Gabrielle kept her four selected pieces after a restart, with her hair visible and the hat excluded. These observations cover two residents. They cannot establish visual fit, streaming or reload behaviour across the full roster. Earlier research found hand and arm attachment points. Working bow use remains unproven and outside this feature.

**ENGINE/LIVE and VISUALLY VERIFIED in the expanded 1317040 build.** Captain Melville kept **Craft** above **Change Outfit**. After a full restart his Jester Hat and Noble outfit reappeared with chair controls off. Deselecting only Head returned his tricorn. Restoring defaults brought back his usual coat. The five items stayed on the stand. Marianne Reed opened her own panel and could not claim the Captain's linked display. The rehearsal helper opened each nearby resident's native conversation. We clicked the actual dialogue choice. These checks cover four residents across the two builds. The other nine have offline coverage.

**ENGINE/LIVE and VISUALLY VERIFIED on 1326332.** With optional dialogue installed, Captain Melville kept Craft and gained Change Outfit. We used a helper to open the native conversation because automated E presses left the interaction prompt visible. Mouse clicks on Change Outfit, Wear all and Apply and close saved the outfit. His Jester Hat and Noble clothing reappeared after a full restart. All five named rows were selected while chair controls were off. Removing Head restored the tricorn. Restore defaults cleared the saved link and returned his usual coat. The host and client still showed one of each garment on the mannequin. This live check covers one resident on this build. The initial E interaction is unconfirmed.

[Return to the Living Village Guide](../Living%20Village%20Guide.md)
