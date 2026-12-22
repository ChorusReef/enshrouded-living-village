# How the Festival follows the music

Living Village 1.1 includes the playable Festival. For installation, local music preparation and a first concert, see [START HERE](../START%20HERE.md). This chapter follows a press of **Festival Show** from the chair to the last five lights. You can run the choreography tests with stock Lua and no game files.

The design separates three jobs. Content patches give the game a chair, compatible animation graphs and visual templates. The native controller owns staff input, residents, travel and sound. The Lua show reads one timing message per track and borrows two performers for gestures. If a gesture fails, the music can carry on.

## Build a stage with a stable identity

Start at [the band roster](../runtime/band.h). Valory plays lute in the Musician’s Chair. Hannah Reed plays flute, Hugo Vanderhall handpan, Marianne Reed hand drum and Lady Leclair harp on four temporary floor marks. Chester and Mei-Yin conduct. Seating, animation, prop attachment and sound each have a separate success condition. Trace them independently when a musician looks right but sounds wrong.

| Source patch | What has to agree with the runtime |
| --- | --- |
| [Musician’s Chair](../festival/mods/musicians-chair/src/mod.lua) | The item, placed template, Workbench recipe and translated name each have a stable GUID. The chair item hashes to `0x9474e24d`. A similar-looking ordinary chair cannot start the show. |
| [Band performance](../festival/mods/band-performance/src/mod.lua) | Four resident graphs acquire start, loop and end states. [Floor performance](../runtime/floor_performance.h) checks the graph, part, prop tag, hand and owner. The flute uses the left hand and the others use the right. |
| [Conductor emotes](../festival/mods/conductor-emotes/src/mod.lua) | Two residents share one adapted graph. The held altar pose borrows the animation with events suppressed. The game never receives a fast-travel order for this gesture. The patch also supplies two silent effects and an inert barrel. |
| [Wisp lights](../festival/mods/festival-wisp-lights/src/mod.lua) | Nine tagged visual templates supply the palette. A light has no hostile AI. The client checks the tag before touching its transforms. |

**The chair is saved.** Treat its IDs as a compatibility contract. Before testing removal of the content patch, dismantle placed chairs, clear spare mod chairs, close the game and back up the world. Opening a save without its templates risks losing the objects on the next save. Temporary instruments and show lights use `DoNotSave`.

In [controller.c](../runtime/controller.c), follow `SOF_UI_FESTIVAL_SHOW`. The handler rechecks authorization and the targeted chair, rejects overlapping shows and checks the [Lua manifest](../festival/emf/mods/band_reference/mod.json) for protocol 2. It verifies the music before moving the cast.

The [music setup](../runtime/music/shared-source/README.md) prepares **80 WAVs** on the player’s computer. The first 15 songs use the game’s note data and samples. An original composition, *The Borrowed Stars*, adds five synthesized parts. Each song needs a lead and four accompaniments.

| Installation | What `festival_audio_ready` and the controller check |
| --- | --- |
| Full set, 80 files | All 15 game leads match their loaded durations, all 60 backing parts report positive durations and all five additional parts contain exactly 60 seconds each. The Festival Lights setting `festival_borrowed_stars` must equal 1. |
| Earlier band set, 75 files | All five additional files are absent. The original 15-song sequence remains playable. |
| Partial set | The show refuses to start. This includes a solo library, a stray `lute-16` part or one extra part with the wrong length. Run setup again and restart after installation. |

The installer verifies hashes. The runtime checks the WAV format and length. A valid header alone cannot establish that the correct musical part is audible.

At the stage, aim at the chair within six metres and select **F8 → Festival Show**. A prior gathering is unnecessary. Keep a flat built floor beside the conductors and empty space above it. The barrel placement code samples support and clearance on both sides if necessary.

**Protect the first cue.** The Lua score consumes a cue when the track changes. If a conductor is missing, that track can play in darkness. In one live rehearsal Mei-Yin took about 106 seconds to arrive. The old 20-second band timeout cost the first three light sequences. In `conductor_tick`, sample the two marked residents against the same six-metre sphere as the Lua score and check that each has stopped moving. Set one bit per conductor. In `party_tick`, keep gathering until both bits are set and the lead musician holds the intended chair. Only the backing musicians can miss the 20-second grace period. Show the missing name while waiting and call the normal cleanup path at 140 seconds if a conductor is still missing. Switching from **Play Band** uses the same test. A separate notification timer keeps the chair retry schedule intact.

## Give the band one clock

Follow `music_start`, `festival_message` and `close_score` in [controller.c](../runtime/controller.c), then `conductFestival` in [gesture.lua](../festival/emf/mods/band_reference/gesture.lua). The controller uses millisecond deadlines for playback and samples the world tick at playback start. It publishes that tick in EMF’s live `band_reference.festival_cue` setting. The Lua reader polls every 15 ticks. At 60 ticks per second a timer started on receipt could already be a quarter second late.

The setting holds one space-separated string. Numbers below are examples. The first two fields always identify the session and the placed chair entity.

| Example | Meaning |
| --- | --- |
| `8 42 2 32899 4 2 9000` | Session 8, chair 42, act 2, duration 32,899 ms, track 4, protocol 2, start tick 9,000. |
| `8 42 2 60000 16 2 25000` | Start *The Borrowed Stars* at tick 25,000. Track 16 belongs to act 2 and lasts 3,600 ticks. |
| `8 42 2 32899 4 2` | A zero or unavailable start tick falls back to the receipt tick. Timing accuracy falls by up to the polling delay under normal load. |
| `8 42 0 0 0` | Stop immediately, including during a bow. |
| `8 42 0 5600 15 2 35000` | Natural ending of track 15. The last number is now the tick when the bow began. |

