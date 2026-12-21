# Dynamic NPC Dialogue (experimental)

This source snapshot accompanies the Living Village research. It builds a client runtime and includes the EML Lua patcher that adds the ambient text to game data. The C runtime rotates the lines independently for each resident. It is a source snapshot, and Nexus release contents may differ. Newer game builds have not been verified.

- `mod/defaults/MY_DIALOGUE.txt` is the plain-text template. Add one remark per line under an exact `[Character Name]` heading. Personal additions append to the bundled lines when the assets are patched again.
- `mod/defaults/10-public.dialogue.txt` demonstrates the advanced GUID format. A custom advanced pack replaces a resident's collection and can select sequential or random playback.
- `build.ps1` runs the parser and runtime tests and builds the DLL using Zig on Windows. `runtime-mod.json` and `mod/mod.json` are the respective framework manifests.

## A note from the modder

I wanted Valory to have something new to say when I walked past her. Then I wanted you to be able to give her a line about something that happened in *your* village. That’s why you can write a remark in a plain text file and let the game decide when to show it.

I designed the dialogue system for **Chorus Reef Productions**, edited the lines and playtested them in the game. I’m a disabled modder, and I use OpenAI’s Codex and ChatGPT as accessibility tools. They helped write and test the code, draft dialogue and prepare the documentation. I make the final calls on the writing and how the mod plays.

## License

Original contributions are available under [CC0 1.0](LICENSE.txt). The vendored EMF API header retains its [MIT notice](vendor/EMF-LICENSE.txt).
