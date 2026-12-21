# Living Village 1.0

**Use standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) with its content patcher for Enshrouded 1326332.** Kiln is not required. This release was tested with standalone EMF on Windows x64 in private, offline Local worlds. You’ll also need Node.js 24 for setup.

Talk to one of 13 rescued residents and choose **Change Outfit** to dress them using real clothing on an armour mannequin. Use the Summoning Staff for seating and saved gatherings. Bed recovery is included. Ambient dialogue and Valory's locally prepared music are optional. The private Festival, NPC Studio, companion and combat projects are separate.

The 1326332 test covered Captain Melville's native menu, applying clothing, a full restart and removal. A test helper opened the conversation after automated keypresses left the Talk prompt on screen. Ordinary keyboard entry and the other 12 residents still need in-game confirmation on this build.

## Before copying anything

Check the game data number at the bottom left of the main menu. For **1326332** (Steam build **27410447**), use standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) with its content patcher. This release requires C API 49. When upgrading, replace the controller, conversation patch and bed recovery files together. Living Village 1.0.0 bundles staff, wardrobe and bed modules numbered 0.2.20. The older name Only Staff Fans can still appear in EMF for the staff module. Keep its existing folders and world profiles.

The previous **1317040** client (Steam build **27093864**) retains its own profile for [EMF 0.6.24](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.24). For any other build, wait for a matching version. The controller verifies the executable before using native functions. Do not bypass a refused build.

Close Enshrouded. Back up your saves and existing mod folders before changing anything. Keep your existing world bindings, arrangements, outfits, music and custom dialogue. If you have the private Festival controller, keep that installation separate. Both packages use the same DLL name and installing one over the other replaces it.

## Install the player ZIP

1. Install standalone EMF separately with its content patcher. Look for `emf/emf_content.dll` beside `emf/emf_core.dll`. Extract the player ZIP outside the game. Copy the **contents of `game`** into the folder containing `enshrouded.exe`. Leave the source and setup tools outside the game.
2. Check the three folders below. Install the conversation and the controller from the same ZIP, even when upgrading from an earlier candidate. An old controller can leave you with a dialogue choice that opens nothing.

| Path relative to the game folder | What belongs there |
| --- | --- |
| `mods/lv-wardrobe-talk/` | `mod.json` and `src/mod.lua` add the conversation choice. |
| `emf/mods/resident_controls/` | `mod.json`, `resident_controls.dll` and `ui/` provide the outfit panel and staff controls. |
| `emf/mods/resident_rally/` | `mod.json` and `resident_rally.dll` provide bed recovery. |

### Set up your Local world

For an imported world, resolve any duplicate ID warning in the game's save manager first. **Use this ID only here** lets the selected world keep its identity and gives the other copies new IDs. Select the original if you want it to keep its identity. Check the confirmation text before proceeding. Load the copy once and quit normally.

With the game closed, use Node.js 24 in the extracted player folder. Replace the game path, label and example slot **8** with your own. Use the Local slot shown in the game. The first command reads the save header and writes separate mod configuration. If the world is already configured, start with the second command.

```powershell
node music-setup/configure-world.cjs --game "<game folder>" --slot 8 --name "My village"
node music-setup/configure-world.cjs --check --game "<game folder>" --slot 8
```

Look for **Setup matches** and load that Local world offline. The dialogue choice can appear across this installation, but the outfit panel requires a configured private offline world. Leave chair controls off if you just want to change outfits.

## Your first session

### Dress a resident

1. Put a Jester Hat or other compatible clothing on a free, standard in-game armour mannequin near a rescued resident such as Hannah Reed. Use one mannequin per resident. Keep it within 48 m of the resident and close enough for the game to load both.
2. Talk to Hannah and choose **Change Outfit**. A small EMF panel opens beside the conversation. Use **Previous** or **Next outfit** if several mannequins are available.
3. For just the hat, leave only **Head** selected. Choose **Wear all** for a full outfit. Check the rows marked **Selected**. Choose **Apply and close** to save or **Cancel** to discard. Advance the resident's reply to return to the conversation.

