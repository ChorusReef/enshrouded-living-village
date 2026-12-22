# Living Village 1.1 · Festival

**Use standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) with its content patcher and Lua Scripts for Enshrouded 1326332.** Kiln is not required. This build is for Windows x64 and private, offline Local worlds. You’ll also need Node.js 24 for setup.

Talk to one of 13 rescued residents and choose **Change Outfit** to dress them using real clothing on an armour mannequin. Use the Summoning Staff for seating and saved gatherings. Bed recovery is included. The Festival is included. For the full concert, complete the world and music setup below. Ambient dialogue is included as a separate option.

For the outfit roster, clipping notes and in-game test coverage see the wardrobe guide in `source/docs/wardrobe.md`.

## Before copying anything

Check the game data number at the bottom left of the main menu. For **1326332** (Steam build **27410447**), use standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) with its content patcher. This release requires C API 49. When upgrading, replace the controller, conversation patch and bed recovery files together. Living Village 1.1.0 replaces the 1.0 staff controller in place. Bed recovery and the wardrobe conversation patch retain version 0.2.20. Keep its existing folders and world profiles.

The previous **1317040** client (Steam build **27093864**) retains its own profile for [EMF 0.6.24](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.24). For any other build, wait for a matching version. The controller verifies the executable before using native functions. Do not bypass a refused build.

Close Enshrouded. Back up your saves and existing mod folders before changing anything. Keep your existing world bindings, arrangements, outfits, music and custom dialogue. Install one copy of `resident_controls` only. If upgrading from 1.0, use the existing folders. Do not remove `worlds.ini` or `worlds/`.

**If you already have a custom Whisper**, use a copy of your world to test the upgrade. Only one mod should register her. Keep any other custom resident providers your world depends on. Back up their files and your saves before changing providers.

## Install the player ZIP

1. Install standalone EMF separately. Check for `emf/emf_content.dll`, `emf/emf_core.dll` and `emf/mods/lua/lua.dll`. Enable EMF’s **Lua Scripts** (1.43.0 in the manual bundle) and content patching. Extract the player ZIP outside the game. Copy the **contents of `game`** into the folder containing `enshrouded.exe`. Leave the source and setup tools outside the game.
2. Check the folders below. Install the conversation and the controller from the same ZIP, even when upgrading from an earlier candidate. An old controller can leave you with a dialogue choice that opens nothing.

| Path relative to the game folder | What belongs there |
| --- | --- |
| `mods/lv-whisper/` | Whisper, her staff entry and her fixed outfit. Keep the `assets` folder intact. |
| `mods/musicians-chair/` | The Workbench recipe and placeable stage chair. |
| `mods/band-performance/`, `mods/conductor-emotes/`, `mods/festival-wisp-lights/` | Instruments, conductor gestures and temporary lights. |
| `emf/mods/band_reference/` | **Living Village - Festival Lights** runs the show. Keep all its Lua files together. |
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

