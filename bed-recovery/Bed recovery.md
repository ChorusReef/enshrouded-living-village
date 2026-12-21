# Building resident bed recovery

Use the Windows x64 Zig C compiler. From the repository root run

    zig cc -std=c11 -Wall -Wextra -Werror -O2 -shared -s -Iruntime/native/vendor -Iruntime bed-recovery/resident_rally.c runtime/world_binding.c runtime/target_model.c -lshell32 -lole32 -luuid -o resident_rally.dll

For lifecycle checks use `bed-recovery/test_lifecycle.c`, omit `-shared` and use `test_lifecycle.exe` as the output. Run the executable with assertions enabled. The top-level release build runs these checks automatically.

Release builds log startup and world binding. EMF 0.6.25 flushes each log line synchronously under a shared lock, so routine resident changes and recovery traces stay off the simulation thread. For a short diagnostic run on a copy, compile with `-DLV_BED_RECOVERY_TRACE`. This restores the detailed trace and can itself affect timing. Leave it off for performance checks.

## Reproducing a morning exit

1. Use a configured offline copy. Watch the resident sleep in their assigned bed. Record the bed, owner, resident position and roam range. A daytime snapshot alone cannot establish that the resident just woke.
2. Watch the normal wake first. Give the game eight seconds after release, or 3.5 seconds after a fresh walking failure. A conversation, active reservation or pending task can delay release. Putting away a construction hammer can clear `AvoidBuildingCursor`. In that case allow the full grace period again.
3. If the resident stays elevated, test the floor they used on approach, then the ends and sides of the bed. For the measured bed, local X follows its length. The end offsets are ±2 m and the side offsets are ±1.35 m on local Z. Test a 0.75 m path along the aisle. Recheck the actual endpoint, height, occupants, movement and bed ownership when the answer arrives.
4. Compare the landing with a later sample. Allow a second nearby move only if the first left the resident stranded after ten seconds without subsequent walking. Stop when they clear the bed. Keep 0 m residents out of automatic morning recovery.

**ENGINE/LIVE on 1326332.** After a clock advance, 17 of 18 confirmed sleepers were clear at the first sample. The last resident moved from mattress height to the floor 2 m from the centre of the bed. All 18 were clear at the next sample, about 12 seconds after the change, with their original assignments. This measures the combined behaviour of the game and the module. It cannot count how many needed assistance.

**ENGINE/LIVE with the construction hammer.** Hovering over the bunkhouse in Spark mode during wake-up reproduced cursor avoidance. Four residents stood at mattress height at first. Two were still elevated about 79 seconds after the clock change. A clear aisle and putting the hammer away before waking give the game a better chance to move everyone normally.

**SIMULATED.** The lifecycle harness holds cursor avoidance past 90 seconds, delivers a late path reply and checks the fresh grace period. The final in-game test used a shorter hold.