The clothes stay on the mannequin and remain visible there. Changing an item on the display changes that selected slot. No wearable copy is created and no stats change. To free the mannequin or remove the outfit, choose **Change Outfit → Restore defaults → Apply and close**. This works even if the stand is gone. Unlink before moving a stand.

### Use the staff

Press **F8** or **Ctrl + Left Alt + M** and choose **Turn on chair controls**. Check other EMF mods for overlapping F6 through F9 shortcuts.

| Action | Control |
| --- | --- |
| Seat a resident | Select them with the Summoning Staff, aim at an empty chair within 10 m and press **F7**. |
| Release their seat | **F6**. Saved layouts stay available. |
| Link a whole outfit through F8 | Stand within 3 m of exactly one dressed mannequin. Use **Choose resident** in F8, then **Wear nearby mannequin's outfit**. **Restore normal outfit** clears an existing link. |
| Save or load | Choose a numbered row under **Saved seating**. Save the held seats, rename the layout or load its available seats. A full replacement asks for confirmation. |
| Preview a gathering | Pick the guests and **Preview seating**, then aim at the floor near chairs. **F9** confirms the preview and **F8** cancels. |

F8 lists only spawned residents. Outfits are separate from chair layouts. They can return automatically with chair controls off once the offline world, resident and display are available. Bed recovery runs independently in configured worlds. After a resident wakes, give them a moment to leave on their own. For a wandering resident still standing on their bed, the mod looks for a clear spot on the same floor. A blocked room can still prevent recovery. Keep a walkable aisle beside the bed. If several residents stand still while you build, put the construction hammer away. The game can keep them waiting for the building cursor to clear. Residents set to 0 m are excluded from automatic morning moves.

### If something is missing

- **No Change Outfit row** — Check the roster in the player ZIP's `source/docs/wardrobe.md`, the resident's rescue status, the content patcher and the mod locations above. Restart after installation. The added conversation text is in English.
- **No panel** — Finish any gathering or seating change, close F8 and stay near the resident. If you see **Offline only**, check the session type and that the game can write `enshrouded.log` beside its executable. The wardrobe reads that log to verify offline play.
- **No available outfits** — Check that the mannequin holds compatible clothing and is free or already linked to this resident. Return near both the stand and resident after travel. If the stand moved or changed pose, restore defaults and link it again.

## Optional modules

- **Dynamic NPC Dialogue** adds ambient lines independently of Change Outfit. With content patching enabled, copy the contents of `optional/dialogue/game` into the game only if you want this module. Keep your own `mods/dynamic-npc-dialogue/MY_DIALOGUE.txt` and `packs`. For a first personal file, copy the template from `defaults/MY_DIALOGUE.txt` into the mod's root. Restart after editing.
- **Music** uses local game resources. With the game closed, choose a new private folder outside your installation and saves. Run the commands below, then seat Valory and choose a song in F8. Do not redistribute the generated audio.

```powershell
node music-setup/prepare-music.cjs --game "<game folder>" --output "<new private music folder>"
node music-setup/install-music.cjs install --game "<game folder>" --source "<prepared music folder>"
```

## Roll back

Release seats and turn chair controls off. Close the game. If you installed music, use `node music-setup/install-music.cjs restore --game "<game folder>"` first.

Back up `emf/mods/resident_controls/worlds.ini`, its sibling `worlds/` folder and your custom dialogue. Keep both `.v1` and `.v2` outfit files. This version reads older links and saves changes in `.v2`. Older controllers can see only their earlier choices.

Restore the previous folders or move only the modules you added outside the active mod directories. Remove **both** `mods/lv-wardrobe-talk` and its matching `emf/mods/resident_controls` when uninstalling. Include `emf/mods/resident_rally`. If you added the optional dialogue module, include both `mods/dynamic-npc-dialogue` and `emf/mods/dynamic_npc_dialogue`. Keep your backups. The game retains the clothes on the mannequins.

The player ZIP includes the corresponding source and the **Living Village Guide** under `source`. The source ZIP contains the same material at its root. Read the guide's wardrobe chapter for the roster, implementation and evidence. The optional private show has its own developer lesson there.
