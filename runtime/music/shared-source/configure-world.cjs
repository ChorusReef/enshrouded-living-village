// Explicit Local-world setup. Reads a save header; writes only this mod's setup.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { execFileSync } = require('node:child_process');
const { DEFAULT_GAME } = require('./game-music-reader.cjs');
const { closed, installationTarget } = require('./install-music.cjs');
const sha = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const ID = /^(?!0{32}$)[0-9a-f]{32}$/;

function savedGamesDirectory() {
  assert.equal(process.platform, 'win32', 'World setup currently supports Windows Local saves');
  // Shell folder metadata, not UI input. This follows relocated Known Folders too.
  const script = '[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false);' +
    '$shell=New-Object -ComObject Shell.Application;$folder=$shell.NameSpace("shell:SavedGames");' +
    'if(!$folder){throw "Saved Games folder unavailable"};[Console]::Write($folder.Self.Path)';
  const folder = execFileSync('powershell.exe', ['-NoProfile', '-NonInteractive', '-STA', '-Command', script],
    { encoding: 'utf8', windowsHide: true, timeout: 10000 }).trim();
  assert(path.isAbsolute(folder), 'Windows did not return an absolute Saved Games folder');
  return fs.realpathSync(folder);
}
function checkedDirectory(directory, create = false) {
  if (!fs.existsSync(directory) && create) fs.mkdirSync(directory);
  const stat = fs.lstatSync(directory);
  assert(stat.isDirectory() && !stat.isSymbolicLink(), 'Linked/non-directory world setup path refused');
  return fs.realpathSync(directory);
}
function readFile(file) {
  const stat = fs.lstatSync(file);assert(stat.isFile() && !stat.isSymbolicLink(), 'Linked/non-file world setup input refused');
  assert(stat.size <= 4 * 1024 * 1024, 'World configuration input is too large');
  return fs.readFileSync(file);
}
function parseIni(bytes) {
  if (!bytes) return new Map();
  assert(bytes.length <= 262144, 'World setup file is too large');
  const text = bytes[0] === 0xff && bytes[1] === 0xfe ? bytes.subarray(2).toString('utf16le') : bytes.toString('utf8').replace(/^\uFEFF/, '');
  const sections = new Map();let section;
  for (const line of text.split(/\r?\n/)) {
    const trimmed = line.trim();if (!trimmed || trimmed.startsWith(';') || trimmed.startsWith('#')) continue;
    const heading = /^\[(OnlyStaffFans|local([1-9][0-9]{0,2}))\]$/.exec(trimmed);
    if (heading) {
      assert(!sections.has(heading[1]) && (!heading[2] || +heading[2] <= 255), 'Repeated/invalid world section');
      section = new Map();sections.set(heading[1], section);continue;
    }
    const field = /^(version|identity|name)=(.*)$/.exec(trimmed);
    assert(section && field && !section.has(field[1]), 'Unknown or repeated world setup field');
    section.set(field[1], field[2]);
  }
  assert.equal(sections.get('OnlyStaffFans')?.get('version'), '1', 'Unsupported world setup version');
  assert.equal(sections.get('OnlyStaffFans').size, 1, 'Unexpected setup metadata');
  const worlds = new Map();
  for (const [name, fields] of sections) if (name !== 'OnlyStaffFans') {
    assert(fields.size === 2 && ID.test(fields.get('identity')) && fields.has('name'), 'Invalid configured world');
    worlds.set(+name.slice(5), { identity: fields.get('identity'), name: fields.get('name') });
  }
  return worlds;
}
function encodeIni(worlds) {
  let text = '; Only Staff Fans: explicitly configured Local worlds. No automatic recall.\r\n[OnlyStaffFans]\r\nversion=1\r\n';
  for (const [slot, world] of [...worlds].sort((a, b) => a[0] - b[0])) {
    assert(Number.isInteger(slot) && slot >= 1 && slot <= 255 && ID.test(world.identity), 'Invalid configured world');
    assert(typeof world.name === 'string' && !/[\x00-\x1f\x7f"]/.test(world.name) && Buffer.byteLength(world.name, 'utf8') <= 95,
      'Use a short plain world label without quotes or line breaks');
    text += `\r\n[local${slot}]\r\nidentity=${world.identity}\r\nname=${world.name}\r\n`;
  }
  return Buffer.concat([Buffer.from([0xff, 0xfe]), Buffer.from(text, 'utf16le')]);
}
function saveIdentity(savedGames, slot) {
  assert(Number.isInteger(slot) && slot >= 1 && slot <= 255, 'Choose a Local slot from 1 to 255');
  const file = path.join(savedGames, 'keen games', 'Enshrouded', 'default', `world${slot - 1}.ksd`);
  const stat = fs.statSync(file);assert(stat.isFile() && stat.size >= 28, 'The selected Local world has no valid save header');
  const fd = fs.openSync(file, 'r'), header = Buffer.alloc(28);
  try { assert.equal(fs.readSync(fd, header, 0, 28, 0), 28); } finally { fs.closeSync(fd); }
  assert.equal(header.toString('ascii', 0, 4), 'SV2C', 'Unsupported world-save header');
  const identity = header.subarray(12, 28).toString('hex');assert(ID.test(identity), 'Invalid saved world identity');
  return { identity, headerSHA256: sha(header) };
}
function contentMatches(content, slot, identity) {
  return content?.version === 1 && content.world?.provider === 'local' && content.world.slot === slot && content.world.identity === identity;
}
function worldTarget(gameDirectory) {
  const t = installationTarget(gameDirectory);
  const version = JSON.parse(readFile(path.join(t.mod, 'mod.json')).toString('utf8').replace(/^\uFEFF/, '')).version;
  const parts = version.split('.').map(Number);assert(parts[0] > 0 || parts[1] >= 2, 'World setup needs resident_controls 0.2.0 or later');
  return t;
}
// This check may run while the game is open. It never configures, repairs or arms.
function inspectWorld(options, { savedGames = savedGamesDirectory } = {}) {
  const t = worldTarget(options.gameDirectory), slot = options.slot, saved = savedGames();
  const selected = saveIdentity(saved, slot), ini = path.join(t.mod, 'worlds.ini');
  const configured = parseIni(fs.existsSync(ini) ? readFile(ini) : null).get(slot);
  const result = { slot, name: configured?.name ?? `Local world ${slot}`, readOnly: true,
    readyForInGameCheck: false, gameplayVerified: false };
  const setupStep = 'Quit Enshrouded, then run configure-world.cjs with this Local slot. Existing world profiles are retained.';
  if (!configured) return { ...result, state: 'Needs setup', nextStep: setupStep };
  if (configured.identity !== selected.identity) return { ...result, state: 'Saved world differs from setup',
    nextStep: setupStep,
    note: 'A copied world can receive a new identity on its first load. Load a newly imported copy once, quit normally, then configure it. Do not edit identities to reuse another world\'s chairs.' };
  const profile = path.join(t.mod, 'worlds', `local${slot}-${selected.identity}`, 'residents.json');
  if (!fs.existsSync(profile)) return { ...result, state: 'Arrangement profile missing', nextStep: setupStep };
  let content;
  try { content = JSON.parse(readFile(profile).toString('utf8').replace(/^\uFEFF/, '')); }
  catch (error) { return { ...result, state: 'Arrangement profile unreadable',
    nextStep: 'Keep the current file and restore its matching profile from a backup, or investigate the file error. No repair was attempted.' }; }
  if (!contentMatches(content, slot, selected.identity) || !Array.isArray(content.scenes) ||
      !content.scenes.every(scene => scene && typeof scene.id === 'string' && Array.isArray(scene.assignments)))
    return { ...result, state: 'Arrangement profile does not match',
      nextStep: 'Keep the current file and restore the correct profile from a backup. Do not relabel another world\'s profile. No repair was attempted.' };
  // Recheck after reading configuration; an autosave/import may have replaced it.
  if (saveIdentity(saved, slot).headerSHA256 !== selected.headerSHA256)
    return { ...result, state: 'Save changed while checking', nextStep: 'Wait for saving to finish, then run this read-only check again.' };
  return { ...result, state: 'Setup matches', readyForInGameCheck: true,
    savedGatherings: content.scenes.map(scene => ({ name: scene.name ?? scene.id, seats: scene.assignments.length })),
    nextStep: content.scenes.length ? 'Load this Local world, enable chair controls in F8, and recall a saved gathering. Nothing recalls automatically.' :
      'Load this Local world and enable chair controls in F8. Seat companions with the staff, then save a gathering in F8. This world has no saved gatherings yet.',
    note: 'This checks the saved setup, not the running session, saved chair positions, availability or music. The game validates those separately.' };
}
function configureWorld(options, { processGuard = closed, savedGames = savedGamesDirectory } = {}) {
  processGuard();const t = worldTarget(options.gameDirectory);
  const slot = options.slot, selected = saveIdentity(savedGames(), slot);
  const name = (options.name ?? `Local world ${slot}`).trim();
  const ini = path.join(t.mod, 'worlds.ini'), before = fs.existsSync(ini) ? readFile(ini) : null;
  const worlds = parseIni(before);worlds.set(slot, { identity: selected.identity, name });
  const encoded = encodeIni(worlds); // Validate every label before creating files.
  const profiles = checkedDirectory(path.join(t.mod, 'worlds'), true);
  const profile = checkedDirectory(path.join(profiles, `local${slot}-${selected.identity}`), true);
  const contentFile = path.join(profile, 'residents.json');let migrated = false;
  if (fs.existsSync(contentFile)) {
    const content = JSON.parse(readFile(contentFile).toString('utf8').replace(/^\uFEFF/, ''));
    assert(contentMatches(content, slot, selected.identity), 'Existing arrangement profile belongs to a different world');
  } else {
    let bytes;
    const legacy = path.join(t.mod, 'residents.json');
    if (fs.existsSync(legacy)) {
      const old = readFile(legacy), content = JSON.parse(old.toString('utf8').replace(/^\uFEFF/, ''));
      if (contentMatches(content, slot, selected.identity)) { bytes = old;migrated = true; }
    }
    if (!bytes) bytes = Buffer.from(JSON.stringify({ version: 1, world: { provider: 'local', slot, identity: selected.identity },
      settings: { idle_enabled: false, schedule_enabled: false, actor_cooldown_seconds: 60, global_cooldown_seconds: 12 },
      actors: [], scenes: [], schedule: [] }, null, 2));
    fs.writeFileSync(contentFile, bytes, { flag: 'wx' });assert(readFile(contentFile).equals(bytes));
  }
  function verifyInputsUnchanged() {
    processGuard();assert.equal(saveIdentity(savedGames(), slot).headerSHA256, selected.headerSHA256, 'World changed during setup');
    assert.equal(fs.existsSync(ini) ? sha(readFile(ini)) : null, before ? sha(before) : null, 'World setup changed concurrently');
  }
  if (before?.equals(encoded)) {
    // An unchanged INI is not proof that its save/profile stayed unchanged while
    // we read them. Keep the same final guards as the write path, without writes.
    verifyInputsUnchanged();
    return { slot, name, state: 'Already configured', existingArrangementsPreserved: true };
  }
  const backups = checkedDirectory(path.join(t.mod, '.world-setup-backups'), true);
  const run = checkedDirectory(path.join(backups, crypto.randomBytes(12).toString('hex')), true);
  if (before) { fs.writeFileSync(path.join(run, 'worlds.ini'), before, { flag: 'wx' });assert(readFile(path.join(run, 'worlds.ini')).equals(before)); }
  fs.writeFileSync(path.join(run, 'record.json'), JSON.stringify({ slot, identity: selected.identity,
    priorIniSHA256: before ? sha(before) : null, nextIniSHA256: sha(encoded), migrated, createdUtc: new Date().toISOString() }, null, 2), { flag: 'wx' });
  verifyInputsUnchanged();
  const temporary = path.join(t.mod, `.worlds.ini-${crypto.randomBytes(12).toString('hex')}`);
  fs.writeFileSync(temporary, encoded, { flag: 'wx' });fs.renameSync(temporary, ini);
  assert(readFile(ini).equals(encoded), 'World setup did not verify');
  return { slot, name, state: 'Configured', migratedMatchingLegacyArrangements: migrated, saveWrites: 0,
    note: 'Load this Local world, then enable controls in F8. No gathering starts automatically.' };
}
function main(args = process.argv.slice(2)) {
  if (args.length === 1 && args[0] === '--help') {
    console.log('Configure a Local world with Enshrouded closed:\n' +
      'node configure-world.cjs --game "<game folder>" --slot 8 --name "My village"\n\n' +
      'Read-only check, also safe while the game is open:\n' +
      'node configure-world.cjs --check --game "<game folder>" --slot 8\n\n' +
      'Use the Local slot number shown in the game. Requires resident_controls 0.2.0+.\n' +
      'For a newly imported copy: load it once and quit normally before setup.\n' +
      'The save is read only. Arrangements are kept separately for each slot and stable world identity.');return;
  }
  const check = args[0] === '--check';if (check) args = args.slice(1);
  const options = { gameDirectory: DEFAULT_GAME }, seen = new Set();
  for (let i = 0; i < args.length; i += 2) {
    const flag = args[i], value = args[i + 1];
    assert(['--game', '--slot', '--name'].includes(flag) && !seen.has(flag) && value && !value.startsWith('--'), 'Invalid world setup arguments; see --help');
    seen.add(flag);options[flag === '--game' ? 'gameDirectory' : flag.slice(2)] = value;
  }
  assert(/^[1-9][0-9]{0,2}$/.test(options.slot), 'Choose a Local slot with --slot');options.slot = Number(options.slot);
  assert(!check || !seen.has('--name'), 'Read-only checking takes --game and --slot; it does not rename a world');
  console.log(JSON.stringify(check ? inspectWorld(options) : configureWorld(options), null, 2));
}
module.exports = { configureWorld, inspectWorld, savedGamesDirectory, saveIdentity, parseIni, encodeIni };
if (require.main === module) {
  try { main(); } catch (error) { console.error(`World setup stopped: ${error.message.split('\n')[0]}`);process.exitCode = 1; }
}
