// Install/restore only the fixed local Festival files. Backups and a recovery journal
// follow the existing dialogue installer's design; no framework, DLL or save writes.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { DEFAULT_GAME, supportsVersion } = require('./game-music-reader.cjs');
const { validateWave } = require('./prepare-music.cjs');
const { leads: NAMES, backing } = require('./render-game-lute.cjs');
const stars = require('./render-borrowed-stars.cjs');
// Journal schemas describe the exact file set that was backed up. Never
// infer the old set from the currently installed version of the mod.
const LEGACY = Object.freeze([...NAMES, ...backing]);
const FULL = Object.freeze([...LEGACY, ...stars.names]);
const CATALOGUES = [null, NAMES, LEGACY, FULL];
const JOURNAL = '.only-staff-fans-music.json';
const HASH = /^[0-9a-f]{64}$/;
const hash = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const json = file => JSON.parse(fs.readFileSync(file, 'utf8').replace(/^\uFEFF/, ''));

function closed() {
  assert.equal(process.platform, 'win32', 'Music installation currently supports Windows');
  try {
    execFileSync('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command',
      '$ErrorActionPreference="Stop"; if(Get-CimInstance Win32_Process -Filter "Name=\'enshrouded.exe\' OR Name=\'enshrouded_server.exe\'"){throw "Enshrouded is running"}'],
    { windowsHide: true, stdio: 'pipe', timeout: 10000 });
  } catch (error) {
    throw new Error('Close Enshrouded and its server before changing mod files. The process check must succeed.', { cause: error });
  }
}
function regular(file) {
  if (!fs.existsSync(file)) return false;
  const stat = fs.lstatSync(file);
  assert(stat.isFile() && !stat.isSymbolicLink(), 'Linked or non-file music input refused');
  return true;
}
function checkedDirectory(directory, create = false) {
  if (!fs.existsSync(directory) && create) fs.mkdirSync(directory);
  const stat = fs.lstatSync(directory);
  assert(stat.isDirectory() && !stat.isSymbolicLink(), 'Linked or non-directory installation path refused');
  return fs.realpathSync(directory);
}
function target(gameDirectory) {
  assert(gameDirectory && path.isAbsolute(gameDirectory), 'Use an absolute Enshrouded folder');
  const game = fs.realpathSync(gameDirectory);
  let mod = game;
  for (const part of ['emf', 'mods', 'resident_controls']) mod = checkedDirectory(path.join(mod, part));
  assert(regular(path.join(mod, 'mod.json')), 'Install the resident_controls mod before its music');
  const metadata = json(path.join(mod, 'mod.json'));
  assert.equal(metadata.id, 'resident_controls', 'Not the Only Staff Fans resident-control module');
  const match = /^(\d+)\.(\d+)\.(\d+)$/.exec(metadata.version);
  assert(match && (+match[1] > 0 || +match[2] > 1 || (+match[2] === 1 && +match[3] >= 14)),
    'Music catalogue needs resident_controls 0.1.14 or later');
  assert(regular(path.join(mod, 'resident_controls.dll')), 'Resident-controls DLL is missing');
  const music = path.join(mod, 'music'), state = path.join(mod, JOURNAL), backups = path.join(mod, '.music-backups');
  if (fs.existsSync(music)) checkedDirectory(music);
  if (fs.existsSync(backups)) checkedDirectory(backups);
  if (fs.existsSync(state)) regular(state);
  return { game, mod, music, state, backups };
}
function currentHash(file) { return regular(file) ? hash(fs.readFileSync(file)) : null; }
function atomicWrite(file, bytes) {
  // Only a sibling temporary file is moved, never a computed directory tree.
  const parent = checkedDirectory(path.dirname(file));
  assert.equal(path.dirname(path.resolve(file)).toLowerCase(), parent.toLowerCase(), 'Noncanonical write target');
  const temporary = file + '.sof-write-' + crypto.randomBytes(8).toString('hex');
  fs.writeFileSync(temporary, bytes, { flag: 'wx' });
  try { fs.renameSync(temporary, file); }
  catch (error) {
    if (regular(temporary) && currentHash(temporary) === hash(bytes)) fs.unlinkSync(temporary);
    throw error;
  }
}
function saveState(t, record) { atomicWrite(t.state, Buffer.from(JSON.stringify(record, null, 2))); }
function loadState(t) {
  const record = json(t.state);
  assert([1, 2, 3].includes(record.version), 'Unknown music-install record version');
  assert(/^[0-9a-f]{24}$/.test(record.id), 'Invalid music-install record ID');
  assert(['Prepared', 'Installed', 'RecoveryNeeded', 'Restored'].includes(record.state), 'Invalid music-install state');
  const names = new Set(CATALOGUES[record.version]);
  assert(typeof record.createdMusicDirectory === 'boolean' && record.rows?.length === names.size, 'Invalid music-install record');
  for (const row of record.rows) {
    assert(names.delete(row.name) && HASH.test(row.after) && (row.before === null || HASH.test(row.before)),
      'Invalid or repeated journal music file');
  }
  return record;
}
function sourceSongs(source) {
  assert(source && path.isAbsolute(source), 'Use an absolute prepared-music folder');
  checkedDirectory(source);
  assert(regular(path.join(source, 'setup.private.json')) && regular(path.join(source, 'catalogue.private.json')),
    'Run the music preparation tool first');
  const receipt = json(path.join(source, 'setup.private.json'));
  assert.equal(receipt.complete, true, 'Music preparation is incomplete');
  const metadata = json(path.join(source, 'catalogue.private.json'));
  assert(supportsVersion(metadata.gameVersion), 'Prepared music uses an unsupported game data version');
  assert(Array.isArray(metadata.songs) && [15, 16].includes(metadata.songs.length), 'Incomplete music catalogue');
  const extended = metadata.songs.length === 16;
  if (extended || receipt.songs !== undefined)
    assert.equal(receipt.songs, metadata.songs.length, 'Music receipt does not match the catalogue');
  const band = metadata.backing !== undefined || receipt.backingFiles !== undefined;
  assert(!extended || band, 'Incomplete Festival backing tracks');
  if (band) {
    const count = extended ? FULL.length - 16 : backing.length;
    assert.equal(receipt.backingFiles, count, 'Incomplete Festival receipt');
    assert(Array.isArray(metadata.backing) && metadata.backing.length === count, 'Incomplete Festival backing tracks');
  }
  const names = new Set(extended ? FULL : band ? LEGACY : NAMES);
  return [...metadata.songs, ...(metadata.backing ?? [])].map((song, i) => {
    assert(names.delete(song.file) && HASH.test(song.sha256), 'Unexpected/repeated prepared tune');
    assert.equal(NAMES.includes(song.file) || song.file === stars.names[0], i < metadata.songs.length,
      'Prepared lead and backing tracks do not match');
    const file = path.join(source, song.file);assert(regular(file), 'Prepared tune missing');
    assert(fs.statSync(file).size <= 44 + 60 * 96000, 'Prepared tune is too large');
    const bytes = fs.readFileSync(file);
    assert.equal(hash(bytes), song.sha256, 'Prepared tune hash mismatch');
    assert.equal(validateWave(bytes), song.durationMs, 'Prepared tune duration mismatch');
    if (stars.names.includes(song.file))
      assert.equal(bytes.length, 44 + 96 * stars.durationMs, 'Expected the full synthesized song');
    return { name: song.file, bytes, after: song.sha256 };
  });
}
function restoreRecord(t, record, processGuard) {
  processGuard();
  const backup = checkedDirectory(path.join(t.backups, record.id));
  assert(regular(path.join(backup, 'prepared.json')), 'Music recovery snapshot is missing');
  const prepared = json(path.join(backup, 'prepared.json'));
  assert(prepared.version === record.version && prepared.id === record.id &&
    prepared.createdMusicDirectory === record.createdMusicDirectory && prepared.rows?.length === record.rows.length &&
    record.rows.every(row => prepared.rows.some(old => old.name === row.name && old.before === row.before && old.after === row.after)),
  'Music journal differs from its original recovery snapshot');
  // Check every prerequisite before restoring any file. A player edit is preserved.
  for (const row of record.rows) {
    const current = currentHash(path.join(t.music, row.name));
    assert(current === row.before || current === row.after, 'Music changed since installation; preserving it for review');
    if (row.before !== null) assert.equal(currentHash(path.join(backup, row.name)), row.before, 'Music backup changed');
  }
  record.state = 'RecoveryNeeded';saveState(t, record);
  for (const row of record.rows) {
    const file = path.join(t.music, row.name);
    const current = currentHash(file);if (current === row.before) continue;
    assert.equal(current, row.after, 'Music changed during restoration; preserving the new edit');
    if (row.before === null) {
      // Only a fixed, hash-verified file added by this installation is removed.
      assert(FULL.includes(path.basename(file)) && path.dirname(file) === t.music);
      assert.equal(currentHash(file), row.after);fs.unlinkSync(file);
    } else atomicWrite(file, fs.readFileSync(path.join(backup, row.name)));
  }
  for (const row of record.rows) assert.equal(currentHash(path.join(t.music, row.name)), row.before, 'Music restore did not verify');
  if (record.createdMusicDirectory && fs.existsSync(t.music) && fs.readdirSync(t.music).length === 0) fs.rmdirSync(t.music);
  record.state = 'Restored';record.restoredUtc = new Date().toISOString();saveState(t, record);
  return { state: 'Restored', files: record.rows.length, backupsRetained: true };
}
function installMusic(options, processGuard = closed, afterWrite = () => {}) {
  processGuard();
  const t = target(options.gameDirectory), songs = sourceSongs(options.source);
  if (fs.existsSync(t.state)) {
    const old = loadState(t);
    if (old.state === 'Installed') {
      assert(songs.length === old.rows.length && songs.every(song => old.rows.some(row => row.name === song.name && row.after === song.after) &&
        currentHash(path.join(t.music, song.name)) === song.after), 'Music already managed; restore it before replacing it');
      return { state: 'Already installed', files: songs.length };
    }
    assert.equal(old.state, 'Restored', 'Previous music installation needs recovery; run restore first');
  }
  checkedDirectory(t.backups, true);
  const id = crypto.randomBytes(12).toString('hex'), backup = path.join(t.backups, id);
  checkedDirectory(backup, true);
  const version = CATALOGUES.findIndex(files => files && files.length === songs.length);
  assert(version > 0, 'Unknown music catalogue size');
  const record = { version, id, state: 'Prepared', createdUtc: new Date().toISOString(),
    createdMusicDirectory: !fs.existsSync(t.music), rows: songs.map(song => ({ name: song.name,
      before: currentHash(path.join(t.music, song.name)), after: song.after })) };
  for (const row of record.rows) if (row.before !== null) {
    fs.copyFileSync(path.join(t.music, row.name), path.join(backup, row.name), fs.constants.COPYFILE_EXCL);
    assert.equal(currentHash(path.join(backup, row.name)), row.before, 'Previous music backup failed');
  }
  fs.writeFileSync(path.join(backup, 'prepared.json'), JSON.stringify(record, null, 2), { flag: 'wx' });
  saveState(t, record);
  processGuard();
  for (const row of record.rows) assert.equal(currentHash(path.join(t.music, row.name)), row.before, 'Music changed during preparation');
  checkedDirectory(t.music, true);
  try {
    for (let i = 0; i < songs.length; i++) {
      const song = songs[i], row = record.rows[i];
      assert.equal(currentHash(path.join(t.music, song.name)), row.before, 'Music changed during installation');
      atomicWrite(path.join(t.music, song.name), song.bytes);
      assert.equal(currentHash(path.join(t.music, song.name)), song.after, 'Installed music did not verify');
      afterWrite(i, t, record); // fault-injection seam; no command-line bypass
    }
    record.state = 'Installed';record.installedUtc = new Date().toISOString();saveState(t, record);
    return { state: 'Installed', files: songs.length, previousMusicBackedUp: record.rows.some(row => row.before !== null) };
  } catch (error) {
    try { restoreRecord(t, record, processGuard); }
    catch (recoveryError) { error.message += `; recovery pending: ${recoveryError.message}`; }
    throw error;
  }
}
function restoreMusic(options, processGuard = closed) {
  processGuard();const t = target(options.gameDirectory);
  assert(fs.existsSync(t.state), 'No managed music installation to restore');
  const record = loadState(t);
  if (record.state === 'Restored') return { state: 'Already restored', files: record.rows.length };
  return restoreRecord(t, record, processGuard);
}
function parseArguments(args) {
  if (args.length === 1 && args[0] === '--help') return { help: true };
  const action = args[0], options = { gameDirectory: DEFAULT_GAME };
  assert(['install', 'restore', 'status'].includes(action), 'Choose install, restore or status; see --help');
  const seen = new Set();
  for (let i = 1; i < args.length; i += 2) {
    const flag = args[i], value = args[i + 1];
    assert(['--game', '--source'].includes(flag) && !seen.has(flag) && value && !value.startsWith('--'), 'Invalid music-install arguments');
    seen.add(flag);options[flag === '--game' ? 'gameDirectory' : 'source'] = value;
  }
  assert(action === 'install' ? !!options.source : !options.source, '--source is required only for install');
  return { action, options };
}
function main() {
  const parsed = parseArguments(process.argv.slice(2));
  if (parsed.help) {
    console.log('With Enshrouded closed:\n' +
      'node install-music.cjs install --game "<game folder>" --source "<prepared music folder>"\n' +
      'node install-music.cjs restore --game "<game folder>"\n' +
      'node install-music.cjs status --game "<game folder>"\n\n' +
      'Installation preserves previous tunes. Restore refuses changed music and retains backups.\n' +
      'For a managed upgrade, prepare all 80 files in a new folder. Restore the old set, then install the new one.');return;
  }
  const { action, options } = parsed;
  const result = action === 'install' ? installMusic(options) : action === 'restore' ? restoreMusic(options) : (() => {
    const t = target(options.gameDirectory);
    if (!fs.existsSync(t.state)) return { state: 'Not managed by this installer' };
    const record = loadState(t);
    return { state: record.state, files: record.rows.length };
  })();
  console.log(JSON.stringify(result, null, 2));
}
module.exports = { installMusic, restoreMusic, parseArguments, closed, installationTarget: target, NAMES, JOURNAL };
if (require.main === module) {
  try { main(); } catch (error) {
    const firstLine = error.message.split('\n')[0], recovery = /recovery pending: ([^\n]+)/.exec(error.message);
    console.error(`Music installation stopped: ${firstLine}${recovery ? '; recovery pending: ' + recovery[1] : ''}`);
    process.exitCode = 1;
  }
}
