// Stage only the preparation sources and their notices. No game assets.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '../../..');

function stageSetup(destination) {
  assert(destination && path.isAbsolute(destination), 'Pass an absolute new staging folder');
  assert(!fs.existsSync(destination), 'Refusing to overwrite an existing setup bundle');
  fs.mkdirSync(destination);
  const tools = path.join(destination, 'music-setup');fs.mkdirSync(tools);
  const files = [];
  function record(file) {
    const bytes = fs.readFileSync(file);
    files.push({ path: path.relative(destination, file).replaceAll('\\', '/'), bytes: bytes.length,
      sha256: crypto.createHash('sha256').update(bytes).digest('hex') });
  }
  for (const name of ['prepare-music.cjs', 'render-game-lute.cjs', 'render-borrowed-stars.cjs', 'game-music-reader.cjs', 'install-music.cjs', 'configure-world.cjs', 'PROVENANCE.md']) {
    const target = path.join(tools, name);
    fs.copyFileSync(path.join(__dirname, name), target, fs.constants.COPYFILE_EXCL);record(target);
  }
  const readme = path.join(destination, 'README.txt');
  fs.writeFileSync(readme,
    'Living Village - local Festival music preparation\n\n' +
    'This folder only prepares music for an existing installation.\n' +
    'Use Node.js 24 with Zstandard support.\n\n' +
    'Run these commands from this folder.\n' +
    'node music-setup/prepare-music.cjs --game "<your Enshrouded folder>" --output "<new private music folder>"\n\n' +
    'Use absolute paths. The output folder must be new and outside the game and saves.\n' +
    'Preparation reads fifteen game tunes and synthesizes The Borrowed Stars locally.\n' +
    'It validates all 80 files without playback or installation. Allow several minutes.\n' +
    'Close Enshrouded and its server before installing or restoring music.\n' +
    'If the previous set was installed with this tool, restore it first using the command below.\n' +
    'Install the newly prepared set after installing resident_controls.\n' +
    'node music-setup/install-music.cjs install --game "<game folder>" --source "<prepared music folder>"\n' +
    'To restore the previous library, run this command.\n' +
    'node music-setup/install-music.cjs restore --game "<game folder>"\n\n' +
    'Installation changes only the fixed band files and its own backups/record.\n' +
    'Restore preserves edited files by refusing a mismatch. Backups are retained.\n' +
    'For resident_controls 0.2.0+, configure a Local world with the game closed:\n' +
    'node music-setup/configure-world.cjs --game "<game folder>" --slot 8 --name "My village"\n' +
    'Use your actual Local slot number. Setup reads the save; it never changes it.\n' +
    'Matching legacy arrangements are copied, and every world has a separate profile.\n' +
    'Load that world and enable controls in F8. No gathering starts automatically.\n\n' +
    'Keep generated audio and backups private.\n' +
    'See music-setup/PROVENANCE.md before redistributing this candidate.\n', { flag: 'wx' });
  record(readme);
  fs.mkdirSync(path.join(destination, 'licenses'));
  for (const name of ['LICENSING.md','NOTICES.md','licenses/0BSD.txt','licenses/CC0-1.0.txt',
                      'licenses/GPL-3.0-or-later.txt','licenses/Zig-LICENSE.txt','licenses/Mingw-w64-COPYING.txt']) {
    const file = path.join(destination, name);
    fs.copyFileSync(path.join(root, name), file, fs.constants.COPYFILE_EXCL);
    record(file);
  }
  const manifest = { kind: 'music-preparation-source-candidate', createdUtc: new Date().toISOString(),
    containsGameAudio: false, containsReflectionCache: false, compilerRequired: false,
    runtimeRequired: 'Node.js with Zstandard support', noticeRevision:2,musicReaderLicense:'GPL-3.0-or-later',published: false, files };
  fs.writeFileSync(path.join(destination, 'manifest.json'), JSON.stringify(manifest, null, 2), { flag: 'wx' });
  return manifest;
}
module.exports = { stageSetup };
if (require.main === module) {
  assert.equal(process.argv.length, 3, 'Usage: node stage-setup.cjs <new-staging-folder>');
  const manifest = stageSetup(process.argv[2]);
  console.log(JSON.stringify({ destination: process.argv[2], files: manifest.files.length, containsGameAudio: false }));
}
