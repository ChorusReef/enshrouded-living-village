# Source, licences and retained notices

Living Village 1.1.0 includes the Festival controller, Festival Lights, four Festival content patches, Whisper, the 0.2.20 wardrobe conversation patch and 0.2.20 bed recovery. Original code is
offered under 0BSD and original documentation/artwork under CC0 1.0, with explicit
third-party exceptions. See [LICENSING.md](LICENSING.md).

| Component | Source and status |
| --- | --- |
| Whisper (`festival/mods/lv-whisper/`) | Original patch code under 0BSD. The eight files in `assets/` contain original suit artwork and its streaming tails, released under CC0 1.0. The player’s game supplies the avatar geometry, item templates, staff icon and animation graph. |
| Chair controller, arrangement model, original setup/recovery tools, tests and Guide | Original project software: 0BSD. Original Guide/documentation/artwork: CC0 1.0. These grants do not cover upstream or game property; the table identifies exceptions. |
| `native/vendor/emf_api.h` | EMF 0.6.24 and 0.6.25 C API, version 49. The retained `EMF-LICENSE.txt` is included beside it and beside the module. |
| Music resource reader and combined preparation program | Reader distributed under GPL-3.0-or-later, conservatively preserving Brabb3l/kfc-parser v0.2.0 reading research/logic and its full GPL text. Exact upstream commit and the dated music-only adaptation are recorded in `PROVENANCE.md`. Original independent files retain 0BSD; distribution of the combined setup program retains GPL-covered source and notices. The native runtime does not load/link this reader. |
| UI images and wardrobe table | Project artwork and numeric compatibility references for the pinned build. No game texture or model is included. |
| Dynamic NPC Dialogue | The optional module carries its own CC0 text and EMF header notice. |
| Compiler-package notices | `licenses/Zig-LICENSE.txt` and `licenses/Mingw-w64-COPYING.txt` retain the exact Zig 0.15.2 notice files used for the build. No compiler is bundled. |
| Game data and generated music | Not bundled. Preparation reads the player's installed game. Generated WAVs and extracted resources must stay private. |

The staff DLL checks two supported executable profiles and includes build-specific interface
facts, offsets and resident identifiers. The package contains no game executable,
decompiled function body, model, animation, instrument sample, note catalogue,
save file, reflection database or compiler.

The corresponding source package includes the original source used to build the mod, the
music setup source, the upstream GPL text, 0BSD/CC0 texts and retained notices.
Do not copy the reader into a permissive-only project while dropping its terms.
See the repository README for the tested framework configuration and known limits.
The retained notices match the pinned upstream [Zig license](https://github.com/ziglang/zig/blob/0.15.2/LICENSE)
and [mingw-w64 copying notice](https://github.com/ziglang/zig/blob/0.15.2/lib/libc/mingw/COPYING)
byte-for-byte. Package checks reject missing or changed copies. This is a concrete
notice-retention step. Any file-specific toolchain exceptions continue to apply
to their portions; the original-code grant does not override them. Keep source
and binary provenance records together for final distribution review.

