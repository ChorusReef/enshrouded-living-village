# Living Village 1.1 music

The full Festival uses **16 songs with five parts each**. Setup reads 15 tunes from the installed game and synthesizes an original one-minute piece, **The Borrowed Stars**. It creates 80 WAVs locally. The release contains the source and installer. Keep generated WAVs, extracted data, receipts and backup copies private.

For normal installation follow [Your first Festival](../../../START%20HERE.md#your-first-festival) in the player ZIP. The commands here run from the **source root**. For the link between audio, performers and effects see [How the Festival follows the music](../../../docs/festival.md).

## Prepare and install

Use Windows x64, Node.js 24 with Zstandard support and the supported Enshrouded data. Setup was checked with Node.js 24.22.1 and game data 1326332. The scripts require no compiler, reflection cache or other project. Install the player files first. The music installer looks for `emf/mods/resident_controls/mod.json` and `resident_controls.dll` beside the game.

Close the game and server. In PowerShell replace the example paths. Choose a new output folder outside the game and saves. The script creates it.

```powershell
$Tools = 'runtime/music/shared-source'
$Game = 'C:\Games\Enshrouded'
$Score = 'C:\Games\VillageMusic11'
node "$Tools/install-music.cjs" status --game "$Game"
```

`status` reads the installation journal. An intact **Installed** set of 80 files is current. For **Prepared** or **RecoveryNeeded**, use the restore command below to resolve the interrupted installation before proceeding.

A complete older set of 75 files still plays the 15-song show when all five files for the extra song are absent. A library of 15 leads supports solo playback only. To upgrade either, prepare the new set first.

```powershell
node "$Tools/prepare-music.cjs" --game "$Game" --output "$Score"
```

Wait for **Validated all 80 files**. This can take several minutes. Preparation reads the game and writes to the new folder. It plays no sound and leaves installation to the next step.

If `status` showed an **Installed** library of 15 or 75 files, run the restore command below now. For **Restored** or **Not managed by this installer**, proceed directly to installation.

```powershell
node "$Tools/install-music.cjs" install --game "$Game" --source "$Score"
```

Expect **Installed** or **Already installed** with 80 files. The installer checks the prepared catalogue and receipt, validates file names, headers, sizes, durations and SHA-256 digests, then installs only the fixed WAVs into `emf/mods/resident_controls/music`. Repeating the same installation verifies the on-disk digests.

To undo a managed install or recover an interruption, close the game and server and run this **before removing the controller**.

```powershell
node "$Tools/install-music.cjs" restore --game "$Game"
```

The journal retains the old and new hashes. Recovery accepts files matching one of those recorded states and restores the old library from verified backups. It refuses unexpected changes. If you edited the files, keep the edits and the original backups separate until the mismatch is resolved. Leave `.only-staff-fans-music.json` and `.music-backups` with the controller during upgrades. The journal filename is retained for compatibility with earlier releases.

[configure-world.cjs](configure-world.cjs) handles Local world setup separately. Its `--check` action reads the current save identity, configuration and profile. A match establishes that those records agree. Chair availability still needs a loaded world.

## How the five files line up

[game-music-reader.cjs](game-music-reader.cjs) reads `enshrouded.kfc` and `enshrouded.kfc_resources`. It checks the data build and bounds before decoding the collection, songs, MIDI and sampler resources. The song lookup uses both GUID and type. The reader also recognises historical resource layouts. Runtime compatibility is governed separately by the controller’s build guard.

[render-game-lute.cjs](render-game-lute.cjs) chooses the lute’s `Lead` track for each song. For each accompaniment it prefers a playable `Back` track, falling back to the first playable track for that instrument. An absent or silent required part fails preparation. The file names and slot order must match `band_part_path` in [controller.c](../../controller.c).

| Part | Example file for song 1 |
| --- | --- |
| Valory, lute | `lute-01.wav` |
| Hannah Reed, flute | `lute-01-Flute.wav` |
| Hugo Vanderhall, handpan | `lute-01-Hangdrum.wav` |
| Marianne Reed, hand drum | `lute-01-DounDoun.wav` |
| Lady Leclair, harp | `lute-01-Harp.wav` |

The renderer writes 48 kHz mono signed 16-bit PCM. Notes use millisecond timestamps and velocity ranges. Pitched samples step by `tuning × 2^((note − 60) / 12)`. Unpitched samples advance one sample at a time. An early autocorrelation check on the first four lute samples gave 0.944–0.997 at 48 kHz versus 0.117–0.845 at 44.1 kHz. That check helped identify the sampling rate.

Release envelopes are approximate. The renderer skips CC74 timbre, and ignores channel pressure and modulation in the accompaniment. Unsupported event types fail validation. The catalogue uses numbered titles and does not filter songs by player unlocks.

## Composing a new movement

[render-borrowed-stars.cjs](render-borrowed-stars.cjs) separates the cue sheet in `play` from its sound generators. The cue sheet calls functions such as `bell(time, note, volume, pan)`. Times are seconds and notes use MIDI numbers. To test a timing change, pass event collectors in place of the instruments as [test-render.cjs](test-render.cjs) does. You can compare musical attacks with [the flight cues](../../../festival/emf/mods/band_reference/wisp_accents.lua) without playing a sound.

The score opens on D, with impacts at 7, 10 and 13 seconds. Chords then change every three seconds through six formations. The first voices fall away at 31 seconds. Bells at 33.30 and 33.47 seconds answer them. A descending cascade begins at 45 seconds and the last D sounds at 58.09 seconds.

The filenames still designate the five stage positions. Here the lute carries the plucked lead and low choir, the flute carries the high choir, the handpan takes the bells, the drum plays the impacts and air effects, and the harp answers. These are synthesized timbres. Each mono part lasts exactly 2,880,000 frames at 48 kHz. A seeded noise source and one shared room impulse keep the stems consistent. A common limiter preserves their relative levels before the playback mixer adjusts them.

The files use `lute-16` and the same four suffixes as the game songs. The controller plays the new piece **after song 13**, then proceeds to 14 and 15 so the closing scene still has its original ending. The extra song requires the Festival Lights manifest setting `festival_borrowed_stars` at 1. If that check fails, install the matching Festival Lights files and restart.

[prepare-music.cjs](prepare-music.cjs) checks all 80 outputs and writes `setup.private.json`. Keep that receipt with `catalogue.private.json` and the WAVs. The older preview path in the renderer makes only a short solo clip. A legacy `lute-preview.wav` can appear when no full tracks load. The Festival requires all five parts for every song.

## Playback and troubleshooting

[catalogue.h](catalogue.h) discovers the lead tracks when the controller loads. Restart after installation. The Borrowed Stars appears only when all 15 original leads and its own five valid parts have been found. `festival_audio_ready` checks the accompanying files before taking the chair or summoning anyone. A partial set for the new song stops the show from starting. Prepare and install the full set again if that happens.

[audio.c](audio.c) uses one XAudio2 engine with a lead voice and up to four accompaniment voices. The controller owns the song sequence. Solo playback can repeat, and the Festival advances through the full set. Each voice has a finite buffer. When a performer joins mid-song, the player starts that part at the current sample index of the lead. The accompaniment trim uses the lead and part levels. See `sof_audio_band_gain` for the precise calculation.

- **Silence at the front row.** [audio_settings.c](audio_settings.c) reads the active Steam account’s saved settings. [content.c](../../content/content.c) accepts preferences versions 13 and 14. Saved Master, Effects and Instruments levels multiply the distance gain. Background Music is independent. If the profile cannot be read, playback cannot start. Missing listener or level data during a song mutes the current voices until it returns.
- **Only the lute is audible.** Check that the other four performers have reached their marks, attached their instruments and remained in the act. An absent performer’s part has zero gain. Check the controller log for `Band joined`.
- **Sound fades while walking.** All five voices share the lead chair as their origin. Festival gain is 0.30 through 3 m, 0.255 at 12 m and zero at 25 m. Ordinary solo gain is 0.30 through 2 m and zero at 15 m. Confirmed crowd reactions can briefly reduce Festival music by 24%. There is no directional panning, wall occlusion or multiplayer sharing.

## Evidence and maintenance

Earlier solo trials confirmed the seated lute pose, audible distance fade, two distinct tunes and a stop that left Valory seated. One early release cut off the sound about 20 ms after the request. That was an observation on the test machine. The [Living Village Guide](../../../Living%20Village%20Guide.md#use-the-players-saved-audio-levels) describes the later saved-level tests.

On 1326332 the 75 game-derived outputs matched the earlier five-musician performance byte for byte. Repeated local renders of the five additional stems produced identical SHA-256 digests with Node.js 24.22.1. An isolated installer test upgraded a 75-file library using the restore step, verified the 80 installed files and restored the prior contents. These checks establish file consistency. An in-game listening test is needed to judge the mix.

For local tests with PowerShell 7, Node.js 24 and Zig 0.15.2 on `PATH`, run from the source root.

```powershell
$env:SOF_ZIG = (Get-Command zig.exe -CommandType Application -ErrorAction Stop).Source
& ./runtime/music/shared-source/check.ps1
```

[check.ps1](check.ps1) runs synthetic MIDI, rendering, resource decoding, installer recovery, world setup, audio and saved-level checks. It uses temporary fixtures, including a directory junction test. The optional `-SilentDevice` switch sends zero-valued PCM through the actual Windows audio device. Neither test mode plays a song.

[stage-setup.cjs](stage-setup.cjs) stages the six setup scripts, their provenance and notices separately. The player download also contains the source and guide. See [PROVENANCE.md](PROVENANCE.md) for the music reader’s origins and distribution terms.
