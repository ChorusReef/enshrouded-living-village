// Read-only, music-only KFC4 reader for the explicitly supported game data build.
// Fixed field layouts replace the private reflection-cache dependency.
// Format research: Brabb3l/kfc-parser v0.2.0; see PROVENANCE.md before distribution.
const fs = require('node:fs');
const path = require('node:path');
const zlib = require('node:zlib');
const assert = require('node:assert/strict');

const SUPPORTED_VERSION = '1287369|^/game38/branches/release_1.0|2026-11-04T11:17:54.051725Z';
const supportsVersion = version => version === SUPPORTED_VERSION ||
  version === '1326332|^/game38/branches/release_1.0|2026-12-15T11:32:45.315061Z' ||
  version === '1317040|^/game38/branches/release_1.0|2026-12-02T16:26:28.209992Z' ||
  version === '1314962|^/game38/branches/release_1.0|2026-12-01T14:55:24.056177Z';
const DEFAULT_GAME = 'C:/Program Files (x86)/Steam/steamapps/common/Enshrouded';
const TYPES = Object.freeze({
  'keen::MidiSongCollection': { hash: 176063118, size: 120 },
  'keen::MidiSongResource': { hash: 3871003886, size: 48 },
  'keen::MidiResource': { hash: 3821060259, size: 28 },
  'keen::SamplerInstrumentResource': { hash: 3609986743, size: 32 },
});
const INSTRUMENTS = ['None', 'Lute', 'Flute', 'Harp', 'DounDoun', 'Hangdrum'];
const SAMPLES = ['Lute', 'LuteChord', 'Flute', 'Harp', 'DounDoun', 'Tambourin', 'Hangdrum'];
const ROLES = ['Lead', 'Chord', 'Back'];
const MAX_CHUNK = 64 * 1024 * 1024;
const MAX_RESOURCE = 64 * 1024 * 1024;