Abridged from the Lua reader, after parsing and checking the session, chair ID, track and duration bounds, two checks reject impossible starts.

```lua
local now=w:tick()
if started and (started>now or now-started>=duration*.06) then return end
-- Reject impossible act/track pairs before calculating a flight path.
if act~=(track<4 and 1 or track==15 and 3 or 2) then return end
```

The factor `.06` converts milliseconds to 60 Hz ticks. For the first example, receipt at tick 9,012 gives 12 elapsed ticks, 0.2 seconds and phase `12 / (32899 × .06) ≈ 0.00608`. Durations outside 1,000–60,000 ms are rejected. Track 16 also has an exact 60,000 ms check.

**Keep track IDs stable when inserting a piece.** The native player uses `1–13 → 16 → 14 → 15` for the complete set and `1–13 → 14 → 15` for the earlier library. Tracks 1–3 belong to act 1. Act 2 includes 4–14 and the extra piece. Track 15 alone enters act 3. This keeps the last pair, the Crown and the curtain call together. When extending a score, update the controller’s next-track choice, the Lua cue validation and [the accent table](../festival/emf/mods/band_reference/wisp_accents.lua) together.

**There is no event queue.** A live setting can persist across worlds. The controller clears retained cues at session boundaries and the reader remembers the initial value without playing it. Checking the session alone is insufficient because a new session can reuse both numbers. A stalled reader should catch up to the current phrase and drop expired accents.

## Borrow the conductors safely

[gesture.lua](../festival/emf/mods/band_reference/gesture.lua) scans loaded actors when opening the station. It checks each conductor’s NPC identity and animation graph, looks for the instrument players and caches the entity IDs. Subsequent checks validate the two identities and the chair within one metre of its original position. A matching ID alone cannot distinguish a despawned actor from a replacement.

For a pose, inspect the server and network animation inputs. Accept idle and locomotion states, find the parameter slot or a free slot, and save its old hash, value and animation state. On release, restore only fields that still contain this gesture’s writes. For example, the slot check is

```lua
if slot and slot.hash==parameter and slot.value==wave then slot.hash,slot.value=old.key,old.value end
```

An actor who has begun a conversation may miss a cue. The score advances anyway. Chester’s summon and Mei-Yin’s Victory send ripples from opposite ends of the stage only when the corresponding client animation input is observed. A queued pose alone would produce a reply even when the performer had done nothing.

The controller owns the residents’ marks. Lua owns the temporary effects. The barrel belongs to Mei-Yin and the wisp pool belongs to Chester. Each server-side cleanup checks its parent link and the exact lifetime value recorded at creation. In [wisp_orbit.lua](../festival/emf/mods/band_reference/wisp_orbit.lua) the test is

```lua
local function owned(w,s,p)
    local link=w:get('DespawnLink',p.id)
    local life=w:get('LifeTime',p.id)
    return link and link.parentEntityId==s.chester and life and life.lifeTime==p.life
end
```

If an ID now belongs to another entity, forget the old record and leave that entity alone. A finite lifetime of roughly two minutes bounds a stranded light’s life if Lua stops running. Normal renewal is staggered across the cast.

## Move the lights without a visible jump

`M.stage` in [wisp_orbit.lua](../festival/emf/mods/band_reference/wisp_orbit.lua) uses the chair as origin. The chair’s orientation gives the front direction. The vector from the conductors’ midpoint to the chair is a fallback. The code chooses the lateral axis so positive X points toward Chester. Author shapes in local metres and rotate into world coordinates only at the end. [wisp_response.lua](../festival/emf/mods/band_reference/wisp_response.lua) applies the same transform to aerial bursts and checks that the destination is empty.

```lua
local wx=s.stageX+s.rightX*x-s.rightZ*z
local wz=s.stageZ+s.rightZ*x+s.rightX*z
local wy=s.stageY+y
local air=emf.block_at(w,wx,wy,wz)
if not air or air.kind~='empty' then return end
emf.spawn(w,palette[tone],wx,wy,wz,{DoNotSave={}})
```

Keep each light’s index across formations. On a track change, capture its previous position. Use song phase for musical accents and time since receipt for the entry blend. This lets a delayed cue catch the beat without jumping through the first part of the flight. [wisp_refrain.lua](../festival/emf/mods/band_reference/wisp_refrain.lua) also starts new pairs at positions occupied by existing pairs.

For a small exercise, open a ring into an arch by varying `u` from zero to one across the lights. This is pseudocode for a new formation.

```text
angle = pi * u
arch = (radius * cos(angle), height * sin(angle), depth)
t = clamp(secondsSinceReceipt / 3.85, 0, 1)
position = lerp(previousPosition, arch, t * t * (3 - 2 * t))
```

The cubic blend has zero slope at both ends. Ensure both positions are in the same coordinate system before interpolating. Keep allocation separate from drawing. During songs, the server sweeps the pool every six ticks, adds at most two lights per sweep and rotates its ownership checks. The opening starts with a single light. The show peaks at 60, or 36 with the lighter setting. The local client updates tagged `CurrentTransform` and `RenderTransform` positions in fixed-point units of 2³² per metre.

### Invite the audience with one scout

