# Dynamic NPC Dialogue · optional module

This source snapshot accompanies the Living Village research. It builds a client runtime and includes the EML Lua patcher that adds the ambient text to game data. The C runtime rotates the lines independently for each resident. It is a source snapshot, and Nexus release contents may differ. On game data 1326332, offline readback verified all 28 dialogue pools and 280 entries alongside the 13 Change Outfit choices. Use the runtime and content patch from the same package.

- Copy `mod/defaults/MY_DIALOGUE.txt` to the installed `mods/dynamic-npc-dialogue/MY_DIALOGUE.txt` if you have no personal file yet. Add one remark per line under an exact `[Character Name]` heading. Personal additions append to the bundled lines when the assets are patched again. Keep your edits in the root file during updates.
- `mod/defaults/10-public.dialogue.txt` demonstrates the advanced GUID format. A custom advanced pack replaces a resident's collection and can select sequential or random playback.
- `build.ps1` runs the parser and runtime tests and builds the DLL using Zig on Windows. `runtime-mod.json` and `mod/mod.json` are the respective framework manifests.

Original contributions are available under [CC0 1.0](LICENSE.txt). The vendored EMF API header retains its [MIT notice](vendor/EMF-LICENSE.txt).
