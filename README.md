# Living Village 1.1 · Festival

**Use standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) with its content patcher and Lua Scripts for Enshrouded 1326332.** Kiln is not required. This build is for Windows x64 and private, offline Local worlds. You’ll also need Node.js 24 for setup.

*An Enshrouded project for the community by Chorus Reef Productions*

[Player download on GitHub](https://github.com/ChorusReef/enshrouded-living-village/releases/tag/v1.1.0) · [Nexus Mods](https://www.nexusmods.com/enshrouded/mods/395) · [Installation and rollback](START%20HERE.md) · [Living Village Guide](Living%20Village%20Guide.md)

**Throw a Festival.** Craft a Musician’s Chair for one twig and place it under the open sky. Choose **F8 → Festival Show**. Valory leads a five-piece band through 16 songs. Chester sends a single wisp over the crowd. Nine colours answer him, and Mei-Yin joins in with fireworks. Watch the red dragon rise behind Chester during *Flaming Heartbeat*. It returns to duel the armoured eye in *The Borrowed Stars*. Stay for the last wisp and the gold crown with its white band, ruby and sapphires.

[Set up the Festival](START%20HERE.md#your-first-festival) · [How the light show works](docs/festival.md)

The 16-song concert has played through to the curtain call in game. The latest changes to stage direction and the wait for both conductors passed simulation. Audience cheers depend on which residents are free, especially at bedtime.

Give your residents a place at the table. Use the Summoning Staff to seat them, save up to ten named arrangements and bring a gathering back for another evening. Let Valory play the lute, change a resident’s outfit or add optional ambient dialogue. Residents keep their homes and can return to their routines.

**Meet Whisper.** Pick her on the Summoning Staff or [give her a name of your own](START%20HERE.md#meet-whisper). Her fitted charcoal-and-gold suit is part of her design. The [wardrobe guide](docs/wardrobe.md) shows how to build a look like hers using original textures and the game’s models.

**Coming from 1.0?** The playable Festival starts with 1.1. Update in place and run the music setup below. Keep your world settings, arrangements, outfits and personal dialogue.

## Get started

Download **Living-Village-1.1.0-Windows-1326332.zip**. The source archives are for developers. Close the game, back up your saves and mod folders, then follow **START HERE.md** in the player ZIP. For an upgrade, keep your world bindings, saved layouts and outfits. The Festival needs all five parts for each song. Run the music setup even if you already have Valory’s solo tunes. Your own game supplies the music.

Use the **standard in-game armour mannequin** in a configured offline Local world. Dress one free mannequin per resident and keep it within 48 m of them. Talk to the resident, choose **Change Outfit**, select the pieces and choose **Apply and close**. The real items stay on the mannequin. The resident gets the appearance only. You can leave chair controls off. Choose **Restore defaults** and apply before moving the stand or reusing it. The [wardrobe walkthrough](docs/wardrobe.md) lists all 13 residents, explains how to restore their original appearance and shows how the selection reaches the renderer.

The [Festival lesson](docs/festival.md) explains the music clock, controlled reactions and cleanup. The [playable show](festival/) ships in the Windows ZIP. After setup, aim at the Musician’s Chair within six metres, press **F8** and choose **Festival Show**.

## Build it locally

Use Windows x64, PowerShell 7, Zig 0.15.2 and Node.js 24 with Zstandard support. From the source root, run

```powershell
./build-candidate.ps1 -Compiler zig
```

This runs offline checks and produces `build/candidate/verified-build.json` and three DLLs in the corresponding `staff`, `bed` and `dialogue` subdirectories. Pass the path to your Zig executable if needed. The silent audio check uses an actual Windows audio device playing zeros. No game files are required to compile or to run these tests. The Festival music preparation step reads a compatible installation separately.

The conversation choice also needs the [content patch](wardrobe-talk/mod/) and EMF's content patcher. The player ZIP pairs `mods/lv-wardrobe-talk/` at the game root with `emf/mods/resident_controls/`. Keep both from the same build. Dynamic NPC Dialogue is optional.

## Saved seating

Open **F8 → Saved seating** to choose one of ten layouts for the current Local world. Each row shows its name and seat count. You can rename a preset, save the seats residents hold now, update just one resident or switch layouts. Loading a preset checks chair availability first. The [seating walkthrough](Living%20Village%20Guide.md#switching-seating-layouts) explains how to preview a new arrangement and keep the old one.

The seating changes passed offline controller and UI tests. The updated ambient dialogue runtime queues busy encounters and processes one request per client step. The guide separates these checks from observations in a running game.

## Source and evidence

| Area | What this snapshot shows |
| --- | --- |
| [Staff, gatherings and music](runtime/) | Controller, native adapter, UI, tests and local music preparation. Earlier live trials demonstrated group seating, release, bedtime behavior and Valory’s lute performance. Chair reservations and recall across reloads remain important test cases. |
| [Resident outfits](runtime/wardrobe/) | All 13 residents passed simulated selection and restore checks. In game, Captain Melville and Marianne opened their own panels. The Captain kept his outfit after a restart. An earlier pilot covered Hannah and Gabrielle. Individual pieces can clip. |
| [Bed recovery](bed-recovery/) | A failed path from mattress to aisle and a successful aisle-to-aisle path established a practical recovery point. The code checks the bed owner, reservation, and nearby floor before displacement. In one ordinary 1326332 morning test all 18 confirmed sleepers were clear within 12 seconds. Hovering over the beds with the construction hammer can still interfere. See the [recovery notes](bed-recovery/Bed%20recovery.md). |
| Saved homes and social targets | Temporary activities can alter a resident’s saved home in some native flows. The guide documents what we saw and how controls preserve the original placement. It also distinguishes native social-target selection from visible gestures or lip movement. These are research findings and incomplete experiments. |
| [Dynamic NPC Dialogue](dialogue/) | Independent experimental source for sequential or shuffled ambient text. This snapshot includes public sample text and excludes private village writing. It may differ from Nexus artifacts and makes no claim about the availability of a Nexus download. |

## Build scope

- **Living Village 1.1** targets Windows game data **1326332** (Steam **27410447**) with standalone [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25), C API **49**. The [build guard](runtime/native/engine_build.h) checks the game number and SHA-256 digest. It also recognises **1317040** (Steam **27093864**) with [EMF 0.6.24](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.24). The two clients use separate native addresses.
- **Dynamic NPC Dialogue runtime 0.3.1** uses EMF C API **14 or later** with the **0.3.0** EML-compatible content patcher. This optional module also recognises **1287369** and **1314962**. Those earlier targets apply only to ambient dialogue.
- Earlier research also covered Kiln-hosted configurations. This release targets standalone EMF and offline Local sessions. Later builds, multiplayer and dedicated servers are outside its scope.

The repository contains original source, selected tests and documentation. Game assets, saves and generated music stay outside the distribution. The music tools read your own installation. See [LICENSING.md](LICENSING.md) for reuse terms and upstream exceptions.

For a walkthrough of the code, open the [Living Village Guide](Living%20Village%20Guide.md). It covers successful experiments, mistakes and the limits of the evidence. We welcome bug reports and technical corrections in [GitHub Issues](https://github.com/ChorusReef/enshrouded-living-village/issues).

## A Few Words from the Creator

I'm a huge fan of Enshrouded. At some point, after spending an unreasonable amount of time building a magnificent dining hall, I decided it would be nice if somebody actually sat down and ate in it.

Things got a little out of hand from there.

I've spent over 100 hours working on this project, much of that time devoted to design, experimentation, playtesting and refinement. I'm a great believer in elegance of design. I want my additions to feel as though they belong in the original game, with careful consideration given to balance, immersion and the existing mechanics.

I'm also a disabled creator, and AI has made it possible for me to pursue projects of this scale. I've worked extensively with ChatGPT and Codex throughout development, from exploring ideas and investigating game behaviour to writing code and troubleshooting. My own contributions include the creative direction, systems design, gameplay decisions and extensive in-game testing.

One of the things I'm particularly proud of is the accompanying **Living Village Guide**. It documents our discoveries, our mistakes and many of the solutions we arrived at along the way.

Whether you embrace AI or strongly oppose its use, I hope you'll find something valuable in there. If you're a traditional programmer who can take these discoveries and build something better entirely by hand, please do. I'd love to play it.

Knowledge is worth sharing.

## An Invitation to Collaborate

Collaboration is something I genuinely enjoy, and it's the inspiration behind the name Chorus Reef. A chorus is made of many voices, and a reef is built gradually through countless individual contributions.

Even when we're working alone, we can be building something together.

Whether you're a programmer, artist, writer, fellow modder or simply an enthusiastic player with a good idea, I'd love to hear from you. Feedback, criticism, creative challenges and opportunities to collaborate are all welcome.

[**Join us on the Chorus Reef Discord**](https://discord.gg/hCsudMdVB)

**Chorus Reef Productions**\
*Many voices. A world we build together.*
