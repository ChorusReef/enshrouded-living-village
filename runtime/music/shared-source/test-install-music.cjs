// Filesystem transaction checks in disposable fake game folders. Never live files.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { installMusic, restoreMusic, parseArguments, NAMES, JOURNAL } = require('./install-music.cjs');
const { SUPPORTED_VERSION } = require('./game-music-reader.cjs');
const sha = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const hashFile = file => fs.existsSync(file) ? sha(fs.readFileSync(file)) : null;
const json = file => JSON.parse(fs.readFileSync(file, 'utf8'));
const closed = () => {};

function fixture(run) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'sof-music-install-'));
  const game = path.join(root, 'game'), mod = path.join(game, 'emf', 'mods', 'resident_controls');
  const source = path.join(root, 'prepared'), music = path.join(mod, 'music');
  fs.mkdirSync(mod, { recursive: true });fs.mkdirSync(source);
  fs.writeFileSync(path.join(mod, 'mod.json'), JSON.stringify({ id: 'resident_controls', version: '0.1.15' }));
  fs.writeFileSync(path.join(mod, 'resident_controls.dll'), 'not an executable; test fixture');
  fs.writeFileSync(path.join(mod, 'residents.json'), 'preserve resident configuration');
  fs.writeFileSync(path.join(root, 'save.ksd'), 'preserve saved game');
  fs.writeFileSync(path.join(game, 'emf', 'emf_core.dll'), 'preserve framework');
  fs.mkdirSync(path.join(game, 'emf', 'mods', 'other_mod'));
  fs.writeFileSync(path.join(game, 'emf', 'mods', 'other_mod', 'data'), 'preserve other mod');
  const protectedFiles = [path.join(mod, 'resident_controls.dll'), path.join(mod, 'mod.json'), path.join(mod, 'residents.json'),
    path.join(root, 'save.ksd'), path.join(game, 'emf', 'emf_core.dll'), path.join(game, 'emf', 'mods', 'other_mod', 'data')];
  const protectedHashes = protectedFiles.map(hashFile);
  const songs = NAMES.map((name, i) => {
    const wave = Buffer.alloc(140);wave.write('RIFF');wave.writeUInt32LE(132, 4);wave.write('WAVEfmt ', 8);wave.writeUInt32LE(16, 16);
    wave.writeUInt16LE(1, 20);wave.writeUInt16LE(1, 22);wave.writeUInt32LE(48000, 24);wave.writeUInt32LE(96000, 28);
    wave.writeUInt16LE(2, 32);wave.writeUInt16LE(16, 34);wave.write('data', 36);wave.writeUInt32LE(96, 40);wave.writeInt16LE(i, 44);
    fs.writeFileSync(path.join(source, name), wave);
    return { file: name, sha256: sha(wave), durationMs: 1 };
  });
  fs.writeFileSync(path.join(source, 'setup.private.json'), JSON.stringify({ complete: true }));
  fs.writeFileSync(path.join(source, 'catalogue.private.json'), JSON.stringify({ gameVersion: SUPPORTED_VERSION, songs }));
  try {
    run({ root, game, mod, source, music, songs, options: { gameDirectory: game, source } });
    protectedFiles.forEach((file, i) => assert.equal(hashFile(file), protectedHashes[i], 'Unrelated file changed'));
    songs.forEach(song => assert.equal(hashFile(path.join(source, song.file)), song.sha256, 'Prepared source changed'));
  } finally {
    // Resolve and check the absolute recursive target against this explicit temp root.
    const realRoot = fs.realpathSync(root), tempRoot = fs.realpathSync(os.tmpdir());
    assert(realRoot.startsWith(tempRoot + path.sep) && path.basename(realRoot).startsWith('sof-music-install-'));
    assert(!fs.lstatSync(root).isSymbolicLink());
    fs.rmSync(realRoot, { recursive: true });
  }
}
function allInstalled(f) { for (const song of f.songs) assert.equal(hashFile(path.join(f.music, song.file)), song.sha256); }

