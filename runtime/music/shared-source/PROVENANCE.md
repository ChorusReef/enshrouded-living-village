# Local music preparation and distribution record

Music reader adaptation dated November 16, 2026. Distributed with Living Village 1.1.

## Current distribution decision

The music-only reader `game-music-reader.cjs` is distributed conservatively under
GPL-3.0-or-later, preserving its KFC reading research/logic lineage. Upstream is
Brabb3l/kfc-parser v0.2.0, commit
`16708594d686b030d909f2d835b199d879ea9ad8`. The pinned checkout was inspected
without modifications. Its workspace manifest and upstream manifest both name
GPL-3.0-or-later. The container layout, chunk reader and resource-size recovery
are the relevant upstream areas (`crates/kfc-base/src/container/`).

The project produced a bounded, read-only JavaScript reader
for four music resource types and the supported game-data layouts, removing the
sibling checkout, reflection-cache and compiler requirements. That music-only
adaptation and its explicit distribution record are dated November 16, 2026.
Credit for upstream work remains with Brabb3l. Project changes were directed by
Chorus Reef Productions with AI assistance. No claim is made to upstream or game ownership.

The full GPL text and the complete preferred reader/setup source are included.
The combined setup program retains GPL-covered source and notices.
The project’s original source files retain their 0BSD grant. Original documentation is CC0.
The native playback DLL does not load or link this JavaScript setup reader.
`LICENSING.md` and `NOTICES.md` in the package give the precise coverage.

This resolves the older pending reader-distribution decision recorded below
without changing the decoder or claiming a blanket permissive licence.

## Earlier investigation and reproducibility

For the first 15 catalogue entries, the renderer uses the installed game's note events and five instruments’ samples.
Keep generated WAVs, resource blobs and extracted note catalogues private.
The standalone setup bundle contains six JavaScript tools, this record and
licence notices. The full player download includes the Living Village Guide
and corresponding source separately.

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

The sampler and MIDI field offsets and resource type hashes in
`game-music-reader.cjs` describe the game’s data layout. The source includes
no embedded game audio or extracted scores. Before decoding, the reader checks the exact data
version against its supported list. Adding another version requires validating
the layout as well as updating that list.

On December 21, 2026 the distribution added the full Festival. The reader
decodes all seven sampler IDs. The renderer uses the lute and the four backing
instruments selected by the score. It prefers Back tracks and uses the first
playable matching part when a song lacks that role. Channel pressure and
modulation are omitted. On game data 1326332 all
75 files matched the earlier five-musician performance byte for byte.

## The Borrowed Stars

The sixteenth entry is an original project score. Its cue sheet and synthesis
follow the Python score from the project's animation study. The JavaScript
arrangement in `render-borrowed-stars.cjs` produces five 48 kHz mono parts
using oscillators, seeded noise, filtering and a synthesized room response.
The original stereo study used a different sample rate and noise generator.
No game resources, recordings, Python packages or web services are required
to synthesize this movement.

The installer now verifies and journals all 80 WAVs. Earlier journals retain
their original scope of 15 solo files or 75 band files. Setup checks the new
parts for exactly 60 seconds of audio each and verifies the digest of every
generated file before installing it.
