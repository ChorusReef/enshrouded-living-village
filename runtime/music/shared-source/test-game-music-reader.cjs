// Artificial containers and buffers only. No real game, music output or speakers.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const zlib = require('node:zlib');
const assert = require('node:assert/strict');
const { GameMusicReader, TYPES, SUPPORTED_VERSION, parseHeader, guid, decodeMusic, decodeSample } = require('./game-music-reader.cjs');
const { parseArguments, validatePaths, validateWave } = require('./prepare-music.cjs');

const uuid = Buffer.from(Array.from({ length: 16 }, (_, i) => i));
const beforeGuid = Buffer.from(uuid);
assert.equal(guid(uuid, 0), '03020100-0504-0706-0809-0a0b0c0d0e0f');
assert(uuid.equals(beforeGuid), 'GUID parsing mutated its input');
assert.throws(() => guid(Buffer.alloc(15), 0));

function headerFor(rows, chunks, build = SUPPORTED_VERSION) {
  const version = Buffer.from(build + '\0');
  const keys = 144 + version.length, values = keys + rows.length * 32, chunksAt = values + rows.length * 8;
  const header = Buffer.alloc(chunksAt + chunks.length * 20);
  header.write('KFC4');version.copy(header, 144);
  for (const [index, offset, count] of [[0, 144, version.length], [10, keys, rows.length], [11, values, rows.length], [15, chunksAt, chunks.length]]) {
    const p = 16 + index * 8; header.writeUInt32LE(offset - p, p);header.writeUInt32LE(count, p + 4);
  }
  rows.forEach((row, i) => {
    uuid.copy(header, keys + i * 32);header.writeUInt32LE(row.hash, keys + i * 32 + 16);
    header.writeUInt32LE(row.offset, values + i * 8);header.writeUInt32LE(row.size, values + i * 8 + 4);
  });
  chunks.forEach((chunk, i) => {
    const p = chunksAt + i * 20;
    header.writeUInt32LE(chunk.offset, p);header.writeUInt32LE(chunk.compressed, p + 8);
    header.writeUInt32LE(chunk.start, p + 12);header.writeUInt32LE(chunk.length, p + 16);
  });
  return header;
}
const row = { hash: TYPES['keen::MidiSongCollection'].hash, offset: 4, size: 120 };
const payload = Buffer.concat([Buffer.alloc(4), Buffer.alloc(120, 0x15)]);
const compressed = [payload.subarray(0, 40), payload.subarray(40)].map(b => zlib.zstdCompressSync(b));
const chunks = [{ offset: 0, compressed: compressed[0].length, start: 0, length: 40 },
  { offset: compressed[0].length, compressed: compressed[1].length, start: 40, length: payload.length - 40 }];
const header = headerFor([row], chunks), originalHeader = Buffer.from(header);
assert.equal(parseHeader(header).resources.length, 1);
const current = '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z';
assert.equal(parseHeader(headerFor([row], chunks, current)).version, current);
assert.throws(() => parseHeader(headerFor([row], chunks, current.replace('315061Z', '315062Z'))), /Unsupported game data/);
assert(header.equals(originalHeader), 'Header parsing mutated its input');
for (const buffer of [Buffer.alloc(10), Buffer.from(header)]) {
  if (buffer.length > 144) buffer.write('future', 144);
  assert.throws(() => parseHeader(buffer));
}
for (const mutate of [
  b => b.writeUInt32LE(1000001, 16 + 10 * 8 + 4),
  b => b.writeUInt32LE(0, 16 + 11 * 8 + 4),
  b => b.writeUInt32LE(0x7fffffff, 16 + 10 * 8),
]) { const bad = Buffer.from(header);mutate(bad);assert.throws(() => parseHeader(bad)); }
assert.throws(() => parseHeader(headerFor([row, row], chunks)), /Ambiguous/);
assert.throws(() => parseHeader(headerFor([row], [chunks[0], { ...chunks[1], start: 20 }])), /Overlapping/);
assert.throws(() => parseHeader(headerFor([row], [{ ...chunks[0], length: 0 }])), /chunk size/);

