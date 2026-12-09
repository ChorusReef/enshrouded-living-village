# Reuse this work

Chorus Reef Productions makes our original software contributions available under **0BSD** and
our original Living Village Guide, documentation and project artwork under
**CC0 1.0**. No attribution, share-alike licence or publication of changes is
required by those grants. The included licence texts contain the full terms.
These grants cover only rights we control, not game assets or upstream work.

The source directories and notices below delimit the applicable terms.
The same teaching Guide is included in both the mod and source packages.

## Keep the music reader's upstream terms

The music-only JavaScript reader follows the KFC reading research/logic from
Brabb3l/kfc-parser v0.2.0, commit
`16708594d686b030d909f2d835b199d879ea9ad8`. Its upstream manifest specifies
GPL-3.0-or-later. We distribute `game-music-reader.cjs` conservatively under those
terms, with the full GPL text, upstream reference and modification record.
The older research comment calling upstream MIT was incorrect.

The music-preparation scripts import that reader. Distribute that combined setup
program with its GPL-covered source and notices. Our separately original source
files retain their 0BSD grant, so their original portions can also be reused
independently under that grant. Do not remove the reader's GPL terms by applying
0BSD to a directory containing it.

The native chair/music playback DLL does not load or link the JavaScript reader.
It reads locally prepared audio, so the optional setup program and the native
runtime are separate components. Both components' preferred source is included.
No upstream parser executable, game sound, song catalogue or reflection database
is included. Generated music stays on the player's own computer.

## Other retained material

- The EMF API header retains MIT terms
  and their original EMF notice. The framework binary is not bundled.
- Zig and mingw-w64 runtime/toolchain notices are retained verbatim. Those terms
  continue to cover their respective portions, rather than our original grant.
- Licence texts themselves retain their publishers' copying terms. CC0 does
  not relabel quoted upstream material, game screenshots, game names or assets.

## AI assistance

Chorus Reef Productions directed development and playtesting. OpenAI Codex and ChatGPT assisted
with programming, writing, investigation and documentation. This disclosure is
voluntary; our original-work licences do not require downstream attribution.

Original-code licence: `licenses/0BSD.txt`.
Original documentation/artwork: `licenses/CC0-1.0.txt`.
Music reader: `licenses/GPL-3.0-or-later.txt` and its adjacent `PROVENANCE.md`
(`music-setup/` in the binary package, `runtime/music/shared-source/` in source).
See `NOTICES.md` for dependencies.

Primary records: [upstream licence declaration](https://github.com/Brabb3l/kfc-parser/blob/16708594d686b030d909f2d835b199d879ea9ad8/Cargo.toml),
[0BSD text](https://opensource.org/license/0bsd),
[CC0 legal code](https://creativecommons.org/publicdomain/zero/1.0/legalcode.en).
