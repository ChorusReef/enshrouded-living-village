// Private, read-only game-resource experiment. No installation, playback or save
// writes. Generated game audio belongs in a local cache, never the public mod.
const fs=require('fs'),path=require('path'),assert=require('assert/strict'),crypto=require('crypto');
const {GameMusicReader,DEFAULT_GAME,supportsVersion,TYPES,decodeSample}=require('./game-music-reader.cjs');
const stars=require('./render-borrowed-stars.cjs');
const RATE=48000,SECONDS=15;
const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
function notesFrom(track,duration,accompaniment=false){
 const notes=[],active=new Map();let volume=127,last=-1;
 for(const e of track.events){
  assert(Number.isInteger(e.timestamp)&&e.timestamp>=last&&e.timestamp<=duration,'Invalid millisecond timestamp');last=e.timestamp;
  // The backing renderer uses fixed samples and omits channel pressure and modulation.
  if(accompaniment&&e.eventType===0&&(e.subType===13||(e.subType===11&&e.param1===1)))continue;
  assert(e.eventType===0&&[8,9,11].includes(e.subType),'Unsupported MIDI event');
  assert(Number.isInteger(e.param1)&&e.param1>=0&&e.param1<=127&&Number.isInteger(e.param2)&&e.param2>=0&&e.param2<=127,'Invalid MIDI parameter');
  if(e.subType===11){
   // Two installed tunes include CC74 timbre events. This fixed-sample
   // renderer intentionally omits that effect; it must not create notes or
   // change velocity/volume. Unknown controls still fail closed.
   if(e.param1===74)continue;
   assert(e.param1===7&&(accompaniment||e.timestamp===0),'Only initial volume and unapplied CC74 are supported');volume=e.param2;continue;
  }
  if(e.subType===9&&e.param2){
   const n={note:e.param1,velocity:e.param2,start:e.timestamp,end:duration,volume};
   notes.push(n);const q=active.get(n.note)||[];q.push(n);active.set(n.note,q);
  }else{const q=active.get(e.param1);if(q?.length)q.shift().end=e.timestamp;}
 }
 return notes;
}
function readSampler(g,resource,expectedInstrument=0){
 // Fixed layout is allowed only after the reader verifies the supported build.
 assert(supportsVersion(g.version));assert.equal(resource.hash,TYPES['keen::SamplerInstrumentResource'].hash);
 const b=g.raw(resource),sampleSize=20;assert(b.length>=32);
 assert.equal(b[28],expectedInstrument,'Unexpected sampler instrument');
 const count=b.readUInt32LE(16),start=12+b.readInt32LE(12);
 const pcmCount=b.readUInt32LE(24),pcmStart=20+b.readInt32LE(20);
 assert(count>0&&count<=128&&start>=32&&start+count*sampleSize<=b.length,'Invalid sampler descriptors');
 assert(pcmCount>0&&pcmStart>=32&&pcmStart+pcmCount*2<=b.length,'Invalid PCM bounds');
 const samples=Array.from({length:count},(_,i)=>decodeSample(b,start+i*sampleSize));
 for(const s of samples){assert(Number.isFinite(s.tuning)&&s.tuning>0&&s.tuning<16);assert(s.minNote<=s.maxNote&&s.maxNote<=127&&s.minVelocity<=s.maxVelocity&&s.maxVelocity<=127);assert(s.sampleLength>1&&s.sampleOffset+s.sampleLength<=pcmCount);}
 const volume=b.readFloatLE(0),release=b.readFloatLE(4);
 assert(Number.isFinite(volume)&&volume>=0&&volume<=4&&Number.isFinite(release)&&release>0&&release<=(expectedInstrument===4?10:5));
 return {b,samples,pcmStart,volume,release,sha256:hash(b)};
}
function render(notes,sampler,seconds=SECONDS){
 assert(Number.isFinite(seconds)&&seconds>0&&seconds<=60);const frames=Math.round(seconds*RATE),mix=new Float64Array(frames);
 let renderedNotes=0;
 for(const n of notes){
  if(n.start>=seconds*1000)continue;
  const s=sampler.samples.find(s=>n.note>=s.minNote&&n.note<=s.maxNote&&n.velocity>=s.minVelocity&&n.velocity<=s.maxVelocity);
  assert(s,`No native sample for note ${n.note} velocity ${n.velocity}`);
  // Sampler tuning is relative to MIDI 60. At 48 kHz the native samples'
  // autocorrelation agrees with their expected base pitches (see README).
  const step=s.isPitched?s.tuning*Math.pow(2,(n.note-60)/12):1;
  const start=Math.round(n.start*RATE/1000),off=Math.round(n.end*RATE/1000),release=sampler.release*RATE;
  const end=Math.min(frames,off+Math.ceil(release),start+Math.floor((s.sampleLength-1)/step));
  const gain=sampler.volume*n.velocity/127*n.volume/127;
  for(let i=start;i<end;i++){
   const at=(i-start)*step,j=Math.floor(at),frac=at-j;
   const a=sampler.b.readInt16LE(sampler.pcmStart+2*(s.sampleOffset+j));
   const b=sampler.b.readInt16LE(sampler.pcmStart+2*(s.sampleOffset+j+1));
   const envelope=i<off?1:Math.max(0,1-(i-off)/release);
   mix[i]+=(a+(b-a)*frac)/32768*gain*envelope;
  }
  renderedNotes++;
 }
 let peak=0;for(const x of mix){assert(Number.isFinite(x));peak=Math.max(peak,Math.abs(x));}assert(peak>0,'Silent render');
 const gain=Math.min(0.55/peak,2),data=Buffer.alloc(frames*2);let sum=0,outPeak=0;
 for(let i=0;i<frames;i++){
  const fade=Math.min(1,i/(RATE*.005),(frames-1-i)/(RATE*.2));
  const value=mix[i]*gain*Math.max(0,fade);assert(Math.abs(value)<=0.551);
  data.writeInt16LE(Math.round(value*32767),i*2);sum+=value*value;outPeak=Math.max(outPeak,Math.abs(value));
 }
 const h=Buffer.alloc(44);h.write('RIFF');h.writeUInt32LE(36+data.length,4);h.write('WAVEfmt ',8);h.writeUInt32LE(16,16);h.writeUInt16LE(1,20);h.writeUInt16LE(1,22);h.writeUInt32LE(RATE,24);h.writeUInt32LE(RATE*2,28);h.writeUInt16LE(2,32);h.writeUInt16LE(16,34);h.write('data',36);h.writeUInt32LE(data.length,40);
 return {wav:Buffer.concat([h,data]),frames,renderedNotes,peak:outPeak,rms:Math.sqrt(sum/frames)};
}
function catalogueSongs(g){
 const collection=g.read(g.list('keen::MidiSongCollection')[0]),seen=new Set();
 return collection.songCollection.map(id=>{
  const resource=g.list('keen::MidiSongResource').find(r=>r.guid===id);assert(resource,'Missing collection song');
  const song=g.read(resource),midiResource=g.list('keen::MidiResource').find(r=>r.guid===song.midiSong);assert(midiResource);
  const midi=g.read(midiResource),match=/^Musical_Instruments_Demo_(\d+)__?MIDI$/.exec(midi.debugName);assert(match,'Unknown song identity');
  const number=Number(match[1]);assert(number>=1&&number<=15&&!seen.has(number),'Duplicate/out-of-range song');seen.add(number);
  assert(!midi.isSMPTE&&Number.isInteger(midi.songDurationMS)&&midi.songDurationMS>0&&midi.songDurationMS<=55000);
  const track=midi.tracks.find(t=>t.instrument==='Lute'&&t.role==='Lead');assert(track,'Song has no lute Lead');
  return {id:`lute-${String(number).padStart(2,'0')}`,resource,song,midiResource,midi,track};
 }).sort((a,b)=>a.id.localeCompare(b.id));
}
const parts = Object.freeze({ Flute: 2, Hangdrum: 6, DounDoun: 4, Harp: 3 });
const leads = Object.freeze(Array.from({length:15}, (_,i) => 'lute-'+String(i+1).padStart(2,'0')+'.wav'));
const backing = Object.freeze(Object.keys(parts).flatMap(name => leads.map(file => file.slice(0,-4)+'-'+name+'.wav')));
function renderBand(g,collection,songs,output){
 const resources=g.list('keen::SamplerInstrumentResource'),records=[];
 for(const [name,index] of Object.entries(parts)){
  const instrument=resources.find(r=>r.guid===collection.sampleCollection['samples'+name]);
  assert(instrument,'Missing sampler for '+name);
  const sampler=readSampler(g,instrument,index);
  for(const song of songs){
   const tracks=song.midi.tracks.filter(t=>t.instrument===name&&t.events.some(e=>e.subType===9&&e.param2>0));
   const track=tracks.find(t=>t.role==='Back')??tracks[0];
   assert(track,'Missing '+name+' part for '+song.id);
   const duration=song.midi.songDurationMS;
   const result=render(notesFrom(track,duration,true),sampler,duration/1000+Math.min(1,sampler.release));
   assert(result.renderedNotes>0&&result.rms>0,'Empty backing track for '+song.id);
   const file=song.id+'-'+name+'.wav';
   fs.writeFileSync(path.join(output,file),result.wav,{flag:'wx'});
   records.push({file,durationMs:Math.round(result.frames*1000/RATE),sha256:hash(result.wav)});
  }
 }
 return records;
}
function renderCatalogue(output,{gameDirectory=DEFAULT_GAME}={}){
 assert(output&&path.isAbsolute(output),'Pass an absolute private-cache directory');
 assert(!fs.existsSync(output),'Refusing to overwrite a prior catalogue');
 const g=new GameMusicReader(gameDirectory);
 const songs=catalogueSongs(g);assert.equal(songs.length,15);
 const collection=g.read(g.list('keen::MidiSongCollection')[0]);
 const resource=g.list('keen::SamplerInstrumentResource').find(r=>r.guid===collection.sampleCollection.samplesLute);assert(resource);
 const sampler=readSampler(g,resource);fs.mkdirSync(output,{recursive:true});const records=[];
 for(const song of songs){
  const seconds=(song.midi.songDurationMS+Math.ceil(sampler.release*1000))/1000;
  const result=render(notesFrom(song.track,song.midi.songDurationMS),sampler,seconds);
  assert(result.renderedNotes>0&&result.rms>.001);
  const file=song.id+'.wav';fs.writeFileSync(path.join(output,file),result.wav,{flag:'wx'});
  records.push({id:song.id,file,title:`Lute tune ${song.id.slice(-2)}${song.song.defaultForInstrument==='Lute'?' (default)':''}`,songGuid:song.resource.guid,midiGuid:song.midiResource.guid,debugName:song.midi.debugName,track:song.track.name,sourceDurationMs:song.midi.songDurationMS,durationMs:Math.round(seconds*1000),frames:result.frames,renderedNotes:result.renderedNotes,peak:result.peak,rms:result.rms,unappliedCC74:song.track.events.filter(e=>e.subType===11&&e.param1===74).length,sha256:hash(result.wav)});
 }
 // Keep game extraction at its original fifteen tunes. The sixteenth has
 // no native GUID or MIDI asset. Its five stems are synthesized locally.
 const band=renderBand(g,collection,songs,output);
 const [lead,...parts]=stars.render(output).map(file=>({
  file,durationMs:stars.durationMs,sha256:hash(fs.readFileSync(path.join(output,file)))
 }));
 records.push({...lead,id:'lute-16',title:'The Borrowed Stars',synthesized:true,frames:RATE*60});
 const metadata={gameVersion:g.version,sampleRate:RATE,samplesSHA256:sampler.sha256,privateGameAssets:true,played:false,installed:false,
  scope:'Fifteen game tunes with approximate release and one synthesized score. No native unlock filtering.',
  songs:records,backing:[...band,...parts]};
 fs.writeFileSync(path.join(output,'catalogue.private.json'),JSON.stringify(metadata,null,2),{flag:'wx'});
 return {output,songs:records.length,durationsMs:records.map(s=>s.durationMs),played:false,installed:false};
}
function main(){
 const args=process.argv.slice(2);let gameDirectory=DEFAULT_GAME;
 const gameFlag=args.indexOf('--game');
 if(gameFlag!==-1){assert(args[gameFlag+1]&&!args[gameFlag+1].startsWith('--'),'--game needs an absolute game folder');gameDirectory=args[gameFlag+1];args.splice(gameFlag,2);}
 if(args[0]==='--catalogue'){assert.equal(args.length,2,'Usage: --catalogue <private-directory> [--game <game-folder>]');console.log(JSON.stringify(renderCatalogue(args[1],{gameDirectory})));return;}
 assert.equal(args.length,1,'Pass a private WAV output path and optional --game folder');
 const output=args[0];assert(output&&path.isAbsolute(output),'Pass an absolute private-cache WAV path');
 assert(!fs.existsSync(output),'Refusing to overwrite an existing audio trial');
 assert(!fs.existsSync(output+'.json'),'Refusing to overwrite an existing audio manifest');
 const g=new GameMusicReader(gameDirectory);
 assert(supportsVersion(g.version),'Game changed; verify sampler layout and sample rate before rendering');
 const song=g.list('keen::MidiSongResource').map(r=>({r,data:g.read(r)})).find(s=>s.data.defaultForInstrument==='Lute');assert(song);
 const midiResource=g.list('keen::MidiResource').find(r=>r.guid===song.data.midiSong);assert(midiResource);
 const midi=g.read(midiResource);assert(!midi.isSMPTE&&midi.songDurationMS>=SECONDS*1000);
 const track=midi.tracks.find(t=>t.instrument==='Lute'&&t.role==='Lead');assert(track);
 const collection=g.read(g.list('keen::MidiSongCollection')[0]);assert(collection.songCollection.includes(song.r.guid));
 const sampleResource=g.list('keen::SamplerInstrumentResource').find(r=>r.guid===collection.sampleCollection.samplesLute);assert(sampleResource);
 const sampler=readSampler(g,sampleResource),result=render(notesFrom(track,midi.songDurationMS),sampler);
 assert(result.renderedNotes>0&&result.rms>0.001);
 fs.mkdirSync(path.dirname(output),{recursive:true});fs.writeFileSync(output,result.wav,{flag:'wx'});
 const record={status:'Private standalone audio candidate; not played, not attached to NPC',gameVersion:g.version,songGuid:song.r.guid,midiGuid:midiResource.guid,debugName:midi.debugName,track:track.name,sourceSongDurationMS:midi.songDurationMS,previewDurationMS:SECONDS*1000,sampleRate:RATE,samplesGuid:sampleResource.guid,midiSHA256:hash(g.raw(midiResource)),samplesSHA256:sampler.sha256,wavSHA256:hash(result.wav),frames:result.frames,renderedNotes:result.renderedNotes,peak:result.peak,rms:result.rms,limitations:['Solo-local shared playback only','First 15 seconds of the default lute song; native samples with approximate release envelope','Native player instrument action, positional audio and NPC synchronization unproven','Unlocked song catalogue not implemented','Generated game audio must not be distributed']};
 fs.writeFileSync(output+'.json',JSON.stringify(record,null,2),{flag:'wx'});console.log(JSON.stringify({...record,output},null,2));
}
module.exports={notesFrom,readSampler,render,catalogueSongs,renderCatalogue,leads,backing};if(require.main===module)main();