fixture(f => {
  assert.equal(installMusic(f.options, closed).state, 'Installed');allInstalled(f);
  const before = fs.readFileSync(path.join(f.mod, JOURNAL));
  assert.equal(installMusic(f.options, closed).state, 'Already installed');
  assert(fs.readFileSync(path.join(f.mod, JOURNAL)).equals(before), 'Idempotent install rewrote its record');
  assert.equal(restoreMusic({ gameDirectory: f.game }, closed).state, 'Restored');
  assert(!fs.existsSync(f.music), 'Fresh music folder was not removed after its owned files');
  assert.equal(restoreMusic({ gameDirectory: f.game }, closed).state, 'Already restored');
});
fixture(f => {
  fs.mkdirSync(f.music);fs.writeFileSync(path.join(f.music, NAMES[0]), 'original first tune');
  fs.writeFileSync(path.join(f.music, NAMES[6]), 'original seventh tune');fs.writeFileSync(path.join(f.music, 'custom.txt'), 'keep unrelated music data');
  installMusic(f.options, closed);allInstalled(f);restoreMusic({ gameDirectory: f.game }, closed);
  assert.equal(fs.readFileSync(path.join(f.music, NAMES[0]), 'utf8'), 'original first tune');
  assert.equal(fs.readFileSync(path.join(f.music, NAMES[6]), 'utf8'), 'original seventh tune');
  assert.equal(fs.readFileSync(path.join(f.music, 'custom.txt'), 'utf8'), 'keep unrelated music data');
  assert.deepEqual(fs.readdirSync(f.music).sort(), [NAMES[0], NAMES[6], 'custom.txt'].sort());
});
fixture(f => {
  assert.throws(() => installMusic(f.options, () => { throw Error('game running'); }), /game running/);
  assert(!fs.existsSync(f.music));assert(!fs.existsSync(path.join(f.mod, JOURNAL)));assert(!fs.existsSync(path.join(f.mod, '.music-backups')));
  assert.throws(() => installMusic(f.options, closed, i => { if (i === 2) throw Error('simulated copy failure'); }), /copy failure/);
  assert.equal(json(path.join(f.mod, JOURNAL)).state, 'Restored');assert(!fs.existsSync(f.music));
});
fixture(f => {
  fs.mkdirSync(f.music);fs.writeFileSync(path.join(f.music, NAMES[0]), 'original');
  let unavailable = false;
  assert.throws(() => installMusic(f.options, () => { if (unavailable) throw Error('process check unavailable'); }, i => {
    if (i === 2) { unavailable = true;throw Error('simulated interruption'); }
  }), /recovery pending/);
  assert.equal(json(path.join(f.mod, JOURNAL)).state, 'Prepared');
  assert.equal(fs.readdirSync(f.music).length, 3);
  assert.throws(() => installMusic(f.options, closed), /needs recovery/);
  restoreMusic({ gameDirectory: f.game }, closed);
  assert.equal(fs.readFileSync(path.join(f.music, NAMES[0]), 'utf8'), 'original');
  assert.deepEqual(fs.readdirSync(f.music), [NAMES[0]]);
});
fixture(f => {
  installMusic(f.options, closed);fs.writeFileSync(path.join(f.music, NAMES[5]), 'user edit');
  assert.throws(() => restoreMusic({ gameDirectory: f.game }, closed), /Music changed/);
  assert.equal(json(path.join(f.mod, JOURNAL)).state, 'Installed');
  assert.equal(fs.readFileSync(path.join(f.music, NAMES[5]), 'utf8'), 'user edit');
  for (const song of f.songs.filter(s => s.file !== NAMES[5])) assert.equal(hashFile(path.join(f.music, song.file)), song.sha256);
});
fixture(f => {
  fs.mkdirSync(f.music);fs.writeFileSync(path.join(f.music, NAMES[3]), 'previous fourth tune');
  installMusic(f.options, closed);
  const record = json(path.join(f.mod, JOURNAL));
  fs.writeFileSync(path.join(f.mod, '.music-backups', record.id, NAMES[3]), 'corrupted backup');
  assert.throws(() => restoreMusic({ gameDirectory: f.game }, closed), /backup changed/);allInstalled(f);
});
fixture(f => {
  installMusic(f.options, closed);
  const file = path.join(f.mod, JOURNAL), record = json(file);record.rows[0].name = '../resident_controls.dll';
  fs.writeFileSync(file, JSON.stringify(record));
  assert.throws(() => restoreMusic({ gameDirectory: f.game }, closed), /journal music file/);allInstalled(f);
});
fixture(f => {
  fs.mkdirSync(f.music);fs.writeFileSync(path.join(f.music, NAMES[0]), 'original tune');
  installMusic(f.options, closed);
  const file = path.join(f.mod, JOURNAL), record = json(file);record.rows[0].before = null;
  fs.writeFileSync(file, JSON.stringify(record));
  assert.throws(() => restoreMusic({ gameDirectory: f.game }, closed), /recovery snapshot/);allInstalled(f);
});
fixture(f => {
  assert.throws(() => installMusic(f.options, closed, i => {
    if (i === 0) fs.writeFileSync(path.join(f.music, NAMES[4]), 'concurrent user file');
  }), /Music changed during installation.*recovery pending/s);
  assert.equal(fs.readFileSync(path.join(f.music, NAMES[4]), 'utf8'), 'concurrent user file');
  assert.equal(json(path.join(f.mod, JOURNAL)).state, 'Prepared');
});
// Upgrade a managed solo catalogue, roll back a failure on the last backing
// part, then restore a successful five-musician install over an existing file.
fixture(f => {
  const { backing } = require('./render-game-lute.cjs');
  assert.equal(backing.length, 60);
  assert.equal(installMusic(f.options, closed).files, 15);
  const parts = backing.map(file => {
    fs.copyFileSync(path.join(f.source, NAMES[0]), path.join(f.source, file));
    return { ...f.songs[0], file };
  });
  const metadata = path.join(f.source, 'catalogue.private.json');
  const writeParts = rows => fs.writeFileSync(metadata, JSON.stringify({ ...json(metadata), backing: rows }));
  fs.writeFileSync(path.join(f.source, 'setup.private.json'), JSON.stringify({complete:true, backingFiles:60}));
  writeParts(parts.slice(1));
  assert.throws(() => installMusic(f.options, closed), /Incomplete Festival/);
  writeParts(parts);
  assert.throws(() => installMusic(f.options, closed), /restore it/);
  assert.equal(restoreMusic(f.options, closed).files, 15);
  fs.mkdirSync(f.music);
  const original = path.join(f.music, backing[0]);
  fs.writeFileSync(original, 'old part');
  assert.throws(() => installMusic(f.options, closed, i => { if (i === 74) throw Error('last part'); }), /last part/);
  assert.deepEqual(fs.readdirSync(f.music), [backing[0]]);
  assert.equal(fs.readFileSync(original, 'utf8'), 'old part');
  assert.equal(installMusic(f.options, closed).files, 75);
  assert.equal(installMusic(f.options, closed).state, 'Already installed');
  for (const row of [...f.songs, ...parts]) assert.equal(hashFile(path.join(f.music, row.file)), row.sha256);
  assert.equal(restoreMusic(f.options, closed).files, 75);
  assert.equal(restoreMusic(f.options, closed).state, 'Already restored');
  assert.deepEqual(fs.readdirSync(f.music), [backing[0]]);
  assert.equal(fs.readFileSync(original, 'utf8'), 'old part');
});
// A v2 record must still restore its original 75 files after v3 ships.
// Exercise both a partial copy and an interrupted recovery of the new set.
fixture(f => {
  const { backing } = require('./render-game-lute.cjs');
  const stars = require('./render-borrowed-stars.cjs');
  const parts = backing.map(file => {
    fs.copyFileSync(path.join(f.source, NAMES[0]), path.join(f.source, file));
    return { ...f.songs[0], file };
  });
  const stamp = path.join(f.source, 'setup.private.json'), cat = path.join(f.source, 'catalogue.private.json');
  function write(songs, backing) {
    fs.writeFileSync(stamp, JSON.stringify({complete:true, songs:songs.length, backingFiles:backing.length}));
    fs.writeFileSync(cat, JSON.stringify({gameVersion:SUPPORTED_VERSION, songs, backing}));
  }
  const journal = path.join(f.mod, JOURNAL);
  write(f.songs, parts);
  fs.mkdirSync(f.music);
  const old = path.join(f.music, stars.names[4]);
  fs.writeFileSync(old,'a pre-existing player file');
  assert.equal(installMusic(f.options, closed).files, 75);
  assert.equal(json(journal).version,2);
  const wave = Buffer.alloc(44+96000*60);
  fs.readFileSync(path.join(f.source, NAMES[0])).copy(wave);
  wave.writeUInt32LE(wave.length-8,4);wave.writeUInt32LE(wave.length-44,40);
  const [lead,...voices]=stars.names.map((file,index) => {
    wave.writeInt16LE(index+1,46);
    fs.writeFileSync(path.join(f.source,file),wave);
    return {file,durationMs:60000,sha256:sha(wave)};
  });
  const songs=[...f.songs,lead], band=[...parts,...voices];
  write(songs,band);
  assert.throws(() => installMusic(f.options, closed), /restore it/);
  assert.equal(restoreMusic(f.options, closed).files,75);
  assert.deepEqual(fs.readdirSync(f.music),[stars.names[4]]);
  write(songs,band.slice(0,-1));
  assert.throws(() => installMusic(f.options,closed), /Incomplete Festival/);
  write(songs,[...band.slice(0,-1),voices[0]]);
  assert.throws(() => installMusic(f.options,closed), /repeated prepared tune/);
  write([...f.songs,voices[3]],[...band.slice(0,-1),lead]);
  assert.throws(() => installMusic(f.options,closed), /lead and backing/);
  // Even a matching receipt and hash cannot authorize a rounded-up 59999.98ms song.
  const finalFile=path.join(f.source,voices[3].file);
  const truncated=Buffer.from(wave.subarray(0,-2));
  truncated.writeUInt32LE(truncated.length-8,4);truncated.writeUInt32LE(truncated.length-44,40);
  fs.writeFileSync(finalFile,truncated);
  write(songs,[...band.slice(0,-1),{...voices[3],sha256:sha(truncated)}]);
  assert.throws(() => installMusic(f.options,closed), /full synthesized song/);
  write(songs,band);
  assert.throws(() => installMusic(f.options,closed), /hash mismatch/);
  fs.writeFileSync(finalFile,wave);
  assert.throws(() => installMusic(f.options,closed,i => { if(i===79) throw Error('last original part'); }),
    /last original part/);
  assert.equal(json(journal).state,'Restored');
  assert.equal(fs.readFileSync(old,'utf8'),'a pre-existing player file');
  let locked=false;
  assert.throws(() => installMusic(f.options,() => { if(locked) throw Error('game running'); }, i => {
    if(i===78) { locked=true;throw Error('copy interruption'); }
  }), /recovery pending/);
  assert.equal(json(journal).version,3);
  assert.equal(json(journal).state,'Prepared');
  assert.throws(() => installMusic(f.options,closed), /needs recovery/);
  assert.equal(restoreMusic(f.options,closed).files,80);
  assert.deepEqual(fs.readdirSync(f.music),[stars.names[4]]);
  assert.equal(installMusic(f.options,closed).files,80);
  assert.equal(installMusic(f.options,closed).state,'Already installed');
  for (const row of [...songs,...band]) assert.equal(hashFile(path.join(f.music,row.file)),row.sha256);
  fs.writeFileSync(old,'later player change');
  assert.throws(() => restoreMusic(f.options,closed), /Music changed/);
  assert.equal(fs.readFileSync(old,'utf8'),'later player change');
  fs.copyFileSync(finalFile,old);
  assert.equal(restoreMusic(f.options,closed).files,80);
  assert.deepEqual(fs.readdirSync(f.music),[stars.names[4]]);
  assert.equal(fs.readFileSync(old,'utf8'),'a pre-existing player file');
});
assert.equal(parseArguments(['install', '--source', 'S', '--game', 'G']).options.source, 'S');
assert.equal(parseArguments(['restore', '--game', 'G']).action, 'restore');
assert(parseArguments(['--help']).help);
for (const args of [[], ['install'], ['restore', '--source', 'S'], ['erase'], ['install', '--source', 'S', '--source', 'T']]) assert.throws(() => parseArguments(args));
console.log('PASS: fresh/mixed installation and restore, idempotence, busy-game refusal, rollback/recovery, edited-file/backup/journal refusal and unrelated-file preservation; fake games only');
