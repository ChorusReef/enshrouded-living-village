# Local music preparation: source and distribution record

Music reader adaptation dated November 16, 2026. Distributed with Living Village 1.0.

## Current distribution decision

The music-only reader `game-music-reader.cjs` is distributed conservatively under
GPL-3.0-or-later, preserving its KFC reading research/logic lineage. Upstream is
Brabb3l/kfc-parser v0.2.0, commit
`16708594d686b030d909f2d835b199d879ea9ad8`. The pinned checkout was inspected
without modifications; its workspace manifest and upstream manifest both name
GPL-3.0-or-later. The container layout, chunk reader and resource-size recovery
are the relevant upstream areas (`crates/kfc-base/src/container/`).

Modification record: the project produced a bounded, read-only JavaScript reader
for four music resource types and the supported game-data build, removing the
sibling checkout, reflection-cache and compiler requirements. That music-only
adaptation and its explicit distribution record are dated November 16, 2026.
Credit for upstream work remains with Brabb3l; project changes were directed by
Chorus Reef Productions with AI assistance. No claim is made to upstream or game ownership.

The full GPL text and the complete preferred reader/setup source are included.
The combined setup program retains GPL-covered source/notices; separately
original source files retain their 0BSD grant. Original documentation is CC0.
The native playback DLL does not load or link this JavaScript setup reader.
`LICENSING.md` and `NOTICES.md` in the package give the precise coverage.

This resolves the older pending reader-distribution decision recorded below
without changing the decoder or claiming a blanket permissive licence.

## Earlier investigation and reproducibility

The renderer uses the installed game's note events and lute samples. Generated
WAVs, resource blobs and extracted note catalogues are local game-derived data;
they are not files to distribute with the mod. The setup bundle contains source
tools, this record and the canonical Living Village Guide, not those outputs.

The earlier research renderer imported an in-house resource reader. The new
music path uses a narrow reader in this folder, with explicit layouts for the
checked game-data version. It does not import that sibling checkout, load its
reflection cache, run a content patcher or require its compiler. The decoder is
limited to the music resource types needed by this renderer.

Format research includes Brabb3l's
[kfc-parser v0.2.0](https://github.com/Brabb3l/kfc-parser/tree/v0.2.0).
The old research reader's comment labels that source MIT; the actual upstream
[v0.2.0 LICENSE](https://github.com/Brabb3l/kfc-parser/blob/v0.2.0/LICENSE)
is GPL version 3. Do not use the old comment as permission to relicense upstream
code. The November 13 candidate therefore made no blanket MIT claim and left
its reader licence review pending. The current decision above preserves the
GPL-covered reader and source obligations instead of relabelling that work.
No upstream parser executable or reflection database is bundled here.

The sampler/MIDI field offsets and resource type hashes are build-specific
format facts recorded in `game-music-reader.cjs`; they are not embedded sound or
song assets. The supported version is checked before decoding music. Changing
that version string alone is not sufficient support for a new game update.

Playback remains the already-tested Valory-only native runtime. These setup
changes do not add another musician, change her pose, or modify the installed
game/runtime. All fifteen rendered files were compared with the retained working
catalogue and matched byte-for-byte; the isolated source-only bundle reproduced
the same result. This functional check does not replace the release provenance
review.