[wisp_swarm.lua](../festival/emf/mods/band_reference/wisp_swarm.lua) opens track 1 with an amber scout leaving Chester’s estimated hand. It sweeps over the spectator area. At 6.2 seconds a red light answers. Eight more colours follow at 0.29-second intervals. The cast grows from ten to twelve at 11 seconds and joins the rising disc by 15 seconds.

Use the same local arc in both the opening and the later homecoming. For each integer `k` from −4 to 4, place the light at shoulder height above a mark across the stage.

```lua
local x = 1.63 * k
local y = 2.1
local z = (s.audienceSign or -1) * (5.75 - .132 * k * k)
```

The two outer lights are closer to the chair than the centre light. These are **nine stage marks**. An empty place can still answer. This trick works with different guest lists, requires no new resident searches and leaves every spectator’s AI and saved appearance alone.

## Find a movement by ear

The game tune and our light movement have different names. The English tune names below come from the installed 1326332 song resources. Match them by the MIDI demo number in [the music reader](../runtime/music/shared-source/render-game-lute.cjs), since the game's collection order swaps two entries. Track 16 is an original piece. It plays between 13 and 14 when all five parts are installed.

| ID | Music | Light movement |
| --- | --- | --- |
| 1 | Morning Sun | First Light · a scout, nine answers and six turning rays |
| 2 | Cup Runneth Over | Two Currents · cyan and yellow trails interlock into a star |
| 3 | Of Daggers And Wine | The Gathering · an arch, three tilted orbits and two turning squares |
| 4 | Moon Over The Well | Crossfire · the conductors trade volleys |
| 5 | By The Riverside | The Handoff · two wheels frame a duet, then open into a compass rose |
| 6 | Satin Strings | Portal Dance · a doorway winds itself into an upright spiral |
| 7 | Child Of The Lyre | Open Galaxy · a trefoil opens into a blue and violet flower with white tips |
| 8 | Fleeting Memory | Northern Lights · the butterfly-like night moth |
| 9 | Pikemead's Peak | The Pursuit · four pairs chase across the centre |
| 10 | Flaming Heartbeat | Night Wings · a dragon rises behind Chester and breathes fire twice |
| 11 | Market On A Yearfall's Day | Twin Fountains · two streams change places |
| 12 | Mirage | Rose Window · three, five and eight petals |
| 13 | Lonely At The Top | Sky Lantern · a globe lifts away |
| 16 | The Borrowed Stars | Six formations, a dragon and a six-legged armoured eye |
| 14 | Silent Echo | Two Against the Dark · the last two lights visit their conductors |
| 15 | Blood In The Snow | The Crown · gold and pearls become five bowing musicians |

**Try a smaller cast.** In [wisp_refrain.lua](../festival/emf/mods/band_reference/wisp_refrain.lua), `currents` has nine lamps per triangle. If the two interior lamps on an edge sit at exactly one third and two thirds, all six crossings overlap. Move them to 0.245 and 0.755 of that edge. From the back row you can now see both colours. For the squares in `gathering`, twelve lights per square leave three samples per edge. Start the polar sweep at π/4 so there is a lamp on every corner. Both exercises use the same lights throughout.

**Let the audience recognise a motif twice.** In [wisp_borrowed.lua](../festival/emf/mods/band_reference/wisp_borrowed.lua), `figure` takes the same shapes as the later mandalas but gives them a separate clock and height. Tracks 3 and 7 stretch individual figures over a longer phrase. The later movement uses quick three-second changes. Keep song phase separate from time since cue delivery so the first frame of a delayed transition still starts at the previous position.

## Follow the duet, the Last Wisp and the five bows

Read [wisp_accents.lua](../festival/emf/mods/band_reference/wisp_accents.lua) alongside the formations. Each row gives a duration in milliseconds and a list of attacks as fractions of that duration. For example, track 4’s first attack is `0.207909 × 32.899 ≈ 6.84` seconds into the song.

