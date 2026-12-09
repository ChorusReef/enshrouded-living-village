# Existing lute songs: private shared audio

This supplies the controller's solo-local music beside held, seated Valory.
It reads the installed game's lute notes and samples through the standalone,
read-only `game-music-reader.cjs` decoder for the checked data build.
Generated audio stays private and must not be distributed. The earlier procedural
composition remains parked and is not installed.

## Current evidence and candidate

- **0.1.12 live:** the playtester confirmed seated Valory with her lute, audible music,
  and cutoff on release. Logs measured 15.003 seconds to natural finish and
  20 ms from release request to stop. `runtime/current-music-live-run.txt`.
- **0.1.13 live:** F8 playback and audible distance fade were confirmed by
  the playtester. Two natural finishes were logged without native faults. Protected
  continuing saves were unchanged. The game exited before a separate F8 Stop
  check or final runtime-release observation. `runtime/current-distance-live-run.txt`.
- **0.1.14 live:** the playtester confirmed two distinct tunes and the brief replay.
  F8 song selection/Play and Stop callbacks were logged. Stop applied 17 ms after
  the UI command and left Valory holding her seat. Final release/disarm produced
  zero active assignments and stopped audio; game exit was then independently
  verified. Continuing saves were unchanged. `runtime/current-song-live-run.txt`.
  All fifteen files passed silent validation and 5,786 integrated controller
  checks passed offline. Physical mouse interaction for every song is not proven.

The backend owns one XAudio2 source, at 0.30 gain within two metres, fading to
silence at fifteen metres. This is distance attenuation, without directional
panning or occlusion. Missing positions mute the source without restarting it.
Release, bedtime, identity/chair change, disarm, load/session change and native
fault stop it. The current tune never automatically loops or resumes.

F8 shows the selected tune and duration; Choose songs expands the list. Selecting
a row does not play it. Play starts/restarts the chosen song; Stop leaves seating
alone and cancels queued music starts. Only fixed validated local filenames are
offered. The old `lute-preview.wav` remains a fallback if no full tunes exist.
`sof.music.list`, `sof.music.start [song-id]`, `sof.music.stop` and
`sof.music.status` provide the same bounded control and read-only telemetry.
For automated UI checks, allow a frame/callback update after expanding the song
list and after selecting a row before pressing Play. Batched `ui.click` commands
can otherwise refer to widgets that have not been created yet.

`render-game-lute.cjs` reads the default Lute `MidiSongResource`, its
`MidiResource` and the linked Lute `SamplerInstrumentResource`. Resource lookup
uses GUID **and type**. The preview is the first 15 seconds of the actual Lead
track (`Musical_Instruments_Demo_09_MIDI`), using the installed game's samples.
No new composition, animation, NPC writes, spawn or save editing is involved.
`--catalogue <private-directory>` instead renders all fifteen full lute Lead
tracks plus their release tails. Numbered labels are neutral placeholders, not
the game's localized song names. Two tunes contain CC74 timbre events; the fixed
sample renderer deliberately omits that effect and records its count in private
metadata. Unknown MIDI controls still fail validation.

The song has millisecond timestamps: the final events agree with its 30,509 ms
duration. The sampler has nine velocity/key ranges and mono signed-16 PCM.
Its reflected array has over a million elements, so the reader's generic array
limit is retained; this probe validates bounds and reads samples directly from
the resource buffer. Base-pitch autocorrelation at 48 kHz gave 0.944–0.997 for
the first four samples, compared with 0.117–0.845 at 44.1 kHz. The implemented
pitch factor is `tuning * 2 ** ((note - 60) / 12)`.

Rendering includes note-off release, original velocity ranges and initial track
volume, bounded gain and a final fade. Release shape/mix fidelity still need a
listening comparison; this does not claim to reproduce the game's audio engine
exactly. Directional audio, live unlock filtering and native strumming
synchronization are not implemented. This is a disposable solo-world experiment.

Generate into a private D: cache. Do not commit or package generated game audio,
sample data or extracted note lists. The reusable deliverables are original code
and findings. `preview.c` supports `--validate-only` for silent offline checking;
actual playback lasts at most 60 seconds and requires an attended ready signal.
Only the playing PCM file is loaded, bounding stereo 48 kHz audio to 11.5 MB.

## Offline preparation

