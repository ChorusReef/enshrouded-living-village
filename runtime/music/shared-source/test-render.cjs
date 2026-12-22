// Asset-free DSP/parse checks. No files, game, speakers or synthetic song output.
const assert=require('assert/strict');
const {notesFrom,render}=require('./render-game-lute.cjs');
const event=(timestamp,subType,param1,param2)=>({timestamp,eventType:0,subType,param1,param2});
const track={events:[event(0,11,7,80),event(0,9,60,64),event(100,9,60,70),event(200,8,60,0),event(300,9,60,0)]};
const notes=notesFrom(track,1000);
assert.equal(notes.length,2);assert.equal(notes[0].end,200);assert.equal(notes[1].end,300);assert.equal(notes[0].volume,80);
assert.equal(notesFrom({events:[event(0,9,60,64)]},1000)[0].end,1000);
assert.deepEqual(notesFrom({events:[...track.events,event(400,11,74,55)]},1000),notes); // unapplied timbre must not alter notes
for(const events of [[event(200,9,60,64),event(100,8,60,0)],[event(1001,9,60,64)],[event(0,9,-1,64)],[event(0,9,60,128)],[event(0,12,0,0)],[event(1,11,7,80)],[event(0,11,64,127)]])assert.throws(()=>notesFrom({events},1000));

// A fixed test waveform lets us independently count a 2x pitch change and
// verify silence after note-off + release. It is never saved or played.
const b=Buffer.alloc(60000*2);for(let i=0;i<60000;i++)b.writeInt16LE(Math.round(8000*Math.sin(i*2*Math.PI/128)),i*2);
const sampler={b,pcmStart:0,volume:1,release:.1,samples:[{minNote:0,maxNote:127,minVelocity:0,maxVelocity:127,isPitched:true,tuning:1,sampleOffset:0,sampleLength:60000}]};
const note=key=>({note:key,velocity:80,start:0,end:250,volume:80});
const low=render([note(60)],sampler,1),high=render([note(72)],sampler,1);
function crossings(wav){let count=0;for(let i=2401;i<9600;i++)if(wav.readInt16LE(44+2*(i-1))<0&&wav.readInt16LE(44+2*i)>=0)count++;return count;}
const ratio=crossings(high.wav)/crossings(low.wav);assert(ratio>1.95&&ratio<2.05);
assert.equal(low.wav.length,44+48000*2);assert.equal(low.wav.readUInt32LE(24),48000);assert.equal(low.wav.readUInt32LE(40),96000);
assert(low.peak>0&&low.peak<=.551&&low.rms>0);
for(let i=20000;i<30000;i++)assert.equal(low.wav.readInt16LE(44+2*i),0);
assert.equal(low.wav.readInt16LE(44),0);assert.equal(low.wav.readInt16LE(low.wav.length-2),0);
assert.throws(()=>render([note(60)],sampler,61));assert.throws(()=>render([note(60)],sampler,0));assert.throws(()=>render([note(60)],sampler,NaN));
const full=render([note(60)],sampler,60);assert.equal(full.wav.length,44+60*48000*2);
assert.throws(()=>render([note(60)],{...sampler,samples:[]},1));
// Feed the same cue emitter as the player renderer into event sinks. A change
// to these beats should also be reflected in the airborne choreography.
const stars=require('./render-borrowed-stars.cjs');
assert.equal(stars.durationMs,60000);
assert.deepEqual(stars.names,['','-Flute','-Hangdrum','-DounDoun','-Harp'].map(p=>'lute-16'+p+'.wav'));
const events={};
stars.play(Object.fromEntries(['bell','choir','pluck','rush','zip','thud','collapse'].map(key=>{
  events[key]=[];
  return [key,(...args)=>events[key].push(args)];
})));
assert.deepEqual(Object.values(events).map(e=>e.length),[103,110,256,33,29,36,1]);
for(const t of [7,10,13,16,19,22,25,28,31,36,39,42,45])assert(events.thud.some(([at])=>at===t));
for(const [t,n] of [[.09,74],[31.74,74],[33.3,69],[33.47,76],[58.09,74]])
  assert(events.bell.some(([at,note])=>at===t && note===n));
assert(events.zip.some(([at,length])=>at===45 && length===1.46));
assert(events.rush.some(([at])=>at===40.23));
console.log('PASS The Borrowed Stars score timing, melody, impacts, last bell and five file names');
console.log('PASS: MIDI ordering/ranges, overlapping-note pairing, 2x pitch, note-off/release silence, WAV bounds and fades; no audio played');