const root = fs.mkdtempSync(path.join(os.tmpdir(), 'sof-music-reader-'));
const game = path.join(root, 'game');fs.mkdirSync(game);
const headerFile = path.join(game, 'enshrouded.kfc'), resourceFile = path.join(game, 'enshrouded.kfc_resources');
const alias = path.join(root, 'game-junction');
try {
  fs.writeFileSync(headerFile, header);fs.writeFileSync(resourceFile, Buffer.concat(compressed));
  const reader = new GameMusicReader(game), resource = reader.list('keen::MidiSongCollection')[0];
  assert(reader.raw(resource).equals(payload.subarray(4)), 'Resource did not cross chunk boundaries correctly');
  assert(reader.raw(resource).equals(payload.subarray(4)), 'Cached resource changed');
  assert.throws(() => reader.raw({ ...resource }), /Unknown resource/);
  assert.throws(() => reader.list('keen::NpcResource'), /Only supported music/);
  assert(fs.readFileSync(headerFile).equals(header));assert(fs.readFileSync(resourceFile).equals(Buffer.concat(compressed)));
  assert.throws(() => validatePaths(game, path.join(game, 'music')), /outside the game/);
  assert.throws(() => validatePaths(game, game), /already exists/);
  assert.throws(() => validatePaths(game, 'relative/music'), /absolute/);
  assert.throws(() => validatePaths(game, path.join(root, 'Steam', 'userdata', '123', '1203620', 'remote', 'music')), /Steam saved/);
  assert.equal(validatePaths(game, path.join(root, 'music')).output, path.join(fs.realpathSync(root), 'music'));
  fs.symlinkSync(game, alias, 'junction');
  assert.throws(() => validatePaths(game, path.join(alias, 'music')), /outside the game/);

  fs.writeFileSync(resourceFile, Buffer.alloc(1));
  assert.throws(() => new GameMusicReader(game), /Truncated resource/);
  const large = zlib.zstdCompressSync(Buffer.alloc(128));
  fs.writeFileSync(headerFile, headerFor([{ ...row, offset: 0, size: 1 }], [{ offset: 0, start: 0, length: 4, compressed: large.length }]));
  fs.writeFileSync(resourceFile, large);
  const bounded = new GameMusicReader(game);
  assert.throws(() => bounded.raw(bounded.resources[0]), /larger than|output|buffer|size/i, 'Zstandard expansion was not bounded');
} finally {
  // Remove only fixture paths explicitly created above; no recursive deletion.
  if (fs.existsSync(alias)) { assert.equal(fs.realpathSync(alias), fs.realpathSync(game));fs.rmdirSync(alias); }
  for (const file of [headerFile, resourceFile]) if (fs.existsSync(file)) fs.unlinkSync(file);
  fs.rmdirSync(game);fs.rmdirSync(root);
}

const midi = Buffer.alloc(76);
midi.writeInt32LE(20, 8);midi.writeUInt32LE(1, 12); // track at 28
midi.writeUInt32LE(500, 16);midi.writeInt32LE(52, 20);midi.writeUInt32LE(4, 24);midi.write('test', 72);
midi[44] = 0;midi[45] = 0; // Lute / Lead
midi.writeInt32LE(8, 48);midi.writeUInt32LE(2, 52); // events at 56
midi.writeUInt32LE(0, 56);midi[60] = 0;midi[61] = 9;midi[62] = 60;midi[63] = 90;
midi.writeUInt32LE(250, 64);midi[68] = 0;midi[69] = 8;midi[70] = 60;
const decoded = decodeMusic(TYPES['keen::MidiResource'].hash, midi);
assert.equal(decoded.debugName, 'test');assert.equal(decoded.tracks[0].instrument, 'Lute');assert.equal(decoded.tracks[0].role, 'Lead');
assert.deepEqual(decoded.tracks[0].events.map(e => e.timestamp), [0, 250]);
for (const mutate of [b => { b[6] = 3; }, b => { b[44] = 99; }, b => { b[45] = 99; },
  b => b.writeUInt32LE(100001, 52), b => b.writeInt32LE(-999, 48), b => b.writeUInt32LE(2000, 24)]) {
  const bad = Buffer.from(midi);mutate(bad);assert.throws(() => decodeMusic(TYPES['keen::MidiResource'].hash, bad));
}
assert.throws(() => decodeMusic(TYPES['keen::MidiResource'].hash, Buffer.alloc(27)));
assert.throws(() => decodeSample(Buffer.alloc(19), 0));
const sample = Buffer.alloc(20);sample[0] = 2;assert.throws(() => decodeSample(sample, 0));

assert.deepEqual(parseArguments(['--game', 'G', '--output', 'O']), { gameDirectory: 'G', output: 'O' });
assert(parseArguments(['--help']).help);
for (const args of [[], ['--output'], ['--game', '--output'], ['--wat', 'x'], ['--output', 'a', '--output', 'b']]) assert.throws(() => parseArguments(args));
const wave = Buffer.alloc(46);wave.write('RIFF');wave.writeUInt32LE(38, 4);wave.write('WAVEfmt ', 8);wave.writeUInt32LE(16, 16);
wave.writeUInt16LE(1, 20);wave.writeUInt16LE(1, 22);wave.writeUInt32LE(48000, 24);wave.writeUInt32LE(96000, 28);
wave.writeUInt16LE(2, 32);wave.writeUInt16LE(16, 34);wave.write('data', 36);wave.writeUInt32LE(2, 40);
assert.equal(validateWave(wave), 0); // one valid PCM frame, rounded duration
for (const mutate of [b => b.writeUInt16LE(2, 22), b => b.writeUInt32LE(44, 40), b => b.writeUInt32LE(44100, 24), b => b.writeUInt32LE(20, 4)]) {
  const bad = Buffer.from(wave);mutate(bad);assert.throws(() => validateWave(bad));
}
console.log('PASS: immutable GUID/header reads, version/table/type/range refusal, cross-chunk decode, bounded Zstandard, MIDI validation, output/junction protection, CLI and PCM validation; artificial data only');
