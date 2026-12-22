// Player-facing local preparation. Read game data; write only a new private folder.
// Never installs a mod, plays audio, patches game data or needs a compiler/cache.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { DEFAULT_GAME } = require('./game-music-reader.cjs');
const { renderCatalogue, leads, backing } = require('./render-game-lute.cjs');
const stars = require('./render-borrowed-stars.cjs');

function resolvedDestination(destination) {
  let existing = destination;
  const missing = [];
  while (!fs.existsSync(existing)) {
    missing.unshift(path.basename(existing));
    const parent = path.dirname(existing);
    assert(parent !== existing, 'Output has no existing parent folder');
    existing = parent;
  }
  return path.join(fs.realpathSync(existing), ...missing);
}
function within(file, directory) {
  const relative = path.relative(directory.toLowerCase(), file.toLowerCase());
  return relative === '' || (!path.isAbsolute(relative) && relative !== '..' && !relative.startsWith('..' + path.sep));
}
function validatePaths(gameDirectory, output) {
  assert(path.isAbsolute(gameDirectory) && path.isAbsolute(output), 'Use absolute game and output folder paths');
  const game = fs.realpathSync(gameDirectory);
  const destination = resolvedDestination(path.resolve(output));
  assert(!fs.existsSync(destination), 'Output already exists; choose a new folder to preserve the previous music');
  assert(!within(destination, game), 'Choose an output folder outside the game');
  const localSaves = resolvedDestination(path.join(os.homedir(), 'Saved Games', 'keen games', 'Enshrouded'));
  assert(!within(destination, localSaves), 'Choose an output folder outside your saved games');
  assert(!/(?:^|[\\/])userdata[\\/][^\\/]+[\\/]1203620(?:[\\/]|$)/i.test(destination),
    'Choose an output folder outside Steam saved-game data');
  return { gameDirectory: game, output: destination };
}
function validateWave(buffer) {
  assert(buffer.length >= 44 && buffer.toString('ascii', 0, 4) === 'RIFF' &&
    buffer.toString('ascii', 8, 16) === 'WAVEfmt ' && buffer.toString('ascii', 36, 40) === 'data',
  'Invalid prepared WAV header');
  assert.equal(buffer.readUInt32LE(4) + 8, buffer.length, 'Invalid WAV file length');
  assert.equal(buffer.readUInt32LE(16), 16, 'Expected plain PCM header');
  assert.equal(buffer.readUInt16LE(20), 1, 'Expected PCM audio');
  assert.equal(buffer.readUInt16LE(22), 1, 'Expected mono lute audio');
  assert.equal(buffer.readUInt32LE(24), 48000, 'Expected 48 kHz lute audio');
  assert.equal(buffer.readUInt32LE(28), 96000, 'Invalid PCM byte rate');
  assert.equal(buffer.readUInt16LE(32), 2, 'Invalid PCM frame size');
  assert.equal(buffer.readUInt16LE(34), 16, 'Expected 16-bit PCM');
  const bytes = buffer.readUInt32LE(40);
  assert(bytes > 0 && bytes % 2 === 0 && bytes === buffer.length - 44 && bytes <= 60 * 96000,
    'Invalid PCM duration or length');
  return Math.round(bytes / 96);
}
function prepareMusic(options) {
  const paths = validatePaths(options.gameDirectory, options.output);
  const result = renderCatalogue(paths.output, { gameDirectory: paths.gameDirectory });
  const metadata = JSON.parse(fs.readFileSync(path.join(paths.output, 'catalogue.private.json'), 'utf8'));
  assert.equal(metadata.songs.length, leads.length + 1, 'Incomplete music catalogue');
  assert.equal(metadata.backing.length, backing.length + stars.names.length - 1, 'Incomplete band');
  const expected = new Set([...leads, ...backing, ...stars.names]);
  for (const song of [...metadata.songs, ...metadata.backing]) {
    assert(expected.delete(song.file), 'Unexpected or repeated prepared filename');
    const buffer = fs.readFileSync(path.join(paths.output, song.file));
    assert.equal(validateWave(buffer), song.durationMs, 'Prepared duration mismatch');
    if (stars.names.includes(song.file)) assert.equal(buffer.length, 44 + 96 * stars.durationMs, 'Expected the full synthesized song');
    assert.equal(crypto.createHash('sha256').update(buffer).digest('hex'), song.sha256, 'Prepared audio hash mismatch');
  }
  assert.equal(expected.size, 0, 'Missing prepared tunes');
  const receipt = { ...result, backingFiles: metadata.backing.length, complete: true, requiresReflectionCache: false, requiresCompiler: false,
    generatedGameAudioPrivate: true, createdUtc: new Date().toISOString() };
  fs.writeFileSync(path.join(paths.output, 'setup.private.json'), JSON.stringify(receipt, null, 2), { flag: 'wx' });
  return receipt;
}
function parseArguments(args) {
  if (args.length === 1 && args[0] === '--help') return { help: true };
  const options = { gameDirectory: DEFAULT_GAME };
  const seen = new Set();
  for (let i = 0; i < args.length; i += 2) {
    const flag = args[i], value = args[i + 1];
    assert((flag === '--game' || flag === '--output') && !seen.has(flag) && value && !value.startsWith('--'),
      'Use --game <game-folder> and --output <new-private-folder>; see --help');
    seen.add(flag); options[flag === '--game' ? 'gameDirectory' : 'output'] = value;
  }
  assert(options.output, 'Choose a new output folder with --output; see --help');
  return options;
}
function main(args = process.argv.slice(2)) {
  const options = parseArguments(args);
  if (options.help) {
    console.log('Prepare the 15 game tunes and synthesize The Borrowed Stars locally.\n\n' +
      'node prepare-music.cjs --game "<Enshrouded folder>" --output "<new private folder>"\n\n' +
      'Requires Node.js with Zstandard support (tested with Node 24.22.1).\n' +
      'Choose a new output folder outside the game and saves. Keep generated music on your computer.\n' +
      'The generated folder can later be installed as the resident_controls/music folder.');
    return;
  }
  console.log('Preparing the band and synthesizing The Borrowed Stars. This can take several minutes.');
  const result = prepareMusic(options);
  console.log(`Prepared ${result.songs} songs and ${result.backingFiles} backing parts in ${result.output}\nValidated all 80 files. Keep this generated music private.`);
}
module.exports = { prepareMusic, validatePaths, validateWave, parseArguments };
if (require.main === module) {
  try { main(); } catch (error) { console.error(`Music setup stopped: ${error.message}`); process.exitCode = 1; }
}