1. **Duelling conductors, tracks 4–5.** [wisp_story.lua](../festival/emf/mods/band_reference/wisp_story.lua) sends two sides across the stage. Violet and blue land on opposite sides, then gold meets in the middle. During the final 15% of track 4, `position` returns the lights to ring slots. [wisp_duet.lua](../festival/emf/mods/band_reference/wisp_duet.lua) projects those positions onto the lateral axis, ranks each colour separately and uses the index to break ties. Each wing gets a lead and partner. Sorting once at entry keeps neighbours together and prevents roles changing mid-flight.
2. **Portal, tracks 6–7.** [wisp_portal.lua](../festival/emf/mods/band_reference/wisp_portal.lua) carries a cast across the track boundary. An observed summon opens a timed opportunity for [wisp_galaxy.lua](../festival/emf/mods/band_reference/wisp_galaxy.lua) to reshape the flight. By the end of track 7 the original points head toward their track 8 slots. The song clock still advances if Chester is busy.
3. **The wisp dragon, track 10, *Night Wings*.** [wisp_refrain.lua](../festival/emf/mods/band_reference/wisp_refrain.lua) sends the entire 28.5-second movement to [wisp_dragon.lua](../festival/emf/mods/band_reference/wisp_dragon.lua). The dragon rises behind Chester, turns its head, sweeps fire across each side of the audience and banks forward. Its final pose supplies the entry points for *Twin Fountains*.
4. **The Borrowed Stars, track 16.** After the lanterns of track 13, ten familiar points gather over the chair. They join six changing formations, collapse into one, form two creatures and return to the deck. [Follow the full minute](#build-a-minute-of-music-and-light-together) below.
5. **The Last Wisp, track 14, *Two Against the Dark*.** After track 16, the cast first rebuilds from the survivor. `population` in [wisp_refrain.lua](../festival/emf/mods/band_reference/wisp_refrain.lua) reduces the target in stages through 20, 5, 2 and finally 1. `visit` in [wisp_story.lua](../festival/emf/mods/band_reference/wisp_story.lua) moves the last pair along mirrored cubic paths above the audience. Vertical and depth offsets separate them when they cross. The hands are estimated from stage positions, so a moving hand can miss a light. At 88% of the song, one light remains.
6. **The Crown, track 15.** `ascend` lifts the survivor from Chester’s side. Around the first accent at 3.98 seconds the population begins to grow. The orbit records when each new index joins. Each point starts along the same upward path and fans out over 2.65 seconds from its own start time. This creates a branching effect without spawning the entire formation in one frame.
7. **Curtain call.** `curtain` captures the current positions, sorts them by lateral distance and divides them into five lanes. `bow` assigns a head, shoulders, hands and body points in each lane. The centre bows first. Each step outwards adds 0.14 seconds. The upper body hinges at a local height of 1.08 m and tilts by up to 1.10 radians. The outer figures turn slightly inward so the movement reads from the front. Each figure folds into a single note. The server retires the extra lights without replenishing them.

The five figures are made of lights. No musician needs a native bow action. Each conductor also has a short opportunity to wave. This distinction makes the ending robust when a resident’s animation graph is busy.

### Score the colours independently

Start in [wisp_palette.lua](../festival/emf/mods/band_reference/wisp_palette.lua). The flight code asks where a point belongs. The palette asks which lamp should occupy it. For example, to reverse the two colours in *Twin Fountains*, change the song 11 branch from `return left and cyan or blue` to `return left and blue or cyan`. Try that before editing coordinates. Run the score test below after either change.

The [content patch](../festival/mods/festival-wisp-lights/src/mod.lua) builds nine silent templates from the game’s Willow visual. Frost looks white but exposes no colour parameters. Using the same tintable donor across all nine gives the templates matching particle settings. The patch checks the effect and its three four-byte colour fields at byte offsets 0, 28 and 36. The Lua array starts at one, so those are words 1, 8 and 10. Pack red into the low byte, then green, blue and opaque alpha. Keep the other 13 words as supplied by the donor.

| Suffix | 45 | 46 | 50 | 51 | 52 | 53 | 54 | 55 | 56 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Intended tint | Pink | White | Red | Amber | Yellow | Green | Cyan | Blue | Violet |

The server prepares a plan on entry to each song. Track 16 also changes plans at the collapse and the return. `paint` shares a two-emitter budget per sweep with renewals and new points. It starts the replacement at the current location, then retires the owned old light. Existing lights survive a failed colour change. The shared game effect stays unchanged. To make colour travel, move a row of already tinted lamps along the contour. This keeps the cost of changing templates independent of the frame rate.

*The Crown* uses one gold outline, a straight row of white pearls, a four-point ruby and two sapphires. The solo light stays pink until a second light joins. The first two pairs then form the ruby, one pair marks the sapphires and the last slots form the pearl band. In `rail`, divide the remaining lights among six edges on each side. Round the cumulative edge endpoints so the gold lands on the peaks. The aerial bursts flank the outline and stop before the finished shape holds still.

**Turn the pearls into people.** At the handoff, `curtain` sorts points by lateral position and assigns pearls to heads, hands and feet first. The standard crown has 18 pearls. The lighter crown has eight. Both bows need **25 white lights**. That leaves 42 or 28 changes to make, including the pink bodies. The server can replace at most two lights per sweep. For the standard bow, use a sweep every four ticks to finish inside 1.76 seconds even with a late cue. The lighter bow keeps five ticks. The centre figure starts its nod at 1.81 seconds.

Inspect the `lamps.plan(15,n)` assertions in [test-score.lua](../festival/tests/test-score.lua). Check the paired stones and the pearl count first. Then inspect the lamps assigned to each figure during the bow. A static count of white lights cannot tell you whether a hand or a shoulder received one. These assertions verify template choices. Perceived hue, bloom and trails require a rendered view.

### From two ribbons to a moth

Watch song 8 from the audience. The ribbons gather into a night moth with white antennae and colour running along each wing. Open `aurora` in [the score](../festival/emf/mods/band_reference/wisp_refrain.lua). Each side gets the same outline, reflected about the body. Draw the antennae and the scallops first. In lighter mode the last six markings on each wing are absent, so putting the eyespots first would cost part of the outline. The first opening faces the audience. The turns come later. The wings part into two loops to meet the next song.

### Animate a dragon with pairs of points

Start with the two yellow eyes and four white talons. These are the landmarks a spectator can follow through a turn. In [wisp_dragon.lua](../festival/emf/mods/band_reference/wisp_dragon.lua), odd and even slots reflect the same bone across the chest. Pair 2 is the eyes, pairs 3 and 4 frame the mouth, and pairs 14 and 15 are the claws. The first 18 pairs describe the entire animal. The 60-light cast fills out the brow, chest, wing and tail. `M.score` adds the 12 extra lamps needed after track 9 under its usual two-at-a-time limit.

**Choose the sightline first.** Project Chester's position onto the chair axes. Limit the lateral offset to 2.4 metres and put the chest behind his mark. Positive local depth now points toward the audience. Apply `audienceSign` once at the end and skip the random show mirror. Otherwise the dragon can appear behind the other conductor or breathe toward the back of the stage.

| Seconds | Action |
| --- | --- |
| 0–7.60 | Blend directly into the red dragon. Unfold the wings and rear up. |
| 7.60–11.06 | Hold the body, turn the head from 8.90 to 11.00, then let the wrists follow. |
| 11.26 and 16.32 | Send successive red and amber lights through the mouth. Sweep across opposite sides. |
| 20.45–28.50 | Bank forward, then lift the dragon back into position for the next track. |

`pose` caches the shared clock, bank and gaze once per phase. `bone` animates the shoulder and wrist separately. `place` takes the point into audience space. A common failure is to aim the breath at a fixed world point while the jaw is still moving. Instead, transform the mouth midpoint with the same head rotation as the two jaw markers.

```lua
local a,b,c=place(f,head(f,0,-.385-.5*f.jaw,1.825))
local jet=ramp(age,0,1.21)
local length=(b-3.29)*jet
local x=a+length*math.sin(dir)
local y=b-length
local z=c+length*math.cos(dir)
```

The horizontal advance equals the drop, giving a nominal 45° slope. The actual stream twists slightly. Its tips finish 3.13–3.45 metres above the stage plane. This is a stage-relative height, so allow headroom over raised seating. Sixteen existing lamps make the stream, or eight in lighter mode. Each curls back under the wing before its next flight. There is no projectile, damage event or actor target.


Three useful references informed this second pass. [SWAN](https://arxiv.org/abs/2606.25458) follows image features over time and assigns their paths to drones. Here we already know the landmarks, so the same pair of wisps can follow each joint. [Skybrush’s formation tutorial](https://docs.skybrush.io/public/skybrush-studio-for-blender/latest/tutorials/easy-drone-show-design.html) separates matching, transitions and the time spent in a formation. We give every pair a destination before opening the wings. [Drone Lightshow Creator](https://github.com/stackola/Drone-Lightshow-Creator) illustrates evaluating a shared timeline for playback and validation. Our offline harness calls the game’s Lua score directly. Its checks concern visible motion, timing and bounds in a game. They do not certify physical drone flights.

For a regression check, open [test-score.lua](../festival/tests/test-score.lua). The test samples the lead ember against both lips, measures the angle from launch to reach, checks the direction on both chair orientations and confirms a wingspan above 16 metres on both passes. To check the silhouette, look from the back row and then from the side. The visual density of trails depends on the game renderer.

## Build a minute of music and light together

Read `play` in [render-borrowed-stars.cjs](../runtime/music/shared-source/render-borrowed-stars.cjs) alongside `M.count` and `M.point` in [wisp_borrowed.lua](../festival/emf/mods/band_reference/wisp_borrowed.lua). The first produces a cue sheet. The other two answer how many lights belong on stage at this instant and where each one should be. The player hears prerecorded local WAVs. The choreography follows the same elapsed time without inspecting the audio stream.

The original score uses paired choir voices, plucked harmonics, bells, low impacts and filtered noise. The five mono files occupy the regular band slots. At 48 kHz and 60 ticks per second, 800 samples correspond to one tick. For example, the first collision at seven seconds falls at sample 336,000 and tick 420. A simple way to check alignment is to use `play` with callbacks that record their arguments, as [test-render.cjs](../runtime/music/shared-source/test-render.cjs) does.

| Seconds into track 16 | Musical and visual cue |
| --- | --- |
| 0–7 | The lanterns leave one light. A high D sounds at 0.09. The scout and nine answers recall the opening arc. The first answering light rises at 1.1 seconds. |
| 7, 10 and 13 | Three bass hits mark crossings. One pair takes the lead, then three pairs, then nine. Additional points enter gradually. |
| 13–31 | Six chords mark petals, three tilted rings, a rosette, counter-rotating squares, a trefoil and an eclipse. High-numbered slots fold inward first. |
| 31–33 | One trembling light remains at nine metres. The old voices fall to 6% of their amplitude over 0.59 seconds. A bell answers at 31.74. |
| 33–40.24 | Two bells at 33.30 and 33.47 accompany a winged figure assembling. A second low voice enters. At 38 seconds an armoured eye and six legs begin to appear opposite it. |
| 40.24–45 | The red dragon throws a red and amber stream. The blue and violet creature answers 0.36 seconds later with a green eye beam. Both tips meet at one moving point. The same visual lamps play both creatures. |
| 45–50 | Bells cascade every 0.158 seconds as the two outlines open into one rotating burst. At 48 seconds the ten original slots regain their opening colours. |
| 50–60 | The nine answering lights descend in reverse order. Chester’s light takes a wider arc. The last bell sounds at 58.09 and his light arrives at 58.16 seconds. |

### Preserve the shape when the point count changes

The rehearsal used many more particles than the game show. Dropping points at regular intervals can erase a pattern. Take a 13-fold oscillation around a ring and keep only 12 evenly spaced samples. At each angle `a = 2πj / 12`, `cos(13a) = cos(a)`. A rosette turns into a circle.

Instead, distribute the entire cast around one contour and choose a frequency the available points can describe. The rosette in `shape` uses this construction, written here in local coordinates.

```lua
local a = 2 * math.pi * (j + .5) / n  -- j starts at zero
local v = a + .28 * age
local h = n == 60 and 7 or 5
local x = 3.65 * math.cos(v) + 2.26 * math.cos(h * v)
local y = 3.65 * math.sin(v) + 2.26 * math.sin(h * v)
local z = 1.46 * math.sin((h - 1) * v)
```

In `flowers`, each shape has three seconds. The blend into the next shape begins 1.23 seconds into that interval. Evaluate both shapes with the same index and the same song time. The second shape is already moving when the transition ends. To make a motif easier to recognise, first test its outline at 36 points, then add details at 60.

### Give each returning light a home

`borrow` records Chester’s hand estimate and the nine arc marks in `s.homes`. The index is the link to a home. An engine entity can disappear when the cast shrinks to one and a new one can later occupy that index. `wisp_orbit` switches to the duel palette during the pause and restores the opening colours for indices 1–10 before descent. The colours can change during the battle. No named resident owns a persistent light.

For the duel, divide the budget before drawing. At 60 lights, 30 describe the dragon and 20 describe its opponent, leaving ten for the streams. At 36 lights the split is 18, 13 and five. Keep the eye and all six legs at both densities. To make the streams meet, calculate the point of contact once from elapsed time and aim both sides at it. No collision query is needed.

When track 14 follows this movement, `afterStars` limits the returning cast to `1 + floor(18 × elapsedSeconds)` until the ordinary population curve catches up. That rate leaves room under the server’s limit of 20 additions per second.

### Skip stale fireworks

The important ordering in [wisp_response.lua](../festival/emf/mods/band_reference/wisp_response.lua) is to consume elapsed accents **before** checking mute, missing lights or rate limits.

```lua
while hits[beat] and hits[beat]<=s.scorePhase do beat=beat+1 end
local fresh=beat>s.nextHit and time-hits[beat-1]*s.duration<=.23
s.nextHit=beat
```

Only the latest elapsed accent is eligible, and only for 230 ms. If the host stalls or the player unmutes, the show cannot repay a backlog of explosions. Tracks 1–3, 6, 8 and 14 have no aerial bursts. The duel permits up to three simultaneous aerial impacts and the crown up to two. Lighter mode allows one. The ground confetti station has its own timing and floor checks.

## Let someone answer each song

In [festival_audience.h](../runtime/festival_audience.h), `audience_applause` schedules a chance to respond about 160–800 ms after each song. `audience_answer` favours a nearby guest who has rested and skips busy social participants. It allows one outstanding action request. `audience_music` counts a cheer only when that action starts playing. A queued request can fail, and confirming audible speech requires listening.

The search for a volunteer expires 5.2 seconds after the boundary. An outstanding request has a separate 4.9-second withdrawal deadline. Mid-song responses compete for the same slot. Track 14 leaves the space between song boundaries quiet. If nobody is ready, that boundary can pass without applause.

### Make a second voice possible

There are five opportunities for a reply. With the standing semicircle active, the first confirmed cheer can schedule a different guest on songs 3, 6, 10, 12 and 15. In `audience_music`, `now` and `expires` are milliseconds.

```c
unsigned song=a->applause_song;
if(festival_arc()&&a->count>=2&&now+3700<a->expires&&
   (song==3||song==6||song==10||song==12||song==15))
 a->reply_due=now+3300+audience_roll(a,390);
```

The second voice becomes eligible about 3.3–3.69 seconds after the first starts. It must be a different actor, the first ticket must have cleared and the original deadline must still be open. The sequence can end with just one voice. The log distinguishes `Audience playback applause`, `reply` and `accent`.

On confirmed native playback, [controller.c](../runtime/controller.c) multiplies the show’s music gain by `audience_music_gain`. The multiplier steps down to 0.76 over the first 150 ms, a 24% reduction. Recovery begins 2.4 seconds after playback starts and reaches normal gain at three seconds. This affects Festival music owned by the controller. A rejected request leaves the mix alone.

### Keep a few spectators available

A stationary spectator can otherwise spend much of a set trying to walk to a conversation partner. `audience_watch` keeps up to four eligible, idle modular residents available on their marks. It skips quiet spectators and residents already in an exchange. The mark check requires arrival and less than 0.7 m of horizontal and vertical error. The controller never assigns a conversation partner for this purpose.

The field used here is `nextInteractionTime`, an eight-byte deadline at byte offset 32 of the resident’s dynamic state on this build. It uses the engine’s nanosecond clock. When less than six seconds remain, the controller saves the original value once and sets a deadline 14 seconds ahead. Each renewal rolls that deadline forward while preserving the original. The observer is released when they leave the mark, the player leaves the area or the show ends.

The crucial check in `return_social_clock` comes after verifying the resident identity. Restore the original deadline only if the field still holds the value this controller wrote.

```c
int64_t current=0;if(b)memcpy(&current,b+32,8);
if(b&&current==g->early_check)memcpy(b+32,&g->prior_check,8);
```

If another system updates the field first, the observer code yields for the rest of this appearance. Recheck the component layout and time units before porting this code to another game build.

### Help spectators face the band

Use the vector from each guest to the lead chair. Guests near opposite ends of the arc need different angles. In [festival_travel.h](../runtime/festival_travel.h), `travel_face` reads the body rotation, projects its forward axis onto the floor and compares it with that vector. A dot product below cos(45°) on two eligible checks at least two seconds apart can trigger a turn. The request uses the current coordinates and `EMF_TELEPORT_FACE_YAW`. Keep the resident’s departure position and original yaw separate for the trip home.

Chester and Mei-Yin face the audience. Use the lead chair’s horizontal forward vector for both conductors, including after a spacing change or a failed move that has to be undone. With a chair quaternion `q`, the vector is `(2*(q.w*q.y - q.x*q.z), 1 - 2*(q.y*q.y + q.z*q.z))` in the XZ plane. EMF measures yaw from positive Z toward positive X. Use `atan2(x,z)` in C or `math.atan(x,z)` in Lua and convert to degrees. Aiming both conductors at the chair can turn them away from the audience when they stand on the fallback row in front of it.

Check the current transform against the mark just before the turn. Require two positions within 5 cm of each other and a distance of at most 0.7 m from the mark. Leave room for short glances and a player within 1.5 m. Check the ground on a copy of the position so a floor probe cannot lower the resident. Look for `Festival turn aligned` on a later sample to verify the direction after the callback. Repeated corrections wait 8, 16, 32 and then 64 seconds. Observing alignment resets that delay.

With **Ignore Bedtimes** enabled, stationary spectators and conductors borrow the temporary sleep schedule before dusk. If someone still tries to reach their own bed, the controller can ask the worker to finish that precise approach. The worker rechecks identity and task. When releasing the guest, restore the original schedule only if it still holds the borrowed values.

Alden Crowley illustrated why the check for a turn deserves special care. In one rehearsal he stayed on his mark while the AI reported a search with no target and a busy flag. That flag combines several fields. For a paused guest, check for real conversation group membership, dialogue and active action sequences before treating a lingering partner ID or phase as stale. The exception applies only to facing during an eligible search, an idle state or a deferred approach to the resident’s own bed. It grants no permission to change the task, move to another location or play an emote.

## Stop without leaving a second show running

At the natural end of track 15, the controller offers a timed bow only with an active audience, a delivered final cue, a nearby player and a world tick. In [controller.c](../runtime/controller.c) the variable `track` is the one-based song ID. Testing it against the library size would break the ending when track 16 is present.

```c
bool applause=p->audience.active&&p->audience.count;
bool bow=applause&&!p->audience.away&&p->festival_cued&&
         p->festival_act==3&&track==15&&ctl.api->world_tick;
finish_music(bow?ctl.api->world_tick(w):0);
```

The bow fits 5.6 seconds inside the existing six-second audience interval. Lua accepts the offer only for the matching station and track, within 45 ticks of its start and with a final formation target of at least 35 lights. The 36-light mode still fits five figures. The bow ends after 336 ticks even if the next stop message is lost.

Manual **End Festival** or loss of the lead performer takes the immediate stop path. Going beyond 26 m cancels pending audience activity and starts an eight-second grace period. A return inside that period can keep the show running. `closeStation` stops the orbit, marks the borrowed gestures for release and destroys the barrel only if ownership still matches. EMF drops the offer when the barrel is destroyed. Explicitly removing the offer in the same tick can queue edits against an entity that has already gone.

There is also a fallback if the two halves lose contact. Every 30 ticks the client samples the four floor performers’ loop states. The server allows up to 25 seconds for the first confirmation, then about five seconds of silence. A separate five-second grace period past the song deadline catches a stuck loop with no next cue. Seeing a loop in the animation graph is evidence of visual playback only.

## Return the guests

[festival_travel.h](../runtime/festival_travel.h) records each guest’s identity, placement, position and facing before moving them. Guests stand in arcs in chair space when teleport support is available. A roaming guest can return to their departure point. A resident stationed at 0 m belongs back at their station. Someone already asleep in their assigned bed stays there. A new assignment or changed placement takes priority over the old return plan.

Verify the landing as well as the callback. Even when the engine reports a move, a return must have no off-target flag and land within 0.6 m. The code compares squared distances in square metres.

```c
SofPoint landed;
t->done=!(r->flags&EMF_TELEPORT_OFF_TARGET)&&trip_position(w,r->entity,&landed)&&
        sof_distance_squared(t->origin,landed)<.36;
```

The controller allows three attempts per guest and up to 90 seconds for busy guests, checking once per second after the first 20 seconds. An encore inherits a still-valid original departure point so nobody adopts the stage as home. Closing the world early can interrupt that work.

## Reproduce the checks

From the source root, use stock Lua 5.4 with its standard debug library. [test-score.lua](../festival/tests/test-score.lua) loads the actual Festival modules and supplies a mock EMF world. It observes internal state with `debug.getupvalue`. The installed mod needs no test commands.

```sh
lua festival/tests/test-score.lua
```

The default nine passes cover the extended 16-song sequence, the earlier route, reduced and muted runs, blocked bursts, a busy conductor, a reused entity ID, cancellation, missed stops and a moved chair. Every fifth pass skips track 16. A simulator-only stress case raises the finale target to 100. The in-game maximum remains 60. For a longer run in PowerShell, use

```powershell
$env:FESTIVAL_RUNS = '18'
lua festival/tests/test-score.lua
Remove-Item Env:FESTIVAL_RUNS
```

Look for `cleaned.` after each pass and the final `mute and stale session passed.` message. A failed assertion identifies the first broken invariant. Timings printed here measure mock processing and cannot predict in-game frame rate.

To measure just the dragon, watch the test’s `count` and `velocity` variables where `number == 10` and `s.track == 10`. Check the active count after frame 90 to allow time for the server to add the new lights. The test computes speed by multiplying displacement between consecutive rendered positions by 60. Record the maximum for the track separately from the whole-show peak.

For track 16, watch the collapse at frame 1,920, the duel at 2,560 and the home colours at 3,050. The target should be one, then 60 or 36, then the planned return should have the ten opening colours. Frame 3,540 leaves only Chester’s light. Check both `s.target` and `s.points`. The first counts intended slots, while the second tells you which emitters actually exist.

For the native boundary on Windows, put Zig 0.15.2 on `PATH` and run the [controller tests](../runtime/tests/build-controller-tests.ps1) from the same source root.

```powershell
$env:SOF_ZIG = (Get-Command zig.exe -CommandType Application -ErrorAction Stop).Source
& ./runtime/tests/build-controller-tests.ps1
```

`test_borrowed_stars` in [test_controller.c](../runtime/tests/test_controller.c) removes one part at a time, substitutes a short file, tests the capability check and follows the 16-track order through to the bow. `test_festival_score_owner` exercises missing music, the wrong protocol, a rejected cue and stop timing. `test_festival_observer` covers the rolling deadline, restoration, an intervening write and the music gain envelope. A passing Lua test alone cannot detect a controller that never sends the cue.

**Integration exercise.** Delay a start cue by 12 ticks, cancel during the bow and begin an encore while a guest is busy returning. Check for 0.2 seconds of progress on receipt, no replacement lights after cancellation and one return to the original point. For an in-game check, use a backed-up offline copy and let all returns finish before closing it. Watch for clipping, listen for the quiet track and check each guest’s position after the show.

## What the evidence establishes

| Evidence | Result and limit |
| --- | --- |
| **Earlier live observation** | The earlier playable show produced recognisable human figures at the end. That observation concerns the light choreography. It does not establish native bow support or verify a fresh public installation. |
| **Initial 1.1 offline content check, game data 1326332** | Loading the four stage patches listed above alongside wardrobe and optional dialogue produced 18 additions and 34 modified resources. Comparing all 28 original resident templates against the same setup without Festival found only the six intended graph rebindings. This comparison predates Whisper and checks content without running the renderer. |
| **Earlier 15-song simulation** | All 18 passes completed the score and cleanup with the dragon included. The first standard pass reached 60 lights and 52 aerial bursts, with no more than four in one tick. The fastest light across all tracks reached 15.48 m/s. |
| **Offline content checks with Whisper, 1326332** | The seven public content modules initially added 52 resources and changed 36. Expanding the palette from two templates to nine raised the additions to **59**. The same 36 resources changed. Readback found the eight original texture payloads, the custom preset, the older equipment IDs and the staff item. This checks data. It does not show the rendered suit. |
| **Live rehearsal, 1326332** | The first 1.1 player ZIP ran in a private Local copy with optional dialogue, Auto Loot Plus and a separate adapter for legacy residents. A test helper located the chair and the controller command started the same show as the panel. All five parts joined for 15 songs. The client reported 60 lights, then one, then 60 in the finale. The engine acknowledged 15 end reactions, five replies and 14 accents. This measures playback events, not how distinctly every voice carried over the band. All 26 recorded returns had zero reported offset. Dispersal ended with no unresolved guests. |
| **Earlier visual check** | From the back of a built deck, the first flyover crossed the audience’s view. The near wing could obscure the outline. The still pose, head turn, song 8 moth and nine-colour palette came after this rehearsal. |
| **Earlier revised score, simulated** | During song 8 the standard moth used 48 lights and opened to 14.04 m across. During the 1,710 ticks of song 10 the standard cast reached 60 lights. The formed dragon spanned up to 16.78 m, with up to 19.65 m during the earlier helix entry. Peak speed on this song was 15.08 m/s. Both songs also passed with 36 lights. |
| **Palette readback** | Both supported builds loaded the isolated patch. All 92,960 original resources matched the input. The nine additional templates had the intended colour bytes and retained the other parameters. |
| **Visually verified, 1326332** | A later in-game rehearsal showed the nine-colour test row, the butterfly-like moth, the earlier crown and the pink figures. The egg, mask, breath, gold-and-pearl crown and new movement came later. |
| **Audio files tested, 1326332** | All 75 game-derived WAVs matched the earlier show byte for byte. The five synthesized parts were identical across repeat renders on Node.js 24.22.1. Each contained 2,880,000 mono frames. A staged install and restore passed on disposable files. |
| **Earlier extended score, simulated** | An 18-pass run covered 15 full performances and three earlier-library performances. The first full pass reached 60 lights, 61 aerial bursts and 17 confetti pulses. Every pass cleaned up. |
| **Earlier extended score, engine/live on 1326332** | A complete rehearsal reached all 16 songs in order, with 64 backing joins and 26 successful returns. All 16 cheers expired without a ready guest. Several spectators had bed targets after an in-show clock change. The correlation needs a controlled test. |
| **Earlier facing rehearsal, 1326332** | All 20 spectators arrived. Three body corrections were confirmed on later samples. The viewer still saw Chester and Alden facing away. Mei-Yin reached the stage after the opening three songs. The lights began on song 4, reached 60 during the dragon and continued through the crown. The game acknowledged cheers after songs 1–7. All 16 songs played and dispersal reported zero unresolved guests. |
| **Revised opening and directions, simulated** | The controller tests replay late arrival, timeout, switching from band playback and cancellation. They cover both conductors, Alden’s observed task states, a retained social ID, genuine group membership, dialogue, movement and restored schedules. The Lua test rotates the stage, changes conductor spacing and simulates a failed second move. The final wait and facing changes still need a live check. |
| **Revised choreography, simulated and visually verified in part** | All 18 simulation passes cleaned up. The first full pass reached 60 lamps, 47 aerial bursts with at most three on one tick, and 17 confetti pulses. In the subsequent facing rehearsal, the moth, both downward fire sweeps, the creature duel and the gold crown with a white band and three jewels were visible from the deck. The opening three light sequences still need a live check with both conductors present from the start. |
