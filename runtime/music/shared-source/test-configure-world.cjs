// Fake Local saves and mod directories only. No live configuration/save writes.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const assert = require('node:assert/strict');
const { configureWorld, inspectWorld, parseIni, encodeIni } = require('./configure-world.cjs');
const A = '0123456789abcdef0123456789abcdef', B = 'fedcba9876543210fedcba9876543210', C = '11112222333344445555666677778888';
const root = fs.mkdtempSync(path.join(os.tmpdir(), 'sof-world-setup-'));
const game = path.join(root, 'game'), mod = path.join(game, 'emf', 'mods', 'resident_controls');
const saved = path.join(root, 'Saved Games'), saves = path.join(saved, 'keen games', 'Enshrouded', 'default');
fs.mkdirSync(mod, { recursive: true });fs.mkdirSync(saves, { recursive: true });
fs.writeFileSync(path.join(mod, 'mod.json'), JSON.stringify({ id: 'resident_controls', version: '0.2.0' }));
fs.writeFileSync(path.join(mod, 'resident_controls.dll'), 'fixture only, never executed');
const header = id => { const b = Buffer.alloc(28);b.write('SV2C');Buffer.from(id, 'hex').copy(b, 12);return b; };
const save = (slot, id) => fs.writeFileSync(path.join(saves, `world${slot - 1}.ksd`), header(id));
const options = { gameDirectory: game, slot: 8, name: 'the disposable test world' };
const deps = { processGuard: () => {}, savedGames: () => saved };
const ini = path.join(mod, 'worlds.ini');
const profile = (slot, id) => path.join(mod, 'worlds', `local${slot}-${id}`, 'residents.json');
const json = file => JSON.parse(fs.readFileSync(file, 'utf8'));
function snapshot(at = root, rows = []) {
  for (const entry of fs.readdirSync(at, { withFileTypes: true })) {
    const file = path.join(at, entry.name);assert(!entry.isSymbolicLink());
    if (entry.isDirectory()) { rows.push([path.relative(root, file), 'directory']);snapshot(file, rows); }
    else rows.push([path.relative(root, file), fs.readFileSync(file).toString('base64')]);
  }
  return rows;
}
function readOnlyCheck(settings, extraDeps = {}) {
  const before = snapshot(), result = inspectWorld(settings, { ...deps,
    processGuard: () => { throw Error('A read-only check must not require game closure'); }, ...extraDeps });
  assert.deepEqual(snapshot(), before, 'Read-only check changed a file or directory');
  assert.equal(result.readOnly, true);assert.equal(result.gameplayVerified, false);return result;
}
try {
  save(8, A);save(9, B);save(10, A);
  const original8 = fs.readFileSync(path.join(saves, 'world7.ksd')), original9 = fs.readFileSync(path.join(saves, 'world8.ksd'));
  const legacy = Buffer.from(JSON.stringify({ version: 1, world: { provider: 'local', slot: 8, identity: A },
    settings: { idle_enabled: false, schedule_enabled: false, actor_cooldown_seconds: 60, global_cooldown_seconds: 12 },
    actors: [], scenes: [{ id: 'legacy-scene', name: 'Preserve this authored data', assignments: [] }], schedule: [] }));
  fs.writeFileSync(path.join(mod, 'residents.json'), legacy);
  const missing = readOnlyCheck(options);
  assert.equal(missing.state, 'Needs setup');assert.equal(missing.readyForInGameCheck, false);
  assert.throws(() => configureWorld(options, { ...deps, processGuard: () => { throw Error('game running'); } }), /game running/);
  assert(!fs.existsSync(ini));assert(!fs.existsSync(path.join(mod, 'worlds')));
  assert.throws(() => configureWorld({ ...options, slot: 0x108 }, deps), /Local slot/);
  assert.throws(() => configureWorld({ ...options, name: 'name\n[local9]' }, deps), /plain world label/);
  assert(!fs.existsSync(ini));
  assert(configureWorld(options, deps).migratedMatchingLegacyArrangements);
  const ready = readOnlyCheck(options);
  assert.equal(ready.state, 'Setup matches');assert.equal(ready.readyForInGameCheck, true);
  assert.deepEqual(ready.savedGatherings, [{ name: 'Preserve this authored data', seats: 0 }]);
  assert.throws(() => inspectWorld({ ...options, slot: 0x108 }, deps), /Local slot/);
  assert(fs.readFileSync(profile(8, A)).equals(legacy));assert(fs.readFileSync(path.join(mod, 'residents.json')).equals(legacy));
  assert.equal(parseIni(fs.readFileSync(ini)).get(8).identity, A);
  const oldIni = fs.readFileSync(ini);
  assert.equal(configureWorld(options, deps).state, 'Already configured');assert(fs.readFileSync(ini).equals(oldIni));
  configureWorld({ ...options, slot: 9, name: 'Village 九' }, deps);
  const empty = readOnlyCheck({ ...options, slot: 9 });
  assert.equal(empty.state, 'Setup matches');assert.deepEqual(empty.savedGatherings, []);
  assert.match(empty.nextStep, /no saved gatherings yet/);
  assert.equal(json(profile(9, B)).scenes.length, 0);assert.equal(parseIni(fs.readFileSync(ini)).get(9).name, 'Village 九');
  assert.equal(parseIni(fs.readFileSync(ini)).get(8).identity, A);
  configureWorld({ ...options, slot: 10, name: 'Copied world' }, deps);
  assert.equal(json(profile(10, A)).world.slot, 10);assert.equal(json(profile(10, A)).scenes.length, 0);
  assert(fs.readFileSync(profile(8, A)).equals(legacy), 'A copied identity reused another slot\'s scenes');
  save(8, C);
  const changed = readOnlyCheck(options);
  assert.equal(changed.state, 'Saved world differs from setup');assert.equal(changed.readyForInGameCheck, false);
  assert.match(changed.note, /first load/);assert(fs.readFileSync(profile(8, A)).equals(legacy));
  configureWorld(options, deps);
  assert.equal(parseIni(fs.readFileSync(ini)).get(8).identity, C);assert.equal(json(profile(8, C)).scenes.length, 0);
  assert(fs.readFileSync(profile(8, A)).equals(legacy), 'Replacing the slot destroyed its previous world profile');
  assert(fs.readFileSync(path.join(saves, 'world7.ksd')).equals(header(C)));assert(fs.readFileSync(path.join(saves, 'world8.ksd')).equals(original9));
  assert(fs.readFileSync(path.join(saves, 'world9.ksd')).equals(original8));
  const currentProfile = profile(8, C), validProfile = fs.readFileSync(currentProfile);
  fs.writeFileSync(currentProfile, '{broken');
  assert.equal(readOnlyCheck(options).state, 'Arrangement profile unreadable');
  fs.writeFileSync(currentProfile, JSON.stringify({ ...JSON.parse(validProfile), world: { provider: 'local', slot: 9, identity: C } }));
  assert.equal(readOnlyCheck(options).state, 'Arrangement profile does not match');
  fs.unlinkSync(currentProfile);assert.equal(readOnlyCheck(options).state, 'Arrangement profile missing');
  fs.writeFileSync(currentProfile, validProfile);
  // Repeating setup must not bypass the final guards merely because its INI
  // bytes match. These simulate external changes, never live game activity.
  const unchangedIni = fs.readFileSync(ini), unchangedTree = snapshot();
  let repeatedChecks = 0;
  assert.throws(() => configureWorld(options, { ...deps, processGuard: () => {
    if (++repeatedChecks === 2) throw Error('game started during repeated setup');
  } }), /game started during repeated setup/);
  assert.equal(repeatedChecks, 2);assert.deepEqual(snapshot(), unchangedTree);
  for (const change of ['save', 'ini']) {
    const read = fs.readFileSync;
    let changedOnce = false;
    try {
      fs.readFileSync = (file, ...args) => {
        const bytes = read(file, ...args);
        if (!changedOnce && path.resolve(file) === path.resolve(currentProfile)) {
          changedOnce = true;
          if (change === 'save') save(8, B);
          else fs.writeFileSync(ini, encodeIni(new Map([[8, { identity: C, name: 'Concurrent label' }]])));
        }
        return bytes;
      };
      assert.throws(() => configureWorld(options, deps), change === 'save' ? /World changed during setup/ : /changed concurrently/);
      assert(changedOnce);
    } finally { fs.readFileSync = read; }
    assert(fs.readFileSync(currentProfile).equals(validProfile));
    if (change === 'save') {
      assert(fs.readFileSync(ini).equals(unchangedIni));assert(fs.readFileSync(path.join(saves, 'world7.ksd')).equals(header(B)));
    } else assert.equal(parseIni(fs.readFileSync(ini)).get(8).name, 'Concurrent label');
    save(8, C);fs.writeFileSync(ini, unchangedIni);
    assert.deepEqual(snapshot(), unchangedTree, 'Repeated setup created files before detecting a concurrent change');
  }
  const actualRead = fs.readFileSync;
  try {
    // Simulate the game replacing the header while the checker reads its profile.
    fs.readFileSync = (file, ...args) => {
      const bytes = actualRead(file, ...args);
      if (path.resolve(file) === path.resolve(currentProfile)) save(8, B);
      return bytes;
    };
    const raced = inspectWorld(options, deps);
    assert.equal(raced.state, 'Save changed while checking');assert.equal(raced.readyForInGameCheck, false);
  } finally { fs.readFileSync = actualRead;save(8, C); }
  assert(fs.readFileSync(currentProfile).equals(validProfile));
  fs.writeFileSync(ini, oldIni);
  let calls = 0;
  assert.throws(() => configureWorld({ ...options, slot: 9 }, { ...deps, processGuard: () => {
    if (++calls === 2) fs.writeFileSync(ini, encodeIni(new Map([[9, { identity: B, name: 'Concurrent edit' }]])));
  } }), /changed concurrently/);
  assert.equal(parseIni(fs.readFileSync(ini)).get(9).name, 'Concurrent edit');
  assert.throws(() => parseIni(Buffer.from('[OnlyStaffFans]\nversion=2\n')), /version/);
  assert.throws(() => parseIni(Buffer.from(`[OnlyStaffFans]\nversion=1\n[local8]\nidentity=${A}\nidentity=${B}\nname=x\n`)), /repeated/);
  assert.throws(() => encodeIni(new Map([[9, { identity: '../escape', name: 'x' }]])), /Invalid/);
  assert.throws(() => encodeIni(new Map([[9, { identity: B, name: '"quoted"' }]])), /plain world label/);
} finally {
  const real = fs.realpathSync(root), temp = fs.realpathSync(os.tmpdir());
  assert(real.startsWith(temp + path.sep) && path.basename(real).startsWith('sof-world-setup-'));
  assert(!fs.lstatSync(root).isSymbolicLink());fs.rmSync(real, { recursive: true });
}
console.log('PASS: explicit Local setup, legacy/profile preservation, Unicode labels, copied/replaced identities, busy/concurrent refusal and unchanged headers; repeated setup rechecks game/save/INI before reporting success; read-only checks cover missing/changed/malformed profiles, empty gatherings and a concurrent save; fake files only');
