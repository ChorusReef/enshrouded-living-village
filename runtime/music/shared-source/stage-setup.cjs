// Stage only the original preparation sources and canonical guide. No game assets.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const assert = require('node:assert/strict');
const { packageGuide } = require('../../package-guide.cjs');
const {PROJECT_LICENSE_NAMES,projectLicenseBytes,licenseMap,coveredFile}=require('../../release/license-coverage.cjs');

function stageSetup(destination) {
  assert(destination && path.isAbsolute(destination), 'Pass an absolute new staging folder');
  assert(!fs.existsSync(destination), 'Refusing to overwrite an existing setup bundle');
  fs.mkdirSync(destination);
  const tools = path.join(destination, 'music-setup');fs.mkdirSync(tools);
  const files = [packageGuide(destination)];
  function record(file) {
    const bytes = fs.readFileSync(file);
    files.push({ path: path.relative(destination, file).replaceAll('\\', '/'), bytes: bytes.length,
      sha256: crypto.createHash('sha256').update(bytes).digest('hex') });
  }
  for (const name of ['prepare-music.cjs', 'render-game-lute.cjs', 'game-music-reader.cjs', 'install-music.cjs', 'configure-world.cjs', 'PROVENANCE.md']) {
    const target = path.join(tools, name);
    fs.copyFileSync(path.join(__dirname, name), target, fs.constants.COPYFILE_EXCL);record(target);
  }
  const readme = path.join(destination, 'README.txt');
  fs.writeFileSync(readme,
    'Only Staff Fans - local music preparation\n\n' +
    'Private checked candidate, not the full public mod release.\n' +
    'Requires Node.js with Zstandard support; tested with Node 24.22.1.\n\n' +
    'From this folder, run:\n' +
    'node music-setup/prepare-music.cjs --game "<your Enshrouded folder>" --output "<new private music folder>"\n\n' +
    'Use absolute paths. The output folder must be new and outside the game and saves.\n' +
    'Preparation validates fifteen lute tunes without playback or installation.\n' +
    'With the resident_controls mod installed and Enshrouded closed, install the prepared files:\n' +
    'node music-setup/install-music.cjs install --game "<game folder>" --source "<prepared music folder>"\n' +
    'Restore the previous library with:\n' +
    'node music-setup/install-music.cjs restore --game "<game folder>"\n\n' +
    'Installation changes only the fixed lute files and its own backups/record.\n' +
    'Restore preserves edited files by refusing a mismatch. Backups are retained.\n' +
    'For resident_controls 0.2.0+, configure a Local world with the game closed:\n' +
    'node music-setup/configure-world.cjs --game "<game folder>" --slot 8 --name "My village"\n' +
    'Use your actual Local slot number. Setup reads the save; it never changes it.\n' +
    'Matching legacy arrangements are copied, and every world has a separate profile.\n' +
    'Load that world and enable controls in F8. No gathering starts automatically.\n\n' +
    'Keep generated audio and backups private.\n' +
    'Read Living Village Guide.md for the project, evidence and remaining release work.\n' +
    'See music-setup/PROVENANCE.md before redistributing this candidate.\n', { flag: 'wx' });
  record(readme);
  const scope=path.join(destination,'LICENSING.md');fs.copyFileSync(path.resolve(__dirname,'../../release/LICENSING.md'),scope,fs.constants.COPYFILE_EXCL);record(scope);
  const licenses=path.join(destination,'licenses');fs.mkdirSync(licenses);
  for(const name of PROJECT_LICENSE_NAMES){const file=path.join(licenses,name);fs.writeFileSync(file,projectLicenseBytes(name),{flag:'wx'});record(file);}
  const coverage=path.join(destination,'LICENSE-MAP.json');fs.writeFileSync(coverage,JSON.stringify(licenseMap(files.filter(row=>coveredFile(row.path))),null,2),{flag:'wx'});record(coverage);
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
