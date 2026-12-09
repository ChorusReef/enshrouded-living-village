# Source, licences and retained notices

This is the 0.2.19 distribution package. Original code is
offered under 0BSD and original documentation/artwork under CC0 1.0, with explicit
third-party exceptions. See `LICENSING.md` .

| Component | Source and status |
| --- | --- |
| Chair controller, arrangement model, original setup/recovery tools, tests and Guide | Original project software: 0BSD. Original Guide/documentation/artwork: CC0 1.0. These grants do not cover upstream or game property; the table identifies exceptions. |
| `native/vendor/emf_api.h` | EMF 0.6.24 C API, version 49. The retained `EMF-LICENSE.txt` is included beside it and beside the module. |
| Music resource reader and combined preparation program | Reader distributed under GPL-3.0-or-later, conservatively preserving Brabb3l/kfc-parser v0.2.0 reading research/logic and its full GPL text. Exact upstream commit and the dated music-only adaptation are recorded in `PROVENANCE.md`. Original independent files retain 0BSD; distribution of the combined setup program retains GPL-covered source and notices. The native runtime does not load/link this reader. |
| UI images and drawing script | Project UI artwork and source, kept separate from game assets. No game texture or model is included. |
| Compiler-package notices | `licenses/Zig-LICENSE.txt` and `licenses/Mingw-w64-COPYING.txt` retain the exact Zig 0.15.2 notice files used for the build. No compiler is bundled. |
| Game data and generated music | Not bundled. Preparation reads the player's installed game. Generated WAVs and extracted resources must stay private. |

The DLL is pinned to one game executable and includes build-specific interface
facts, offsets and resident identifiers. The package contains no game executable,
decompiled function body, model, animation, instrument sample, note catalogue,
save file, reflection database or compiler.

The corresponding source package includes the original source used to build the mod, the
music setup source, the upstream GPL text, 0BSD/CC0 texts and retained notices.
Do not copy the reader into a permissive-only project while dropping its terms.
See the repository README for the tested framework configuration and alpha limits.
The retained notices match the pinned upstream [Zig license](https://github.com/ziglang/zig/blob/0.15.2/LICENSE)
and [mingw-w64 copying notice](https://github.com/ziglang/zig/blob/0.15.2/lib/libc/mingw/COPYING)
byte-for-byte. Package checks reject missing or changed copies. This is a concrete
notice-retention step. Any file-specific toolchain exceptions continue to apply
to their portions; the original-code grant does not override them. Keep source
and binary provenance records together for final distribution review.