Look for **Setup matches**. For the Festival, keep the game closed and [prepare the music](#your-first-festival) next. Otherwise, load that Local world offline. The dialogue choice can appear across this installation, but the outfit panel requires a configured private offline world. You can leave chair controls off if you just want to change outfits.

## Meet Whisper

Open the Summoning Staff, choose **Whisper** and place her where you want her to live. Her fitted charcoal-and-gold suit, sleeves and boots come with her. She keeps this outfit and has no **Change Outfit** choice. The 13 wardrobe residents still use real clothes on mannequins. See `source/docs/wardrobe.md` to learn how her outfit was made.

**Rename Whisper.** Close the game. In `mods/lv-whisper/`, beside `mod.json`, create a plain UTF-8 file called `name.txt`. Type one name of 1–32 characters, such as `Lyra`, and restart. Look for that name on the Summoning Staff. The English name changes across this installation. Her outfit and identity stay the same. Delete `name.txt` and restart to bring back the name Whisper.

## Your first Festival

**Prepare the music once with the game and server closed.** Run these commands in PowerShell from the extracted player folder. Set `$Game` to the folder containing `enshrouded.exe`. Keep this PowerShell window open for the next steps.

```powershell
$Game = 'C:\Games\Enshrouded'
node music-setup/install-music.cjs status --game "$Game"
```

| Status | Next step |
| --- | --- |
| **Not managed by this installer** or **Restored** | Continue to preparation below. |
| **Installed**, **15** files | Restore the previous solo installation first with `node music-setup/install-music.cjs restore --game "$Game"`. Then prepare the Festival music. |
| **Installed**, **75** files | You can keep playing the original 15 songs. To add *The Borrowed Stars*, prepare a fresh folder below first. Once all 80 files pass, run `node music-setup/install-music.cjs restore --game "$Game"` before installing the new music. |
| **Installed**, **80** files | If the music is intact, [skip to building the stage](#build-the-stage-and-start-the-show). Status reports the installation record. It does not recheck every file. |
| **Prepared** or **RecoveryNeeded** | An installation was interrupted. Run `node music-setup/install-music.cjs restore --game "$Game"` before retrying. If it reports an edited file, preserve your edits and backups. Stop here until the mismatch is resolved. |

Choose an absolute path for `$Score` outside the game and your saves. The script creates this folder, so choose a name that does not already exist.

```powershell
$Score = 'C:\Games\VillageMusic11'
node music-setup/prepare-music.cjs --game "$Game" --output "$Score"
```

Wait for **Validated all 80 files**. If upgrading a managed 75-file set, restore it as described above. Then run the installer.

```powershell
node music-setup/install-music.cjs install --game "$Game" --source "$Score"
```

Check for **Installed** or **Already installed** with **80** files. Your PC has prepared five parts per song, drawing 15 tunes from the installed game and synthesizing an original piece, *The Borrowed Stars*. Keep the generated game audio private. You can skip music preparation if you only want seating, outfits and bed recovery.

### Build the stage and start the show

1. In your configured offline Local world, craft **Musician’s Chair** under **Workbench → Fun** for one twig. Point the chair toward the audience. Aim for a flat, built floor with about six metres clear on each side and nine metres in front. Leave open sky above and around the stage. The wisp dragon spreads nearly 20 metres across. No cages, guest chairs or special altar layout are required.
2. Bring the performers into the loaded area. Valory plays lute, Hannah Reed plays flute, Hugo Vanderhall plays handpan, Marianne Reed plays hand drum and Lady Leclair plays harp. Chester and Mei-Yin lead the lights and fireworks. If someone is absent or occupied, summon them nearby and give them room. Dusk is a good time to start.
3. Aim at the Musician’s Chair within six metres. Press **F8** and choose **Festival Show** once. Put the staff away while the players settle. You can leave ordinary roaming ranges alone. Guests gather in a semicircle. You do not need to press Gather or Auto Seat first.
4. Stay near the stage through all 16 songs and the short curtain call. Choose **End Festival** to stop earlier. Leaving the area for more than eight seconds beyond 26 m also ends the show. Stay in the world for the guests to return. Busy guests can take longer.
5. For a lighter show enable **Limit the show to 36 wisps** in EMF’s **Living Village - Festival Lights** settings before starting. The standard show uses up to 60. The **Fireworks** setting controls aerial bursts.

**No Festival Show button?** Check that the chair is the craftable Musician’s Chair. If F8 opens the main panel, choose **Open Musician's Chair**. You can also try **Inspect** on the chair within four metres. If the button is grey, end any normal gathering and check the world setup and music files. Use a complete 80-file set or an intact older 75-file set. Restart after installing music.

**No music?** Keep Steam signed in to the account you play on, even in a Local world. The mod reads the saved Master, Effects and Instruments volume levels from that Steam profile. Check that all three are above zero and return to the game after saving any changes. Background Music can stay off. Stand near Valory to check the sound. Festival music fades to silence at 25 m.

**Playing after dark?** In F8, the sentence above the bedtime button shows the current rule. **Invited guests can stay up** means the exception is already active. If you see **Guests follow normal bedtimes**, turn on chair controls and choose **Let invited guests stay up**. Other residents keep their usual hours.

**Waiting for Chester or Mei-Yin?** Song one waits for both conductors. If the stage stays empty, choose **End Festival**, let the guests return and summon the missing performer nearby. Give them room and try **Festival Show** again. A stalled opening ends automatically after 2 minutes and 20 seconds.

**No lights?** Check that Lua Scripts, Festival Lights and all four stage content folders are active, then restart the game. Leave room on the built floor beside Mei-Yin for her confetti barrel.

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

## Roll back

**Before downgrading to 1.0 or uninstalling**, end the Festival and let residents return. If you have summoned Whisper, keep her provider installed or restore a save from before she joined. Back up the world before removing any custom resident. Dismantle placed Musician’s Chairs and clear spare mod chairs while the content patch is still loaded. Make a backup before loading a world without the chair patch. The game can discard unknown items or placed objects when saving. Release seats and turn chair controls off. Close the game. If you installed music, use `node music-setup/install-music.cjs restore --game "<game folder>"` first.

Back up `emf/mods/resident_controls/worlds.ini`, its sibling `worlds/` folder and your custom dialogue. Keep both `.v1` and `.v2` outfit files. This version reads older links and saves changes in `.v2`. Older controllers can see only their earlier choices.

Restore the previous folders or move only the modules you added outside the active mod directories. Remove **both** `mods/lv-wardrobe-talk` and its matching `emf/mods/resident_controls` when uninstalling. Include `emf/mods/resident_rally`, `emf/mods/band_reference` and the four Festival content folders listed above. Leave shared EMF and Lua installations in place for other mods. If you added the optional dialogue module, include both `mods/dynamic-npc-dialogue` and `emf/mods/dynamic_npc_dialogue`. Keep your backups. The game retains the clothes on the mannequins.

The player ZIP includes the corresponding source and the **Living Village Guide** under `source`. The source ZIP contains the same material at its root. Read the guide's wardrobe chapter for the roster, implementation and evidence. The Festival implementation is explained in `source/docs/festival.md`.
