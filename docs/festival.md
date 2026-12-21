# How the Festival follows the music

This public walkthrough covers staff controls and cosmetic effects. The playable Festival, rehearsal tools and locally prepared music stay in a separate private build. Examples use pseudocode.

## Give the band one clock

Verify the lead musician holds the right chair before starting playback. Use the chair as the stage origin. Draw formations in metres right, up and forward so they rotate with the chair.

Send the session, chair, act, track, duration and playback start tick together. The conductor checks every 15 ticks at 60 ticks per second. Starting a fresh timer on receipt could put fireworks a quarter second behind the band.

```text
age = currentTick - cue.startTick
length = cue.durationMs * 60 / 1000
if sessionChanged or wrongChair or age < 0 or age >= length
    discard cue
else
    phase = age / length
    drawFormation(phase)
```

Clear retained cues when changing worlds. A later session can reuse an earlier chair number.

## Move the lights without a visible jump

Keep each wisp’s index across formations. On a track change, capture its displayed position and blend toward the new path. Song phase sets the accents. Time since receipt sets the blend so late cues still produce smooth movement.

To open a ring into an arch, vary `u` from zero to one across the lights.

```text
angle = pi * u
arch = (radius * cos(angle), height * sin(angle), depth)
t = clamp(secondsSinceReceipt / 3.85, 0, 1)
position = lerp(previousPosition, arch, t * t * (3 - 2 * t))
```

Separate drawing from spawning. The client updates visible positions each frame. The host checks the pool every six ticks, adding at most two lights per check. Give effects a finite lifetime and verify ownership before removing them.

## Let someone answer each song

Wait 160–800 ms after each song, then favor a nearby guest whose voice has rested. Skip guests in conversation. Allow one outstanding request. Count a cheer when the requested action starts playing. A queued request can fail, and confirming audible speech requires listening.

Stop looking for a new volunteer after 4.1 seconds. The natural finale can fit a 5.6-second bow inside a six-second audience interval. Manual Stop or losing the performer cancels the show immediately.

## Return the guests

Before moving anyone, record their identity, placement, position and facing. A roaming guest can return to their departure point. A resident stationed at 0 m returns to their station. Leave someone already asleep in their assigned bed there. Yield to a new assignment or an edited home.

Verify each landing. Reject off-target callbacks and errors of 0.6 m or more. Allow three return attempts per guest. Wait up to 90 seconds for busy guests, checking once per second after the first 20 seconds. An encore inherits the original departure point so nobody adopts the stage as home.

**Verification exercise.** Delay a cue by 12 ticks, cancel during the bow, then start another show while a guest is busy. Check for 0.2 seconds of song progress on receipt, no replacement lights after cancellation and one return to the original position. The latest 0 m and return changes have simulation coverage. In-game confirmation is pending.