`prepare-music.cjs --game <absolute-game-folder> --output <new-private-folder>`
is the standalone preparation entry point. It requires Node.js with Zstandard
support (checked with 24.22.1), but no compiler, reflection cache, sibling project,
content patcher or playback helper. `--help` prints the usage. It prepares all
fifteen tunes, validates PCM/durations/hashes and writes a completion receipt.
It refuses existing output and destinations inside the game or saved-game data;
path checks resolve existing ancestors so a junction into the game is refused.
It does not install the output. `install-music.cjs install --game <folder> --source
<prepared-folder>` handles that separate step; `restore --game <folder>` restores
the previous library. It checks both game/server processes, manages only the fixed
fifteen WAV names, backs up old files, and journals before replacement. Recovery
checks old/new hashes against the original snapshot and refuses edits rather
than overwriting them. Backups are retained. This is music-only installation, not
the complete public mod installer.

November 13: all fifteen files matched the accepted 0.1.14 audio baseline
byte-for-byte. A source-only bundle staged by `stage-setup.cjs` reproduced the
same outputs outside the checkout. Existing-output refusal, source manifest hashes
and absence of bundled WAVs/reflection databases/binaries were checked. Private
evidence: `runtime/current-music-setup-run.txt`. No additional listening trial is
needed for identical audio. The native runtime/Valory behavior is unchanged.

`test-game-music-reader.cjs` uses artificial resource buffers/containers to check
version/table/range refusal, immutable reads, cross-chunk decoding, bounded Zstd,
MIDI validation, output/junction protection and CLI/PCM validation. It is included
in `check.ps1`. Its junction test needs a filesystem/environment permitting
creation of a temporary junction; the restricted helper sandbox refused that
operation, and the ordinary private-drive check passed outside that sandbox.

`test-install-music.cjs` uses fake game/mod folders for install/restore,
idempotence, busy-game refusal, automatic rollback, interrupted recovery, edited
file/backup/journal refusal and unrelated-file preservation. Its checked recursive
cleanup target is restricted to the fixture's resolved temporary root. The real
Windows process probe was also verified without changing the live installation.

`configure-world.cjs --check --game <folder> --slot <number>` now reports stored
world/profile agreement and saved gathering counts without writing files or
requiring the game to close. It distinguishes missing setup, a changed world,
missing/malformed profiles and an empty gathering list. A matching report is not
in-game chair validation. `test-configure-world.cjs` checks byte-identical files
and directories before/after inspection, profile refusal and a save changing
during the check. Normal configuration still requires a closed game and retains
older profiles. A newly imported copy should be loaded once and quit normally
before configuration: our Local7 trial changed identity on its first load.

Read `PROVENANCE.md` before distributing a setup candidate. The old research
reader's MIT label for kfc-parser v0.2.0 was incorrect: upstream's license is GPL-3.0.
This update records that fact rather than silently copying the old attribution.
The source-only candidate is not a licensing clearance or a full public release.

`node test-render.cjs` runs asset-free checks without speakers or file output.
The tests cover MIDI order/ranges, overlapping notes, a measured 2x pitch change,
silence after note-off/release, WAV bounds and fades.

The developer-only `prepare.ps1 -OutputRoot <absolute-private-cache-folder> [-Catalogue] [-GameDirectory <folder>]` creates a new run,
renders the private clip, compiles the Windows helper and runs only its silent
validator. It never installs a mod, launches Enshrouded or plays sound. The script
passed its combined fifteen-song run on November 13. The root `check.ps1`
also runs the asset-free DSP checks and backend failure/cleanup harness. Its
optional `-SilentAudioDevice` test uses real XAudio2 with all-zero PCM, including
gain changes and cross-thread cleanup; it generates no audible musical signal.

## Historical integration: 0.1.12

The 0.1.12 controller reads `music/lute-preview.wav` beside its DLL. Its explicit
`sof.music.start` command requires enabled, bound LOCAL8 controls and a confirmed
held Valory seat. It does not seat or move anyone. `sof.music.stop` stops the
preview. Release, bedtime, identity/chair change, disarm, session/load change and
native fault also stop it. The clip never loops or resumes automatically. If
world ticks cease in a menu, the WAV still ends within that build's validated
20-second maximum. The newer catalogue uses the same finite-buffer property
with a 60-second validation limit.

The integration compiled and passed 3,944 controller checks with mocked audio,
plus current native/target checks. On November 13, the playtester confirmed Valory seated
with her lute, audible music, and the replay cutting off on release. Telemetry
records a 15.003-second natural finish and a stop 20 ms after release was requested.
No native fault was logged. Evidence: `runtime/current-music-live-run.txt`.
The volume was reported somewhat loud; this led to the quieter, distance-aware
0.1.13 source described above.
The private deployment bundle could not be created on November 12 because
automatic approval review hit its usage limit. The November 13 retry succeeded:
the exact DLL/audio/source hashes were verified and the private bundle staged.
Installation and the single-Valory live trial subsequently passed on November 13.