function bounds(buffer, offset, length, label) {
  assert(Buffer.isBuffer(buffer) && Number.isSafeInteger(offset) && Number.isSafeInteger(length) &&
    offset >= 0 && length >= 0 && offset <= buffer.length && length <= buffer.length - offset,
  `Invalid ${label} bounds`);
}
function guid(buffer, offset) {
  bounds(buffer, offset, 16, 'GUID');
  const hex = buffer.subarray(offset, offset + 16).toString('hex');
  const reverse = (start, end) => Buffer.from(buffer.subarray(offset + start, offset + end)).reverse().toString('hex');
  // Reverse copies only; GUID decoding must not mutate a shared resource buffer.
  return `${reverse(0, 4)}-${reverse(4, 6)}-${reverse(6, 8)}-${hex.slice(16, 20)}-${hex.slice(20)}`;
}
function arrayRange(buffer, offset, stride, limit, label) {
  bounds(buffer, offset, 8, label);
  const count = buffer.readUInt32LE(offset + 4);
  assert(count <= limit, `${label} is too large`);
  const start = offset + buffer.readInt32LE(offset);
  if (count) bounds(buffer, start, count * stride, label);
  return { start, count };
}
function stringAt(buffer, offset) {
  const { start, count } = arrayRange(buffer, offset, 1, 1024, 'music string');
  return count ? buffer.toString('utf8', start, start + count).replace(/\0$/, '') : '';
}
function enumAt(buffer, offset, values, label) {
  bounds(buffer, offset, 1, label);
  const value = values[buffer[offset]];
  assert(value !== undefined, `Unknown ${label}`);
  return value;
}
function decodeSample(buffer, offset) {
  bounds(buffer, offset, 20, 'sampler descriptor');
  assert(buffer[offset] <= 1, 'Invalid pitched flag');
  return {
    isPitched: buffer[offset] !== 0, tuning: buffer.readFloatLE(offset + 4),
    minNote: buffer[offset + 8], maxNote: buffer[offset + 9],
    minVelocity: buffer[offset + 10], maxVelocity: buffer[offset + 11],
    sampleOffset: buffer.readUInt32LE(offset + 12), sampleLength: buffer.readUInt32LE(offset + 16),
  };
}
function decodeMusic(hash, buffer) {
  const type = Object.values(TYPES).find(t => t.hash === hash);
  assert(type, 'Unsupported music resource type');
  bounds(buffer, 0, type.size, 'music resource');
  if (hash === TYPES['keen::MidiSongCollection'].hash) {
    const songs = arrayRange(buffer, 0, 16, 64, 'song collection');
    return { songCollection: Array.from({ length: songs.count }, (_, i) => guid(buffer, songs.start + 16 * i)),
      sampleCollection: Object.fromEntries(SAMPLES.map((name, i) => ['samples' + name, guid(buffer, 8 + 16 * i)])) };
  }
  if (hash === TYPES['keen::MidiSongResource'].hash) {
    return { midiSong: guid(buffer, 16), defaultForInstrument: enumAt(buffer, 44, INSTRUMENTS, 'default instrument') };
  }
  assert(hash === TYPES['keen::MidiResource'].hash, 'Read sampler data through the bounded sampler decoder');
  assert(buffer[6] <= 1, 'Invalid SMPTE flag');
  const tracks = arrayRange(buffer, 8, 28, 64, 'MIDI tracks');
  return { isSMPTE: buffer[6] !== 0, songDurationMS: buffer.readUInt32LE(16), debugName: stringAt(buffer, 20),
    tracks: Array.from({ length: tracks.count }, (_, i) => {
      const p = tracks.start + i * 28;
      const events = arrayRange(buffer, p + 20, 8, 100000, 'MIDI events');
      return { name: stringAt(buffer, p), instrumentName: stringAt(buffer, p + 8),
        instrument: enumAt(buffer, p + 16, SAMPLES, 'track instrument'), role: enumAt(buffer, p + 17, ROLES, 'track role'),
        events: Array.from({ length: events.count }, (_, j) => {
          const at = events.start + j * 8;
          return { timestamp: buffer.readUInt32LE(at), eventType: buffer[at + 4], subType: buffer[at + 5],
            param1: buffer[at + 6], param2: buffer[at + 7] };
        }) };
    }) };
}
function parseHeader(buffer) {
  bounds(buffer, 0, 144, 'KFC header');
  assert.equal(buffer.toString('ascii', 0, 4), 'KFC4', 'Unsupported KFC header');
  const table = (index, stride, limit) => {
    const field = 16 + index * 8;
    const offset = field + buffer.readUInt32LE(field), count = buffer.readUInt32LE(field + 4);
    assert(count <= limit, 'KFC table is too large');
    bounds(buffer, offset, count * stride, 'KFC table');
    return { offset, count };
  };
  const version = table(0, 1, 256);
  const build = buffer.toString('utf8', version.offset, version.offset + version.count).replace(/\0+$/, '');
  assert(supportsVersion(build), 'Unsupported game data build; music setup needs an updated decoder');
  const keys = table(10, 32, 1000000), values = table(11, 8, 1000000), chunkTable = table(15, 20, 65536);
  assert.equal(keys.count, values.count, 'Mismatched KFC resource tables');
  assert(chunkTable.count > 0, 'Missing resource chunks');
  const chunks = Array.from({ length: chunkTable.count }, (_, i) => {
    const at = chunkTable.offset + i * 20;
    const chunk = { offset: buffer.readUInt32LE(at), compressed: buffer.readUInt32LE(at + 8),
      start: buffer.readUInt32LE(at + 12), length: buffer.readUInt32LE(at + 16) };
    assert(chunk.compressed > 0 && chunk.compressed <= MAX_CHUNK && chunk.length > 0 && chunk.length <= MAX_CHUNK,
      'Unsupported resource chunk size');
    return chunk;
  });
  const ordered = [...chunks].sort((a, b) => a.start - b.start);
  for (let i = 1; i < ordered.length; i++) assert(ordered[i].start >= ordered[i - 1].start + ordered[i - 1].length,
    'Overlapping resource chunks');
  const rows = Array.from({ length: keys.count }, (_, i) => {
    const key = keys.offset + i * 32, value = values.offset + i * 8;
    return { guid: guid(buffer, key), hash: buffer.readUInt32LE(key + 16),
      offset: buffer.readUInt32LE(value), size: buffer.readUInt32LE(value + 4) };
  });
  // Preserve the prior reader's checked recovery of size values truncated at 24 bits.
  const starts = [...new Set(rows.map(r => r.offset))].sort((a, b) => a - b);
  const end = Math.max(...chunks.map(c => c.start + c.length));
  const next = new Map(starts.map((start, i) => [start, starts[i + 1] ?? end]));
  const musicHashes = new Set(Object.values(TYPES).map(t => t.hash));
  const resources = rows.filter(r => musicHashes.has(r.hash));
  const identities = new Set();
  for (const resource of resources) {
    const gap = next.get(resource.offset) - resource.offset - resource.size;
    if (gap >= 0x1000000 && gap % 0x1000000 < 16) resource.size += Math.floor(gap / 0x1000000) * 0x1000000;
    assert(resource.size > 0 && resource.size <= MAX_RESOURCE && resource.offset + resource.size <= end,
      'Invalid music resource range');
    const identity = `${resource.hash}:${resource.guid}`;
    assert(!identities.has(identity), 'Ambiguous music resource identity');
    identities.add(identity);
  }
  return { version: build, chunks: ordered, resources };
}

