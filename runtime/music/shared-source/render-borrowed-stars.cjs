'use strict';
// The Borrowed Stars. Offline rendering of the supplied score for the five
// Festival voices. Uses no game assets or third-party packages.
// Invoked by prepare-music.cjs. The optional stereo rehearsal stays local.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {sin, cos, exp, min, sqrt, PI} = Math;
const tau = 2 * PI;
const rate = 48000;
const durationMs = 60000;
const frames = rate * durationMs / 1000;
const names = Object.freeze(['', '-Flute', '-Hangdrum', '-DounDoun', '-Harp'].map(s => 'lute-16' + s + '.wav'));
const [lute, flute, pan, drum, harp] = names.map((_, i) => i);
const samples = d => Math.round(d * rate);
const hz = n => 440 * 2 ** ((n - 69) / 12);

// The pitches, cue times, chord voicings and synthesis envelopes follow the
// original score. The five stems split the timbres by musical function. Stereo
// rendering also follows the original panning, optional for rehearsal only.
function play({bell, pluck, choir, thud, rush, zip, collapse}) {
  function chord(at, notes, d = 3, gain = 1, brightness = .33) {
    notes.forEach((n, i) => choir(at + .026*i, n, d, (i ? .083 : .171)*gain,
      i%2 ? -.23 : .23, brightness, i ? flute : lute));
  }
  function answer(at, notes, gain = 1) {
    [0,1,2,3,4,3,2,1,3,4,5,4].forEach((k, i) =>
      pluck(at + .25*i, notes[k], gain*[.155,.067,.094,.063,.13,.064][i%6],
        .61*sin(.67*i + at), .71, harp));
  }
  bell(.09, 74, .18, -.1);
  chord(0, [38,45,57,64], 4.25, .78, .14);
  [50,57,62,64,69,74,76,81].forEach((n,i) => pluck(.63+.21*i,n,.098,-.65+.18*i));
  for (const [a,n,p] of [[1.11,69,.64],[2.28,77,-.36],[2.92,76,-.26],[3.25,74,-.48],
    [4.05,69,.58],[5.06,72,.2],[5.81,69,-.28],[6.05,67,.2]]) bell(a,n,.105,p);
  chord(4.1,[34,41,53,60,65],2.5,.84);
  answer(4,[46,53,58,60,65,69],.82);

  // Three impacts, then six formations at six beats each.
  const changes = [
    [[31,43,50,57,62],[43,50,55,57,62,65],[74,77,76,74]],
    [[33,40,52,55,61],[45,52,57,61,64,67],[76,81,79,76]],
    [[26,45,53,57,62],[50,57,62,65,69,76],[81,77,76,74]],
    [[34,41,50,57,60],[46,53,58,62,65,69],[77,81,84,81]],
    [[29,41,48,57,64],[41,48,53,57,60,64],[79,81,76,72]],
    [[36,43,52,55,62],[48,55,60,64,67,74],[76,79,84,81]],
    [[31,43,50,58,65],[43,50,55,58,62,65],[82,81,77,74]],
    [[33,45,55,61,64],[45,52,57,61,64,67],[76,79,76,73]]
  ];
  changes.forEach(([low,arp,mel],i) => {
    const a = 7+3*i;
    chord(a-.22,low,2.86,1.03,.4);
    answer(a,arp,i<2 ? .88 : 1.05);
    thud(a,low[0],i<3 ? .47 : .31);
    if (i<3) { zip(a,.51,.084,i%2 ? -.45 : .45); rush(a,.95,.043); }
    mel.forEach((n,j) => {
      const b = a+[0,1,1.5,2.5][j];
      bell(b,n,[.111,.07,.079,.063][j],j%2 ? -.34 : .34);
      if (i>1) pluck(b+.04,n-12,.121,-.15);
    });
    if (i>1) {
      thud(a+1.5,low[0]+7,.186);
      for (const k of [1,2.25,2.75]) rush(a+k,.12,.016,.25,true);
    }
  });
  zip(31,.91,.087,0); thud(31,26,.33); bell(31,86,.157);
  collapse();
  bell(31.74,74,.086); bell(33.3,69,.142,-.32); bell(33.47,76,.16,.32);

  // The eyes, wings, armour and opposing streams.
  for (let k=0;k<24;k++) zip(33.4+k*.132,.21,.016,.76*sin(k*4.5));
  rush(32.84,3.4,.049);
  const battle = [
    [[26,38,45,53,57,64],[50,57,62,65,69,76]],
    [[34,41,50,53,60,65],[46,53,58,62,65,69]],
    [[31,43,46,55,62],[43,50,55,58,62,67]],
    [[33,40,49,55,61,64],[45,52,57,61,64,67]],
    [[26,38,45,53,57,64],[50,57,62,65,69,76]],
    [[29,41,48,53,57,64],[41,48,53,57,60,64]]
  ];
  battle.forEach(([lo,notes],i) => {
    const a = 33+3*i;
    chord(a-.04,lo,3,i ? 1.27 : .86,.55);
    if (i) answer(a,notes,1.08);
    if (i>0 && i<5) {
      thud(a,lo[0],.54);
      for (const k of [.75,1.5,2.5]) thud(a+k,lo[0]+7,.166);
    }
    notes.forEach((n,k) => pluck(a+.5*k,n+(i ? 0 : 12),.126,.62*sin(k*3.48)));
  });
  [74,76,77,81,84,81,79,77,74,73,76,81,86,81,77,76,72,69].forEach((n,i) => {
    const a=33+i;
    bell(a,n,.11,.35*sin(a));
    if (i>1) choir(a,n-12,1.19,.108,.39,.47);
  });
  for (const a of [36,38.6,40.23,40.74,42.12,43.5,45,46,46.45,46.9,47.35]) {
    const p=sin(3.7*a)*.48;
    if (a===40.23 || a===40.74) rush(a,4.8-(a-40),.036,p,true);
    else {
      rush(a-.36,.82,.058,p);
      if (a>=45) thud(a,26,.29);
    }
  }
  zip(45,1.46,.104,0);
  for (let j=0;j<33;j++)
    bell(45+j*.158,[86,81,77,76,74,69,65,64,62,60,57,53][j%12],.053,.7*sin(j*3.1));

  // Each light returns. The opening note has the last word.
  chord(50.86,[34,41,50,57,60],2.81,.71,.21);
  chord(53.87,[38,45,57,62,64],3.45,.74,.18);
  [53,58,62,65,69,72,77,76,74,69,65,62,50,57,62,64,69,74,76,81].forEach((n,i) =>
    pluck(51+.286*i,n,.105,.65*sin(i)));
  for (const [a,n] of [[51,77],[52.11,76],[53.3,72],[54,69],[55.06,65],[56.2,64],[58.09,74]])
    bell(a,n,.109);
}

