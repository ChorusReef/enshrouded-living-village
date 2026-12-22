# Living Village Guide

**Living Village 1.1** uses the Only Staff Fans module to let a player use the Summoning Staff to seat a rescued resident,
save a table of guests and release them back to native routines. This guide follows
one chair request from keypress to cleanup and one **Change Outfit** request
from a conversation to the draw call. It also records how we tested Valory’s
lute, recovered residents stuck at beds and investigated native conversations.

## Choose a starting point

| What you want to do | Where to start |
| --- | --- |
| Read the C code and run a small test without the game | [Trace one staff request](#trace-one-staff-request) and [test a two-chair swap](#test-a-two-chair-swap-offline) |
| Try the controls in a configured Local world | [Seat one resident](#give-the-player-a-simple-way-to-direct-residents), [switch seating layouts](#switching-seating-layouts) or [preview a gathering](#fill-a-banquet-without-assigning-each-chair) |
| Add a choice to a resident's conversation | [Trace Change Outfit](#trace-change-outfit-from-talk-to-the-renderer) and [check the roster offline](#check-the-wardrobe-roster-offline) |
| Help a resident step off a bed | [Observe a morning exit](#resident-bed-recovery-in-0220) and [test the recovery code](bed-recovery/Bed%20recovery.md) |
| Create a custom resident with a signature outfit | [Whisper’s suit, material maps and saved equipment IDs](docs/wardrobe.md) |
| Build a Festival | [Follow the playable show from the Musician’s Chair to the final bow](docs/festival.md) |
| Try the cosmetic examples | [Resident wardrobe](docs/wardrobe.md) and [Festival timing and effects](docs/festival.md) |
| Diagnose a refusal | [Chair range](#understand-the-seating-range), [reservation handoff](#release-the-chair-reservation-that-actually-blocks-the-gathering) and [native release checks](#explain-why-a-native-release-was-refused) |
| Reuse one part in another mod | [Source and tests](#find-the-implementation), [dialogue example](#let-dialogue-and-new-characters-remain-separate) and [reuse terms](LICENSING.md) |
| Check a claim against the experiment | [Evidence levels](#understand-what-has-actually-been-proved) and [dated results](#keep-the-discoveries-and-their-history) |

**Build scope.** This repository contains source and research. Living Village 1.1.0 includes the Festival controller, Festival Lights, four Festival content patches, Whisper and her original artwork, the 0.2.20 wardrobe conversation patch and 0.2.20 bed recovery. It
targets Windows Local worlds, game data **1326332** (Steam **27410447**) and
standalone **EMF 0.6.25** with C API **49**. The previous **1317040** profile
retains its own addresses for EMF 0.6.24. The [loader](runtime/native/staff_runtime.c)
checks the [executable fingerprint](runtime/native/engine_build.h) in `emf_mod_load()`.
A matching API version alone is insufficient. The [README](README.md) lists the
separate dialogue targets and the contents of this snapshot.

**Evidence.** On 1326332, the game retained a five-piece mannequin outfit
through a full restart. We also observed a morning exit for 18 sleepers.
The revised presets and seat switching have offline tests. A full live
seating cycle and Valory's music were demonstrated on earlier builds.
Dates and version numbers below matter. A command, UI label, package script or
engine offset in an older trial may apply only to that trial.

## Contents

1. [Start with one small result](#start-with-one-small-result)
2. [Understand what has actually been proved](#understand-what-has-actually-been-proved)
3. [Give the player a simple way to direct residents](#give-the-player-a-simple-way-to-direct-residents)
4. [Ask the NPC to use its own chair behavior](#ask-the-npc-to-use-its-own-chair-behavior)
5. [Keep a resident seated without taking over the whole village](#keep-a-resident-seated-without-taking-over-the-whole-village)
6. [Remember the right chairs after a reload](#remember-the-right-chairs-after-a-reload)
   - [Switching seating layouts](#switching-seating-layouts)
   - [Keep each world's arrangements separate](#keep-each-worlds-arrangements-separate)
7. [Gather a group without fighting chair reservations](#gather-a-group-without-fighting-chair-reservations)
   - [Understand the seating range](#understand-the-seating-range)
   - [Keep the good seats when one chair fails](#keep-the-good-seats-when-one-chair-fails)
   - [Change one saved seat](#change-one-saved-seat)
8. [Release residents and respect bedtime](#release-residents-and-respect-bedtime)
   - [Preserve the home without rolling back the whole resident](#preserve-the-home-without-rolling-back-the-whole-resident)
   - [A distant home can make a resident leave](#a-distant-home-can-make-a-resident-leave)
   - [Resident bed recovery in 0.2.20](#resident-bed-recovery-in-0220)
9. [Make music without rebuilding the animation system](#make-music-without-rebuilding-the-animation-system)
10. [Make the menu explain itself](#make-the-menu-explain-itself)
11. [Let dialogue and new characters remain separate](#let-dialogue-and-new-characters-remain-separate)
    - [Trace Change Outfit from Talk to the renderer](#trace-change-outfit-from-talk-to-the-renderer)
    - [Check the wardrobe roster offline](#check-the-wardrobe-roster-offline)
12. [Learn from native workstation interactions](#learn-from-native-workstation-interactions)
13. [Test without making the player do repetitive work](#test-without-making-the-player-do-repetitive-work)
14. [Recover from failures without losing the evidence](#recover-from-failures-without-losing-the-evidence)
15. [Turn a test-world mod into a public package](#turn-a-test-world-mod-into-a-public-package)
16. [Catalog the game's existing NPC behaviors](#catalog-the-games-existing-npc-behaviors)
   - [What we can see in a native conversation](#what-we-can-see-in-a-native-conversation)
   - [Fill a banquet without assigning each chair](#fill-a-banquet-without-assigning-each-chair)
17. [Find the implementation](#find-the-implementation)
18. [Keep the discoveries and their history](#keep-the-discoveries-and-their-history)
19. [Source credits](#source-credits)

## Help an NPC village feel inhabited

### Trace one staff request

Suppose Valory is standing by a table. You select her with the Summoning Staff,
aim at an empty chair and press **F7**. Which number should your mod remember?

| Value in this example | Lifetime and use |
| --- | --- |
| Staff item `1100674176` | The selected item identifies a row in [`sof_staff_npcs`](runtime/native/engine_build.h). |
| Resident `218342694` | This is [Valory’s persistent NPC ID](runtime/native/resident_names.h). A saved assignment pairs it with a chair description. |
| Live actor and chair entities | Resolve these for the current world. Recheck them before acting. A reload can assign new numbers to either object. |
| Chair descriptor | [`sof_chair_descriptor()`](runtime/target_model.c) records position and a fingerprint based on meaningful chair data and orientation. Recall needs one valid match. |

Trace the call in this order. The functions are internal to this project.
Use the code as an example when writing a mod against EMF.

1. In [`staff_runtime.c`](runtime/native/staff_runtime.c), `watch_staff()` tracks
   the selection. The F7 handler calls `sof_native_seat_at_cursor()`, which resolves
   the chair and forwards the request to the controller.
2. In [`controller.c`](runtime/controller.c), `sof_native_external_request_seat()`
   queues the NPC ID, session, live chair and expected descriptor. The F8 seat
   button uses `dispatch()` to queue the same action. In `execute()`, follow
   `SOF_UI_SEAT_AT_TARGET`. If the chair changed, the request stops here.
3. `begin_recall()` receives a temporary one-seat scene. `plan_recall()` checks
   the resident, range and reservations. If necessary, `request_departures()`
   and `recall_tick()` wait for a verified handoff. The temporary scene never
   becomes a saved layout.
4. `queue_recall()` submits the request. Follow the
   [assignment pool](runtime/native/assignment_pool.c) and
   [chair kernel](runtime/native/seat_kernel.c) to distinguish a pending request,
   a held seat and a release. An accepted request can still fail in the worker.

**Check the result.** In a configured test world with the module loaded, these
read-only EMF console commands let you compare the same resident before F7,
during the hold and after F6. Run them separately at each point.

```text
sof.status
sof.list
sof.handoff.inspect 218342694
sof.home.inspect 218342694
```

Look for `holding` in the assignment list. In the handoff report, check
`valid=1`, `nativeState=9` and `seating=1`. Match `currentTarget` to the assigned
chair and `currentOwner` to the live `entity`. After release, verify that the old
assignment ended. Compare `homeBits`, `rangeBits` and `overrideRange` with the
original home report. A `valid=0` report lacks the data for that comparison. The resident may have chosen a different native activity by
then. A screenshot can establish the pose. It cannot identify a reservation owner.

### Test a two-chair swap offline

A guest can already be in the chair another guest needs. The small regression
`test_preset_switch()` in [`test_controller.c`](runtime/tests/test_controller.c)
starts with two held seats and asks the guests to trade places.

Run the controller tests from the repository root in a fresh PowerShell 7
session with Zig 0.15.2 on `PATH`. The [test script](runtime/tests/build-controller-tests.ps1)
sets temporary and cache paths for the session. It builds against a simulated
world and writes fixtures under the chosen build directory.

```powershell
$env:SOF_ZIG = (Get-Command zig.exe -CommandType Application -ErrorAction Stop).Source
$env:SOF_RUNTIME_BUILD_ROOT = Join-Path $env:TEMP ("village-" + [guid]::NewGuid())
.\runtime\tests\build-controller-tests.ps1
```

Look for `PASS` and `integrated bridge checks`. To follow the swap in a debugger,
put a breakpoint on the first `recall_scene()` in `test_preset_switch()`.
The fixture checks the following sequence.

| Simulated event | Expected result |
| --- | --- |
| A holds chair A, B holds chair B. Load their reversed layout. | Two release requests, zero new seating requests. |
| Advance the mock clock 300 ms while both releases are pending. | Still two release requests in total. Neither guest moves into a reserved seat. |
| Call `finish_release()` for each guest and advance another 300 ms. | Two requests now target the opposite chairs. |
| Run the next case with B’s destination moved out of range. | No releases or new seat requests. B keeps the chair A would need. |

Try a variation in a working copy. Replace the two adjacent `finish_release()`
calls in the first case with the following code. Leave the subsequent poll in
place so the controller can observe B’s release.

```c
finish_release(NPC_A);
mock.now += 300;
recall_tick(WORLD, sof_native_status(), mock.now);
CHECK(ctl.recall.active && !mock.seat_calls);
finish_release(NPC_B);
```

Run the same script again. The extra poll tests whether the planner waits
for both chairs to clear within the three-second deadline.
Both versions passed on the 0.2.20 candidate. The original reported 11,485
checks and the variation reported 11,497. The count may change as tests evolve.
The harness exercises the real controller with mocked native completion.
It cannot tell you how smoothly a resident gets up.

## Start with one small result

A convincing living village starts with a resident doing one useful thing on
request. Our first decisive result was one resident sitting in one chosen chair,
remaining there, and leaving when released or when bedtime arrived.

That small result grew into a sixteen-person banquet and a seated Bard. It was
more useful than beginning with an elaborate daily routine, pathfinding system,
new skeleton, or large cast of custom characters.

Start with one question. **Can this resident use this chair, stay seated
for thirty seconds and leave on release?** Prepare the
test, observe it, and stop. Add another resident only after the first result is
clear. Teleporting to an assigned place or using a static native pose can be a
reasonable first version when convincing walking or continuous performance is
not yet available.

## Understand what has actually been proved

A useful report says how each result was obtained.

- **Live observed.** The game ran. Identify the build and say whether the
  evidence came from a person, a screenshot or telemetry. A log showing native
  Sitting cannot establish visual stability.
- **Tested offline.** Real code ran against fixtures or simulated engine calls.
  These checks establish what the code requested and which cases it refused.
- **Code verified.** A source or executable inspection identified an implementation.
  The path may never have run during a trial.
- **Hypothesis.** A proposed cause or next experiment still needs evidence.

This table summarizes earlier trials. Read each result against its own version.
The [timeline](#keep-the-discoveries-and-their-history) records later experiments.

| Feature | Evidence | Remaining boundary |
| --- | --- | --- |
| Intermittent chair bobbing | November 17: two 0.2.12 runs had player-reported flicker; copied worker roots corroborated one with a vertical range of 0.083618 m. A later read-only 0.2.14 run held/released all sixteen and its four copied samples per resident showed unchanged roots. | The clean sampled run is a comparison, not a fix or proof of every rendered frame. The 0.2.13 attempted adjustment never engaged and was withdrawn. Reload and visual acceptance remain open. |
| Residents leave at bedtime | Build 0.0.10: visible sustained sitting, F6 release and reported movement to bed. In 0.2.8, seven newly saved test-world seats recalled, held at least 53.959 seconds and all released with logged bedtime triggers; music stopped 27 ms after the clock change. | The seven-person trial used telemetry and periodic observations. Bed arrival and automatic morning return were outside its scope. |
| Group banquet | Build 0.1.6: sixteen-person recall, manager loop and reload. Packaged 0.2.2: all sixteen after one targeted retry, held at least 114 seconds. In 0.2.8, a new seven-seat layout in the copied village passed recall and bedtime with sixteen residents' recorded home/range values unchanged. | Current full-sixteen and reload acceptance remain. The copied village's older layouts did not match its current chairs and were preserved. A separate new layout was used. |
| A resident stays far from home | 0.2.10: Visitor stayed seated about 106.745 m from her permanent home for 137.983 seconds, then released at bedtime. Saved home/range bits matched throughout. Nearby Valory used no radius override and released too. | Focused two-resident trial, not all-NPC/full-group/reload acceptance. Shared-template safety has code and offline isolation/exception evidence; arbitrary template-changing mods remain untested. |
| Saved chairs survive a restart | Earlier three-seat application-restart trial passed; later full-group world-reload trial passed. | Transient entity handles changed; ambiguous or changed chairs must still be rejected. |
| Valory sits with her own lute | Human observation and screenshots of the native seated pose. | A lute pose does not prove continuous strumming or sound. This snapshot supports Valory alone. |
| Valory's shared music | Earlier trials confirmed distance fade and song selection. In 0.2.2, the playtester confirmed the seated lute pose and audible music; a replay stopped 11 ms after release while fifteen others stayed held. A separate 0.2.6 replay again had human-confirmed pose/audio and logged cutoff 28 ms after the release request. | Local audio, not demonstrated co-op sound or note-synchronized hands. Saved audio-level support was added and tested separately in 0.2.8 below. |
| Follow saved audio levels | 0.2.8 passes the complete offline suite and a read-only real preference probe. In-game, the playtester heard baseline playback, heard no lute with Effects at zero, then heard it after restoring Effects with background Music zero. The restored gain matched saved Master and distance. | Three separate playbacks, not uninterrupted same-source mute/unmute through menus. Instruments alone and Master mute remain untested live. A pre-launch/in-session preference difference is unexplained; this is not native mixer-bus integration. |
| Standalone music preparation | November 13: a source-only setup bundle regenerated all fifteen tunes byte-for-byte, outside the development checkout, without a reflection cache or compiler. | Checked on the supported data build. The installer has separate fixture tests. See [reuse terms](LICENSING.md) for the reader’s licence. |
| Music installation and removal | November 13: fake-game tests cover clean/mixed libraries, exact restore, busy-game refusal, automatic rollback, interrupted recovery, changed-file/backup refusal and unrelated-file preservation. The real Windows closed-game probe passed. | An isolated filesystem result, not a live music installation or a complete mod installer. |
| Extracted-package lifecycle | November 15, 0.2.8: extracted tools regenerated all fifteen real tunes identically and passed fresh world setup, music install/restore, module update and whole-folder removal/restoration in an isolated fake game. Real installed mod and protected files stayed unchanged. | Synthetic world header and injected saved-folder lookup. Not proof of native first-run loading, stock-EMF fallback, reload or bedtime. |
| Separate Local-world setup | Packaged 0.2.0 installed in the disposable test world: legacy arrangements copied exactly, all sixteen saved descriptors matched, world authorization succeeded, and Valory's individual request reached native holding telemetry. | Full-group recall timed out twice during chair handoff. No second live world, new visual pose confirmation, music, release or reload acceptance was completed in this trial. |
| A fresh copy of the continuing village | In 0.2.3, first-load identity mismatch paused safely. Setup was refreshed after quitting; the next load authorized Local7. Automated and player staff commands produced held seats; eight were captured as a new gathering. Music was heard, and release/disarm were acknowledged. | The test ended at the player's request before recall of that new group, saved-seat reload or bedtime. The final status query did not execute. |
| Portable candidate package | The 80-file 0.2.2 package passed its isolated source build, manifest/Guide checks, captured-lease handoff, group hold and Valory music/release trial in the disposable test world. | Private preview, not a published release or a second-world portability claim. One native seat refusal needed a retry. Framework and generated audio are omitted. |
| Clear staff controls | UI wording and styling accepted. Build 0.1.15 with companion-core revision 2 has confirmed physical number-key selection while F8 remains open. | Switching tools with F8 open is limited and accepted as optional polish. Physical F7/F6 with that panel was not separately retested in the latest UI-only trial. |
| Keep the pause-menu Quit button readable | 0.2.4 installed. The player reported a two-second disappearance and accepted the timing. Full offline suite: 6,571 controller checks, including hint removal/restoration with unchanged assignment state. | Pointer visibility is a menu proxy, not a dedicated pause flag. Pause/return and controller cases were not independently isolated. |
| Inspect a resident's saved home | 0.2.5 live comparison in the disposable test world: Valory's home moved 4.893 m during the staff summon, and remained at that location after confirmed native chair release and idle state. The read-only output matches the checked layout. | Chair release alone did not preserve the home. The later 0.2.6 result below is a separate change and experiment. |
| Preserve the home during a summon | November 14, 0.2.6: one Valory request exercised tracked restoration. Before/held/after home bytes and roaming settings matched exactly; native holding lasted 100.951 seconds, followed by release to Idle with no chair target or owner. Music played to its natural end; final seats, pending home writes and armed controls were zero. | One nearby chair in disposable Local7; human pose/audio were confirmed in a separate replay. Distant-home, group/reload/bedtime and pause/crash-window acceptance remain. |
| Rolling dialogue | Dynamic NPC Dialogue loaded alongside the 0.2.6 seating trial. The separate [runtime tests](dialogue/test_runtime.c) cover line rotation, refused writes and queued work across session changes. | Co-loading establishes startup only. A performance comparison in a live village remains open. |
| Work at a forge | Upstream Shroudlink source and maintainer's game-test report. | Not implemented or tested in Only Staff Fans. Exact workstation selection remains unresolved. |

A successful command reply is not a successful performance. A test that expects a
mocked spawn to succeed cannot prove that the real framework supports that spawn.
Thousands of passing assertions do not replace a short, well-observed game trial.

## Give the player a simple way to direct residents

Use a [configured Local world](#keep-each-worlds-arrangements-separate) with
the module loaded. Check that other mods leave the staff keys free.

1. Press **F8** or **Ctrl + left Alt + M** and choose **Turn on chair controls**.
   The heading changes to **Chair controls are active**. Close the panel.
2. Equip the **Summoning Staff** and choose a resident. Confirm the selected name
   in the staff hint before making a request.
3. Aim at a suitable chair within **10 m** and press **F7**. Wait for the
   resident to sit before issuing another request.
4. Press **F6** to cancel that resident’s pending seat or release their held seat.
   To release all staff seats, open **F8** and use **Release everyone**.

The player should not need to know a memory address, entity number or animation
state. Explain the interaction before displaying diagnostics.

In the implementation, `runtime/native/staff_runtime.c` reads the checked staff
cursor and translates its item selection into a stable NPC identity. The UI in
`runtime/ui/ui.c` sends intentions to `runtime/controller.c`. The controller
validates the world and session before asking the native adapter to act.

Keep UI drawing and NPC changes separate. Our UI works from copied summaries;
requests are processed in the appropriate world/worker context. Do not make a
rendering callback hold an engine pointer for later arbitrary writes.

## Ask the NPC to use its own chair behavior

The useful shortcut is to request behavior the NPC already knows. We do not need
to animate every joint or build a new seated character for each chair.

The current adapter validates the actor, stable NPC identity, chair type, target
position, occupancy and native availability. Only after those checks does
`sof_begin_seat()` in `runtime/native/seat_kernel.c` make these native calls:

```c
f->set_target(ctx, &r->chair);
f->set_decision(ctx, 2); /* WantsToSitDown */
f->set_state(ctx, r->direct_sit ? 9 : 6);
```

In the checked executable, state 6 is the approach to a target and state 9 is
sitting. These numbers are build-specific discoveries, not a general Enshrouded
modding API. The actual function includes guards omitted from this short example.

Our broader summon path can relocate the resident; the chair kernel itself uses
native transitions. Prefer tracked native transitions over writing a guessed
state byte: entry and exit code can own occupancy, attachment and cleanup work.

**Reproduce the result:** use a disposable character and world, one available
resident, one nearby NPC-compatible chair, and daytime. Verify visible sitting,
inspect the assignment, wait thirty seconds, then release and verify departure.
An ordinary player-sittable object is not automatically an NPC-compatible seat.

F7 always checks a ten-metre range. A saved layout has a
[separate search range](#understand-the-seating-range).

## Keep a resident seated without taking over the whole village

Our early symptom looked like jitter: a resident would briefly sit or stand in
place, then ordinary AI would choose something else. The observations support
interruption after a few seconds; they do not establish one universal two-second
timer for every NPC behavior.

The solution was scoped ownership of the intended activity. Before renewing a
seat, `sof_hold_seat()` checks the session, actor identity, native state, target,
and bedtime. For the verified held seat it renews the native sitting timer:

```c
f->refresh_sit_timer(ctx);
```

An additional interruption check could send a resident away from the player's
building cursor. The adapter suppresses that particular check only for the owned
resident/helper during that worker's call. A thread-local scope is restored even
when an exception occurs. Unrelated NPCs keep their normal behavior.

**Failed approach:** broader music experiments skipped native interruption and
state-machine updates. That established stationary control, but could also prevent
the native idle cycle that produces the desired lute pose. Standing still is not
proof that a natural animation remains available.

**Lesson:** stop only the behavior that conflicts with the activity you own.
Give ownership an end condition, and leave sleep, unrelated actors and other
interactions alone. "Freeze the whole NPC" is a much wider intervention than
"keep this verified chair assignment active."

## Remember the right chairs after a reload

The game can give the same resident or chair a different entity number after a
load. Persisting today's entity number creates tomorrow's wrong target.

We save a stable resident identity and a chair description: meaningful native
configuration, normalized orientation and location. On recall, the controller
finds candidates and requires one valid match. It rejects missing, ambiguous,
moved, unavailable or foreign-owned targets.

For example, an assignment conceptually means **Oswald uses the west chair at the
table**, not **Oswald always uses entity 1234**. Do not silently choose the nearest
unrelated chair when the intended seat cannot be identified.

`runtime/target_model.c` contains `sof_chair_descriptor()`, `sof_target_locate()`
and `sof_target_check()`. Orientation normalization also treats equivalent
quaternions consistently before hashing them.

**Important failed hypothesis:** an older nine-seat Banquet capture stopped
matching. We discovered that the chair fingerprint included byte 7 of a native
structure, an alignment-padding byte with no reflected field. Hashing that byte
was a real implementation defect. Tests checked all 256 possible old padding
values, while still rejecting changed meaningful fields, position or ownership.

However, fixing padding **did not repair the old live capture**. Some mismatches
remained, and one chair position differed beyond the matching tolerance. We kept
that failed hypothesis in the record and proved fresh captures instead. Do not
retell this as "padding explained every recall failure."

**Reusable lesson:** persist meaningful fields, not raw padded memory. Diagnose
identity, position, occupancy and availability separately rather than presenting
one opaque failure and repeatedly trying the same recall.

There was also a reload problem: native authorization resets on each load, while
the controller originally noticed only session/slot changes. A load-generation
counter now invalidates binding, queued UI requests and routines on every load.
The actual full-group reload changed session; the exact same-session edge case
remains an offline regression, not an independently isolated game result.

### Switching seating layouts

A preset is a list of saved resident and chair pairs for one Local world.
Selecting a row changes which layout the controls address. Loading it requests
movement. Releasing residents leaves the saved pairs intact.

1. [Seat one or two residents](#give-the-player-a-simple-way-to-direct-residents)
   at a table. In **F8 → Saved seating**, choose an empty slot, for example
   **Preset 1 (Empty)**. Click **Save to preset 1**, then **Rename** it *Supper*.
   Its stored ID remains `preset-1`.
2. Create a second arrangement. Release the first group, seat the guests at
   another table and save to **Preset 2**. Alternatively, select that empty slot
   and use **Preview seating for preset 2**. Aim at the floor near the chairs.
   **F9** seats the guests and saves confirmed seats. **F8** cancels the preview.
   If the plan changes, review it and confirm again.
3. Stand within [range](#understand-the-seating-range) of the first table,
   select *Supper* and click **Load preset 1**. You can switch between **saved**
   layouts while guests are seated. The controller checks which seats can change,
   releases verified assignments where needed and checks again before seating.
   A blocked chair may leave the layout partly loaded. Read the result beside
   the preset and open **Details & settings** for the reason.
4. To change one place, seat the selected resident at the new chair and click
   **Update selected resident's seat**. To capture the entire table again,
   choose **Replace preset 1** and review the warning. **Replace saved seating**
   records only currently held seats. Absent guests lose their saved places.
   **Cancel** preserves the old arrangement.

The ten numbered slots coexist with up to 24 earlier arrangements under
**Older seating**. Each layout holds up to 48 pairs. They store neither a
character inventory nor a position to return to after release. Load a world,
enable chair controls and choose a layout each time you want to recall it.

The bedtime sentence describes the current rule. **Invited guests can stay up**
means the exception is active. Click **Use normal bedtimes** to end it.
[See which seats qualify](#fill-a-banquet-without-assigning-each-chair).

### Keep each world's arrangements separate

Starting in 0.2.0, explicit Local setup replaced the original compiled
test-world path. Each profile belongs to one slot and saved world identity.
Early gameplay trials confirmed authorization. Group recall and reload have
their own results below.

The [setup tool](runtime/music/shared-source/configure-world.cjs) expects an
installed `resident_controls` module with its `mod.json`. This source snapshot
does not install the module. With the game closed, run the tool from the
repository root, substituting your installation and Local slot.

```powershell
node runtime/music/shared-source/configure-world.cjs --game "<absolute game folder>" --slot 8 --name "My village"
```

Use the Local save's slot number in both commands. Here 8 is an example. If the ordinary world
list does not show it, load that Local world, open EMF's console with the key
below Escape (usually the backtick key), and enter `sof.status`. Read `slot=8`
from the reply, then quit normally before running setup. This read-only status
command does not enable controls or create chair assignments. Do not guess the
slot from a world's position in the list. The label is
for display, not proof of identity. The tool reads the selected save's first 28
bytes and writes only this mod's setup and external arrangement files. It does
not edit a save or start a gathering. Matching legacy `residents.json` arrangements
are copied byte-for-byte; the original stays intact.

The mod keeps a small `worlds.ini` selection file, encoded as UTF-16LE so Windows
can read non-English labels. One example section is:

```ini
[OnlyStaffFans]
version=1

[local8]
identity=0123456789abcdef0123456789abcdef
name=My village
```

That identity is artificial: use the setup tool to read the real identity. The
arrangements then live at `worlds/local8-<identity>/residents.json` beside the DLL.
Slot plus identity distinguishes copied saves in different slots and replacement
worlds in the same slot. Previous profiles stay available rather than being
silently overwritten.

`runtime/world_binding.c` obtains Windows' Saved Games known folder, derives the
Local save path, and checks its `SV2C` header identity. An INI entry cannot redirect
the native controller to an arbitrary save path. EMF's storage byte matters:
Local slot 9 is `9`, while Steam slot 9 is `0x109`; the first portable preview
accepts Local storage only. It also retains the exact supported-executable check.

On every world load, `bind_loaded_world()` clears old content, queued work, music
and UI state, reads the selected profile, and checks its provider, slot and
identity. The native runtime starts unbound and disarmed; only the verified bridge
can authorize the current session. The player must still enable controls in F8.
Native resident scans begin after authorization. Revoking permission cancels new
work while owned workers can still finish release in the same bound session.

Reproduce the policy without touching a game using `test_world_binding.c`,
`test-configure-world.cjs`, the native adapter harness and the controller harness.
Their other-slot tests use fake files and a simulated engine; they do **not**
configure or modify a continuing Local9 world. Unicode file load/save is checked
separately by the content harness. Full second-world group recall and packaged
reload acceptance remain necessary. A copied-village trial now has limited live
evidence below. The first packaged trial in the disposable world confirmed
migration, authorization and matching descriptors, but its group handoff
timed out. An individual Valory request reached native holding. This is partial
live evidence, not acceptance of portable group recall.

**November 14 setup correction:** even an “Already configured” result needs a
final consistency check. The original repeated-setup branch returned early when
the INI bytes already matched, skipping the second closed-game check and the save
header/INI rechecks used by the write path. A world import, concurrent label edit
or game start during the profile read could therefore produce a misleading success.
Both paths now use `verifyInputsUnchanged()` before completing. Fixture tests
simulate all three changes on that formerly skipped branch and verify refusal,
unchanged profiles and preservation of the external edit. Successful repeated
setup remains idempotent; no save is written. This is setup tooling, not a change
to the installed chair DLL.

### Let a copied world establish its identity before setup

A filesystem copy can initially carry the source world's saved identity. In our
Local7 experiment, a copy of the current village acquired a different identity
on its first game load. Setup had recorded the earlier header, so the controller
refused authorization. We observed the before/after headers and paused-control
message; the precise engine mechanism was not investigated.

Quitting normally and rerunning setup for **the copy's slot** created the matching
profile. The next load authorized correctly. The original world and existing
test-world profile were unchanged by that refresh. Older profiles were retained.
Do not make identity checks optional or silently attach the earlier profile to
a different world to avoid this extra step.

For a newly imported copy, follow the [duplicate ID instructions](START%20HERE.md#set-up-your-local-world)
before setup. If the copy receives a new ID, quit the game and run setup
for the copy again. You can run the read-only check while the game is open.

```powershell
node runtime/music/shared-source/configure-world.cjs --check --game "<absolute game folder>" --slot 8
```

“Setup matches” says the stored header, slot and profile agree. It does not mean
controls are armed, the running session is authorized, chairs still match or
music is audible. The report names saved gatherings and counts their seats; an
empty list explains why loading a copied world did not seat anyone. Missing,
changed and unreadable profiles produce recovery guidance without a repair.
Fixture checks compare all file/directory contents before and after inspection
and simulate a header replacement while the profile is being read.

### A copied village may need fresh chair assignments

An earlier test world had a sixteen-seat layout that did not match the current
village copy. Every old target was refused by read-only inspection. We made new
assignments instead of weakening the location/fingerprint check. The agent seated
Valory and Balthazar; the player added seats through the staff while arranging
chairs, and the controller saved an eight-resident `village-check` gathering.
Music was heard in this second world. The test ended before that new gathering
was recalled, so capture and holding must not be described as a recall pass.

One direct Oswald request was outside ten metres; another chair was reserved for
someone else. Both were refused. These are expected boundaries, not a reason to
overwrite native ownership. The captured eight-seat group later included Oswald
after a player staff assignment.

The first visit used the backed-up player character and the game autosaved that character. We preserved
the new character save and made a fresh backup; we did not restore an older one
to manufacture an unchanged-save result. The original world still matched its
backup at the setup refresh. Later ordinary play is a separate period and must
not be compared against the trial's old baseline as though the game stayed idle.

## Gather a group without fighting chair reservations

Several residents sitting correctly is a different problem from recalling them
into a group. Some may already be in one another's chairs, and an empty-looking
chair can still have a native reservation.

We observed an older chair retaining the same resident as owner after the resident
was held elsewhere. Teleporting directly between activities can skip cleanup that
would ordinarily occur between them.

The working group approach is:

1. Resolve and validate the awake group's saved targets before moving anyone.
2. Adopt a resident already correctly seated after checking actor, target, state
   and ownership; do not reset that resident unnecessarily.
3. Ask blocking participants to finish their verified current seat tasks.
4. Wait for bounded native cleanup, then revalidate and request the new seats.
5. Renew only verified held assignments and cancel pending work when the session,
   world, manual selection or arrangement changes.

The relevant implementation is `plan_recall()`, `request_departures()` and
`recall_tick()` in `runtime/controller.c`, plus the chair handoff/lease checks in
`runtime/native/staff_runtime.c`. Preparation polls at 100 ms for a 10 m
request and 250 ms for wider Recall, within the same three-second handoff deadline.

Do not clear every chair reservation in the area. Recovery is restricted to
leases whose ownership and relationship to our held resident can be established.

**History matters:** an intermediate twelve-of-thirteen result required manual
repairs. That was not an unassisted thirteen-seat success. Build 0.1.6 later
recalled all sixteen without repairs and passed manager and reload checks.
A later build refused a current-seat handoff for Elio; a bounded retry passed
offline checks, but a new full-group success on the latest package is still a
separate acceptance check. Preserve both results.

### Understand the seating range

Only Staff Fans looks for chairs around the player in the current Local world.
The search is a sphere, so standing on stairs or another floor uses part of the
range. Neither the Flame Altar boundary nor a resident's home defines this search.

In **F8 → Gathering**, choose **10 m** or **25 m**. Each world starts at
25 m. The choice applies to loading saved seating and previewing a gathering.
F7 stays at 10 m. The [range header](runtime/recall_range.h) also accepts
50 m for experiments. The [UI tests](runtime/ui/test_ui.c) verify that the
public menu offers no 50 m button.

| What is measured | Current limit and implementation |
| --- | --- |
| Player to chair when aiming | `is_chair()` and `pick_one()` in `runtime/native/staff_runtime.c` require 10 m or less. The mod uses the native cursor first. Its fallback also requires a chair in front of the camera and within 0.9 m of the aim ray at the chair's adjusted aim point. |
| Player to chair when recalling | The manual Recall range is carried from `begin_recall()` to the chair scan, handoff checks, and each native assignment. `prepare_assignment()` checks the same range against the current positions and components. F7 and individual routine requests use 10 m. |
| Saved chair position to its current position | `sof_chair_descriptor()` and `sof_target_locate()` in `runtime/target_model.c` use a matching tolerance of up to 15 cm for a chair with the same fingerprint. This is for identifying the saved object after load. |
| Resident to chair after a summon | `progress_assignments()` in `runtime/native/staff_runtime.c` waits for the resident to be under 3 m away in a suitable state before requesting Sitting. `sof_begin_seat()` in `runtime/native/seat_kernel.c` also has a 10 m outer safety check measured from the resident. An already verified held seat has no recurring player-to-chair distance check. |
| Seats and search capacity | `NEAR_CHAIRS` caps a scan at 256 eligible nearby chair entities. Finding a 257th makes the scan fail for the entire request. `SOF_SCENE_ASSIGNMENTS` allows 48 saved seats per arrangement and `SOF_MAX_ASSIGNMENTS` allows 64 runtime assignment slots. These are limits in this mod. |

These player-to-chair limits are in our code. The controller uses EMF to enumerate
entities available in the authoritative world, then filters them itself. It needs
the chair's current transform, native seating template and dynamic seat data,
and a discoverable, active resident. Resident discovery checks identity and
components without a separate player-distance filter. If the game has unloaded
or has yet to initialize either entity, increasing our search radius cannot
restore the missing data. Native availability and ownership checks can also
refuse a seat. We have no confirmed universal engine streaming radius or fixed
ten-metre restriction from EMF or the Summoning Staff. The staff's native
placement and roaming settings are a separate feature.
[Keen Games' notes on NPC placement and roaming](https://enshrouded.com/en-US/news/enshrouded-souls-of-the-frozen-frontier-update)

The checked native NPC worker does enforce a separate distance from **home**. It
can return an NPC home when its 3D distance exceeds the larger of its template's
search and bed radii plus 1 m. A temporary adjustment limited to one verified
Sitting update let Visitor hold a chair 106.745 m from home until bedtime. That
trial measured home-to-chair distance. Remote Recall beyond the player-to-chair
limit remained untested in that trial. See the [distant-home investigation](#a-distant-home-can-make-a-resident-leave)
for the evidence and cleanup.

For a simple geometry check, put a chair 15 m away horizontally and 20 m above
the player. Its 3D distance is exactly 25 m because `15² + 20² = 25²`, so it
passes the default range check. Moving it another 0.25 m up makes it fail that
check. The controller and native tests both exercise this boundary.

The scanner filters on position before building each chair's fingerprint. A
Recall request that waits for a handoff polls every 100 ms at 10 m or
250 ms at 25 m, within a three-second window. The native adapter prepares batches
with at most four gathering summons pending at once, even if the game has yet
to consume the previous batch. The 256-chair scan cap still applies. In a dense
settlement, F8 reports when the cap is exceeded so you can select a shorter
range. If an individual resident or chair disappears, Recall can continue with
the other seats. The setting leaves the saved arrangement format untouched.

**Evidence and limits:** the wider ranges are checked offline. Live streaming,
summon timing and furniture density may vary across settlements. When different
districts load separately, district gatherings let players recall seats near
each area. The current Local-only path assumes one player position and an
authoritative server world. A guest client lacks that world, and shared recall
would need rules for whose position and seat requests take precedence.

### Keep the good seats when one chair fails

A 23-seat gathering survived a restart with all 23 saved rows. The log recorded
Recall stopping on the Nameless One's saved chair in one attempt and Valory's in
another. The old message grouped missing, changed, ambiguous and out-of-range
chairs together, so it cannot establish which condition applied. In that same
layout the two furthest seats were 18.58 m apart. Near their midpoint every saved
chair position was within about 9.3 m, while standing at either end put the far
seat outside the search. The geometry shows why changing where you stand can
change the result with exactly the same saved file.

The saved rows are independent. The old group preflight returned as soon as any
required row could not be matched or its resident was unavailable. This protected
against releasing an occupant during a chair swap before confirming where they
could go. The consequence was that an unrelated failure could stop the whole
group before anyone was queued. The old submission path could also roll back
new tickets if another submission failed.

For a saved layout, `plan_recall()` skips unavailable seats while
keeping the world, identity and reservation checks. When the initial plan
skips a resident, a dependent row that needs their chair must also be skipped.
When a handoff times out, the controller queues the remaining usable
seats. A native refusal for one request leaves the other requests in place.
If two rows match the same chair, both conflicting rows are skipped. Whole-group
refusals still apply to shared prerequisites such as the authorized world and
session, enabled controls, a usable player position and a complete chair scan.
These rules are covered by offline tests. Older alphas used the stricter
all-or-nothing preflight.

F8 shows the saved-seat count separately from active chair assignments. The
result beside Recall counts a seat only after `observe_recall_report()` sees
the corresponding native assignment reach holding. It distinguishes verified
bedtime skips from unsuccessful requests and keeps queued work marked waiting.
Use Recall again in the morning or after reloading. F8 explains that controls
start paused after a load and shows where to enable them.

### Change one saved seat

Moving a resident changes their live seat. To make the move part of a saved
gathering, seat them in the new chair, select that gathering in F8, and choose
**Update selected resident's seat**. Full capture replaces the list with the
chairs currently held, so a resident who is away can disappear from the plan
if you use full capture after a partial recall.

`save_resident_seat()` in `runtime/controller.c` verifies the live chair and
updates the row keyed by the resident's stable ID. The usual chair matcher
checks for a conflict with the other saved chairs, including legacy descriptors.
A saved chair is a descriptor of its position, orientation and seat setup. Its
runtime entity ID can change on load. Physically moving the furniture beyond the
tolerance or rotating it enough to change the fingerprint can invalidate that
row. Seating the resident elsewhere with F7 leaves the saved destination as it
was. Saving their new chair updates just their row and preserves the others.
The controller validates and saves the revised plan before using it. A rejected
edit leaves the previous plan available. The controller harness writes an edit
to disk, reloads it, and recalls the changed chair with a different runtime ID.

## Release residents and respect bedtime

### Recheck a departure when native behavior changes

The first packaged 0.2.0 trial found a group-handoff timeout despite correct saved
chair matches. Offline investigation then reproduced a controller bug: the native
response `SOF_CURRENT_SEAT_NONE` was remembered as a completed departure. That
response means no releasable seated task was found at that instant; it does not
prove an observed reservation disappeared. On the next poll, native AI could
have chosen a chair, but `was_departed()` caused the controller to skip it forever
within that recall. A finished release followed by another chair choice had a
similar problem.

The 0.2.1 candidate changes `request_departures()` to recheck NONE responses and
terminal release results when the latest chair plan still has that blocker. It
keeps a queued release alone while it is pending. It does not duplicate departure
history, extend the original three-second deadline, clear unverified leases, or
queue the new group before the checked chairs are free.

`test_handoff_rechecks()` in `runtime/tests/test_controller.c` reproduces NONE →
later seated, pending → completed → another chair choice, and a reservation that
never clears. The first new check failed against 0.2.0, then passed with the
correction. A persistent reservation still times out, retaining its owner and
issuing no new group seats. The full controller harness now passes 6,298 checks.

This proves a source defect and its mocked correction, **not the cause or cure of
the live timeout**. The previous game capture also showed Codex in front of the
game; foreground was not controlled and its effect remains unknown. The next
bounded trial must control focus and inspect real native state.

The new read-only diagnostic is:

```text
sof.handoff.inspect <persistent npcId>
```

It reports the active entity's validated native state, current target, whether
that target is a chair, its owner and the mod's release status. It reads only in a
verified Local server world, copies scalar values rather than exposing pointers,
and changes no task or chair. Native harness checks verify its read-only behavior,
unconfigured/Steam refusal and lock release after an injected component-read fault.
Use it with ordinary scene inspection to distinguish a current seat from an old
reservation; do not invent a cleanup rule from the word "idle" alone.

### Release the chair reservation that actually blocks the gathering

The foreground-controlled 0.2.1 trial exposed the missing distinction. Scene
inspection showed a banquet chair reserved by Cade. In the same diagnostic batch,
Cade's validated current target was a different object without a verified seating
template. His native state was 6 before and after the bounded attempt. Releasing
his **current** seat could not address the old reservation on that other chair.
Another participant finished a current seat but retained a different old lease.
The three-second recall correctly stopped without queueing new group seating.

This is why an activity-state number alone is insufficient. Check the actual
target, its seating template and the owner of the chair that blocks the request.
The NONE bookkeeping defect was real, but its correction alone did not fix this
game case. Foreground activation and midday setup did not remove the blocker.

The 0.2.2 candidate passes the exact blocked chair from the preflight plan to:

```c
/* In the verified server callback, for an awake gathering participant. */
SofCurrentSeatReleaseResult result =
    sof_native_release_chair_lease(blocker_npc_id, blocked_chair_entity);
/* QUEUED means wait for a fresh occupancy snapshot, not permission to reseat. */
```

`release_native_lease()` independently verifies the active resident identity,
session, awake schedule, seating template and owner=self. It reuses the existing
bounded native worker-release path. If the captured chair is still the actor's
active seat, native FinishTask releases it. If the current target differs,
`sof_release_seat()` leaves that activity alone and `clear_own_reservation()` queues
cleanup only for the captured lease, checking its current owner again. An unknown
active state on that same target is refused. A pre-existing mod-held assignment
cannot be borrowed this way.

The caller still preflights the entire awake group, never dislodges an unrelated
owner, waits for pending work, and checks actual ownership again before seating.
One participant's multiple old leases are handled one at a time, within the same
original three-second gathering deadline. Cancellation and world/session changes
invalidate unconsumed work.

`test_captured_native_lease()` reproduces the observed state-6/different-target
case. It verifies exact-lease cleanup while retaining the other target and state,
two successive old leases, active-seat FinishTask, foreign-owner preservation,
cancellation, expiry, changed identity/entity/session, invalid targets and fault
unwinding. `test_handoff_rechecks()` checks the exact chair passed by the controller
and selection of the remaining lease after native completion. The full offline
suite passes, including 6,471 controller checks.

**Live result, November 13:** the packaged 0.2.2 handoff cleared the blockers and
queued all sixteen residents. Fifteen entered native holding immediately. Emily's
first native availability check refused her seat. A second Recall kept the other
fifteen and queued only Emily; she then entered holding. All sixteen were still
held at least 114 seconds later. This is a successful captured-lease handoff and
group hold, with a remaining first-attempt availability limitation.

The playtester confirmed the seated group and Valory's native lute pose with audible
music. The first clip finished naturally. A short replay stopped 11 ms after
Valory alone was released, while the other fifteen remained held. Final release,
disarm and music stop were acknowledged with zero owned assignments before the
user quit normally. Protected continuing saves and the framework were unchanged;
no native fault was logged. Menu automation was interrupted by the helper and was
not accepted as an unattended workflow. Foreground was not independently verified
in this trial; the earlier 0.2.1 foreground-controlled timeout remains separate
evidence for the reservation problem.

**Keep the remaining limit visible:** native seating availability is a separate
check from the chair's owner and `isAvailable` flag. The kernel already delegates
to the game's predicate, including its twenty-second offset-cache rule. A zero
`validOffsetsMask` alone does not mean unavailable. The reflected data field is
`DynamicActiveNpcTarget.lastOffsetUpdateTime` at byte 8, followed by the mask at
16 and owner at 24. Whether that cache caused Emily's one refusal has not been
measured. Do not silently bypass the predicate, clear its cache, or claim that a
short retry is a proven fix. The working preview workaround is another Recall:
held participants remain seated, and only missing requests are queued.

The 0.2.3 source adds **read-only** timing evidence to `sof.scene.inspect`: the
nearest matched chair's `lastOffsetUpdateTime`, the callback world's ECS time,
their nonnegative difference in seconds, and `validOffsetsMask`. A missing clock
or future/invalid timestamp reports an unknown age rather than overflowing.
`sof.status` also reports whether Enshrouded owns the foreground window. Neither
addition changes seating, retries, cache timestamps or focus. Offline checks cover
the timing arithmetic and missing clock; 6,507 controller checks pass. These
diagnostics still need a packaged game check. Use them during reload/bedtime
acceptance to investigate the remaining refusal instead of adding speculative
cache writes or an indefinite retry loop.

Release should end our ownership and let native behavior resume. It should not
mean issuing an unrelated teleport/reset command.

`sof_release_seat()` checks that the same actor still owns the same native seat
task, then requests:

```c
f->set_state(ctx, 17); /* FinishTask */
```

That native task-ending path can handle interaction/occupancy cleanup. Bedtime
normally ends the held seat. A [gathering exception](#fill-a-banquet-without-assigning-each-chair) can extend it. The sleep-window helper handles overnight
intervals; unknown or invalid clock/schedule values release control rather than
blocking sleep indefinitely.

**Observed baseline:** in the first successful single-resident trial, the native
sleep hour was 22.715 and a release occurred at about 22.765. The player confirmed
movement to bed and sleep. Later group logs also contain intentional bedtime
departures; they are not automatically evidence that seating was broken.

**Important boundary:** ending an activity is not the same as reconstructing an
interrupted task or restoring every original home coordinate. Native Reset used
for relocation can change a saved home anchor. Exact home restoration and recovery
from interruption need their own proof before promising them to players.

### Check whether a gathering moves someone's home

A resident getting up successfully answers “did the chair release?” It does not
answer “will they roam around their old home afterward?” The explicit summon
emits a native staff Reset event before the chair kernel runs. Therefore the
kernel's promise not to write home data does not establish that the whole
gathering leaves home data unchanged. The native event handler can change it.

In 0.2.5, `command_home_inspect()` in `runtime/native/staff_runtime.c` reads a
resident's saved home without moving, seating or releasing them. It works with
controls paused, but only in an authorized, configured Local world. It verifies
the current server session, one unambiguous spawned resident, persistent identity
and exact component size. It copies scalar values and keeps no component pointer.
Missing or invalid data produces `valid=0`, rather than a made-up zero home.

The supported build's `ActiveNpcStateSaved` component is 48 bytes. Its home is
three 32-bit floats at offset 0, the roaming override is one byte at offset 12,
and roaming range is a 32-bit float at offset 16. These are checked build facts,
not offsets to reuse blindly after an update. Other fields include sleep state
and a pending destination; the diagnostic does not write or restore any of them.

For a small reproducible comparison in a disposable configured world:

1. Before assigning a seat, run `sof.home.inspect 218342694` for Valory.
2. Seat her at a different chair using the staff, wait for confirmed holding,
   and run the same command again.
3. Release her, wait for native movement, and run it a third time. Record all
   replies with the visible result. A later reload/bedtime check is separate.

Example output from the **fake-world harness**, not a game observation:

```text
valid=1 position=(-12.5,0,2048) roamingRange=9.5 overrideRange=1
homeBits=c1480000/00000000/45000000 rangeBits=41180000
```

Compare the three `homeBits`, `rangeBits` and `overrideRange` values for exact
field equality; the readable coordinates explain their meaning. Tiny float
differences and signed zero can change bits without a meaningful relocation.
The harness also covers missing/wrong-size components, nonfinite coordinates,
invalid range/override, duplicate or changed identity, session/world refusal,
disarmed observation and lock cleanup after an injected component fault.
It checks that inspection leaves saved fields, tasks, chair ownership,
assignments, selection and emitted commands unchanged.

**Current boundary:** these are offline checks and source inspection. The
before/after game comparison has not run. Restoration needs a separate design:
blindly writing an old home could undo a player's later staff placement. Do not
label this diagnostic a fix for home restoration or a new activity system.

**Later live result, November 13:** the three-snapshot experiment ran in the
the disposable Local 7 world with 0.2.5. Valory's original home was approximately
`(1668.05115, 1080, 652.746887)`. An explicit summon to a different, verified free
chair changed it to `(1669.94885, 1080.05005, 657.256226)`, about **4.893 metres**
away. Native telemetry confirmed Sitting (9), the intended chair target and
self-owned reservation. After release it confirmed Idle (3), target 0 and no
reservation, but the saved home bits still matched the new coordinates. Roaming
range and its override flag stayed unchanged. This is direct evidence of the
home side effect, not a failure to release the chair.

The short trial did not separately capture Valory's visible held pose or play
music. It did not recall the eight-seat group or test reload/bedtime. Final
stop/release/disarm was acknowledged and a direct snapshot showed zero active
assignments and stopped music. Exit was verified afterward; both protected
continuing worlds and the backed-up player character matched the fresh backup. Profiles, audio library,
framework and loader were unchanged, and no native fault marker appeared.

The earlier “not run” paragraph preserves the pre-trial boundary. The next
experiment is conditional preservation of **only the three home coordinates**,
using the framework's tracked writer. Do not overwrite the full 48-byte saved
component: it also contains unrelated sleep, happiness and pending-destination
data. Require the same actor/session and the exact home written by our summon;
if a later placement has changed it, leave that newer home alone. Restoring the
anchor promptly would avoid keeping a long-lived override throughout an event,
but that policy and its failure/reload boundaries still need implementation and
testing.

### Preserve the home without rolling back the whole resident

The 0.2.6 candidate implements the next experiment. Its purpose is to let a
resident attend a chair gathering while keeping the home they had before our
summon. It does not teleport them back when the event ends or reconstruct their
previous activity.

`runtime/native/home_guard.c` keeps copies of two positions: the original home
and the home that our particular Reset is expected to write. The existing native
summon program reads the original immediately before emitting the event. A failed
event emission commits no claim. The general server callback verifies the same
unambiguous actor and session, then a later invocation of the same registered
program reads the saved home again. If it exactly matches our expected new home,
the program obtains EMF's tracked writable component and checks again before:

```c
memcpy(saved, guard->original, sizeof guard->original); /* three floats: 12 bytes */
```

The actual helper calls this member `g->original`. No other saved fields are
copied. In particular, roaming settings, sleep state, happiness and a pending
destination remain as the game currently holds them. Do not use an old 48-byte
snapshot as a substitute for this narrow change.

The program declares `ActiveNpcStateSaved` in both `other_read` and `other_write`.
It calls `program_read_other()` before deciding a write is needed, then
`program_write_other()` immediately before applying it. This uses the game's
write tracking; mutating a pointer returned by `get_component()` would not provide
the same tracking. Static resident identity remains checked on the general server
callback: EMF's other-entity program declarations accept dynamic components,
not the template-only `ActiveNpcState` identity.

This is a short claim, not a permanent override. The candidate limits it to two
seconds, requires an identity check no more than 250 ms old, cancels across world
loads/sessions, and leaves a different home unchanged. A pending claim is kept
outside the reusable chair-assignment slots, so rapid release/reassignment cannot
replace the first original home with the temporary one. Already-owned chair
adoption still needs no Reset or home write. Release/disarm and a seat refusal
do not prevent finishing an otherwise valid pending home repair in the same
authorized world.

**Offline evidence:** the pure helper tests exact matching, a twelve-byte restore,
preservation of the other 36 bytes, invalid data, stale identity/session/time,
and a home changed between inspection and writing. The native adapter harness
also checks the tracked writer, failed event emission, missing components,
disarm/failed-seat cleanup, changed/duplicate actors, world reload, writer refusal,
freshness and rapid reassignment. These results do not establish game behavior.

**First live result, November 14:** after the earlier interrupted launch and
passive startup check, a focused 0.2.6 trial ran in the disposable Local 7 world.
We chose a different free chair so an unchanged home could not pass by accident.
The log recorded the home-restoration marker before native holding. Home bytes,
roaming-range bytes and the override flag matched before seating, while held and
after release, with the same actor throughout. Holding lasted **100.951 seconds**
between the logged native holding/release events. After release, native telemetry
showed Idle (3), target 0, seating 0 and owner 0. This establishes one working
home-preserving request; it does not establish a full-group or across-village
result.

The lute source also reported playing with distance attenuation, then logged its
natural end before release. This was **not** a new release-cutoff experiment.
Final status reported controls disarmed, zero assignments, `homePending=0` and
music stopped. The desktop helpers could not initialize, so the trial used the
existing EMF command file and native diagnostics. No new screenshot or human
pose/listening confirmation is claimed from those logs.

**Separate replay later that evening:** the playtester had been away during the original
comparison, so we repeated only the watch/listen portion after setting the test
copy to noon. He confirmed “seated with lute and music.” The replay's home bytes
also remained unchanged. We intentionally released Valory about 22 seconds into
the 32-second tune; the log recorded the cutoff 28 ms after the release request.
The short clip was a test action, not evidence that the game's music setting
truncated playback.

This replay did **not** supply a second verified FinishTask-to-Idle result. Its
release returned our diagnostic code 101: the native release helper did not
confirm that transition for the assigned chair. Later snapshots showed another
native chair interaction. The original comparison's result 100 and Idle snapshot
remain separate, valid evidence. Our worker does not react immediately to a false
timer-refresh return. **November 15 source review clarified the boundary:** the
regular server scan already compares actual native target/state and chair owner;
it queues release if they no longer match. Thus the false return is not ignored
by the controller indefinitely. An assignment labelled `holding` between scans
still cannot establish uninterrupted ownership. Do not force-release a later
unrelated native activity just to make the resident appear idle.

After normal exit, both protected continuing-world files and the backed-up player character matched the
fresh backup. Profiles, generated audio, framework and loader were unchanged.
The prior Clean Multiplayer mode was restored through the checked mode helper;
the temporary solo trial did not select a new permanent mode.

To reproduce the useful part in your own disposable world:

1. Verify the supported build, configured world and current actor/chair IDs.
   Use a different, unoccupied chair; entity numbers from an old session expire.
2. Record `sof.home.inspect <npcId>` before the request. Arm controls and use
   `sof.seat <npcId> <chairEntity>` once, keeping the game in front.
3. Require both the restoration marker and native holding, then inspect home
   again. Compare the raw home bytes as well as roaming settings.
4. Release that resident. Inspect home and native activity again, and require
   the same actor, unchanged bytes and no remaining chair reservation.
5. Stop music, release remaining test assignments, disarm, and query fresh final
   status. A successful command file alone is insufficient evidence.

**Known boundaries:** a pause, very late native event or crash between relocation
and repair can leave the temporary
anchor; an expired claim is dropped without writing. There is no persistent
recovery journal or cross-load replay. A later placement with *different* home
bits is protected; an identical placement during this short window cannot be
distinguished from our own expected value by this comparison alone. Group recall,
reload, bedtime, pause/crash timing and a chair far from the original home still
need live coverage. A short nearby-chair success does not prove how the native
AI behaves when its preserved home is far away.
It preserves the home present at the start of a **new** request; it cannot infer
where an older build or an earlier player placement originally moved a resident
from. Check `homePending=0` in `sof.status` as well as zero chair assignments and
stopped music when finishing a trial of this candidate.

Automatic daily banquets, a music hour and next-morning return are separate
scheduling features. Data structures and offline scheduling checks exist; they
are not a demonstrated unattended daily village routine.

### A distant home can make a resident leave

**November 16, 0.2.8 — a failed distant-seat test.** Visitor's saved home was
about 110.214 metres from the tested chair. The first attempt met a foreign
reservation and was refused. After one retry, the controller restored her home,
she reached native holding, then 34 ms later her native state/target had changed
and our controller released its claim. Her original home/range bytes remained
unchanged. This is a failure to keep that distant resident seated, not a successful
performance or a lost-home incident.

The same visit seated seven other residents, saved them under a separate test
arrangement, released and recalled them, and held all seven for at least 53.959
seconds. All seven then released automatically at their common verified sleep
time. Sixteen residents' repeated home/range snapshots matched. The player was
AFK; the agent saw seated residents and collected native telemetry. The older
sixteen-seat layout did not match the copy's current chairs and was not relabelled
or overwritten. A same-process reload was not reached because automated Escape
did not open the menu. Post-exit file checks must be recorded separately.

After normal quit, the protected continuing saves, framework/loader and all
retained module files outside the deliberately added test scene matched their
backups. Removing only that new scene from the updated profile reproduced its
original content exactly. Audio sound fields matched before launch, at the title
screen, after world load before music, and after exit; the earlier unexplained
preference change did not recur. The prior HybridSolo mode was still selected.

**Possible explanation, not yet a verified cause:** the pinned EMF AI notes
describe a state-machine distance check against the spawn/home origin, followed
by returning home and entering Roam. Their leash detail is marked medium
confidence. Restoring a far-away home immediately after summoning could expose
that check even while we refresh Sitting. Native state 7/target zero after
Visitor's departure is consistent with this explanation; it does not prove it.

**Next decisive step:** inspect the current worker's copied home origin and the
native transition around a distant seat. Establish which value the leash reads
before adding a change. A narrowly scoped temporary override of a worker's
scratch data may be worth testing if that layout is verified; it is not
implemented or accepted here. Keeping a different saved home throughout an event
would instead require a recovery policy for crashes and abrupt exits. Do not
quietly trade the preserved-home guarantee for a resident staying in a chair.

**Lesson:** preserving the permanent home and maintaining a distant activity are
two separate requirements. A nearby-chair success does not establish both.

**0.2.9 diagnostic source:** the existing owned-worker hook now copies state,
target and fixed-point position immediately before and after the native update.
It also copies twelve raw bytes from the old notes' possible helper-origin field
at `ctx + 0x1c`. Those notes describe an older game build; the field is deliberately
named `candidate_origin_bits` and is not trusted as a current home value.
`sof.worker.inspect <npcId>` reports the last copied sample and its age. The
general server callback logs the retained sample on departure; the worker itself
does not call the logging API. No pointer escapes the hook, no native scratch
data is written, and no new hook or home/hold policy is added. Native movement is
observed rather than undone. Offline tests cover copied boundaries, unchanged
homes/scratch data, native changes, mismatched requests and session/world refusal.
These checks do not establish the live field layout or fix distant seating.

**0.2.9 live result:** the nearby comparison retained Sitting and its target.
Visitor changed from Sitting/its chair to Roam/target zero inside the native
update. CurrentTransform was unchanged within that sample; do not infer that a
teleport completed during the observed interval. Saved homes/ranges stayed
unchanged. The candidate bytes at `ctx + 0x1c` did not form either resident's home
vector, so that layout was rejected for writes. Seven saved descriptors matched
after application restart. After release/disarm and normal exit, protected saves,
profiles/music/framework/loader and saved audio fields passed their comparisons.
Computer Use failed even after a confirmed resume; native commands completed the
test. No new human pose/audio observation was claimed.

**Current-build static check:** the older notes' state-machine signature did not
match this executable. Reusing earlier hash-pinned callsite evidence and checked
PE function-region boundaries located the actual distance branch. It reads the
saved home through `ctx + 0x1e0`, compares 3D distance against the larger of the
template's search/bed radii plus one, and can request return-home followed by
Roam. This confirms that path exists in the supported binary, not that changing
an unrelated scratch origin would affect it. Private instruction dumps remain
outside the package. The next proposed experiment uses a temporary template copy
for one owned seating update; permanent homes and shared templates must remain
unchanged, including through exceptions. It is not implemented by the 0.2.9 trial.

**0.2.10 scoped-distance implementation:** rather than
moving the permanent home, let one verified owned Sitting update tolerate its
current distance. `sof_seat_leash_radius()` computes a radius only when the NPC is
outside the existing native limit. It validates coordinates/radii and gives two
metres of headroom for the engine's float conversion:

```c
float radius;
bool needed = sof_seat_leash_radius((SofPoint){110, 0, 0},
                                  (SofPoint){0, 0, 0}, 5, 5, &radius);
/* needed is true; radius is at least 112. No native data is written here. */
```

The adapter makes an aligned private copy of the resident's template and widens
only its bed-radius field. During the native update, the per-entity context points
at this copy. The saved component and shared game template are not modified.
Both the context pointer and the copied radius are restored afterward, including
exceptions. Copies have bounded process-lifetime storage, rather than exposing a
pointer into a returned stack frame; a busy copy cannot be reused concurrently.
Nested/parallel workers use separate residents' copies. A later different context
pointer is preserved instead of overwritten during cleanup.

This scope requires the same authorized session, matching actor/identity/seat and
owned Holding/Sitting state. Disarm, bedtime, mismatched sessions and invalid data
withdraw it. Ordinary NPC routines keep their normal radius. Existing native
availability, foreign-owner and release checks remain in effect. The worker
diagnostic now copies saved-home bits from the exact-build saved-component field,
and records whether the temporary radius was used.

Offline tests first reproduce a native-style distance departure without the
scope, then retain the owned seat with it. They verify unchanged shared templates
and homes, restored pointers/copy data, an unowned actor retaining native behavior,
nested/parallel isolation, exception cleanup and refusal cases. The complete
controller/content/UI/audio/setup suite also passes. At the offline milestone,
Visitor's distant hold and clean release/bedtime still required the live trial
reported next.
Interactions with mods that retain or replace template pointers remain untested.

**0.2.10 focused live pass, November 16:** Visitor stayed in a verified native
chair about 106.745 metres from her permanent home until bedtime, 137.983 seconds
after entering Holding. Earlier and later native inspections showed Sitting,
the intended target and owner=self. The temporary radius was 108.744614 metres;
copied saved-home bits matched the independent home inspector. Valory, about
5.204 metres from home, stayed seated without the override. Both released with
native bedtime triggers, and active music stopped 39 ms after the clock change.
Visitor's helper returned 101 after native AI had already gone to Roam; this was
not treated as a failed forced FinishTask. Final controls, assignments, home claims
and audio were clear. Post-exit protected saves, profiles/music/framework/loader
and saved audio fields matched their backups; prior HybridSolo mode was retained.

The agent observed seated Valory, but did not visually identify distant Visitor
with certainty or obtain a new human listening report. Visitor's hold is native
telemetry evidence. The player position was not locked. This result supports the
specific distance workaround; it does not establish all NPCs, a current sixteen-seat
gathering, same-process reload or compatibility with unrelated template mods.

**Later November 16, 0.2.10 full-group attempt:** all sixteen saved chairs matched,
but only fifteen assignments reached Holding. Visitor's desired chair became
reserved by Visitor; her queued request timed out with no actor bound to it.
Afterward, native inspection showed Sitting, the desired target and owner=self,
while the controller still correctly reported Failed. That later pose is not
proof that a controlled hold succeeded. The trial stopped before music/reload.
The fifteen controlled residents released. A short disposable-world bedtime
change then let native AI leave Visitor's chair; midday was restored. All sixteen
home/range snapshots and the post-exit protected saves, retained files and audio
settings matched. The state during the original wait was not captured, so its
exact cause remains unconfirmed.

**0.2.11 offline correction:** a reservation by the intended actor can still be
an unfinished approach or a leftover reservation from another activity. The
group preflight previously skipped every owner=self chair. An offline regression
reproduced that missing handoff; after correction, manual recall reuses the same
exact-chair, owner-checked worker release described earlier, within the original
three-second preparation deadline. Native Sitting on the exact chair and existing
held mod assignments keep their pose/adoption path. Scheduled single-resident
recalls do not perform this handoff.

The read-only `sof_native_is_seated_in_chair()` in `runtime/native/staff_runtime.c`
checks the actor identity, native Sitting state, current target and self-owned
seating data inside the server callback. `plan_recall()` and `request_departures()`
in `runtime/controller.c` use it to distinguish a completed seat from a reservation.
No new hook or animation state was introduced. Pending-request diagnostics now
copy the observed actor state and target, so another timeout can distinguish the
specific native activity instead of relying on a later screenshot.

The complete offline suite passes, including 7,035 integrated controller checks,
native read-only/refusal/lock-unwind checks, 99 kernel, 212 pool and 2,974 content
checks, plus UI/audio/setup. This fixes a verified source-level gap; it does not
yet prove that the gap caused Visitor's live failure or that a new full-group and
reload trial passes. A reservation can also change between preflight and the
native seat request; retain the bounded native refusal and capture that case
rather than claiming preflight makes later ownership permanent.

**0.2.11 partial live result:** fourteen residents, including Visitor, reached
confirmed Holding. Emily and Oswald instead returned the native availability
refusal twice. Everyone was released and controls/music stopped; all sixteen
home/range values and post-exit protected saves, retained files and audio settings
matched. The thirty-second full-group hold, music and reload phases were not
reached. Visitor's successful hold in this run does not prove the exact cause of
her earlier failure or universal success of the new preflight.

The two refused chairs had `available=1` and no owner, but their recently
calculated `validOffsetsMask` was zero. Read-only inspection of the same pinned
executable confirmed that the native availability predicate rejects a zero mask
while its twenty-second cache is current. Expired cache data is handled differently;
zero alone does not mean permanently unusable. The observations were about 4.917
and 17.717 seconds old at the first post-recall inspection. The quick retry could
therefore encounter the same valid refusal. What made the native calculation
produce zero—path obstruction, crowding or another condition—remains unverified.

The next private test waits for the observed cache window plus a small margin
before its one permitted manual recall retry. It still calls native availability;
it does not rewrite the cache, manufacture valid-offset bits or force a foreign
reservation. Its 24 offline checks cover this delay, saved chairs occupied by
verified gathering participants, outsider/mismatch refusal, fresh evidence and
cleanup. This is a proposed diagnostic procedure, not automatic public-mod
retry behavior or a demonstrated live cache-expiry fix.

**Test-area lesson from the next visit:** the cache-aware retry never started.
The inspector could not match one saved seat because it only scans chairs within
ten metres of the player. A read-only position query put the player about 11.052
metres from that saved location, including height above the floor. That is not
evidence that a chair was deleted or moved. Describe it as a range limit before
alarming the player about a broken arrangement. No seating/time/music commands
were posted; normal exit and protected/retained/audio checks passed.

The playtester then proposed a dedicated quarantine area. A flat seating area with a
marked central observation point, clear approach space and all test chairs within
about eight metres gives margin below the actual ten-metre limit. Nearby beds
allow separate checks of release and native sleep behavior. Begin with four
residents/seats/beds and expand toward sixteen after the small case is stable;
provide room between furniture rather than changing several variables at once.
Keep the residents loaded near the test area. New beds alone do not prove they
are the residents' chosen beds: verify native bed ownership/use separately.

The current world and highest-level character were copied into previously unused
Local slots using the existing name-only container-copy method. Inventory,
progression, world building blocks and all other stored blocks stayed identical;
only the visible-name payload changed. Container checksums were validated, a
fresh full backup was retained and every pre-existing save file matched afterward.
No existing slot or rolling backup was overwritten. These are offline copy checks,
not a successful first in-game load. Let the game perform its normal first save,
then read the resulting slot/world identity before creating the mod's separate
world profile. Never configure the continuing world just because a clone initially
shares its container identity. Do not distribute those private saves with the mod.

**First quarantine visit, November 16:** the copies loaded and saved successfully.
The game assigned separate identities, and the mod then configured the new Local
world without replacing the older test profiles. Four chairs and four beds were
observed close to the player. This verifies the test area's furniture and world
setup, not bed ownership or a successful gathering.

The first trial also exposed an automation mistake: it reused Oswald and Visitor
from the older test roster. They could still be enumerated and their saved homes
read, although they were inactive far from the new area. The actual local group
was Cade Hawthorn, Balthazar, Emily Fray and Valory. **A resident appearing in a
global list is not proof that its native actor is active at the test site.** Check
the current actor state and position before selecting participants. Rediscover
entity and chair identifiers after a reload; those numbers are session-specific.

Valory entered verified native Sitting in the requested chair. Emily reserved her
requested chair but continued another native activity; the direct seating request
timed out, including its single retry. The group test stopped there. No arrangement
was saved, no music started, and neither group holding nor bedtime passed. The
existing guarded handoff used by group recall is a candidate for individual
seating too; that correction has not been implemented or demonstrated here.

Cleanup released owned seating, stopped music and disarmed controls. After a
positive process-exit check, the three protected continuing saves, pre-existing
module files, framework, loader and sound settings matched their baselines. The
intentional new-world registration was checked separately; its new arrangement
profile remained empty. No native fault markers were observed. These checks do
not turn the incomplete gathering into a pass.

For a reproducible retry, use the actual nearby residents, capture fresh chair
descriptors, and keep separate evidence for direct seating, stable holding and
saved recall. Do not silently repair a failed recall with direct seat commands
and then report that recall succeeded. A stable-hold observation must also fail
if an actor leaves; reseating it would start a different experiment.

**0.2.12 offline follow-up.** At this checkpoint individual seating adopted
the group handoff. F7 and `sof.seat` each copied the requested chair into an
intent. The controller rechecked its descriptor and created a temporary
one-seat `SofScene`. The historical call below did not enable a schedule or
save an arrangement.

```c
/* 0.2.12 after descriptor validation */
SofScene single = {0};
single.assignment_count = 1;
single.assignments[0] = (SofSavedAssignment){i->npc_id, i->expected};
recall_scene(w, &single, 0, 0);
```

The current [controller](runtime/controller.c) uses
`begin_recall(w, &single, 0, 0, true)` for this action. The last argument
permits a deliberate [one-chair replacement](#replace-the-resident-in-one-chair)
after the ownership checks. It retains the three-second handoff and the option
to adopt verified Sitting without disturbing the pose. A saved group uses
`recall_scene()`, which passes `false` for replacement. Both paths use
`sof_native_seat_tagged()` underneath, avoiding a recursive controller request.

The new regression failed against the previous individual-seating implementation
and passed after the correction. Offline checks cover pending own reservations,
correct-seat adoption, foreign owners, changed descriptors, timeout, manual
release cancellation, a full intent queue and changed sessions. The native adapter
also verifies that the F7/command paths defer to the controller without directly
creating a pool assignment. The full suite passes, including 7,602 integrated
controller checks. This is offline evidence; the new quarantine trial remains
unverified until actually run. Send individual requests sequentially when testing:
a newer manual command is allowed to cancel an unfinished earlier preparation.

**First 0.2.12 visit:** the requested individual seat was correctly refused because
Cade had reserved it between discovery and execution. No native assignment was
created. This verifies the foreign-owner refusal in that visit; it does not verify
the new handoff, four-person holding, recall or music. A compact test area removes
the distance problem but its native residents still change activities while the
tester is inspecting them. Refresh ownership immediately before each request,
prefer that resident's current native chair, and let native guards decide again
when the command executes. Preserve a refused setup attempt as a refusal, rather
than reporting it as a failed native sitting transition.

The first cleanup checker also made an incorrect assumption: it required every
participant to own no native chair, even though the mod had seated nobody.
Ordinary native AI was still allowed to reserve and sit in chairs. Cleanup must
verify that **our assignments and pending releases** are finished, controls are
off, music has stopped and saved homes are unchanged. It should not suppress
ordinary village behavior to make its assertions pass. The original failed
checker report was retained alongside a separate reviewed cleanup record. No
forced native release was used to make the evidence look cleaner.

After normal exit, the 0.2.12 visit's protected saves, retained profiles and music,
framework/loader files and saved sound settings matched the fresh backup. The
new world profile was still empty. The corrected private test passes a replay
of the recorded stale-seat case: it prefers Emily's freshly observed native
chair instead of the earlier planned one. That replay is an offline check, not
a successful in-game handoff. Future release checks also require an observed
requested native release, and a still-playing tune immediately before bedtime
followed by the performer-seat cutoff message. A song ending naturally cannot
count as proof that bedtime stopped it.

**Corrected 0.2.12 quarantine trial, November 16. Focused live pass.** Emily,
Valory, Cade and Balthazar each entered native Sitting with the requested chair
as their current target and themselves as its owner. Emily's individual request
used the guarded reservation handoff before queuing her new seat. All four were
then observed holding for 36.275 seconds, with native checks every five seconds
and no logged assignment departure. No foreign-owner setup retry was needed.

The test saved those four seats, observed all four requested native releases,
then issued one saved-arrangement recall. All four returned to their saved
chairs; no direct-seat commands repaired the recall. A fresh lute playback
status showed 10.525 seconds still remaining immediately before the test set the
time to bedtime. Music stopped 30 milliseconds later with the performer-seat
cutoff reason, and all four assignments recorded observed bedtime release.
The tune therefore did not simply finish naturally. All inspected saved home
coordinates, roaming-range bits and range-override flags matched their baseline.

Cleanup acknowledged controls off, zero active assignments, zero pending home
repairs, no queued command file and music stopped. Ordinary native behavior was
retained. This evidence is native telemetry plus periodic observations, not a
continuous visual recording. New human sound/pose confirmation and post-exit
protected-save checks are separate, pending observations at this checkpoint.
Bed arrival, a same-process reload of this new arrangement, the current full
sixteen-person case, and live F7/F8 interaction were not tested in this visit.

**Follow-up listening check and final audit:** the user missed the first short
clip, so a separate replay provided a 25-second listening window. The user then
explicitly confirmed audible music and Valory seated with her lute. Replay
cleanup completed with the game in the background: controls off, zero active
assignments and pending home repairs, music stopped and saved homes unchanged.
After normal exit, the protected continuing saves, retained profiles/music,
installed payload, framework/loader, audio settings and test-copy identities
passed the file comparison. The four-seat profile contains only the expected
saved arrangement; the later replay did not change it.

This replay exposed a **workflow mistake**, not a need for exclusive computer
control. An initial private-script check refused to start when the game was in
the background. Answering a readiness question or checking Codex can itself
change focus. Native command-file operations do not require keyboard focus;
acknowledged callbacks, world/session/identity checks and native ownership checks
are the relevant conditions. The replay's successful background cleanup gives
direct evidence that switching windows did not erase progress. Keyboard/mouse
input tests still need their intended target, and a paused server can delay
command acknowledgments; neither case means saved work was lost.

The private native-command tests now record focus without making it a starting
requirement. Offline fixtures accept both foreground and background starts while
retaining authorization, active-assignment and pending-home guards. Keep the
player informed with explicit **Preparing**, **Playing now**, **Cleaning up** and
**Done** messages. Allow for setup before a 25-second listening window.
State preparation time separately and explain any delay as soon as it happens.
Do not leave someone waiting for music that has not started. The repeated
completion chime is a private testing aid and does not change game volume.

### Explain why a native release was refused

Code 101 alone cannot tell a developer whether the actor changed chair, changed
activity, lost a component or failed an identity/session guard. These cases need
different responses. Repeating FinishTask against a new activity could interrupt
the wrong interaction.

The 0.2.7 source adds **observation**, with the same seating/release decisions.
`sof_release_seat_traced()` copies the native state and target at the exact
release check, then records why it accepted or refused the transition. These
are scalar copies, not stored pointers. The worker holds the existing lock;
the general server callback later prints the diagnostic, so the worker does
not call logging APIs.

There are two observation points. `beforeNativeState` and `beforeNativeTarget`
are copied before the game runs its own NPC update with our hold withdrawn.
`releaseState` and `releaseTarget` are copied afterward, at our release helper.
If the first still targets our chair but the second no longer does, the native
update changed the interaction before our helper checked it. The `observed`
flags must be true before interpreting either snapshot; zero values alone are
not evidence. The adapter test simulates this exact ordering without a game.

For example, an assignment's log can end with:

```text
releaseTrigger=target-changed releaseObserved=1 releaseState=9 releaseTarget=78 releaseCheck=other-target
```

This means the controller had already observed a different target, and the
release worker again saw target 78 instead of its assigned chair. It leaves
that later activity alone while clearing only its own old reservation. By
contrast, `releaseCheck=finish-task` records that the worker issued native
FinishTask for the matching chair; a later activity snapshot is still needed
to prove the resulting state. The trigger `requested` includes explicit release,
disarm and other calls to the ordinary release entry point; it does not identify
a particular person or input device. Bedtime and detected target/state/owner
changes have separate trigger labels.

**Current evidence:** offline kernel, assignment-pool and real-adapter harness
checks cover matching release, changed targets/activities, invalid identity or
session, retained first trigger and preservation of unrelated leases/home bytes.
At this stage the live diagnostic trial was still pending; the source change
was not claimed as a fix for the November 14 discrepancy.

**Live result later on November 15:** two cycles ran in disposable Local8 Chair
Test, with foreground verified. In the first, the trace copied Sitting (9) and
the assigned chair before the game's NPC update, then state 14 with the same
target when our helper ran. Result 101 therefore reflected a native transition
that had already left Sitting. A later snapshot confirmed Idle, target 0 and no
current reservation. In the second, the actor still targeted the chair in state
9 at both boundaries, so our helper issued FinishTask (result 100); that cycle
also reached Idle. Holding intervals were 52.951 and 15.951 seconds respectively.

Both cycles exercised home restoration and retained identical before/held/after
home bytes and roaming settings. The first tune ended naturally. A timed release
during the second tune stopped playback in 12 ms, with about 19.5 seconds still
remaining before release. Final controls, assignments, pending home writes and
audio were clear. A desktop snapshot showed the seated Bard at the first chair;
that is not a close-up strumming or listening confirmation.

**Lesson:** this reproduced the ambiguous 101 symptom and supplied a concrete,
non-failing path that explains it. It does not recover the missing intermediate
state in the older 0.2.6 replay or certify every future 101. Keep the existing
release policy for now: inspect the actual transition and resulting activity
instead of forcing another native interaction to finish. Group/reload/bedtime,
distant-home and audio-setting integration remain separate acceptance work.

### Resident bed recovery in 0.2.20

A resident can stop sleeping while their feet are still at mattress height. In a bunkhouse trial, a path query from the mattress to the aisle returned no route. A separate query between two points on the aisle succeeded. Pushing the resident off the bed could restore ordinary walking. These observations identify a useful recovery point. They do not establish a particular collision defect or a cause for intermittent world stalls.

Read the resident’s assigned bed, the bed’s permanent owner, its current reservation, the resident’s task and the world transform together. A saved home and a current interaction target serve different purposes. Keep the home, owner and wander setting intact. Discard an observation if the world changes, the bed moves or ownership changes.

At bedtime, watch for a fresh path failure during an uninterrupted approach to the resident’s own bed. An old failure from another task is insufficient. For a morning exit, record the resident’s actual sleep position and a nearby floor point they traversed on approach. Let the native wake finish. If they have already moved clear, finish observing. In 0.2.20 an observed sleeper who remains on the mattress gets a bedside check after eight seconds of release, or 3.5 seconds if a fresh walking failure was observed. The approach may be missing after loading a sleeping village. Try the witnessed floor first, then at most four positions rotated with the bed. For each candidate, ask for a short level path along the aisle using the resident’s movement rules. Recheck identity, owner, reservation, task, position, floor height and nearby occupants when the answer arrives. A valid path permits a short teleport onto the floor. Hand control back to native AI. Check again after ten seconds. If the resident still stands at mattress height, has not walked away and meets every safety check, allow one more attempt using a different candidate.

A construction cursor can interrupt the wake before any normal walk starts. During a live morning test four residents spent more than 90 seconds standing on beds in state 14 (`AvoidBuildingCursor`). Moving the player outside did not release them. Putting the hammer away did. While the game is handling that state, cancel any pending bedside answer and ignore failed cursor dodges. Start the normal grace period when avoidance ends. Leave a resident who already stepped down alone. The [lifecycle test](bed-recovery/test_lifecycle.c) reproduces the long hold, a stale reply and a natural exit.

All automatic morning checks share a 500 ms interval between searches, with at least a second between attempts for the same resident. Each search allows 48 nodes. Skip 0 m residents and existing movement orders. If local checks fail and the resident has a fresh walking failure, a wandering resident can use a free spawn pad at a Flame Altar within their home range. Retry that fallback at most every two seconds and end the rescue window after 90 seconds of release. A resident first seen standing in daylight lacks a verified sleeping position. Leave them alone until a sleep cycle has been observed. Read PlayerSpawnPoint from the placed entity and verify the base component.

An accepted player interaction followed by the resident waiting beside the player can interrupt sleep before the game clears its pending finish state. That path checks nearby floor positions without waiting for a failed morning path. It must also avoid placing the resident on the player. The interrupted-wake case passed simulated lifecycle checks. An in-game conversation across the displacement still needs live confirmation.

Check the landing position, retained bed ownership and later independent movement separately. In live trials one resident reached an altar and walked onward. Several others cleared the mattress naturally without any rescue order. A successful teleport callback alone cannot distinguish a healthy resident from one stranded at a new location.

**1326332 example.** We sampled residents in sleep state 8 on their assigned
mattresses, advanced the clock in an offline copy and sampled them again.
Seventeen of 18 were clear within two seconds. Ramone was still 0.80 m above
the floor. At the next check, about 12 seconds after the change, he was at
floor height 2 m from the bed centre. All 18 retained their beds. A separate
wake with the construction cursor over the beds left two residents elevated
at the last check. For a repeatable baseline, put the hammer away before dawn.

**Why simulate this too?** The live game tells us where a resident landed.
The [C test](bed-recovery/test_lifecycle.c) lets us deliberately change the
bed owner between a query and its reply. If that late reply still moves the
resident, the test fails. A real morning rarely gives us that exact timing.

See the [recovery notes](bed-recovery/Bed%20recovery.md),
[implementation](bed-recovery/resident_rally.c) and
[lifecycle tests](bed-recovery/test_lifecycle.c).

## Make music without rebuilding the animation system

Music has at least three separate parts: the character's pose, the instrument's
placement, and the sound. Prove each independently.

A player can perform a song because player controls, equipment, animation inputs,
attachments and music playback are connected by player-specific systems. An NPC
can use different animation graphs and inputs, while its AI may replace the state
we just requested. Copying an animation number does not copy that entire system.

### The floating-lute experiments

We tried player-performance clips and added instrument props before fully using
Valory's native behavior. Two lutes appeared floating around her. Inspection found
that her model already included a lute; adding another prop could duplicate it.
An apparently valid server-side hand link did not prove a correct visible grip.

A private model variant that hid the embedded lute was prepared, but its full
appearance was not demonstrated. A mocked client spawn also passed our harness
while the real framework rejected that operation. Neither was a finished solution.
Freezing the current skeleton pose remained a proposal, not a proven fallback.

The simpler successful direction was **Valory in a native chair with her own
lute**, plus a separate owned audio source. Her native pose was accepted. A
standing player-animation retargeting system was no longer a prerequisite.

**Lesson:** inspect the NPC's existing model and native interactions before
spawning props or replacing animation behavior. A static pose acceptable to the
designer can be a better first release than an unfinished animation framework.

### The sound that worked

**Historical audio settings boundary, November 14:** the playtester confirmed hearing the lute with
the game's background music off and requested that performances belong to SFX.
At that milestone, the implementation created its own XAudio2 engine/source and
applied its own distance gain, without reading Master/SFX controls. The saved-level
implementation and later trial below supersede that limitation. Merely changing
an operating-system audio category would not connect it to the game's own sliders.

### Use the player's saved audio levels

**November 15 discovery:** our first inspection looked at the installation's
local JSON, which contained background-mute and voice options. That was the
wrong file for the saved volume sliders. The active Steam account's
`userdata/<account>/1203620/remote/user_settings.json` contains `sound` values
named `masterVolume`, `gameVolume` and `instrumentsVolume`, as well as the separate
`musicVolume`. That trial used version 13 of the preferences format.
The current [parser](runtime/content/content.c) accepts versions 13 and 14.

The installed 0.2.8 runtime reads those first three values to scale Valory's owned audio:

```c
gain = distance_gain * levels.master * levels.effects * levels.instruments;
/* levels.effects comes from gameVolume; musicVolume is deliberately absent. */
```

This makes the performance independent of background music while respecting the
saved Master, game-effects and instrument levels. It does not move the sound into
a native engine mixer bus or reproduce its reverb, panning or volume curve.
The live trial verified saved changes after returning from Audio settings to
gameplay. An in-memory slider change cannot be read until the game saves it;
continuous unsaved menu changes are not established by that test.

Most stored fractional volumes are strings of eight IEEE-754 hexadecimal digits,
while zero and one use the strings `"0"` and `"1"`. For example, `"3f000000"`
represents 0.5. Treating that text as a decimal number or an integer gain would
be wrong. `sof_audio_levels_parse()` in `runtime/content/content.c` reuses our
bounded JSON parser, then decodes the float bits with `memcpy`. It rejects
duplicate keys, unsupported versions, missing fields, invalid encodings, NaN,
infinity and values outside 0..1. Unrelated preferences are read but never changed.
Audio preferences have their own bounded token allowance because ordinary
session history can be larger than the mod's content examples.

`runtime/music/shared-source/audio_settings.c` locates Steam and its active
account through read-only registry values. It reads only that account's settings,
using a shared read handle and matching file identity/size/write-time before and
after the read. It never guesses another account or writes the preferences.
Play forces a fresh read. During playback, a cached check runs at most once per
second, and unchanged files are not parsed again. A saved mute can therefore
silence an existing source without restarting the song; unmuting preserves its
original timeline. Invalid or unavailable settings mute active playback, and a
new Play request reports the missing settings rather than starting at an assumed
full volume.

**Evidence:** the complete 0.2.8 offline suite passes, including 6,684 integrated
controller checks and 2,974 content checks. Artificial settings files cover
Unicode paths, failed/truncated/oversized reads, polling, forced refresh, path
changes and clock reversal. A real read-only probe resolved the active account's
saved values; its file hash was unchanged afterward. The earlier 0.2.7 listening
replay was separately heard by the playtester, ran to its natural end and was cleaned up.
After normal exit, the protected worlds/character and retained mod files matched
their fresh backups, and the previous launch mode was restored.

**November 15 live result, 0.2.8:** three separate playbacks in disposable Chair
Test established audible baseline music, silence with the Audio screen's Effects
at zero, and audible music after restoring Effects to 100%, Master to about 50%
and background Music to zero. The saved Effects field was `gameVolume`. Telemetry
showed gains 0.260, 0.000 and 0.148 respectively; the final gain agreed with the
saved Master value and distance. The player supplied the listening observations.
Final native release, disarm, zero assignments/pending home writes and stopped
audio were acknowledged. After exit, the three protected continuing saves and
retained profiles/music/framework matched their backups; the prior launch mode
was restored. Home bytes stayed unchanged, but this chair did not exercise a
changed-home restoration.

**Unresolved preference observation:** before launch, the saved Master was about
0.50 and Music was zero. During the session, before the requested restoration,
both were saved as one. The cause is unknown. No automated slider edit occurred;
the mod's settings reader uses a read-only handle. Those facts do not identify
what changed the file. Manual restoration left Master approximately 0.5045,
Effects/Instruments one and Music zero after exit. Do not describe that as an
exact byte-for-byte preference restoration or assume startup is responsible.

**Menu workflow lesson:** native command files may wait while a menu pauses the
game's server tick. A posted stop/release is not cleanup until it is acknowledged
after gameplay resumes. This trial restarted playback for each saved-settings
phase; it did not prove uninterrupted mute/unmute of the same source through
menus. Instruments alone, Master mute and exact unsaved slider timing remain
untested live. Generated audio, real preferences, registry exports and account
IDs do not belong in a public package.

The first audible shared source proved playback and release cutoff, but was too
loud. We replaced it with an owned XAudio2 voice, leaving the system mixer alone.
Solo playback uses a gain of 0.30 within two metres and fades to silence at
15 metres. The Festival uses a wider listening area. In `festival_distance_gain`
the gain is 0.30 through three metres, 0.255 at 12 metres and zero at 25 metres.
Both curves scale the existing voices as the listener moves. The saved volume
levels above apply to both. Confirmed [audience reactions](docs/festival.md#make-a-second-voice-possible)
can briefly lower Festival music by 24%.

`runtime/controller.c` checks the performer in `music_performer()`, starts the
source in `music_start()`, and enforces the lifecycle in `music_tick()`.
[audio.c](runtime/music/shared-source/audio.c) owns playback. Valory remains
the lead. A Festival can add four more voices. The controller checks each
player’s mark, actor, prop and departure state before allowing that part
into the mix. When a musician joins late, `sof_audio_band_gain` reads
`SamplesPlayed` from the lead voice and sets `PlayBegin` on the accompaniment
buffer to that sample offset. All five files use the same 48 kHz sample rate.
That shared rate makes the offset meaningful.

Playback stops on release, disarm, a session or held-seat change, or **Stop**.
Bedtime normally ends playback. A guest already holding a gathering seat can
[stay up](#fill-a-banquet-without-assigning-each-chair) when that rule is active.
Missing position data mutes the source. A finite audio buffer also ends naturally
if normal game ticks pause. Stop cancels queued music starts so an old request
does not restart sound after the player has stopped it.

The 0.1.12 trial measured a natural end after 15.003 seconds and a release-to-stop
interval of about 20 ms; the player heard the cutoff. Later trials confirmed
distance fading, two distinct tunes and an F8 Stop response of about 17 ms while
Valory remained seated. These are observations from those trials, not guaranteed
latencies on every computer.

The early solo renderer prepared 15 tunes from the installed lute samples and
note data. Living Village 1.1 adds flute, handpan, hand drum and harp to all
15 tracks. The renderer preserves note timing and velocity but approximates
release envelopes and skips some controls, including CC74 timbre. Numbered
labels identify the tunes. Festival movement names describe the light show.

The sixteenth file number is an original composition. A [local synthesizer](runtime/music/shared-source/render-borrowed-stars.cjs)
builds five independent mono parts from the same 60-second score. The controller
plays it after tune 13, preserving the final pair of songs and the bow. A
complete 75-file set still works. See [the Festival guide](docs/festival.md)
for the timing, colour assignments, light budgets and stage coordinates.

All five voices share one distance calculation at the lead chair. The mod
provides no directional panning, wall occlusion, multiplayer replication or
note-by-note synchronisation with hand animations. Keep generated game audio
private. The public download includes the [preparation tools](runtime/music/shared-source/README.md).

### Prepare music without the development checkout

**November 13 milestone — checked offline:** the music setup no longer imports
the separate dialogue project or requires its reflection cache and compiler.
A narrow read-only decoder handles only the music resource types for the checked
game-data build. The existing sampler/rendering behavior is preserved.

For the player ZIP, follow [Your first Festival](START%20HERE.md#your-first-festival).
The equivalent commands below run from the **source root**. Use Node.js 24
with Zstandard support and an installed copy of the supported game.

```text
node runtime/music/shared-source/prepare-music.cjs --game "<absolute Enshrouded folder>" --output "<absolute new private music folder>"
```

Replace the placeholders with actual paths. Node 24.22.1 was used for this test.
`--help` explains the arguments. The tool reads the installed game's two resource
files and writes a new local folder. It validates all 80 WAVs and their
hashes, refuses an existing output, and rejects destinations inside the game or
saved-game folders, including a tested junction into the game directory.

The November solo trial reproduced all 15 original files from an isolated
setup bundle. For the Festival on game data 1326332, all 75 game-derived files
matched the earlier five-musician performance byte for byte. Artificial tests cover malformed resource tables,
unsupported versions, truncated data, invalid MIDI, bounded Zstandard expansion,
cross-chunk resources and output protection. Neither check played sound or
installed a new runtime. Identical files do not need another listening audition.

Keep this prepared directory outside the game. The separate installer below
reads its receipts and copies only the verified WAVs. The decoder refuses
unknown game data versions. New layouts require checking offsets and types
as well as the version string.

**Provenance correction:** an old research-reader comment called kfc-parser
v0.2.0 MIT. The actual upstream
[v0.2.0 license](https://github.com/Brabb3l/kfc-parser/blob/v0.2.0/LICENSE) is
GPL version 3. The upstream manifest specifies GPL-3.0-or-later. The reader
and combined setup program retain those terms. See the
[provenance record](runtime/music/shared-source/PROVENANCE.md).

### Install or remove music without replacing the rest of the mod

With the controller installed, close Enshrouded and its server. Inspect the
installation record first.

```powershell
node runtime/music/shared-source/install-music.cjs status --game "<absolute game folder>"
```

For a managed 15-file solo or 75-file band library, prepare the new folder
first. Run **restore** before installing the 80-file Festival library.
A fresh installation can go straight to **install**.
The installer verifies the prepared WAVs and preserves previous files in a
local backup. The status report alone reads the journal and file count.

Choose **one** command. The first installs the prepared library. The second
undoes a previous install. Both assume an existing module in the target game.

```powershell
node runtime/music/shared-source/install-music.cjs install --game "<absolute game folder>" --source "<absolute prepared music folder>"
node runtime/music/shared-source/install-music.cjs restore --game "<absolute game folder>"
```

The fixed names are `lute-01.wav` through `lute-16.wav` and four files per tune
with suffixes `-Flute`, `-Hangdrum`, `-DounDoun` and `-Harp` before `.wav`. Other files,
resident assignments, the native DLL, the framework and saves are outside its
write scope. A repeated identical install is a no-op. Restore puts previous
bytes back, removes only verified files newly added by that install, and leaves
unrelated music-folder contents alone. Backup copies are retained locally.

The journal is written before file replacement. An interrupted operation can be
restored when the game is closed. Recovery accepts only the recorded old/new file
hashes and checks the original backup snapshot; unexpected edits are preserved
and cause refusal rather than being overwritten. Never put these game-derived
backup files in a public package.

Fake-game tests cover those transitions, including an interruption that prevents
automatic rollback and a later explicit recovery. These tests verify the
filesystem operations. The player ZIP includes separate world setup and music
tools. Install standalone EMF with its content patcher and Lua Scripts first.

### Rehearse the downloaded package as a whole

Passing separate setup tests does not prove the files in a download work together.
The November 15 rehearsal copied the complete 0.2.8 candidate to an isolated
folder, checked its manifest, and used the extracted music preparation command
against the installed game's read-only resources. All fifteen rendered tunes
matched the working library byte-for-byte, without sibling checkouts or caches.

The rest ran against a new fake game directory. A synthetic Local save header and
an injected saved-folder lookup kept real saves outside the setup path. The
packaged world setup created an empty gathering profile, repeated without changes,
and remained valid after music install/restore. The actual music command lines
installed all tunes, repeated safely, then removed the newly installed library.
Copying the six module payload files preserved the world profiles, music and
recovery records. Moving the owned fake module folder out and restoring it
preserved its contents and left another addon/framework sentinel alone.

The extracted package, real installed mod and protected continuing files matched
their before hashes. All generated audio and raw receipts stayed private. This
is an integration check of the package's files and tools, **not** a native
first-install game test. It does not establish first-run menu behavior, the stock
framework fallback, saved-seat reload or bedtime. Keep those acceptance checks
separate instead of turning a filesystem result into a gameplay claim.

## Make the menu explain itself

An attractive menu still fails if it assumes the player already knows the mod.
The successful wording explains what to equip, where to aim, and which key to
press before exposing the full roster and diagnostic details.

The staff hint appears while the Summoning Staff is selected. It names the
selected resident, identifies the target where possible and shows available
actions. In F8 the heading describes the current state and the button describes
what a click will do. This distinction matters when changing the bedtime rule
or song repeat. The panel uses original artwork.

### Show who is using the chair

Read the lines separately when aiming at a chair.

- **Chair reserved by** means the game reports an owner. **Chair occupied by**
  additionally requires the matching resident to be Sitting with this chair
  as the current target.
- **Assigned** reports the live staff assignment. A guest may still be on the
  way or getting up. The saved layout is separate.
- **Selected** identifies the resident whose request F7 or F6 will affect.
  Check this line before releasing anyone.

[`update_staff_hint()`](runtime/controller.c) compares the current assignments
and the chair’s owner. If a seated resident obscures the chair,
[`hovered_chair()`](runtime/native/staff_runtime.c) can resolve the seat through
the resident. The hint and the F7 picker both consult that lookup. The F7 picker
also has a camera-ray fallback. The controller and adapter tests cover these
paths. The revised presentation still needs an in-game display check.

### Replace the resident in one chair

Select the new resident, aim at the chair or its seated occupant and check for
**F7 Replace with**. The F8 **Seat at aimed chair** button uses the same
one-chair action. A selected resident who holds a seat elsewhere must be
released first.

The controller reuses the manual handoff in `runtime/controller.c`. It cancels
a queued assignment or asks the native worker to finish the occupant's seat.
For a verified old reservation, the worker can clear the claim on that chair
while the resident continues their current activity. The controller waits for
the chair to clear before it queues the replacement. If a different person
claims the chair during the wait, the request stops. Saved gatherings keep
their own recall rules and retain their saved seats.

### Keep gameplay hints out of the player's menus

The playtester reported that the five-line staff hint obscured the pause-menu Quit button.
The 0.2.4 source uses the same native Windows cursor-presence signal already used
by the optional companion input support. `menu_pointer_visible()` in
`runtime/controller.c` reads `GetCursorInfo`; when the game is in front and that
cursor is showing, `update_staff_hint()` clears the passive lines. They return
at the next update after the cursor hides, if the normal staff/world conditions
still hold. An unreadable pointer state also hides this optional text.

This is a visibility proxy, not an exposed native pause-menu boolean. It may also
quiet the hint over inventory screens. No Escape press is intercepted, no input
route changes, no extra hook is installed, and the F8 panel keeps its own
instructions. The controller harness covers hide/restore, repeated updates and
pointer-read failure while comparing the held-assignment pool before and after.
The complete offline suite passes, including 6,571 controller checks. In the
installed trial, the playtester reported that the hint appeared briefly, disappeared
after two seconds and that this timing was acceptable. Record that as accepted
timing, not as independent proof of every pause/return and controller case.
Cleanup showed controls off, zero assignments and music stopped. After the
game exited, the protected world and character hashes matched the baseline.
Those checks were separate from hint visibility.

**Historical input tests.** The following trials used EMF 0.5.0 and an
experimental extension. The current source targets standalone EMF API 49.
Close F8 for full gameplay input.

- Stock EMF 0.5.0 windows could capture mouse and keyboard globally. Merely making a
  panel shorter does not let input reach the native staff strip underneath.
- The framework's internal renderer has abilities the public mod API does not
  expose. A feature in another framework is not automatically a usable EMF widget.

An experimental EMF extension limited this panel to 68% of screen height,
starting 5% below the top. It also provided scoped native input. Without its
optional capability export the mod requested the ordinary manager. Only the
source fallback was verified at that point. Public C API table and struct sizes
stayed unchanged. The extension is outside this repository.

The first extension still blocked physical staff number keys because keyboard
pass-through required a visible Windows cursor. Controller selection worked;
physical numbers worked only with F8 closed. Automated number keys also failed
with F8 closed, so automation alone was not a reliable keyboard baseline.

Revision 2 allows the scoped staff keys with a hidden cursor while retaining
other hidden-pointer gameplay capture. The new regression failed 59 of 70
assertions before correction. The revised framework passed 72 tests/714 assertions
and a mouse-gesture harness; the player then confirmed physical number-key
selection with F8 open. The mod originally withdrew the pass-through flag when
the staff was no longer selected, which could block the keys needed to switch
back. The later F8 build keeps the flag set for the lifetime of its own panel.
The same revision 2 core still handles which inputs can pass through. Close F8
for full gameplay input, including mouse camera control.

A November 16 read-only compatibility review found that the downloaded stock
core lacks the optional export, while the accepted extended core includes it.
Both checked SDK headers declare API 26; the mod's `emf: 24` metadata is a separate
field. Check actual table size and required functions rather than using that
metadata as proof of compatibility. Keep framework changes in a separate trial
from a chair regression, so a failure has one clear variable to investigate.

**Testing lesson:** `ui.click <key>` exercises a mod callback, not physical mouse
hit-testing or the game's native keyboard route. Check both when input routing is
the change you are shipping.

## Let dialogue and new characters remain separate

[Dynamic NPC Dialogue](dialogue/README.md) is a separate example for modders
who want to change what a resident says. The Lua patcher prepares text resources.
The C runtime rotates the available lines. Neither step requires a chair.

For a small content edit, find the existing `[Valory]` heading in
[`MY_DIALOGUE.txt`](dialogue/mod/defaults/MY_DIALOGUE.txt). Add one remark per
line underneath it. Keep each remark within 200 characters. For example, your
edited section might read as follows.

```text
[Valory]
The wind keeps turning my sheet music.
I can hear the forge keeping time.
```

The plain-text pack appends to the bundled lines when the assets are patched
again. To replace a collection or choose sequential or shuffled playback, use
the [advanced example](dialogue/mod/defaults/10-public.dialogue.txt).
Trace the input through the [Lua pack reader](dialogue/mod/src/packs.lua),
[C parser](dialogue/packs.c) and [playback code](dialogue/playback.c).
Use `dnd.status` to inspect the collections. `dnd.next` requests the next
line for loaded residents.

In [runtime 0.3.1](dialogue/runtime.c), a successful advance sets the next
deadline 45 seconds ahead. A scan queues candidate entity numbers only when
the previous queue is empty and at least 500 ms have elapsed since the last
scan. Each client step processes at most one queued ID, resolving its data
again. Changing world or session drops the old queue. The
[adapter tests](dialogue/test_runtime.c) exercise rejected writes, shuffle
retries and a session change with work still pending. This limits processing
per step. Measuring the frame-time effect requires a live comparison.

An older prototype had nineteen ten-line pools. Its November 14 progress
estimate was a playtester report, with no separate acceptance test.
Changing ambient text does not demonstrate new voice recordings, lip sync
or a native conversation. Creating a resident also requires a stable identity,
a registered template, appropriate appearance and animation data, and a safe
way to persist or remove the character. Seating reads a fixed
[roster](runtime/native/engine_build.h).

### Trace Change Outfit from Talk to the renderer

Suppose Gabrielle wears a Noble outfit and a Jester Hat. The player wants
her own hair back while keeping the dress. They talk to her, choose **Change
Outfit**, deselect **Head** and press **Apply and close**. The choice is part
of the game's conversation. The five rows beside Gabrielle belong to an EMF
window. The actual hat stays on a standard in-game armour mannequin. Use
one free, loaded mannequin per resident, within 48 m. To release that
mannequin, choose **Restore defaults** and then **Apply and close**.

There are two pieces to install together. The [content patch](wardrobe-talk/mod/src/mod.lua)
adds the conversation choice. The [staff controller](runtime/controller.c)
responds to a selection in a configured offline Local world. Chair controls
can stay off. The ambient dialogue mod is optional. See [setup](START%20HERE.md)
and the [player walkthrough](docs/wardrobe.md).

**1. Give the choice a lasting condition.** Start in `rescue_condition()`.
Find the resident in `NpcCollection` and verify the preset. Use the resident's
existing rescue flag as the option's `knowledgeRequirement` with `SimpleBool`,
`Equals` and value `1`. A quest topic can expire after a player reads it.
Our first attempt used a zero knowledge ID. The loader reported success and
the game hid the option. This is why we check the menu in a running game.

`conversation()` checks the template, NPC ID, preset and existing options.
Append one entry to `NpcDialog.dialogResource.dialogOptions` and keep the
existing order. Use separate IDs for the choice and its reply. Insert the
new strings in sorted order in the English and fallback dictionaries.
Leave explicit knowledge unlock operations empty.

| Value for Gabrielle | What it identifies |
| --- | --- |
| `2051296717` | The resident across sessions |
| `795759725` | Her expected character preset |
| `2783916154` | The option the player selects |
| `2683250440` | The text of the reply |
| Current target entity | This instance of Gabrielle, resolved again on load |

**2. Recognize a fresh selection.** Follow `talk_observe()` in
[wardrobe_talk.h](runtime/wardrobe/wardrobe_talk.h). On both 1317040 and 1326332,
`ClientPlayerInput` is 1,544 bytes. The 12 bytes at offset 412 hold the
option, target and version. A corresponding stop record starts at 424.
These offsets are build-specific. Preserve the executable and component
size checks when adapting the example.

Record the first versions seen for each session and player. Dispatch only
when the choice version changes, and discard a matching simultaneous stop.
Check the target's NPC ID, option, preset and distance. Opening the screen,
hearing a greeting or reading the reply gives no evidence of a selection.
Pass the session, IDs and time through `talk_queue()`. Leave engine pointers
inside the callback that obtained them.

**3. Stage a draft, then validate it again.** On the host, `talk_update()`
waits 300 ms and drops requests older than four seconds. It checks the
session, world binding, offline state and five-metre reach. When a row
appears but the panel stays closed, check the world binding first. The
content patch applies to the installation. The host also requires
`lv_offline()` to find a completed `Host_Offline` transition in the game log.

`talk_find()` collects up to 16 dressed mannequins within 48 m of the resident,
putting the current display first. It skips displays linked to someone else.
[Item labels](runtime/wardrobe/talk_labels.h) come from EMF when available,
then a checked local English table, then a garment category. Matching uses
item IDs and slots, so a missing translation cannot change ownership.

Cancel, Back and X discard the draft. On Apply, `talk_apply()` checks the
record revision. Before linking a display it also compares its pose,
position and current stacks with the ones the player saw. Try changing a
stack between opening and applying in a fixture. The old request must fail.
**Restore defaults** removes the link even if the display has disappeared.

**4. Save the choice and let the game dress the resident.** The five bits
run from Head at bit 0 through Chest, Hands, Legs and Feet at bit 4.
With five pieces on the mannequin, hiding Head gives `31 & ~1 = 30`.
In [wardrobe_links.h](runtime/wardrobe/wardrobe_links.h), `lv_host_tick()`
computes that visible mask from the current stock and saved exclusions.
The client checks the actor, preset, stand and inventory again before
publishing a snapshot. In [wardrobe_render.c](runtime/wardrobe/wardrobe_render.c),
`draw_actor()` copies 216 bytes of selection data for one call. Each selected
slot points to the stand and its slot index. Leaving the head reference
untouched lets the renderer use Gabrielle's own appearance. The callback
never writes back to her inventory, stats, hair or preset.

The version 2 file holds the Local slot, world identity, resident IDs,
stand poses and positions, and excluded slots. A valid version 1 file is
read only when version 2 is absent. The first deliberate edit writes version
2. A damaged version 2 stops the operation, so an old outfit cannot silently
return. On reload, resolve new entity IDs and require one match per
resident and stand. Compare the exact position or its saved 1/16384 m
truncation. The client uses a coarser 1/1024 m representation for the
already identified stand. Using that coarser grid to discover a stand on
the host could confuse two placements.

### Check the wardrobe roster offline

The Lua patch, [C listener roster](runtime/wardrobe/talk_roster.h) and
[clothing table](runtime/wardrobe/clothing_table.h) must agree. A mistyped
option can produce a perfectly readable menu row that the listener ignores.
Run this read-only exercise in PowerShell at the source root with Node.js 24.
It reads the current source layout directly. If you reformat the tables,
adjust the extraction patterns too.

```powershell
@'
const { readFileSync } = require('node:fs')
const assert = require('node:assert/strict')
const read = name => readFileSync(name, 'utf8')
const rows = (file, pattern) => [...read(file).matchAll(pattern)].map(m => m.slice(1))
const lua = rows('wardrobe-talk/mod/src/mod.lua',
  /npc = (\d+), preset = (\d+),\s+option = (\d+), reply = (\d+)/g)
const choices = rows('runtime/wardrobe/talk_roster.h',
  /\{(\d+)u,\s*(\d+)u,\s*(\d+)u\}/g)
const bodies = rows('runtime/wardrobe/clothing_table.h',
  /\{(\d+)u,\s*(\d+)u\},\s*\/\*/g)
const keys = (list, n) => list.map(row => row.slice(0, n).join('/')).sort()
assert.equal(lua.length, 13)
assert.equal(new Set(lua.map(row => row[0])).size, 13)
assert.equal(new Set(lua.map(row => row[1])).size, 13)
assert.equal(new Set(lua.flatMap(row => row.slice(2))).size, 26)
assert.deepEqual(keys(lua, 3), keys(choices, 3))
assert.deepEqual(keys(lua, 2), keys(bodies, 2))
console.log('13 residents, 13 presets matched, 26 distinct dialogue tags')
'@ | node -
```

To see a failure without editing a source file, add `lua[0][2] = '0'` just
before the assertions and run the block again. The option comparison should
fail. This check covers agreement between tables. It cannot tell you whether
the game will show a choice or how a hat will fit.

| Test | What we learned |
| --- | --- |
| **Tested offline** with patched 1317040 and 1326332 resources | All 13 choices were appended. All 56 existing choices kept their order. Loraine, Mei-Yin and Captain Melville retained their crafting entries. A combined build retained the 280 ambient lines. |
| **Simulated** in development fixtures | All 13 residents passed 31 nonempty slot masks each. Separate selection tests covered stale clicks, wrong targets, changed stock, Cancel, restoration and a restart with new entity IDs and chair controls off. |
| **Visually verified** in the earlier offline pilot | Hannah and Gabrielle both showed a clickable native row. Gabrielle's dress and hair were visible after deselecting Head. A full restart kept her four selections and Hannah's hat. A helper opened Gabrielle's conversation, then a mouse click selected the real row. |
| **Visually verified** in the expanded offline build | Captain Melville kept Craft. Marianne Reed opened her own panel while his mannequin was in use. His five pieces returned after a full game restart, even though the actor and display both had new entity numbers. Removing Head restored the tricorn. Restore defaults brought back his coat. |

**1326332 rehearsal.** With both content patches and EMF 0.6.25 loaded,
the Captain retained Craft above Change Outfit. We clicked the native row,
Wear all and Apply and close. A full game restart assigned different entity
numbers to the Captain and his mannequin. His panel still showed all five
selections. Turning off Head restored his tricorn. Restore defaults cleared
the link and returned his original coat. A test helper opened the conversation
after automated E presses left the Talk prompt on screen. This verifies the
menu selection onward. The initial keyboard interaction still needs a manual
check. See [wardrobe evidence](docs/wardrobe.md#what-the-checks-establish).

**How to check a game update.** Keep a separate profile per executable.
For 1326332 the input fields above stayed in place, but the staff functions
and the actor renderer moved. Adding a number to an allowlist would have
sent calls to the old addresses. Compare the [two profiles](runtime/native/engine_build.h)
and the [renderer checks](runtime/wardrobe/wardrobe_render.c). Verify the
call site, the destination and the component layouts independently. The
[English item text](runtime/wardrobe/talk_labels.h) moved inside the data
archive even though the table contents were identical.

Test the patch twice, alone and with ambient dialogue. Read back the saved
resources and compare the original choices in order. Then click a native
choice in an offline copy, equip a hat, quit the entire game and load the
same copy. Remove just the hat before restoring defaults. These steps
separate an input failure, a failed render and a lost link.

The first panel test showed generic garment types for all five pieces.
The development installation had an extra text container. The stock game
used a different one. Reading the validated stock table fixed all five
names on the next launch. Keep the category fallback and check the same
items on a clean installation before depending on a resource offset.

For a live check, inspect the original conversation before selecting the
new row. Confirm the correct name on the panel, change one piece, cancel
and reopen. Apply the same edit, leave the area, return and reload. Check
the wardrobe again, inspect fit from several angles and restore defaults.
Record the build and residents observed. A correct mask cannot show hair
clipping, missing geometry or the timing of a refresh.

## Learn from native workstation interactions

A forge role should make a compatible NPC perform a native interaction before we
try to invent a complete crafting automation system.

We inspected BJCK's open-source Shroudlink/Assistants at commit
`bfeebd07e08f963ef84640c0f96430ebba10c342`. Its maintainer reports the Blacksmith
working at a forge. This is upstream source/report evidence, not an Only Staff
Fans game result; no second framework was installed for this review.

`base.rs::work_at_station()` accepts idle, roaming or waiting states and requests
**WantsToInteract (3)** followed by **FindTarget (5)**. It does not name a station
entity. Native AI finds a compatible target, approaches it and runs a short
interaction. The work loop tries again when the actor becomes idle, roughly every
five seconds near the work site.

Our existing EMF adapter already has checked native decision/state functions and
the NPC worker context. It is plausible to reuse that transition idea without
installing Shroudlink or stacking another hook over our worker. The proposed
sequence is **not implemented code**:

```text
verify Oswald is awake, idle and not assigned to seating
request native WantsToInteract, then FindTarget
observe the actual target, approach and visible forge sequence
renew only while the bounded work role remains active
stop renewal and verify native completion/release
```

Shroudlink's walking mechanism separately moves a saved home point toward a site
with a small roaming range, remembers the original, and restores it when work
ends. Restart recovery is part of its design. Its idle guard protects transition
requests, but walking can change home/range before a busy-state nudge is refused.
Do not assume that every saved field of a seated or sleeping actor is untouched.

For our first experiment, put Oswald beside one compatible forge and avoid home
edits. Trace one bounded interaction, then prove release and later chair seating.
Only investigate home relocation if approach is the problem. Native target type
must match the NPC: an arbitrary villager is not automatically a blacksmith.

**Limits:** exact selection of one named forge is not demonstrated. Upstream says
the game recomputes target availability/ownership, so writing those fields is not
a proven way to force its search. Actual production orders also manage recipes,
supplies and outputs separately; a forge animation does not prove crafting output.
This work remains outside the first chair-and-Valory release.

## Test without making the player do repetitive work

The chosen attended workflow is deliberately simple: the developer prepares,
backs up, installs and launches; the player handles character/world menus and
travel, then says ready at the table. The developer runs the bounded commands,
collects evidence, and clearly announces when the player can quit. Human visual
and sound observations verify things logs cannot. Automated menu loading and
normal shutdown were not proved by the 0.2.2 trial; do not treat it as an overnight
test certification.

Most preparation can be done without leaving the player idle in a running game:
builds, data validation, target matching, controller simulations, fault injection
in a harness, UI layout checks and audio rendering/validation.

### A sitting status can hide visible flicker

On November 16, build 0.2.12 recalled all sixteen test-world
residents after one bounded native-availability retry. Independent checks showed
native Sitting, the intended chair target and the correct chair owner throughout
the sampled hold. Manual release, unchanged saved homes, cleanup and post-exit
protected-save checks passed. **The playtester nevertheless saw Athalan and Cade bobbing
up and down.** He described it as rubber banding or flickering and had seen it
before. We recorded a visual failure and deferred reload acceptance.

A state identifier answers "what activity does the AI report?" It does not
establish the position of the rendered body, a stable animation, or collision
behavior. A later still screenshot of standing residents cannot show the earlier
vertical motion. Keep the player report alongside the successful native checks;
do not replace either with the other.

The current hold path is small: `sof_hold_seat()` in
`runtime/native/seat_kernel.c` verifies the actor, session, chair and Sitting
state, then calls `refresh_sit_timer()`. The latter refreshes a timer in
`runtime/native/staff_runtime.c`. It does not teleport on every hold update.
The native worker still runs, including its own chair approach/attachment code.
That source inspection narrows the investigation; it does **not** establish the
cause of the flicker or rule out a native position correction.

For the next reproduction, collect both rendered movement and copied native
positions **while the resident is still held**. With controls already enabled
and a verified native seat, these are read-only diagnostic commands:

```text
sof.handoff.inspect 2103948589
sof.worker.inspect 2103948589
```

The example ID is Cade's persistent NPC ID in the pinned game build. The first
command reports native activity, target and owner. The second logs the latest
copied before/after worker observation: `sampledMs`, native state/target,
`positionBeforeFixed` and `positionAfterFixed`. Read it several times and check
that `sampledMs` changes: printing the same old sample repeatedly is not a motion
recording. A request sent after returning to the menu may not execute; our late
post-release request did not collect usable samples in this trial.

Positions use signed 32.32 fixed-point values. Subtract the integers before
converting to metres, so large world coordinates do not hide a small correction:

```javascript
const metresMovedUp =
  Number(BigInt(afterY) - BigInt(beforeY)) / 4294967296;
```

Repeat for all axes and compare several distinct samples. A moving server root
with an unchanged Sitting state suggests a positioning problem to investigate.
A stable root with a visibly moving body instead points the next investigation
toward animation or client presentation. Neither result alone proves a cause.
Compare the same resident in an open, unobstructed chair before changing movement,
collision or animation hooks. Keep release and home-preservation checks in both
cases. The current cause and fix remain **unverified**.

**The repeat gave us a measurable lead.** the playtester saw Elio and Alden flicker this
time. Four distinct copied worker samples over 33 seconds showed both roots moving
through the same vertical values: 0.050171, 0.083618, 0 and 0.033447 metres above
chair height. Their horizontal distance from the chair was about 0.099976 metres.
The other fourteen recorded roots stayed still. These two actors retained native
Sitting and their intended chair ownership; neither used the distant-home radius
override. The measured movement supports the human report, without proving which
engine update caused it.

The playtester also reports similar bobbing on pre-existing the test settlement benches and believes
this could help the game's developers. We have not performed a controlled
unmodded comparison or verified an official bug report. Record that distinction
without dismissing the observation: a useful community contribution can begin
with a precise reproduction, even before it becomes a general fix.

Exact-build disk inspection found a 0.1-metre three-dimensional arrival check in
the native chair-alignment path. A resident about 0.1 metres sideways from the
goal can be inside that limit at floor height but outside it after a small upward
movement. This is a **causal hypothesis**, not yet a demonstrated engine defect.

The unsuccessful private 0.2.13 prototype changed that call's distance option to 0.15 metres when
all of these conditions hold: our verified owned native Sitting task; the same
actor/session/chair; the native 0.1-metre option and expected mode flags;
horizontal distance between 0.095 and 0.105 metres; vertical difference at most
0.1 metres; total distance outside the original threshold but below 0.15 metres.
The original native function still completes the alignment. Other calls retain
their original options. The caller's data, transforms, collision settings and
saved homes are not written by this adjustment.

In that archived prototype, `sof_seat_alignment_tolerance()` in
`runtime/native/seat_kernel.c` implemented the small numeric decision.
`seat_alignment_detour()` in `staff_runtime.c` limited it
to one guarded worker call and passes a private copy of the options. The worker's
thread-local scope restores on normal return and exceptions; diagnostics retain
an adjustment count. Offline checks reproduce the recorded boundary and cover
foreign ownership, wrong actor/world, release, mode flags and unchanged inputs.
**The subsequent live comparison did not fix the motion.** All sixteen held and
released, with unchanged homes, but Cade's root still varied vertically by
0.083618 metres over 33 seconds. Every recorded adjustment count was zero.
Therefore this trial did not exercise the proposed tolerance change: it neither
establishes that 0.15 metres is a solution nor proves which eligibility condition
was missed. The prototype and its source were preserved, then withdrawn from
active source and installation. Do not generalize it to every vanilla NPC or
advertise an engine fix. The game-control input shim was also present during this
autonomous trial; earlier human-observed cases occurred without it.

The next 0.2.14 prototype returns to the checked seating behavior and only copies
two more observations: the common-state flags and whether the optional pointer
that gates native alignment is present. It does not dereference that optional
pointer, change physics, or add an address hook. Older framework research names
the slot as Teleport; current-build behavior and its relationship to the bobbing
still need a read-only comparison before any new fix is proposed.

**November 17 outcome: a clean sampled run, not a fix.** The 0.2.14 diagnostic
held all sixteen residents for at least 30 seconds and released them with original
home/range values. Four distinct worker samples per resident covered 32.984
seconds; all recorded root coordinates stayed unchanged. The optional alignment
pointer was absent in every sample. Common flags were zero for thirteen residents
and four for three residents. Because none of these samples captured the bobbing,
they cannot tell us which flag differs during a faulty update. The input shim was
present. There was no new human visual assessment. Protected saves, retained
profiles/music, framework/loader and audio settings passed the post-exit audit.
The tested 0.2.12 payload was restored; no save restoration was needed for this run.

**Do not let a quiet inspection hide movement between inspections.** The old
recorder retains the most recent before/after worker sample. A resident could
move and return between two inspection commands. Source candidate 0.2.15 adds a
bounded per-assignment range rather than retaining unlimited samples or logging
from a worker thread. `sof_worker_motion_record()` in
`runtime/native/assignment_pool.c` compares signed 64-bit coordinates directly,
retains each axis's minimum/maximum, and preserves the first excursion sample.
Missing snapshots and updates that leave Sitting or target another chair have
separate counters and cannot enlarge the reported *seated* range. New requests
and session resets clear the record; release preserves it for inspection.

For example, three eligible seated pairs with vertical positions `0, 0.0625, 0`
should report a range of 0.0625 m even when the final copied sample is back at
zero. Inspect with `sof.worker.inspect <persistent npcId>` while holding or after
release. A `Worker range` line reports eligible calls, seated/missing/off-seat
pairs and fixed-point bounds; the first excursion's copied flags are also logged.
Subtract fixed-point bounds as integers before converting to metres. An empty or
incomplete range is not evidence of a stable pose. This prototype changes no
movement, chair timers, collision or ownership policy and adds no address hook.
Its offline and live acceptance must be recorded separately. It still observes
worker boundaries, not every client frame or skeleton bone.

The complete offline 0.2.15 suite passed: 99 kernel, 229 assignment-pool,
7,602 controller and 2,974 content checks, plus native-adapter, UI, audio, setup
and integrated DLL link checks. Source hashes matched before and after the run.
The new native regression exercises a 0.0625 m excursion followed by return to
the initial position; the retained range still reports that movement. These
offline results do not establish that a real flickering update will be captured.

**November 17 live outcome: the recorder works, but the window needs care.** In
one unattended 0.2.15 run in the disposable test world, sixteen residents held and released with
unchanged homes. The bounded recorder counted 37,254 eligible native updates,
2,328–2,330 per resident across about 38.8 seconds, with no missing or off-seat
pairs. It retained movement that the final snapshots alone would omit. Release,
music stop, disarm, verified exit and protected-save/retained/audio checks passed.
The regular 0.2.12 module was restored; no saves were restored for this visit.

Those lifetime ranges include the initial native alignment into each chair:
several roots traveled about 0.7 m while already reporting Sitting. Do not label
all of that movement as flicker. Cade's retained entry sample and later samples
differed vertically by 0.083618 m, but the four later inspections had the same
height. This run therefore verifies the recorder, not repeated settled bobbing
or a fix. Its startup pointer/flag observations cannot establish the cause.
The next useful comparison starts a fresh observation window *after* initial
alignment, then records subsequent movement. That separate window is a proposed
diagnostic refinement, not an implemented command in 0.2.15.

Test-procedure lesson: a navigation route must refuse an unexpected spawn. It
did so before any gamepad attach/input in this run; the normal saved-chair
preflight then passed from the actual position, so navigation was unnecessary.
Keep that distinction in the evidence rather than letting inherited report
wording imply a route was performed. Likewise, accept the log's zero-padded world
slot with a numeric check; a `0008` formatting mismatch is not a failed world load.

**Start a separate window after chair entry.** Source candidate 0.2.16 implements
`sof.worker.begin <persistent npcId>` for this diagnostic purpose. It requires an
armed, configured Local session, a held assignment and a copied Sitting pair no
more than one second old. It logs the previous observations, then clears only
our sample/range buffers and advances a diagnostic window number. It does not
release or reseat the resident, restart the interaction, move a transform, or
change a home. The ordinary staff and gathering controls are unchanged.

For a reproducible comparison, recall the group, verify native Sitting/target/
owner, wait ten seconds, verify again, and begin each resident's new window:

```text
sof.worker.begin 2103948589
sof.worker.inspect 2103948589
```

Inspect periodically for at least thirty seconds, then release and disarm as
usual. Match the acknowledged `windowEpoch` in every copied sample/range. Do not
mix the old entry range back into the new measurement. Waiting ten seconds is a
declared observation boundary, not a guarantee that all native motion has ended.
Record any remaining alignment pointer and flags rather than hiding them.

An update can already be running when the command begins. The worker captures
the window number with its before-snapshot and publishes only if that number
still matches afterward. Thus an old in-flight update cannot contaminate the
new range, while its native behavior still completes normally. See
`command_worker_begin()` and `worker_detour()` in `runtime/native/staff_runtime.c`.
Offline regression checks exercise that interleaving, native-data preservation,
stale evidence and wrong-session/paused/releasing/invalid-target refusals. The
complete 0.2.16 suite and DLL link passed (99 kernel, 229 pool, 7,602 controller,
2,974 content checks plus native/UI/audio/setup). The new-window command's live
acceptance remains separate; it is not a chair-flicker fix.

**November 17 live result: the separate window is verified.** After all sixteen
held, the procedure waited ten seconds, checked native state/target/ownership
again, and began sixteen fresh windows. Each acknowledged window number matched
its subsequent samples and range. Each resident contributed 2,040 eligible
updates over 33.984 seconds: 32,640 total, no missing/off-seat pairs, and no
recorded change on any root coordinate. Initial entry observations were kept in
the log and excluded from this measurement. Native release, unchanged homes,
cleanup, verified exit and protected-save/retained-file checks passed. The playtester
missed the visual window; one agent screenshot shows part of the seated group,
not stable rendered motion for every resident. The intermittent defect and
current reload/visual acceptance therefore remain open.

During this attended visit the playtester intentionally changed Master from zero to
100%. The original baseline remains intact; the audit records the user-confirmed
exception and verifies that all other sound settings stayed unchanged. Restoring
the regular 0.2.12 payload preserved his current audio choice. A cleanup tool
must not overwrite a legitimate player preference merely to make an unchanged-
settings assertion pass. No saves were restored in this visit.

**A historical base-game precedent is now verified.** Earlier notes below and
above distinguish the playtester's report from an independently verified official report.
The follow-up found Keen Games' [Patch #9 v.08.1.2 notes](https://enshrouded.com/en-us/news/changelog-for-patch-9-v0812),
dated June 5, 2025, revision 709870. They describe fixing small jumps by survivors
using chairs and similar furniture. This confirms that the symptom category has
existed in the base game. It does not prove our current build has the same cause,
that the historical fix regressed, or that our mod is uninvolved. The notes do
not supply a technical cause or reproduction recipe. A controlled native/modded
comparison and a captured faulty post-entry window are still useful next steps.

The first prototype launch was refused before loading a world: its new raw-byte
guard omitted a redundant instruction prefix that the disassembly's mnemonic
text did not display. We corrected the byte check and added a private on-disk
assertion against the pinned executable. Native functions can also have several
chained Windows unwind regions; inspecting only the first region can omit most
of the function. Follow those chains when checking a routine's complete input
use, and compare actual bytes when writing a hook guard. This was a preparation
error and safe startup refusal, not evidence about whether the proposed flicker
adjustment works. No trial world or chair command ran in that failed launch.

### Preserve the failing seat before resetting it

**What this accomplishes:** compare the failure while it is happening, rather
than repeatedly reseating until everyone happens to look correct.

Later on November 17, the 0.2.17 trial initially seated all sixteen. The playtester saw
Cade flicker. In a later separate recall he reported Cade, Elio and Mei-Yin
flickering, followed by only Elio continuing. We preserved that seating instead
of resetting it. In a fresh 28-second window, Elio's root position spanned
0.100341796875 metres vertically; Cade and Mei-Yin stayed unchanged. Native
Sitting, target chair and chair ownership were correct.

Twelve subsequent copied samples, one second apart, retained seven distinct
heights. Relative to the lowest observed value these were 0, 0.0167236328125,
0.033447265625, 0.0501708984375, 0.06689453125, 0.0836181640625 and
0.100341796875 metres. The sequence returned through the same levels. Within
each of those twelve sampled NPC-worker calls, the before and after positions
were identical; positions differed between samples. This supports investigation
of another movement stage. It does **not** prove that every worker call was
unchanged, identify the collision source, establish the exact oscillation
frequency, or show that short characters are uniquely affected.

The 0.2.18 prototype tested whether the final arrival check’s ten-centimetre
tolerance could keep triggering a correction for a small vertical displacement.
For one verified held seat, an optional command enabled a 15-centimetre
tolerance only near horizontal alignment and within a bounded vertical range.
The change lasted for one call at a time. Disarm and reload cleared the option.
Copied call and adjustment counts distinguished an unexercised hook from an
actual experiment. The trial changed no collider, home or transform directly.

The public loader exposes `sof.align.inspect` for copied diagnostics. The old
`sof.align.trial` command is outside the registered public command set.

This is a private experiment, **not a demonstrated fix**. The earlier 0.2.13
attempt required a roughly ten-centimetre horizontal error and applied no
adjustments. The new experiment examines a different, mostly vertical boundary.
If the new option increases the bobbing range, that is useful negative evidence;
if no call is adjusted, it has not tested the proposed tolerance change.

A workflow lesson: the proposed five one-minute cycles were not completed. One
settled minute was captured, then the next seating was incomplete. The playtester asked
for short seat-and-reset attempts because he suspected entry determines the
failure. Five subsequent requests stopped at saved-chair preflight and created
no new seats, so none counts as a successful seating repetition. After the playtester
repositioned, a separate Recall held all sixteen and produced the preserved
Elio failure above. Do not count command acknowledgments or blocked attempts as
successful trials. Recheck prerequisites before repeating a refused action, and
keep entry behavior separate from a long settled hold.

Everyone was finally released with unchanged homes, the game quit normally,
protected saves/retained files/audio checks passed, and regular 0.2.12 was
restored. No saves were restored and the player's Master volume of 100% choice was retained.

### Ten clean entries do not identify which change helped

The first two 0.2.18 sessions each completed five short Elio seating observations.
The playtester watched and reported no flicker in either batch. All ten fresh root
windows were unchanged. The native arrival hook was exercised, with hundreds of
recorded calls per entry, but its optional tolerance treatment stayed OFF and
its adjustment count stayed zero. These are ten encouraging clean entries in
the new build. They do not demonstrate that an extra five centimetres fixed
anything, because that option was never applied.

In the first entry of the first batch, the playtester saw Emily walk away. At her actual
refused availability call, the copied before/after data agreed: enabled target,
dynamic data present, available, owner zero, **current approach cache and zero
usable offsets**. The diagnostic classified `empty-current-offset-cache`.
This identifies a native refusal branch, not a flicker cause. The second batch
logged no native availability refusals. Both sessions released everyone with
unchanged homes, passed closed-game protected/retained/audio checks and restored
regular 0.2.12. Human observations remain distinct from those native checks.

The next comparison should keep the test world, backup character, furniture,
entry procedure and initial save bytes matched while comparing the earlier
diagnostic build with the new instrumentation. Instrumentation can affect timing,
so even an inactive treatment deserves investigation if behavior changes.
Preserve the clean runs as evidence while testing what explains them.

### Ask why a free-looking chair still refuses a resident

**What this accomplishes:** separate a stale overview from the actual decision
the game makes. A chair can be unoccupied in one inspection and still fail the
native seating check a few seconds later. Repeating Recall without learning why
is an expensive way to test, especially when the failure is intermittent.

On November 17, the 0.2.16 lifecycle trial held and released sixteen residents in
its first world session. A normal main-menu reload succeeded in the same process.
The saved chair descriptions matched again, but Emily and Oswald initially
failed native availability. One bounded retry recovered Oswald; Emily still
failed. We stopped before declaring the reload accepted. Cleanup, unchanged
homes, normal Quit, protected-save checks and regular-build restoration passed.
The original whole-trial time allowance had been missed during menu automation;
a separate three-minute continuation was declared at the main menu before the
reload and failed within that allowance. Neither fact is erased by the other.

Inspecting the pinned executable's availability function on disk identified this
order of checks:

1. If a chair template is present, its interaction-enabled byte must be set.
2. The dynamic chair data must exist and mark the target available.
3. A nonzero owner must be the requesting resident.
4. When the approach-offset cache is current, its usable-offset mask must be
   nonzero. An expired cache follows a different branch.

This is exact-build reverse-engineering evidence, not a portable engine API.
It does not establish which condition caused Emily's refusal or whether this
has the same cause as visible chair flicker. Keep those questions separate.

The 0.2.17 diagnostic prototype copies these fields immediately before and after
the **one original availability call**. It also calls the game's guarded
read-only cache-freshness getter instead of comparing an unrelated clock. See
`availability_snapshot()` and `native_available()` in
`runtime/native/staff_runtime.c`, and `SofAvailabilityTrace` with
`sof_availability_reason()` in `runtime/native/seat_kernel.h` and `.c`.
The worker keeps bounded copied values; logging occurs later on the existing
general callback. No component pointer is retained. No availability answer,
owner, mask, home, transform or native state is overridden by this diagnostic.

For example, a refused attempt with an enabled, available, unowned chair and a
stable **current cache plus zero offsets** is classified as
`empty-current-offset-cache`. Different before/after values are classified as
`inputs-changed`; missing observations remain `not-observed`. These bracketed
copies support an inference, not an atomic observation inside native code.
Do not turn `unexplained` into proof of a cache problem.

Offline fixtures exercise original-call counts, stable and changing fields,
disabled templates, expired caches, and preservation of native home/state/
transform data. Live capture of the refusal and any resulting behavioral fix
are separate milestones. Proprietary disassembly stays private; public packages
contain our explanations, guarded adapter source and original tests.

### Check the order of evidence, not just reassuring words

An automated log checker can shorten a live trial without asking the player to
repeat the developer's work. For our focused 0.2.6 home trial, the required chain
is: the correct module and one configured test-world load; a home snapshot before
the seat request; confirmed holding and the restoration marker; another home
snapshot while held; native release and a later home/activity snapshot; then
disarmed controls, zero seats, `homePending=0` and stopped music. The same actor,
session and home bits must agree throughout.

Ordering matters. A cleanup status captured before a new seat request cannot
prove the new request was cleaned up. Likewise, a stopped-music status before a
later Play command is stale evidence. An identical home alone is insufficient
to exercise restoration if the test reused a chair already at that home. The
focused checker therefore requires an actual restoration marker before the held
snapshot, and reports missing evidence as incomplete rather than calling it a
successful trial.

The November 14 development helper
`runtime/build-checkpoints/check-home-preservation-trial.cjs` implements this
read-only check. Its synthetic-log tests cover wrong versions/worlds, changed
homes and identities, mixed sessions, pending home writes, stale cleanup/music,
native fault markers and partial logs. The retained 0.2.5 live log is also a useful
negative example: holding and release succeeded, but home preservation did not.
This helper is private development tooling, not yet part of the package allowlist;
the evidence sequence above is the reproducible method.

A telemetry pass still cannot certify visible animation, audible sound, process
exit or unchanged save hashes. Keep those observations and audits separate. The
checker deliberately leaves them unverified rather than inferring them from a
successful command reply.

### Let cancellation stop the experiment without blocking cleanup

The November 16 preparation of a supervised group-test helper exposed a useful
failure before the game was loaded: its work deadline and cancellation check
also guarded cleanup. Once the experiment timed out, it could refuse the very
stop/release/disarm commands needed to finish safely. This was a test-helper
problem, not a new failure of the installed chair controller.

Use separate checks for work and cleanup. Both must confirm the same running
application, authorized disposable world and uninterrupted log, and refuse a
native fault. Cleanup may bypass only the experiment's elapsed-time/cancel gate.
Track a mutation when its command is posted, because missing acknowledgment does
not prove the game did nothing. Require a fresh status after release showing
controls off, no active seats or pending home writes, stopped music, and completed
native release; compare the home snapshots separately.

Never overwrite someone else's pending command file. Do not append to a file the
game may be reading and removing. Briefly wait for your own exact pending payload
to be consumed, then post cleanup as a new request. If the game is in a menu and
does not consume it, report cleanup as unacknowledged and ask for a return to
gameplay. A posted command is still not a completed action.

The private `runtime/build-checkpoints/run-release-group-0.2.10.cjs` implements
this sequence; its 17 in-memory checks exercise cancellation, timeout, unknown
pending commands, stale acknowledgments, native ownership/release and refusal
paths. Parsing retained two-resident telemetry also passed. The helper is outside
the public source allowlist; the method above is self-contained. These are offline
workflow checks, not a new full-group/reload or audible-music acceptance result.

The first successful 0.2.6 log passed this checker in Local7, including an actual
restoration rather than a no-op target. The reported holding duration is derived
from its event timestamps, with midnight rollover handled for a short trial.
Synthetic tests also cover missing timing data; the recorder does not substitute
a memorized duration or turn missing human observations into success.

A human should not repeatedly sit watching an NPC while source is being changed.
Prepare one candidate first. For the attended trial, state the exact world and
character, expected duration, action, observation and stopping point. Announce
when the test is finished and whether the game can be closed.

Use a disposable **character as well as world**. A character can still lose health
or items while a test world is left unattended. Back up current saves and verify
exit before replacing loaded files. Do not restore an old whole-world snapshot
over newer play progress just to recover a mod experiment.

With the module loaded in a configured test world, use an existing preset’s
stored ID to inspect it. For example, if you named preset 3 *Winter feast*,
these commands read the current session and the saved chairs without issuing
a seating request.

```text
sof.status
sof.scene.inspect preset-3
```

Confirm the world and expected resident IDs first. For an active check on a
disposable copy, arm the controls and issue one recall. Wait for the arm
acknowledgment before recalling, and poll the assignment list after the
controller has processed the request.

```text
sof.arm
sof.scene.recall preset-3
sof.list
```

Observe actual seating, wait thirty seconds and inspect again. Request release,
wait for the assignments to clear, then disarm and inspect the final status.

```text
sof.release all
sof.off
sof.status
```

Send dependent commands in separate steps when a native tick must complete.
Changing time and immediately recalling in one batch can still see the old cached
clock. Likewise, open a song chooser, wait for its new rows, select a song, wait
for selection, then play. Command-file acceptance alone is not completion.

For the broader offline suite use the same compiler and build directory
variables as in the [controller test](#test-a-two-chair-swap-offline) and a
Node.js installation with Zstandard support. Run
`.\runtime\check.ps1 -SilentAudioDevice` from the repository root. The
[script](runtime/check.ps1) runs seating, content, music, UI and controller
checks and links the runtime. It needs no personal save, reflection cache or
sibling NPC project. Silent validation cannot establish audible playback.

To check all three modules, use Windows x64, PowerShell 7, Zig 0.15.2 and
Node.js 24. Run `./build-candidate.ps1 -Compiler zig` at the source root.
The [build script](build-candidate.ps1) includes the runtime suite above,
the dialogue tests and the bed lifecycle tests. Check the three DLL hashes
in `build/candidate/verified-build.json` against the files you plan to ship.
Pair the controller with the [conversation patch](wardrobe-talk/mod/).

An overnight live batch is **not yet rehearsed**. First prove launch, correct
world/character, observation, bounded activity, release and normal shutdown as a
complete unattended cycle. Until then, use overnight time for offline work.

## Recover from failures without losing the evidence

### A crash report and a source bug are different findings

We observed a GPU device-loss crash followed by game-creation failures. Logs also
showed very low available memory/commit and later GPU allocation failure. Loading
recovered after disk space and module state changed. That did not isolate one
cause or establish save corruption.

Separately, source review found exception paths that could abandon a resident
lock. The corrected adapter uses `__finally` cleanup, records fault context,
disarms failed work and requires a new load before rearming. A harness injected
exceptions and checked that locks could be acquired again. This fixes a concrete
exception-safety defect; it does not prove the original GPU crash is solved.

On November 14, another Local7 launch reported `VK_ERROR_DEVICE_LOST`, with a
GPU/Nvidia crash source, before we sent gameplay commands. That narrows the
observed failure stage; it does not clear every mod or identify the underlying
cause. The system drive had about 1.07 GB free. We preserved an old generated
music-build tree on another drive, verified all 369 file hashes, and retained its
original path through a junction. This recovered about 5.09 GiB without discarding
the old evidence. The next launch survived the focused trial. A smaller
test world was planned, but the native log identified the same authorized
disposable world as before. We recorded the actual slot.
Consequently this is neither proof that a smaller world fixed the crash nor
proof that disk space alone caused it. Keep the failed launch and successful
retry as separate evidence.

Do fault injection in an isolated harness, not the player's live game. Keep
exception boundaries, native cleanup and the possibility of unrecoverable engine
failure distinct. Avoid heavy compilation alongside a memory-hungry game.

### An input-helper report does not establish who pressed a key

The computer-use helper repeatedly reported Escape cancellation when the player
said no Escape was pressed. The workflow treats that as a tool-level interruption
with its exact cause unconfirmed. Do not blame the player, repeatedly investigate
the same settled issue, or turn forced termination into the normal quit workflow.

Resume when allowed, use supported mod commands for mod operations, and let the
player handle a quick menu step when convenient. If an input action was refused,
record that outcome rather than claiming the menu opened or the game closed.

## Turn a test-world mod into a public package

This section records how earlier candidates were assembled and tested. This
checkout contains source, selected tests and documentation. The historical
release scripts, binary packages and verification receipts described here
are outside the snapshot.

For a binary distribution, check five things separately.

1. **World setup.** The 0.2.0 source introduced explicit Local setup and
   per-slot identity profiles with controller, pool, native and header checks.
   The first packaged trial confirmed migration and authorization,
   but group handoff timed out twice. The later 0.2.2 captured-lease correction
   passed group handoff and held sixteen residents after one targeted retry.
   Test packaged reload and a second disposable world before calling it portable.
2. **Music preparation.** The standalone preparation tool passed without a
   sibling checkout, reflection cache or compiler. Keep game-derived WAVs,
   reflection data and proprietary models out of distribution.
3. **Packaging.** Use an explicit list of files, neutral examples, exact
   supported-build requirements, dependency notices and clear installation,
   update and removal steps. A historical candidate passed an isolated source
   build. The 0.2.2 package passed group hold and Valory playback and release
   in a test world. Repeat the check on the actual files you distribute.
4. **Framework choice.** Document the tested stock EMF configuration and
   identify any extension separately. Keep the installed framework intact.
5. **Final acceptance.** Test installation, removal, group recall and release,
   reload, bedtime and Valory playback and cutoff. Check that unrelated mods
   and continuing saves remain intact.

The first alpha focused on chairs, saved gatherings, manual release, native
bedtime and Valory’s music. Closing F8 to change tools was an accepted
limitation. Extra musicians, workstations, new characters and automated daily
events were outside that milestone.

Keep optional dialogue and character-content packs independently installable and
versioned. NPC creation has persistent-world concerns that a temporary seating
controller does not automatically solve.

The [licence guide](LICENSING.md), [notices](NOTICES.md) and
[licence texts](licenses/) describe the terms for this snapshot. Original
project software is offered under **0BSD** and original documentation and
artwork under **CC0 1.0**, to the extent the project controls those rights.
These grants leave game assets, quoted material and dependencies under their
own terms. See the [dialogue licence](dialogue/LICENSE.txt) for that project.

The music resource reader conservatively retains **GPL-3.0-or-later** because of
its recorded Brabb3l/kfc-parser reading research/logic lineage. Its full preferred
source, GPL text, pinned upstream commit and modification record are supplied.
The combined setup program retains those terms; independently original files
retain their own 0BSD grant. The native runtime does not load or link this
optional JavaScript reader. EMF material retains MIT notices, and exact compiler
notices stay with their portions. This is the November 16 resolution of the older
pending reader decision, not permission to apply one blanket licence to upstream
work. AI programming/writing assistance is disclosed plainly.

### Historical package checks

The November candidate’s package checker rejected missing or modified licence
texts, omitted coverage, incorrect grants and hashes that differed from the
delivered source. Its `LICENSE-MAP.json` belonged to that candidate. When
packaging a revision, keep a single canonical guide, copy it into the staged
bundle and compare the bytes before distribution.

The historical `stage-release.cjs` replaced an earlier 0.1.0 test recipe.
It required a checked DLL and source snapshot, refused an existing output
folder, copied fixed files only and neutralized example world identities.
Its checker verified every listed file and rejected extras and private bindings.
The game payload included the resident controls module and original UI images.
It left the EMF core untouched.

Use the [music scripts](#prepare-music-without-the-development-checkout)
directly for a local installation. For distribution,
[`stage-setup.cjs`](runtime/music/shared-source/stage-setup.cjs) now copies
five setup scripts and their provenance record to a new folder without the historical
packaging helpers. The player ZIP contains the whole source tree with this guide.

**A useful failed packaging check:** the first isolated build found an omitted
resident-name header. An include-closure scan also found a missing synthetic-audio
test header. Both were present in the development tree, which is why ordinary
builds passed. Adding them to the fixed allowlist and checking local C includes
made the corrected isolated build pass. A file manifest proves which bytes are
present; an isolated build proves whether those files are sufficient. Use both.

**A later receipt correction:** the public verification JSON originally retained
the development hashes for example JSON files even though staging replaced their
private world identities with neutral examples. The package manifest described
the delivered bytes correctly, but that extra source list was confusing. The
stager now derives the public source list from the files actually copied, and
the checker compares both lists. A fixture deliberately changes the receipt and
its manifest hash to ensure this additional consistency check still refuses it.
The private build receipt remains the record of the original checked inputs.

**November 14 package checks:** file hashes alone do not catch a stale verification
receipt if someone updates the outer manifest consistently. The checker now also
compares the receipt's DLL hash and version with the binary and package actually
delivered. It requires the exact six supported game-module filenames, rather than
merely six files under the module directory. It also rejects rolling saves and
renamed binary/audio backups such as `.ksd.1`, `.wav.bak` and `.dll.disabled`.
Synthetic fixtures deliberately update the outer hashes around these mistakes;
the extra consistency and artifact checks still refuse them. Existing reviewed
packages had no such leak; this improves the guard for future packaging changes.

The first corrected source package passed 5,972 controller checks, 77 kernel checks,
191 assignment-pool checks, native fault/authorization tests, 2,603 content checks,
UI tests, standalone setup/recovery tests and silent XAudio2 tests. Its build uses
the supplied source, Windows system libraries, Node and a separately installed
Zig 0.15.2 compiler. It needs no personal save, reflection cache or sibling NPC
project. These checks still do not prove the packaged game behavior.

### Prepare a repository without publishing the development folder

A separate source tree lets other developers build the mod without receiving
test worlds, private bindings or extracted audio. The historical
`stage-source.cjs` copied an explicit source list, the packaging tools and
this guide into a new folder. It generated a README, contributor instructions,
ignore rules and a manifest with file hashes. Publishing remained a separate step.

The November 13 source-only 0.2.3 draft passed the complete isolated suite,
including 6,507 controller checks. Its package-check fixtures also reject private
Windows paths, case-varied private identifiers, private manifest metadata,
changed files, extra files, path traversal and a mismatched Guide. Private values
are supplied from the developer's own record rather than embedded in a checker
that would itself be published. These checks are useful safeguards, not a claim
that an automated scanner can settle provenance or identify every possible secret.

A frozen candidate records what was known at that milestone. When the
guide changes, stage a new candidate and keep the reviewed copy intact.
The November source draft still needed licence review and live acceptance
at the time of that trial.

## Catalog the game's existing NPC behaviors

**Requested investigation, November 15 — not yet a completed inventory.** After
the lute and first-release work, examine rare NPC triggers and itemize the
existing behaviors for each supported resident. Knowing what the game already
provides may let future modders request a greeting or social activity instead
of constructing a new animation system.

The playtester observed Mei-Yin waving and Visitor/Oswald taking paired stances that
resembled conversation. Preserve those observations without assuming the cause.
The playtester also saw Cade's lips move while Cade faced Valory. A wave or lip movement
alone cannot identify the native state or audio source.

### What we can see in a native conversation

**Checked on disk, November 24, 2026.** The installed executable matched the
then-supported **1287369** build. Its reflection records and registered ECS
callback names supplied the field layouts, state values and checks in this
section. The older EMF notes supplied leads. Recheck all offsets before using
them on another executable, including the current seating target **1326332**.
[EMF engine map and reflection references](https://github.com/matenm/emf-enshrouded/blob/main/docs/ENGINE_MAP.md)

- `find_npc_to_npc_interactions` walks the native nearby list in
  `DynamicActiveNpcState`. That build checks both residents for
  `ReadyForInteraction`, no assigned social target, and elapsed attempt timing.
  It looks up live transforms and proposes a point based on their midpoint for
  a path-grid check. The exact neighborhood cutoff and preference between
  several eligible partners remain open.
- The NPC worker checks for a social target and nonzero social phase. The
  checked interrupt branch accepts Idle (3) or Roam (7), sets
  WantsToSocialize (4), sets the target, and enters GoToTarget (6). The EMF AI
  notes describe arrival into NpcSocializing (11). That binary reflects
  state 11 and has a separate `npc_socializing` program. Its target data has
  participant slots, a last speaker, a greeting mask, and speaking/reacting
  phases. Resident templates have greeting, talking and reaction sequence
  lists. The exact facing rules and choice of gesture within each list remain
  untraced. Treat `socializingEntityId` as a target handle until it is resolved
  by component type. Its name alone does not identify the other speaker.
- `DynamicActiveNpcState` is 136 bytes. Task state, previous state and decision
  are at `+0`, `+1` and `+2`. Social target ID and phase are at `+8` and `+12`.
  `NpcCommon.currentTargetId` at `+64` is a separate task target. Position and
  rotation come from `CurrentTransform`. Read these from the authoritative
  world with size and identity checks and copy only scalars. A useful trace
  records changes for two selected residents, with chair owner if applicable.
  The existing worker diagnostics already record before/after task state and
  chair target for an owned seating assignment. They do not record social
  phase or partner identity.
- **Seen in archived telemetry.** Visitor was in native state 11 when her
  seating request was prepared. She subsequently reached Holding and was
  later released on request while still Sitting (9). This confirms a resident
  used the native social state in play. It gives no partner or audio evidence.

### Follow the sound from the actor sequence

The checked executable registers `actor_voiceover_events`, and the EMF program
map links this client path to `ClientActor`, the action-sequence registry, and
the voice/FX systems. There is also a separate `play_dialog_voiceover` program
for player dialog options. That binary reflects separate greeting
timers in `DynamicNpcState`. Server social state, player greetings and dialog
can therefore be investigated separately. Start by correlating the chosen
actor sequence with a timed vocalization and its client sound or voice cue.
We have no verified cue ID or supported call for replaying these ambient sounds.
The sequence and cue are the path to investigate for reusing installed audio.

### Keep chair departures and Recall delays separate

The checked social interrupt accepts Idle and Roam. It has no direct path from
Sitting. A resident may socialize **after** losing a chair or leaving for
another reason. `sof_hold_seat()` renews a verified sitting task and the pool
releases on target or state changes, lost components or ownership, or bedtime.
We have seen native Roam follow a distant-home check in the earlier experiment.
The reviewed social sample gives no evidence of socializing ending a held seat.
Capture the first state, target and owner change while reproducing an early
departure, then follow the social phase if it changes afterward.

The follow-up Recall code processes missing residents, unavailable chairs and
failed native submissions individually. A seat occupied by a skipped resident
can still block its dependent row. There is also a **shared wait** before queue
submission. If a planned chair needs a handoff, even unrelated clear rows wait
for up to three seconds before the planner drops unresolved rows and submits
the rest. In the configurable-range candidate, four pending gathering summons
share a native batch. If all four stall, later rows wait for a slot or a timeout.
The layered timeouts can make Recall seem stalled without any social behavior.

### Stage one encounter without writing AI state

Start with two selected, awake residents in a disposable Local world. Capture
their states while separated, then use ordinary game placement to put the same
two close together on clear ground as each other's only eligible neighbors.
Run a bounded, read-only observation of those residents and their resolved
social target. Record changes in readiness, assigned target, approach, state 11,
speaker/reactor and facing. A matched comparison and a captured shared target
with both residents in the social state would demonstrate deliberate staging.
It would leave an exact pair command as a separate research question. The
checked `NpcCommandEvent` has Reset and GoToPosition. It exposes no pair or
socialize command. A future direct request would need to honor the native
two-resident handshake and cleanup that keep these slots consistent.

### Save a guest's original situation before a visit

**Historical prototype.** The public controller rejects visit and return
requests. See [`test_excluded_visits()`](runtime/tests/test_controller.c).
The prototype’s `sof.visit.snapshot` command and visit buttons are unavailable
in this snapshot. The design is recorded here because a saved home, a current
position and an interrupted task answer three different questions.

The prototype captured a loaded guest before a gathering. It verified the
world and resident, then refused any active mod-owned chair assignment so a
banquet seat could never become the recorded origin. Capture moved nobody.

The separate JSON record beside that world's arrangement profile holds the
resident ID, fixed-point position, rotation, saved home, and roaming settings.
An ordinary native chair owned by the resident can be recorded by its stable
descriptor. Other task observations and live entity IDs carry session context
for diagnosis. Those observations cannot safely recreate a previous task on
their own. The writer flushes a temporary file and publishes it without
replacement, so a later capture cannot overwrite the original.

The experiment handled one awake, unoccupied guest at a time, 2–25 m from
the player. The controller recorded a pending return before inviting them.
Both moves used the native Reset event and home repair. A temporary radius
adjustment let the guest roam near the venue. Bedtime retained priority.

Returning required the player to be within 30 m of both the guest and the
saved origin. Any temporary chair had to be released first. The record
remained until the original position, saved home and roaming settings were
observed together. If the session ended mid-summon, the adapter recognized
the recorded temporary home.

The November 24 update showed the pending guest after a reload and waited
for a loaded, awake, available resident before resuming. A resident already
home needed no second move. An unconfirmed move left the record available
for retry. Offline fixtures covered both moves, home repair and reload
recovery. Live movement, distant unloaded regions, prior tasks and departure
visuals remained unverified.

### Fill a banquet without assigning each chair

In **F8 → Gathering**, the default message is **Guests follow normal bedtimes**.
Choose **Let invited guests stay up** to allow an overnight gathering. The rule
is saved for this world. It applies to held gathering seats from a layout load
or confirmed preview, including a seat adopted during recall. An ordinary F7
sitter still leaves at bedtime. Already sleeping residents are skipped.
Valory may keep playing in a held gathering seat. **Release everyone** ends
the gathering without erasing the rule. After a reload, load the layout again.

The controller records the preference separately from the arrangement. The
native assignment pool and worker consult the same bedtime rule. Offline tests
crossed bedtime with a gathered bard and an ordinary sitter in adjacent chairs.
In the November 26 LOCAL8 live trial, Recall seated 16 residents. We released
Oswald and reseated him through the individual staff command, then advanced
the clock from 18.89 to 0.50. At 0.56, Valory still owned her chair and the
audio source was playing. Oswald had released his chair with the native
bedtime reason. Both were inside their individual sleep windows. Release All
stopped the song, and a second Recall skipped all 16 for bedtime. This trial
checked the transition and a short nighttime hold. A dusk-to-dawn run and a
reload of the saved preference remain separate checks.

For music, seat Valory and open **F8 → Music**. Use **Choose song**, then
**Play**. **Repeat song** changes the status to **Song repeats**. Use **Play
once** to let the current tune finish or **Stop** for immediate silence.
Releasing Valory ends playback.

Open **F8 → Gathering → Choose guests** to pick who to invite for a preview.
Everyone starts included. **Select all** restores that default. **Clear all**
gives you an empty list to build from. Residents marked **Away** stay on the
list. The planner skips them until the game loads them and they are eligible.

The checklist is saved beside the world's arrangement profile, keyed by world
identity and stable resident IDs. This lets the setting survive a reload and
keeps older arrangements compatible. An unreadable list pauses Auto-Seat until
you choose a new list. A failed write leaves the previous selection active.

Select a numbered slot under **Saved seating** and choose **Preview seating
for preset** with that number under **Gathering**. Aim down at the centre of
your floor. The HUD shows the destination, six-metre radius, usable chair count
and how many guests can be matched. Press **F9** to confirm. The controller
checks the plan again before moving anyone. If the chairs or guests have changed, it shows a new
preview and waits for another confirmation. **F8** cancels. The preview does
not reserve chairs, and it scans at most twice per second while aiming, with
a fresh check on confirmation.
The camera ray meets a plane at the player’s feet. Aim from the same floor.
This approximation does not detect walls. The centre must lie within 15 m
of the player. Chairs must fall within 6 m horizontally and 1.25 m vertically
of that centre and satisfy the player-to-chair search range. The planner
prefers existing held assignments and matching saved seats at the venue.
chairs are assigned in a repeatable order, with one resident per usable chair.
Release a gathering first if you want its seated guests to fill a second venue.

In [`controller.c`](runtime/controller.c), `plan_auto_seats()` builds the
preview. Confirmation sends the plan through the normal recall queue.
`finish_auto_seats()` reports attempts, accepted requests and confirmed seats.
Only confirmed seats become new entries in the selected layout.

**Preview and replace have different effects.** Suppose you saved a table
for three and only two guests are available. A confirmed preview updates
their two seats and keeps the absent guest’s place if nobody took that chair.
A full **Replace saved seating** records just the held seats, dropping the
third guest. With zero confirmed seats a preview leaves the layout untouched.

For older arrangements, `choose_auto_venue()` can allocate a numbered
*Auto Banquet* entry or reuse the selected one. Select a previous entry
under **Older seating** and choose **Preview new seating** for a new venue.
**Add to saved seating** updates an existing *Auto Banquet* venue. These
entries share the 24 older arrangement slots separately from the ten presets.
[Offline tests](runtime/tests/test_controller.c) cover two rooms, profile
reload, an unavailable guest and changed plans at confirmation. The current
preview still needs a live check.

### Keep a record of native behaviors

Build the inventory here, with one row per behavior and NPC/type. Record:

- The action and conditions that trigger it, including proximity, cooldowns,
  time of day, target availability and any other discovered requirements.
- The applicable NPCs, native state, sequence or component, with code references.
- A repeatable observation procedure and, if established, how to request the
  behavior and release control safely.
- Evidence marked **seen in-game**, **source only**, **hypothesis** or **unknown**;
  include failures and differences between NPCs. Explicitly flag gaps rather than
  presenting a partial list as all possible triggers.

Cover greetings, socializing, idle gestures, world interactions and sleep/wake
behavior. Synchronized emotes and an exact social command remain unverified.
A fireworks group photo with coordinated reactions remains a later idea.

## Find the implementation

| Source | What to follow | Related checks |
| --- | --- | --- |
| [Controller](runtime/controller.c) | Queued requests, saved layouts, reservation handoff, session reset and Valory’s audio lifecycle | [Controller scenarios](runtime/tests/test_controller.c) |
| [Chair kernel](runtime/native/seat_kernel.c) | Native seat, hold, release and sleep-window functions | [Transition tests](runtime/native/test_seat_kernel.c) |
| [Home guard](runtime/native/home_guard.c) | Conditional restoration of saved coordinates after a summon | [Home tests](runtime/native/test_home_guard.c) |
| [Staff adapter](runtime/native/staff_runtime.c) and [build guard](runtime/native/engine_build.h) | Executable identity, roster, cursor, worker and reservation checks | [Adapter harness](runtime/native/test_adapter.c) |
| [Assignment pool](runtime/native/assignment_pool.c) and [worker samples](runtime/native/assignment_pool.h) | Deadlines, release reasons and copied before/after observations | [Pool tests](runtime/native/test_assignment_pool.c) |
| [Target model](runtime/target_model.c) | Chair fingerprints, orientation, legacy padding and ambiguity | [Matching tests](runtime/test_target_model.c) |
| [World binding](runtime/world_binding.c) and [setup](runtime/music/shared-source/configure-world.cjs) | Local save headers and per-world arrangement profiles | [Binding](runtime/test_world_binding.c) and [setup fixtures](runtime/music/shared-source/test-configure-world.cjs) |
| [Content](runtime/content/content.c) | JSON validation, scene data and schedule parsing. A parsed action alone provides no executor. | [Content tests](runtime/content/test_content.c) |
| [Staff UI](runtime/ui/ui.c) and [rename dialog](runtime/ui/preset_dialog.c) | Copied summaries, confirmation, stale clicks and lifetime of a name edit | [UI tests](runtime/ui/test_ui.c) |
| [Music](runtime/music/shared-source/) and [audio settings](runtime/music/shared-source/audio_settings.c) | Local tune rendering, saved audio levels, distance and playback | [Audio and setup checks](runtime/music/shared-source/check.ps1) |
| [Dialogue](dialogue/) | Text packs, playback and queued client updates | [Pack tests](dialogue/test_packs.c) and [runtime tests](dialogue/test_runtime.c) |
| [Change Outfit](wardrobe-talk/mod/src/mod.lua) and [wardrobe runtime](runtime/wardrobe/) | Rescue condition, native selection, panel draft, persistent display link and draw-local references | [Roster exercise](#check-the-wardrobe-roster-offline) and [F8 fallback tests](runtime/ui/test_ui.c) |
| [Bed recovery](bed-recovery/resident_rally.c) | Ownership, approach and landing checks | [Lifecycle tests](bed-recovery/test_lifecycle.c) |

## Keep the discoveries and their history

The guide began on November 13, 2026. Earlier entries describe the builds
and unresolved questions of their day. On November 17, ten clean entries
made 0.2.18 a candidate after earlier trials captured visible vertical
flicker. Its optional 15 cm adjustment never activated. The November 21
checkpoint kept the tested DLL, documented the intermittent issue and
left same-session reload and stock EMF startup open for that version.
See [the current build scope](#choose-a-starting-point) before reproducing
a dated trial.

| Date or milestone | Discovery and outcome |
| --- | --- |
| November 17, ten clean entries | Two 0.2.18 five-entry batches had human-confirmed no flicker and unchanged Elio root windows. The arrival hook recorded real calls, but the 15 cm option stayed OFF with zero adjustments. Clean behavior is verified; a tolerance fix is not. Emily's first-batch departure coincided with a precisely observed current-zero approach-cache refusal; the second batch had no availability refusals. Both closed-game audits/restorations passed. |
| November 17, preserved flicker | In 0.2.17, human reports and a fresh window isolated sustained Elio flicker after Cade/Mei-Yin settled. Twelve samples retained a repeating seven-level vertical sequence spanning 10.034 cm, with valid Sitting/target/owner. Before/after positions were equal in those sampled worker calls, so another movement stage is a lead, not an established cause. Cleanup, normal Quit and post-exit audits passed. 0.2.18 prepares a default-off, reversible one-resident arrival-boundary experiment; no fix claimed. |
| November 17, reload refusal | 0.2.16 held/released sixteen before a successful same-process menu reload. On reload, a single bounded retry recovered Oswald but Emily still failed native availability. Cleanup, homes and post-exit protected/retained/audio checks passed. Current reload acceptance failed. 0.2.17 adds read-only copies at the actual availability call to distinguish template, owner and approach-cache gates; no cause or fix is claimed yet. |
| November 17, separate-window live pass | 0.2.16 matched sixteen new window numbers after a ten-second entry delay. Each recorded 2,040 eligible updates over 33.984 seconds; all roots stayed unchanged, with no missing/off-seat pairs. Released cleanly; homes/protected saves/retained files passed. Player missed visual observation. Restored regular 0.2.12 and preserved his confirmed Master change to 100%. This verifies the recorder, not an intermittent-flicker fix or reload acceptance. |
| November 17, official historical precedent | Verified Keen's June 5, 2025 Patch #9 notes, revision 709870, describing a fix for small survivor jumps while seated. Preserved the earlier unverified-report history and added the primary source. Similar symptom category is established; identical current cause or regression is not. |
| November 17, separate observation windows | 0.2.16 adds a diagnostic-only begin command that preserves prior evidence, resets copied counters and numbers each window. An in-flight worker must still match the window number before publishing. The full offline suite/link and focused evidence tests passed; native state/home/transform preservation and stale/session/refusal guards are covered. Live post-entry recording and a flicker fix remain unverified. |
| November 17, movement-recorder live check | 0.2.15 recorded 37,254 eligible updates across sixteen held residents, with no missing/off-seat pairs; release, unchanged homes and post-exit checks passed. Lifetime ranges include initial chair alignment. Four later Cade inspections were at the same height, so its retained entry difference does not prove repeated bobbing. Recorder verified; settled measurement window and cause/fix remain open. Game closed, regular 0.2.12 payload restored, Master zero preserved. |
| November 17, bounded movement recorder | 0.2.15 source retains per-assignment position ranges and the first excursion across eligible seated worker updates, with separate missing/off-seat counts. The full offline suite and DLL link passed (99 kernel, 229 pool, 7,602 controller and 2,974 content checks); 38 focused evidence checks passed. This addresses sparse inspection coverage, not NPC movement. Live capture remains separate. |
| November 17, read-only comparison | 0.2.14 held/released sixteen native seats with unchanged homes. Four copied samples per resident over 32.984 seconds showed unchanged roots, absent optional alignment pointers and common flags of zero or four. No bobbing was captured, so no flag correlation or fix is established. Closed-game protected/retained/audio/framework checks passed; restored tested 0.2.12 payload without restoring saves. |
| November 17, failed alignment prototype | Corrected 0.2.13 loaded after an initial safe byte-guard refusal. Cade still moved vertically by 0.083618 m; every recorded adjustment count was zero, so the proposed tolerance was not exercised. Archived and withdrew the hook. During the earlier prolonged live window the disposable tester died after measurement; cause unknown. Preserved post-trial files and restored only verified disposable character/world files from their pre-trial backup. Ordinary progress was untouched. |
| November 17, autonomous workflow | Reused supported Computer Use and the existing finite gamepad tools to load and navigate the backup tester without manual clicks. A verified spawn/camera-specific 12.8-second route reached the banquet preflight in about 26 seconds; all sixteen saved descriptors matched. Cleanup was acknowledged before supported Alt+F4 shutdown, with Master kept at the player's zero. A phase timeout alone cannot close the application: keep navigation, setup and shutdown within the live-window budget and finish shutdown before offline analysis. |
| November 16, current sixteen-seat visual failure | 0.2.12 matched all saved chairs, reached sixteen native held seats after one bounded availability retry, held at least 30 seconds, and released with unchanged homes and a passing post-exit audit. The playtester saw Athalan and Cade bobbing vertically. Preserved the telemetry pass and visual failure separately; reload was deferred. Added copied-position sampling and evidence checks that prevent a native-state pass from erasing a rendering failure. Cause and fix remain unknown. |
| November 16, source and distribution preparation | The current extracted package passed setup/music/update/removal rehearsal in an isolated fake installation. Delivered source rebuilt with the full suite passing; runtime PE sections matched the tested DLL exactly, with whole-file differences confined to linker timestamp/build identity. Applied original-code 0BSD and original-documentation CC0 with a hashed licence map; retained upstream reader GPL and EMF/compiler notices. No framework was replaced and nothing was published. Native fresh-install and standard-framework acceptance remain. |
| November 13, 0.2.5 home audit | Resumed quality work after release planning. Source inspection distinguished staff Reset relocation from chair FinishTask release. Added read-only home/range inspection and fake-world tests without restoration writes, new hooks or activity changes. The before/after game comparison remains untested. |
| November 13, 0.2.5 live home comparison | Valory's saved home moved 4.893 m during the native staff summon and remained changed after confirmed chair release/idle. Roaming settings stayed unchanged. Cleanup, exit, fresh protected-save comparisons and retained mod/framework files passed; no native fault was logged. No group, reload, bedtime or music acceptance was added by this focused test. |
| November 13, 0.2.6 candidate | Added a coordinates-only conditional repair using the existing summon program and EMF's tracked writer. Pure and native-adapter tests pass. A stale injected-fault fixture initially skipped the new source-actor check; fixing its setup made the intended fault/unwind test run again. Native gameplay acceptance remains pending. |
| November 14, evidence automation | Added a read-only trial-log checker with chronological evidence requirements. Synthetic logs pass the intended case and reject stale cleanup, changed identities/homes, incomplete phases and native faults. The earlier 0.2.5 home-changing trial is rejected as expected. The installed 0.2.6 binary is unchanged; its interrupted launch is not a gameplay pass. |
| November 14, background reliability work | While the playtester played, fixed the repeated-setup branch's skipped final game/header/INI guards, and strengthened package DLL/version, exact-filename and backup-artifact checks. Fake-world/package fixtures pass. No live controls, saves or installed files were changed. A passive current-session log separately confirmed 0.2.6 module startup and Local9 loading; home preservation remains untested. |
| November 14, 0.2.6 focused home trial | In disposable Local7, tracked restoration was exercised and exact before/held/after home bytes matched. Native holding lasted 100.951 seconds; release returned to Idle without a chair reservation. Music ended naturally. Final controls, seats, pending home writes and audio were clear. This is a narrow telemetry pass; new human pose/audio, full-group, reload, bedtime and distant-home acceptance are separate. |
| November 14, separate music replay and exit | The playtester confirmed the seated lute pose and audible tune with background music off. Intentional mid-tune release stopped audio in 28 ms; home bytes stayed unchanged. This release returned 101 and later native activity targeted a different chair, so it is not a second clean Idle proof. Post-exit protected-save and retained-file checks passed. SFX-slider integration was requested and remains unimplemented. |
| November 14, GPU retry and evidence preservation | First launch failed with GPU device loss before gameplay commands. Preserved and hash-checked 369 old build artifacts on another drive, retaining their old path. Retry succeeded in the same disposable village despite a planned smaller-world test. GPU root cause remains unknown. |
| November 15, release observation | Source review confirmed the server scan already releases mismatched native targets/states/owners; a false timer-refresh return is not ignored indefinitely. Added copied state/target/reason at the release worker and a retained trigger, with no new seating policy. Offline kernel/pool/adapter checks pass; live diagnosis remains pending. |
| November 15, two-cycle live release observation | In Local8, one result 101 was observed after native AI had already left Sitting between the before/after snapshots; another cycle issued FinishTask with result 100. Both reached Idle, kept home/range bytes unchanged and exercised restoration. Timed music cutoff was 12 ms. Final mod controls, seats, home claims and audio were clear. This explains a reproduced symptom without retroactively inventing the old replay's missing state. |
| November 15, saved audio levels | Found v13 volume preferences in the active Steam account's user settings after the local installation JSON proved insufficient. Added bounded read-only decoding and saved Master/game-effects/instrument gain in 0.2.8. Full offline checks and an unchanged-file real read probe pass; actual menu timing and audible 0.2.8 behavior remain pending. |
| November 15, saved-volume live trial | 0.2.8: human-confirmed baseline sound, silence with saved Effects zero, and restored sound with background Music zero. Restored gain matched saved Master/distance. Three separate starts, not continuous menu mute/unmute. Final release/disarm, protected saves and retained files passed. Pre-launch and in-session Master/Music values differed for an unknown reason; manual restoration was checked after exit. |
| November 15, extracted-package rehearsal | Regenerated fifteen actual tunes using extracted 0.2.8 tools; all matched the working library. Synthetic-world setup, music install/restore, profile-preserving module update and whole-folder removal/restoration passed in an isolated fake game. The real mod and protected files were unchanged. Native fresh-install/loading and group/reload/bedtime remain separate acceptance work. |
| November 16, copied-village group and distant-seat trial | Actual world was approved Local7, not the requested Local8. Older layouts mismatched current chairs and were preserved. A separate seven-seat arrangement recalled, held at least 53.959 seconds and released automatically at bedtime; music stopped in 27 ms. Sixteen home/range snapshots matched. Visitor, about 110.214 m from home, left native holding after 34 ms despite an unchanged restored home. Native home-distance logic is a hypothesis. Reload was not reached; controls/audio were cleared. After normal exit, protected saves/retained files passed; only the added scene changed the profile. Audio fields stayed stable across captured startup/load/exit phases. |
| November 16, worker diagnostic source | Added copied before/after native state, target, position and raw candidate-origin bytes for owned seats. Inspection uses copied data; logging remains on the general callback. Offline native-adapter checks pass, including unchanged saved homes, native movement retained and request/session/world guards. No native origin write, new hook or policy change. Live layout/cause and a distant-seat fix remain unproved. |
| November 16, worker diagnostic live and static review | Nearby Sitting remained stable; distant Visitor changed Sitting to Roam/target zero within the native update. The proposed scratch-origin bytes were rejected as a full home vector. Exact-build static inspection located a distance check reading the actual saved home and template radii. No cached-origin write or distant-seat fix was attempted. Seven descriptors matched after application restart; post-exit protected/retained/audio checks passed. |
| November 16, scoped distance experiment | 0.2.10 uses a private per-resident template only during an authorized owned Sitting update. Context pointer and copied bed radius restore on return/fault; permanent homes/shared templates stay unchanged. Native regression/isolation/exception/refusal checks and the full offline suite pass. The proposed distant hold and release/bedtime fix remains unverified live. |
| November 16, scoped distance live pass | 0.2.10 held Visitor about 106.745 m from home for 137.983 seconds until automatic bedtime release; nearby Valory held without an override. Saved homes/ranges matched, music stopped in 39 ms, cleanup and post-exit protected/retained/audio checks passed. This is focused telemetry with an agent-observed Bard pose, not an all-NPC or full-group/reload pass. |
| November 15, native trigger inventory requested | Added later research into all supported residents' existing triggers, including rare greetings and social actions. Mei-Yin's wave and Visitor/Oswald's paired stances are human observations; exact causes and repeatable trigger rules remain unknown. Source leads are not a completed inventory. |
| November 5, 0.0.10 | One resident visibly stayed seated; F6 and native bedtime release succeeded. This became the small reliable baseline. |
| Music experiments, reviewed November 12 | Copying player clips and adding a prop produced duplicate floating lutes. Stationary control did not prove preserved native idle. Native seated Valory became the simpler accepted direction. |
| November 12, saved-chair investigation | Padding was incorrectly hashed. Fixing it was necessary, but did not explain the old nine-seat capture's live mismatch. Fresh captures were proved instead. |
| November 12, 0.1.6 | Bounded group handoff and scoped lease recovery enabled the unassisted sixteen-seat banquet, manager release/recall and full-group world reload. |
| November 12, fault review | Lock-unwind defect identified and checked with fault injection. Original GPU cause remained unresolved; later handoff refusal was not the same fault. |
| November 12–13, 0.1.12–0.1.14 | Audio proved separately from pose; release cutoff, quieter distance fading, two tunes and F8 Stop confirmed. |
| November 13, 0.1.15/core revision 2 | Shorter panel accepted. Hidden-cursor keyboard gate corrected; physical numbers worked with F8 open. Tool switching was accepted as deferred polish. |
| November 13, workstation review | Shroudlink's native interaction search is a promising precedent. Exact forge targeting and an EMF work role remain untested here. |
| November 13, first guide | Valory-only first-release scope fixed. This single guide established and tied to packaging and future milestone updates. |
| November 13, standalone music setup | Removed sibling-project/reflection-cache/compiler requirements. All fifteen tunes matched the working WAVs exactly, including from an isolated source-only bundle. Recorded the old reader's incorrect MIT attribution after checking upstream's GPL-3.0 license. Public installation remains separate. |
| November 13, music installer | Added fixed-file installation, preserved originals, hash-checked restore and interrupted-operation recovery. Disposable fake-game tests passed; the real closed-game process probe passed. Existing live music and runtime were left unchanged. |
| November 13, portable-world source | Replaced compiled test paths with explicit Local setup, a known-folder lookup and per-slot/identity profiles. Offline checks cover legacy copying, Unicode paths, copied/replaced worlds, authorization and release in another simulated slot. No live world was reconfigured; package and second-world trials remain. |
| November 13, isolated release candidate | The initial allowlist omitted two headers. Include-closure checks and a corrected 80-file package resolved that; its complete offline suite passed from the isolated copy. The Guide is byte-identical, private bindings are absent, and framework/audio assets are not bundled. Publication and packaged gameplay remain unverified. |
| November 13, first packaged 0.2.0 game trial | Backed up 158 save files, installed only the module payload and copied matching legacy arrangements into the per-world profile. Authorization and all sixteen descriptors passed. Two group recalls stopped at the three-second chair-handoff boundary; an individual Valory request reached holding telemetry. Music/release/reload were not completed. The game exited without a logged native fault; three protected continuing saves and the framework matched their pre-test hashes. An exact unconsumed cleanup command file was removed after verified exit. One capture showed Codex in front of the game, so foreground was not controlled and its effect remains unconfirmed. The next package must include this updated Guide; the frozen candidate retains its pre-trial edition. |
| November 13, bounded handoff correction | A new regression failed against the 0.2.0 controller: NONE was marked departed and skipped on later polls. The 0.2.1 source rechecks NONE and completed releases while retaining the original deadline and ownership guards; 6,298 controller checks pass. Added read-only native handoff inspection with refusal and fault-unwind checks. The source finding is verified offline; its relationship to the game timeout remains unverified. |
| November 13, foreground-controlled 0.2.1 trial | Midday, matched descriptors and a verified foreground game still produced one bounded group timeout. Native inspection identified Cade targeting another non-seating object while owning a desired banquet-chair lease. Current-seat handoff could not clear that separate reservation. Cleanup was acknowledged, controls disarmed and assignments zero before the user quit. Protected saves/framework matched, and no native fault was logged. Music was not tested. |
| November 13, captured-lease candidate 0.2.2 | Added a specific native lease handoff using the existing conditional worker cleanup. Offline checks reproduce a different current target, preserve that activity and foreign owners, and cover multiple leases, cancellation, identity/session changes and faults. The complete suite passes with 6,471 controller checks. Live acceptance remains pending. |
| November 13, packaged 0.2.2 trial | Captured-lease handoff succeeded. Fifteen seated first pass; a targeted second Recall seated Emily while retaining the others. All sixteen held at least 114 seconds. Human-confirmed Valory lute pose/music, natural clip end, 11 ms release cutoff, independent release and final zero-assignment cleanup passed. Protected saves/framework matched and no native fault was logged. One initial availability refusal remains; cached offset timing is an unproven possible cause. Menu-helper interruption prevented proof of unattended loading/quitting. |
| November 13, source-only 0.2.3 draft | Added read-only native cache-age/foreground evidence without changing seat availability or adding automatic retries. The complete suite passed from the isolated 77-file source-only repository draft, including 6,507 controller checks. Package fixtures cover private paths/identifiers and manifest metadata, hashes, extra files, traversal and Guide equality. The new diagnostics are not yet accepted in-game; no remote or publication was created. |
| November 13, copied-village 0.2.3 trial | Created a backed-up Local7 copy of the latest continuing village. Its first load changed identity and was refused safely; explicit closed-game setup refresh allowed the next load. Older test-world targets failed to match the changed layout. Agent and player assignments produced an eight-seat capture, audible Valory music and acknowledged release/disarm. The player ended the trial before new-group recall, reload and bedtime; the final status query did not run. The character’s normal autosave was preserved. |
| November 13, read-only setup check | Added `configure-world.cjs --check` with missing/stale/profile/empty-gathering guidance. Fixtures prove no file/directory changes and refusal during a concurrent header change. Actual checks reported the copied world's stored profile and left the continuing Local9 world unconfigured. Native source and DLL were unchanged; new setup tooling uses focused verification rather than claiming a new native-suite run. |
| November 13, public source receipt correction | Example identities were neutralized correctly, but the public verification source list still described the development example bytes. Staging now derives that list from delivered source files, and a regression refuses an inconsistent receipt even when its outer manifest hash is updated. Private build receipts and frozen historical packages were retained. |
| November 13, menu-hint candidate 0.2.4 | User reported the staff hint covering the pause-menu Quit button. Added presentation-only suppression using the existing native-menu cursor proxy, with restoration and conservative hiding on pointer-read failure. The complete suite and DLL link pass, including 6,571 controller checks. No extra input interception, native seat change or live installation; mouse/controller visual acceptance remains pending. |
| November 13, installed hint-only trial | The offline trial used a backup character and a disposable Local 7 world. The playtester travelled to the table. He reported a two-second hint disappearance and accepted the delay. Exact pause/return/controller cases were not isolated. No seating or music trial was added. Stop/disarm, zero assignments, music stopped, normal exit and three protected-save comparisons passed; profiles/music/framework were unchanged. |
| November 13, retained compiler notices | Added exact Zig 0.15.2 and bundled mingw-w64 notice files to both binary and source staging, with pinned hashes and missing/changed-file fixture checks. Both matched pinned upstream source byte-for-byte. This preserves notices; original-contribution terms, parser terms and applicable runtime-file exceptions still need a publication decision/review. |

### December 20 · Cosmetic outfits and the 0.2.20 candidate

An earlier experiment skipped a slot that already contained a vanity item.
That protected the existing selection but made an occupied head slot look
unchangeable. The [wardrobe](docs/wardrobe.md) now replaces the selected
reference in a draw-local copy. The real item stays on a mannequin. In CPU
emulation, 212 vanity IDs each supplied a visible model for Hannah and the
original render record returned after every unlink. This is evidence for the
selection path. A later two-resident [dialogue pilot](#check-the-wardrobe-roster-offline)
showed that the selections persisted across a process restart. Fit, clipping
and streaming still need individual checks for each resident and outfit.

The [offline swap exercise](#test-a-two-chair-swap-offline) explains a second
lesson. Seeing a chair owner in the destination does not prove the request
can move that owner. Verify the other move before giving up the first seat.
Testing a rejected handoff protects the user who already has a working layout.

When recording a milestone, include what failed, the correction, the scope
of the checks and any remaining uncertainty.

Use this compact record when a finding needs more explanation:

```text
Date and question:
What already worked:
What we tried:
What we actually observed, and how:
Result and lesson:
Small reproduction procedure:
Relevant source and supported build:
What is still unknown:
```

For AI coding assistants: read this guide and the project's current instructions
before proposing a new control system. Inspect the current source and evidence;
historical notes can describe an older binary. State which evidence is live,
simulated or inferred. Keep failures useful, keep test requests bounded, and make
the next experiment answer one named uncertainty.

## Source credits

Our runtime builds on EMF's interface and native-engine research. Preserve its
notices and distinguish upstream work, original controller code and proprietary
game content. An open-source framework does not make game assets freely
redistributable. Review actual source/dependency provenance before a release.

- [EMF 0.6.25](https://github.com/matenm/emf-enshrouded/releases/tag/v0.6.25) supplies the current seating framework. Its API 49 header matches the earlier copy shipped here. See the [vendored API](runtime/native/vendor/emf_api.h) and its [MIT notice](runtime/native/vendor/EMF-LICENSE.txt).
- [EMF 0.5.0 source](https://github.com/matenm/emf-enshrouded/tree/6eeac4763b5e3c4ab092e589ef500ccfa2afdeef) was the historical framework baseline. The window experiments used a separate extension.
- [Shroudlink workstation request](https://github.com/bjck/shroudlink/blob/bfeebd07e08f963ef84640c0f96430ebba10c342/mod/mods/assistants/src/base.rs#L540), [home relocation/restoration](https://github.com/bjck/shroudlink/blob/bfeebd07e08f963ef84640c0f96430ebba10c342/mod/mods/assistants/src/walk.rs#L89), and [interaction renewal](https://github.com/bjck/shroudlink/blob/bfeebd07e08f963ef84640c0f96430ebba10c342/mod/mods/assistants/src/lib.rs#L699): independently inspected precedent, not installed code in this mod.
- [Shroudlink's research and targeting limits](https://github.com/bjck/shroudlink/blob/bfeebd07e08f963ef84640c0f96430ebba10c342/docs/research/assistants.md#L156) and [maintainer's game-test report](https://github.com/bjck/shroudlink/blob/bfeebd07e08f963ef84640c0f96430ebba10c342/mod/docs/assistants.md#L178): reported native Blacksmith interaction and unresolved exact station choice.

The November 13 provenance check compared the then-vendored EMF API with
the pinned `sdk/include/emf/emf_api.h`. It found one added final newline.
The retained MIT notice matches the upstream terms. The kfc-parser workspace metadata explicitly
says [GPL-3.0-or-later](https://github.com/Brabb3l/kfc-parser/blob/v0.2.0/Cargo.toml),
not MIT. Binary and source staging now retain the exact compiler-package
[Zig notice](https://github.com/ziglang/zig/blob/0.15.2/LICENSE) and
[mingw-w64 notice](https://github.com/ziglang/zig/blob/0.15.2/lib/libc/mingw/COPYING)
under `licenses/`. The historical checks compared both with upstream
byte-for-byte. File-specific exceptions and upstream terms still apply.
Review [LICENSING.md](LICENSING.md) before reusing a component.

### December 5, 2026 — A chair can be reserved before anyone sits

**Historical Kiln trials.** The next two entries describe earlier builds. Use [Start here](START%20HERE.md) for the current standalone EMF installation.

On game-data build 1317040, Kiln hosted the existing EMF resident-controls module. During the previous live session the window logged a player close and a reopen six milliseconds apart. The window accepted F8 as a close shortcut while the controller also toggled on F8. The candidate assigns F8 to the controller alone. Escape and the window close button still use the window callback.

The Summoning Staff's bed prompt is the model for the chair wording. The EMF HUD interface we use exposes text, color and screen corner. It exposes no bed-prompt binder, font size or crosshair anchor. The chair prompt uses a white heading and reports three separate facts: the native chair owner, the mod's current assignment, and the selected resident. A reservation can precede sitting. “Occupied by” requires matching resident identity, native Sitting, the resident's chair target and the chair's owner. “Assigned now” describes the live assignment rather than a future saved gathering. F6 releases the selected resident.

An offline reproduction in runtime/tests/test_controller.c (test_same_resident_reseat) caught a dropped request: a second F7 could arrive before F6 finished. The controller now reuses its bounded handoff for the same resident, entity and chair. It rechecks before seating and gives up after three seconds. The offline test expects one new seat request and zero additional departures. The music controller reads Valory's held assignment and stops playback on release. Her earlier refusal has no confirmed music cause. The new Kiln candidate still needs a human check of the actual keys, prompt and repeated seating.

### December 6, 2026 — Give a gathering a number and a name

The F8 candidate for Kiln's compatibility loader puts **Chair Controls** first. Choose a resident with the Summoning Staff, aim at a chair and press **F7**. The chair prompt names the current occupant, live assignment and selected resident. **F6** cancels a pending seating request or releases the selected resident. A resident seated at bedtime can still be identified when the mod has no permission to move them. Compare the physical observation and action checks in `runtime/native/staff_runtime.c`, exercised by `test_own_reservation_inspection` in [`runtime/native/test_adapter.c`](runtime/native/test_adapter.c). Both verify resident identity, native Sitting state, target chair and reservation owner.

**Historical preset trial.** Slot 3 could be named *Winter feast* while
retaining the stored ID `preset-3`. The reader accepted 24 original arrangements
plus ten numbered slots. An older binary may refuse more than 24 arrangements
in total. Keep the earlier seating file when testing a downgrade. See
[switching seating layouts](#switching-seating-layouts) for the current labels.

That trial included an experimental 50 m player-to-chair limit. The public
menu offers 10 m and 25 m. The six-metre circle around the targeted floor
point is a separate measurement.

The native interaction prompt offered predefined verbs. Named F6 and F7
actions used the passive HUD instead. F8 used the host’s selected, disabled
and same-line button states. A Windows text dialog handled naming. The result
was tied to the preset number, open panel and world. Closing the panel or
changing worlds discarded a late result. Physical focus handoff still needed
a human test at that milestone.