class GameMusicReader {
  constructor(directory = DEFAULT_GAME) {
    assert(path.isAbsolute(directory), 'Pass an absolute Enshrouded game folder');
    assert.equal(typeof zlib.zstdDecompressSync, 'function', 'Music setup requires Node.js with Zstandard support');
    this.directory = fs.realpathSync(directory);
    const header = path.join(this.directory, 'enshrouded.kfc');
    const headerSize = fs.statSync(header).size;
    assert(headerSize >= 144 && headerSize <= 128 * 1024 * 1024, 'Unsupported KFC header size');
    Object.assign(this, parseHeader(fs.readFileSync(header)));
    this.resourceFile = path.join(this.directory, 'enshrouded.kfc_resources');
    const size = fs.statSync(this.resourceFile).size;
    for (const chunk of this.chunks) assert(chunk.offset + chunk.compressed <= size, 'Truncated resource file');
    this.chunkCache = new Map();
  }
  list(name) {
    assert(TYPES[name], 'Only supported music resource types can be read');
    return this.resources.filter(row => row.hash === TYPES[name].hash);
  }
  raw(resource) {
    assert(this.resources.includes(resource), 'Unknown resource descriptor');
    const parts = []; let offset = resource.offset, remaining = resource.size;
    for (const chunk of this.chunks) {
      if (!remaining) break;
      if (offset < chunk.start || offset >= chunk.start + chunk.length) continue;
      if (!this.chunkCache.has(chunk.start)) {
        const fd = fs.openSync(this.resourceFile, 'r');
        let compressed;
        try {
          compressed = Buffer.alloc(chunk.compressed);
          assert.equal(fs.readSync(fd, compressed, 0, compressed.length, chunk.offset), compressed.length, 'Short resource read');
        } finally { fs.closeSync(fd); }
        const raw = zlib.zstdDecompressSync(compressed, { maxOutputLength: chunk.length });
        assert.equal(raw.length, chunk.length, 'Resource chunk size mismatch');
        // Bound retained decompressed data; no need to cache the whole resource file.
        if (this.chunkCache.size >= 4) this.chunkCache.delete(this.chunkCache.keys().next().value);
        this.chunkCache.set(chunk.start, raw);
      }
      const length = Math.min(remaining, chunk.start + chunk.length - offset);
      parts.push(this.chunkCache.get(chunk.start).subarray(offset - chunk.start, offset - chunk.start + length));
      remaining -= length; offset += length;
    }
    assert.equal(remaining, 0, 'Incomplete music resource');
    return Buffer.concat(parts);
  }
  read(resource) { return decodeMusic(resource.hash, this.raw(resource)); }
}

module.exports = { GameMusicReader, DEFAULT_GAME, SUPPORTED_VERSION, supportsVersion, TYPES, bounds, decodeSample, decodeMusic, parseHeader, guid };