// Xorshift stream and polar normal sampler. Reset for every render.
function synth(preview) {
  let state = 331;
  function random() {
    state ^= state << 13; state ^= state >>> 17; state ^= state << 5;
    return (state >>> 0) / 4294967296;
  }
  function noise(d, lo, hi) {
    const y = new Float64Array(samples(d));
    for (let i=0;i<y.length;) {
      const u=2*random()-1, v=2*random()-1, r=u*u+v*v;
      if (!r || r>=1) continue;
      const norm=sqrt(-2*Math.log(r)/r);
      y[i++]=u*norm;
      if (i<y.length) y[i++]=v*norm;
    }
    // Two-pole Butterworth prototype. Transform the conjugate pole pair to
    // bandpass then apply the bilinear transform, with a zero at DC and Nyquist.
    const low=Math.tan(PI*lo/rate), high=Math.tan(PI*hi/rate);
    const q=(high-low)/(2*sqrt(2)), x=-low*high, length=Math.hypot(x,2*q*q);
    for (const sign of [-1,1]) {
      const re=-q+sign*sqrt((length+x)/2), im=q-sign*sqrt((length-x)/2);
      const den=(1-re)**2+im*im, a=2*(1-re*re-im*im)/den, b=((1+re)**2+im*im)/den;
      let z1=0,z2=0;
      for (let i=0;i<y.length;i++) {
        const sample=y[i], v=sample+z1;
        z1=z2+a*v; z2=-sample-b*v;
        y[i]=v;
      }
    }
    let sum=0, ss=0;
    for (let i=0;i<y.length;i++) { sum+=y[i]; ss+=y[i]*y[i]; }
    const k=1/sqrt(ss/y.length-(sum/y.length)**2);
    for (let i=0;i<y.length;i++) y[i]*=k;
    return y;
  }
  const channels = Array.from({length:preview ? 7 : 5}, () => new Float32Array(frames));
  function add(part,a,d,v,p,voice) {
    const start=samples(a), len=min(samples(d),frames-start);
    const stem=channels[part], left=channels[5], right=channels[6];
    const l=sqrt((1-p)*.5), r=sqrt((1+p)*.5), mono=(l+r)*.5;
    for (let i=0;i<len;i++) {
      const j=start+i, sample=v*voice(i/rate,i);
      stem[j]+=sample*mono;
      if (preview) { left[j]+=sample*l; right[j]+=sample*r; }
    }
  }
  function pluck(a,n,v=.15,p=0,b=1,part=lute) {
    const f=tau*hz(n), decay=1.65+.012*(n-60), h=noise(3.75,900,5300);
    add(part,a,3.75,v,p,(t,i) => {
      const w=f*t, e=exp(-decay*t);
      let y=sin(w)*e+(.55*sin(2.002*w)+.22*sin(3.004*w)+b*.14*sin(4.015*w))*exp(-2.5*decay*t);
      y+=b*(.15*sin(5.44*w)+.08*sin(7.71*w))*exp(-13*t)+.04*h[i]*exp(-26*t);
      return y*(1-exp(-380*t));
    });
  }
  function bell(a,n,v=.16,p=0) {
    const f=tau*hz(n);
    add(pan,a,5,v,p,t => {
      const w=f*t;
      const y=sin(w)+.41*sin(w*1.003)+.32*sin(2.001*w)*exp(-t*1.7)+.115*sin(3.56*w)*exp(-t*3);
      return y*exp(-t*1.08)*(1-exp(-210*t));
    });
  }
  function choir(a,n,d,v,p=0,br=.3,part=flute) {
    const f=hz(n);
    const amps=Array.from({length:9},(_,i) => {
      const h=i+1, g=f*h;
      return .86/h**1.45+br*(.78*exp(-(((g-680)/220)**2))+.31*exp(-(((g-1130)/193)**2)));
    });
    for (const k of [-1,1]) {
      const phase=random()*4;
      add(part,a,d+.9,v*.58,p+.28*k,t => {
        const w=tau*f*t*(1+k*.0027)+phase+.06*sin(5*t)+.057*sin(tau*5.16*t+3*k)+.67*sin(1.3*t+k);
        const c=2*cos(w);
        let y=0,prev=0,current=sin(w);
        for (let h=0;h<9;h++) {
          y+=amps[h]*current;
          const next=c*current-prev; prev=current; current=next;
        }
        return y*(min(t/.62,1)*min((d+.9-t)/1.2,1))**1.3*(.84+.15*sin(3.32*t+k*.7));
      });
    }
  }
  function thud(a,n,v=.35) {
    const f=tau*hz(n), low=noise(2.3,43,130), top=noise(2.3,170,1300);
    add(drum,a,2.3,v,0,(t,i) => {
      const tone=sin(f*t+10*(1-exp(-t*36)))+.41*sin(1.51*f*t+7*(1-exp(-t*50)));
      return (tone*exp(-3*t)+low[i]*exp(-t*5)*.38+.16*top[i]*exp(-t*28))*(1-exp(-t*390));
    });
  }
  function rush(a,d,v,p=0,high=false) {
    const h=high ? noise(d,380,3100) : noise(d,50,455);
    const air=high ? null : noise(d,610,2788);
    add(drum,a,d,v,p,(t,i) => (h[i]+(air ? air[i]*.24 : 0))*sin(t*PI/d)**2);
  }
  function zip(a,d,v,p) {
    const h=noise(d,210,3280);
    add(drum,a-d,d,v,p,(t,i) =>
      (sin(tau*(92*t+t**3/d**2*202))*.45+h[i])*sin(PI*(t/d)**1.82)**1.75);
  }
  function collapse() {
    for (const ch of channels) {
      for (let i=samples(31.05);i<frames;i++) ch[i]*=1-.94*min((i/rate-31.05)/.59,1);
    }
  }
  play({bell,pluck,choir,thud,rush,zip,collapse});
  return {channels,noise};
}

// A 3.9 second noise impulse, convolved in blocks. Reuse the same mono
// response for all five stems so summing them retains one coherent room.
function room({channels,noise}) {
  const n=1<<19, size=samples(3.9), stride=n-size+1;
  const swap=new Uint32Array(n), cs=new Float64Array(n/2), sn=new Float64Array(n/2);
  for (let i=1;i<n;i++) swap[i]=(swap[i>>1]>>>1) | ((i&1)*(n/2));
  for (let i=0;i<n/2;i++) { cs[i]=cos(tau*i/n); sn[i]=sin(tau*i/n); }
  function transform(r,im,dir) {
    for (let i=1;i<n;i++) {
      const j=swap[i];
      if (j<=i) continue;
      let t=r[i]; r[i]=r[j]; r[j]=t;
      t=im[i]; im[i]=im[j]; im[j]=t;
    }
    for (let len=2;len<=n;len*=2) {
      const half=len/2, step=n/len;
      for (let k=0;k<n;k+=len) {
        for (let i=k,t=0;i<k+half;i++,t+=step) {
          const j=i+half, c=cs[t], s=dir*sn[t];
          const x=c*r[j]-s*im[j], y=s*r[j]+c*im[j];
          r[j]=r[i]-x; im[j]=im[i]-y;
          r[i]+=x; im[i]+=y;
        }
      }
    }
  }
  const rr=new Float64Array(n), ri=new Float64Array(n);
  const xr=new Float64Array(n), xi=new Float64Array(n);
  function impulse() {
    const h=noise(3.9,110,5700);
    let energy=0;
    for (let i=0;i<size;i++) {
      h[i]*=exp(-i/rate*1.94)*min(i/rate/.096,1);
      energy+=h[i]*h[i];
    }
    rr.fill(0); ri.fill(0);
    for (let i=0;i<size;i++) rr[i]=.39*h[i]/sqrt(energy)/n;
    transform(rr,ri,-1);
  }
  // Two real channels at a time, one in each component of a complex signal.
  function wet(a,b) {
    const dry=a.slice(), other=b && b.slice();
    for (let offset=0;offset<frames;offset+=stride) {
      xr.fill(0); xi.fill(0);
      xr.set(dry.subarray(offset,offset+stride));
      if (b) xi.set(other.subarray(offset,offset+stride));
      transform(xr,xi,-1);
      for (let i=0;i<n;i++) {
        const r=xr[i]*rr[i]-xi[i]*ri[i];
        xi[i]=xr[i]*ri[i]+xi[i]*rr[i]; xr[i]=r;
      }
      transform(xr,xi,1);
      const count=min(frames-offset,n);
      for (let i=0;i<count;i++) {
        a[offset+i]+=xr[i];
        if (b) b[offset+i]+=xi[i];
      }
    }
  }
  impulse();
  wet(channels[0],channels[1]); wet(channels[2],channels[3]); wet(channels[4]);
  if (channels.length===7) {
    wet(channels[5]);
    impulse(); wet(channels[6]);
  }
}

// Apply the same limiter gain to every voice to preserve the balance if one
// performer sits out. Leave headroom in the combined mono mix and at its edges.
function master(channels) {
  for (let i=0;i<frames;i++) {
    const fade=min(i/samples(.024),1)*min((frames-1-i)/samples(1.58),1);
    let sum=0;
    for (let j=0;j<5;j++) sum+=channels[j][i];
    const x=sum*fade*1.17;
    const gain=(x ? Math.tanh(x)/x : 1)*fade*1.17*.94;
    for (let j=0;j<5;j++) channels[j][i]*=gain;
    for (let j=5;j<channels.length;j++) channels[j][i]=.94*Math.tanh(channels[j][i]*fade*1.17);
  }
}
function wave(channels) {
  const count=channels.length, bytes=frames*2*count;
  const out=Buffer.alloc(44+bytes);
  out.write('RIFF'); out.writeUInt32LE(bytes+36,4);
  out.write('WAVEfmt ',8); out.writeUInt32LE(16,16);
  out.writeUInt16LE(1,20); out.writeUInt16LE(count,22); out.writeUInt32LE(rate,24);
  out.writeUInt32LE(rate*2*count,28); out.writeUInt16LE(2*count,32); out.writeUInt16LE(16,34);
  out.write('data',36); out.writeUInt32LE(bytes,40);
  let off=44;
  for (let i=0;i<frames;i++) {
    for (let j=0;j<count;j++) {
      const v=channels[j][i];
      if (!Number.isFinite(v) || Math.abs(v)>1) throw new Error('Invalid synthesized sample');
      out.writeInt16LE(Math.round(v*32767),off); off+=2;
    }
  }
  return out;
}
function render(outDir,{preview=false}={}) {
  const files=preview ? [...names,'The Borrowed Stars.wav'] : [...names];
  const folder=fs.lstatSync(outDir);
  assert(folder.isDirectory() && !folder.isSymbolicLink(), 'Expected a real prepared folder');
  for (const file of files) assert(!fs.existsSync(path.join(outDir,file)), 'Existing music file: '+file);
  const audio=synth(preview);
  room(audio); master(audio.channels);
  for (const [i,file] of files.entries()) {
    const channels=i===5 ? audio.channels.slice(5) : [audio.channels[i]];
    fs.writeFileSync(path.join(outDir,file),wave(channels),{flag:'wx'});
  }
  return files;
}
module.exports={render,names,durationMs,play};
