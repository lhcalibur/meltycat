// The music act's three songs, played live by a small synth: no audio files, and nothing sounds until the reader
// presses a button. Each song is a short arrangement of sixteenth-note steps; site.js calls play() a little ahead of
// each step, at the same times it hands the cat its beats.
'use strict';
const Band = (() => {
let ctx = null, master = null, reverbIn = null, analyser = null, noise = null, crackle = null, S = null;
const hz = m => 440 * 2 ** ((m - 69) / 12);
const vary = (v, by = .12) => v * (1 - by / 2 + Math.random() * by);

// Called from a click: browsers only let a page make sound after the reader asks for it.
function unlock() {
  if (!ctx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return false;
    ctx = new AC();
    // On an iPhone, page audio follows the silent switch unless it says it is playback.
    try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch (e) {}
    // A limiter, then a soft clip: the compressor adds its own make-up gain, so the clip keeps peaks below full scale.
    const limit = ctx.createDynamicsCompressor(), clip = ctx.createWaveShaper(), curve = new Float32Array(1024);
    limit.threshold.value = -10; limit.knee.value = 4; limit.ratio.value = 12; limit.attack.value = .003; limit.release.value = .15;
    for (let i = 0; i < curve.length; i++) curve[i] = .95 * Math.tanh(1.3 * (i / 511.5 - 1)) / Math.tanh(1.3);
    clip.curve = curve;
    master = ctx.createGain();
    master.gain.value = .5;
    analyser = ctx.createAnalyser();
    analyser.fftSize = 512; analyser.smoothingTimeConstant = .7;
    master.connect(limit).connect(clip).connect(ctx.destination);
    clip.connect(analyser);
    noise = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate);
    const d = noise.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
    // A record's surface: sparse clicks over a faint hiss.
    crackle = ctx.createBuffer(1, ctx.sampleRate * 3, ctx.sampleRate);
    const c = crackle.getChannelData(0);
    for (let i = 0; i < c.length; i++) c[i] = (Math.random() * 2 - 1) * .012;
    for (let k = 0; k < 140; k++) {
      const at = Math.floor(Math.random() * (c.length - 40)), v = (Math.random() < .5 ? -1 : 1) * (.2 + Math.random() * .6);
      for (let j = 0; j < 30; j++) c[at + j] += v * Math.exp(-j / 4);
    }
    // A room's tail: decaying stereo noise.
    const len = ctx.sampleRate * 2.6, ir = ctx.createBuffer(2, len, ctx.sampleRate);
    for (let ch = 0; ch < 2; ch++) {
      const x = ir.getChannelData(ch);
      for (let i = 0; i < len; i++) x[i] = (Math.random() * 2 - 1) * (1 - i / len) ** 3.2;
    }
    const room = ctx.createConvolver();
    room.buffer = ir;
    reverbIn = ctx.createGain();
    reverbIn.connect(room).connect(master);
  }
  if (ctx.state !== 'running') ctx.resume();
  // WebKit lets a page sound only once something has played inside the tap itself: a silent blip is enough.
  const blip = ctx.createBufferSource();
  blip.buffer = ctx.createBuffer(1, 1, ctx.sampleRate);
  blip.connect(ctx.destination);
  blip.start(0);
  return true;
}

// Each stretch of playing gets its own mix: a bus that fades out the notes already scheduled ahead when it stops,
// a ducked path for the parts that breathe with the kick, a sweepable synth filter, a ping-pong delay at the song's
// tempo and its share of the room.
function begin(i) {
  if (!ctx) return;
  end();
  const song = songs[i], beat = 60 / song.bpm;
  const bus = ctx.createGain(), trim = ctx.createGain(), tone = ctx.createBiquadFilter(), pump = ctx.createGain(), synth = ctx.createBiquadFilter();
  trim.gain.value = song.level;
  tone.frequency.value = song.warmth || 20000;
  synth.frequency.value = 18000; synth.Q.value = .7;
  bus.connect(trim).connect(tone).connect(master);
  synth.connect(pump).connect(bus);
  const rev = ctx.createGain();
  rev.connect(reverbIn);
  const delayIn = ctx.createGain(), l = ctx.createDelay(2), r = ctx.createDelay(2), back = ctx.createGain(), dark = ctx.createBiquadFilter();
  const pl = ctx.createStereoPanner(), pr = ctx.createStereoPanner();
  l.delayTime.value = r.delayTime.value = beat * .75;
  back.gain.value = .38; dark.frequency.value = 3500; pl.pan.value = -.7; pr.pan.value = .7;
  delayIn.connect(l); l.connect(r); r.connect(dark).connect(back).connect(l);
  l.connect(pl).connect(bus); r.connect(pr).connect(bus);
  S = {song, bus, pump, synth, rev, delayIn, beds: [], wow: null};
  if (song.vinyl) {
    S.beds.push(bed(crackle, .22, 'highpass', 900));
    S.beds.push(bed(noise, .018, 'bandpass', 2600));
    // Tape that has been played too often: the keys drift slowly in pitch.
    const lfo = ctx.createOscillator(), depth = ctx.createGain();
    lfo.frequency.value = .37; depth.gain.value = 9;
    lfo.connect(depth); lfo.start();
    S.wow = depth; S.beds.push(lfo);
  }
}
function bed(buffer, gain, type, freq) {
  const s = ctx.createBufferSource(), f = ctx.createBiquadFilter(), g = ctx.createGain();
  s.buffer = buffer; s.loop = true; f.type = type; f.frequency.value = freq; g.gain.value = gain;
  s.connect(f).connect(g).connect(S.bus);
  s.start();
  return s;
}
function end() {
  if (!S) return;
  const {bus, rev, beds} = S, t = ctx.currentTime;
  S = null;
  for (const g of [bus, rev]) { g.gain.setValueAtTime(1, t); g.gain.linearRampToValueAtTime(0, t + .08); }
  setTimeout(() => { beds.forEach(b => b.stop()); bus.disconnect(); rev.disconnect(); }, 600);
}

// performance.now() seconds to the context's clock, so a drum lands when the cat's head dips. A browser that has
// only just started its audio can report a stale output timestamp, so it is trusted only when it roughly agrees with
// the plain estimate.
function when(sec) {
  const plain = ctx.currentTime + sec - performance.now() / 1000 - (ctx.outputLatency || ctx.baseLatency || 0);
  const ts = ctx.getOutputTimestamp && ctx.getOutputTimestamp();
  const stamped = ts && ts.performanceTime ? ts.contextTime + (sec * 1000 - ts.performanceTime) / 1000 : plain;
  return Math.max(Math.abs(stamped - plain) < .5 ? stamped : plain, ctx.currentTime);
}

// The mixer: a voice goes to the bus, the ducked path or the synth filter, with sends to the room and the delay.
function route(node, o = {}) {
  let n = node;
  if (o.pan) { const p = ctx.createStereoPanner(); p.pan.value = o.pan; n.connect(p); n = p; }
  n.connect(o.to === 'synth' ? S.synth : o.to === 'pump' ? S.pump : S.bus);
  if (o.rev) { const g = ctx.createGain(); g.gain.value = o.rev; n.connect(g).connect(S.rev); }
  if (o.del) { const g = ctx.createGain(); g.gain.value = o.del; n.connect(g).connect(S.delayIn); }
}
function amp(t, peak, attack, decay, sustain, len, release) {
  const g = ctx.createGain(), p = g.gain;
  p.setValueAtTime(0, t);
  p.linearRampToValueAtTime(peak, t + attack);
  p.setTargetAtTime(peak * sustain, t + attack, decay / 3);
  p.setTargetAtTime(0, t + Math.max(len, attack), release / 4);
  return g;
}
function osc(type, f, t, stop) {
  const o = ctx.createOscillator();
  o.type = type; o.frequency.setValueAtTime(f, t);
  o.start(t); o.stop(stop);
  return o;
}
function filter(type, f, q = .7) {
  const b = ctx.createBiquadFilter();
  b.type = type; b.frequency.value = f; b.Q.value = q;
  return b;
}
function hiss(t, stop) {
  const s = ctx.createBufferSource();
  s.buffer = noise; s.start(t, Math.random() * 1.5); s.stop(stop);
  return s;
}
function duck(t, depth, release) {
  const p = S.pump.gain;
  p.setValueAtTime(depth, t);
  p.setTargetAtTime(1, t + .01, release / 3);
}
function sweep(t, from, to, seconds) {
  const f = S.synth.frequency;
  f.setValueAtTime(from, t);
  f.exponentialRampToValueAtTime(to, t + seconds);
}

// Drums.
function kick(t, v = 1, o = {}) {
  const s = osc('sine', o.from || 165, t, t + .6), g = ctx.createGain();
  s.frequency.exponentialRampToValueAtTime(o.to || 47, t + (o.drop || .09));
  g.gain.setValueAtTime(v, t); g.gain.exponentialRampToValueAtTime(.001, t + (o.decay || .42));
  s.connect(g); route(g);
  const c = hiss(t, t + .02), cg = amp(t, v * (o.click ?? .35), .001, .01, 0, .005, .01);
  c.connect(filter('highpass', 1800)).connect(cg); route(cg);
}
function snare(t, v = 1, o = {}) {
  const n = hiss(t, t + .5), g = amp(t, v * .42, .001, o.decay || .17, 0, .01, .1);
  n.connect(filter(o.lofi ? 'bandpass' : 'highpass', o.lofi ? 1700 : 1100, o.lofi ? .9 : .7)).connect(g);
  route(g, {rev: o.rev ?? .25, pan: o.pan});
  const b = osc('triangle', 210, t, t + .2), bg = amp(t, v * .35, .001, .07, 0, .01, .05);
  b.frequency.exponentialRampToValueAtTime(150, t + .08);
  b.connect(bg); route(bg);
}
function clap(t, v = 1, rev = .35) {
  const n = hiss(t, t + .5), g = ctx.createGain(), p = g.gain;
  p.setValueAtTime(0, t);
  for (const k of [0, .011, .022]) { p.setValueAtTime(v * .7, t + k); p.setTargetAtTime(0, t + k + .001, .004); }
  p.setValueAtTime(v * .55, t + .033); p.setTargetAtTime(0, t + .034, .05);
  n.connect(filter('bandpass', 1250, 1.4)).connect(g);
  route(g, {rev});
}
function hat(t, v = 1, open = false, pan = .15) {
  const n = hiss(t, t + .6), g = amp(t, v * .17, .001, open ? .28 : .03, 0, .005, open ? .12 : .02);
  n.connect(filter('highpass', 7200)).connect(filter('lowpass', 12500)).connect(g);
  route(g, {pan});
}
function shaker(t, v = 1) {
  const n = hiss(t, t + .2), g = amp(t, v * .12, .012, .05, 0, .02, .03);
  n.connect(filter('bandpass', 6000, 1.6)).connect(g);
  route(g, {pan: -.25});
}
function rim(t, v = 1) {
  const s = osc('square', 1650, t, t + .06), g = amp(t, v * .12, .001, .02, 0, .005, .02);
  s.connect(filter('bandpass', 1700, 3)).connect(g);
  route(g, {rev: .2, pan: .2});
}
function tom(t, f, v = 1) {
  const s = osc('sine', f * 1.5, t, t + .5), g = amp(t, v * .6, .002, .25, 0, .01, .1);
  s.frequency.exponentialRampToValueAtTime(f, t + .06);
  s.connect(g); route(g, {rev: .2});
}
function crash(t, v = 1) {
  const n = hiss(t, t + 2.6), g = amp(t, v * .13, .002, 1.4, 0, .01, .4);
  n.connect(filter('highpass', 4200)).connect(g);
  route(g, {rev: .4, pan: -.2});
}

// Effects.
function riser(t, seconds, v = 1) {
  const n = hiss(t, t + seconds + .05), f = filter('bandpass', 300, 3), g = ctx.createGain();
  f.frequency.setValueAtTime(300, t); f.frequency.exponentialRampToValueAtTime(9000, t + seconds);
  g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(v * .16, t + seconds); g.gain.linearRampToValueAtTime(0, t + seconds + .03);
  n.connect(f).connect(g); route(g, {rev: .3, del: .15});
  const s = osc('sawtooth', 110, t, t + seconds + .05), sg = ctx.createGain();
  s.frequency.exponentialRampToValueAtTime(880, t + seconds);
  sg.gain.setValueAtTime(0, t); sg.gain.linearRampToValueAtTime(v * .035, t + seconds); sg.gain.linearRampToValueAtTime(0, t + seconds + .03);
  s.connect(filter('lowpass', 2500)).connect(sg); route(sg, {rev: .3});
}
function impact(t, v = 1) {
  const s = osc('sine', 95, t, t + 1.6), g = ctx.createGain();
  s.frequency.exponentialRampToValueAtTime(28, t + 1.1);
  g.gain.setValueAtTime(v * .9, t); g.gain.exponentialRampToValueAtTime(.001, t + 1.4);
  s.connect(g); route(g, {rev: .5});
  crash(t, v);
}
function zap(t, v = 1, from = 2600) {
  const s = osc('sawtooth', from, t, t + .3), g = amp(t, v * .1, .002, .22, 0, .01, .05);
  s.frequency.exponentialRampToValueAtTime(90, t + .24);
  s.connect(filter('lowpass', 5000)).connect(g);
  route(g, {del: .45, rev: .15, pan: .3});
}

// Instruments.
function epiano(t, m, len, v = 1, o = {}) {
  const f = hz(m), stop = t + len + 1;
  for (const [cents, pan] of [[-5, -.3], [5, .3]]) {
    const c = osc('sine', f, t, stop), mod = osc('sine', f, t, stop), tine = osc('sine', f * 14, t, stop);
    const mg = ctx.createGain(), tg = ctx.createGain();
    mg.gain.setValueAtTime(f * (o.bright || 2.2), t); mg.gain.setTargetAtTime(f * .5, t, .25);
    tg.gain.setValueAtTime(f * 1.4, t); tg.gain.setTargetAtTime(0, t, .02);
    mod.connect(mg).connect(c.frequency); tine.connect(tg).connect(c.frequency);
    c.detune.value = cents;
    if (S.wow) S.wow.connect(c.detune);
    const g = amp(t, vary(v) * .07, .003, 1.4, .3, len, .35);
    c.connect(g); route(g, {pan, rev: o.rev ?? .18, del: o.del || 0, to: o.to});
  }
}
function vibes(t, m, len, v = 1) {
  const f = hz(m), stop = t + len + 3, c = osc('sine', f, t, stop), mod = osc('sine', f * 4, t, stop), mg = ctx.createGain();
  mg.gain.setValueAtTime(f * 1.3, t); mg.gain.setTargetAtTime(f * .05, t, .12);
  mod.connect(mg).connect(c.frequency);
  const motor = osc('sine', 5.2, t, stop), depth = ctx.createGain(), trem = ctx.createGain();
  depth.gain.value = .35; trem.gain.value = .65;
  motor.connect(depth).connect(trem.gain);
  const g = amp(t, vary(v) * .11, .002, 2.2, 0, len, 1.2);
  c.connect(trem).connect(g); route(g, {rev: .5, pan: -.2, del: .12});
}
function sub(t, m, len, v = 1) {
  const s = osc('sine', hz(m), t, t + len + .4), g = amp(t, vary(v, .08) * .5, .01, .6, .75, len, .12);
  s.connect(g); route(g);
}
function discoBass(t, m, len, v = 1) {
  const stop = t + len + .3, a = osc('sawtooth', hz(m), t, stop), b = osc('square', hz(m - 12), t, stop);
  const f = filter('lowpass', 2200, 6);
  f.frequency.setValueAtTime(2400, t); f.frequency.setTargetAtTime(320, t, .06);
  const bg = ctx.createGain(); bg.gain.value = .5;
  a.connect(f); b.connect(bg).connect(f);
  const g = amp(t, vary(v) * .2, .004, .2, .45, len, .05);
  f.connect(g); route(g, {to: 'pump'});
}
function bass808(t, m, len, v = 1, glideTo = null) {
  const s = osc('sine', hz(m), t, t + len + .5);
  if (glideTo !== null) s.frequency.setTargetAtTime(hz(glideTo), t + len * .7, .03);
  const drive = ctx.createWaveShaper(), curve = new Float32Array(256);
  for (let i = 0; i < 256; i++) curve[i] = Math.tanh(2.6 * (i / 127.5 - 1));
  drive.curve = curve;
  const g = amp(t, vary(v, .06) * .34, .003, 1.2, .55, len, .12);
  s.connect(drive).connect(g); route(g);
}
function supersaw(t, notes, len, v = 1, attack = .006) {
  for (const m of notes) {
    const f = filter('lowpass', 7000, .8);
    f.frequency.setValueAtTime(7500, t); f.frequency.setTargetAtTime(2600, t + attack, .25);
    [-22, -11, 0, 11, 22].forEach((cents, k) => {
      const s = osc('sawtooth', hz(m), t, t + len + .5), pan = ctx.createStereoPanner();
      s.detune.value = cents; pan.pan.value = (k - 2) * .3;
      s.connect(pan).connect(f);
    });
    const g = amp(t, v * .016, attack, .5, .7, len, .15);
    f.connect(g); route(g, {to: 'synth', rev: .22});
  }
}
function pluck(t, m, len, v = 1, o = {}) {
  const stop = t + len + .4, f = filter('lowpass', 7000, 4);
  f.frequency.setValueAtTime(o.open || 7000, t); f.frequency.setTargetAtTime(900, t, .07);
  const a = osc(o.wave || 'sawtooth', hz(m), t, stop), b = osc(o.wave || 'sawtooth', hz(m), t, stop);
  a.detune.value = -8; b.detune.value = 8;
  a.connect(f); b.connect(f);
  const g = amp(t, vary(v) * .09, .002, .28, .18, len, .1);
  f.connect(g); route(g, {del: o.del ?? .35, rev: .2, pan: o.pan || 0});
}
const VOWELS = {a: [800, 1150, 2900], o: [450, 800, 2830], e: [400, 2000, 2550], u: [325, 700, 2530]};
function chop(t, m, len, vowel = 'a', v = 1) {
  const stop = t + len + .3, s = osc('sawtooth', hz(m - 1), t, stop), mix = ctx.createGain();
  s.frequency.setTargetAtTime(hz(m), t, .015);
  const vib = osc('sine', 6, t, stop), vd = ctx.createGain();
  vd.gain.value = hz(m) * .012; vib.connect(vd).connect(s.frequency);
  VOWELS[vowel].forEach((fq, k) => {
    const bp = filter('bandpass', fq, 9), lv = ctx.createGain();
    lv.gain.value = [1, .55, .3][k];
    s.connect(bp).connect(lv).connect(mix);
  });
  const g = amp(t, vary(v) * .9, .012, .3, .8, len, .06);
  mix.connect(g); route(g, {del: .3, rev: .3, pan: -.15});
}

// The songs. Chords are voicings in MIDI notes; each chord lasts a bar and the progression repeats every four.
const songs = [
  // Medium: bright nu-disco pop on an afternoon in the sun.
  {title: 'Sunbeam Strut', artist: 'The Tabbies', bpm: 112, bars: 24, level: 1.15,
    art: 'radial-gradient(circle at 30% 30%,#FFF3B0 0 18%,transparent 19%),linear-gradient(150deg,#FFD36E,#FF7E79)',
    chords: [[57, 60, 64, 67], [55, 59, 62, 64], [53, 57, 60, 64], [53, 55, 60, 62]], roots: [41, 40, 38, 43],
    hook: [
      [[0, 76, 2], [3, 79, 1], [4, 81, 2], [7, 79, 1], [8, 76, 2], [10, 74, 2], [12, 72, 3]],
      [[0, 74, 2], [3, 76, 1], [4, 79, 3], [8, 76, 2], [11, 74, 1], [12, 71, 4]],
      [[0, 69, 2], [2, 72, 2], [4, 74, 2], [6, 76, 2], [8, 77, 2], [10, 76, 2], [12, 74, 2], [14, 72, 2]],
      [[0, 74, 6], [6, 72, 2], [8, 74, 2], [10, 79, 6]]],
    play({n, bar, t, dur}) {
      const c = bar % 4, chord = this.chords[c], root = this.roots[c];
      const drums = bar >= 2 && bar < 23, full = bar >= 4 && bar < 20, chorus = bar >= 12 && bar < 20;
      if (n === 0 && (bar === 4 || bar === 12 || bar === 20)) crash(t);
      if (n === 0 && bar === 0) sweep(t, 700, 16000, 4 * 16 * dur);
      if (n === 0 && (bar === 3 || bar === 11 || bar === 19)) riser(t, 16 * dur, .8);
      if (drums && n % 4 === 0 && !(bar >= 20 && n % 8)) { kick(t); duck(t, .3, .16); }
      if (full && (n === 4 || n === 12)) { clap(t); if (chorus) snare(t, .5); }
      if (bar < 23) {
        if (n % 2) hat(t, n % 4 === 3 ? .5 : .35);
        else if (n % 4 === 2 && bar >= 2) hat(t, .7, true, -.1);
        else hat(t, .25);
      }
      if (bar === 11 && n >= 12) tom(t, [220, 185, 150, 120][n - 12], .8);
      if (bar >= 2 && bar < 23 && n % 2 === 0) {
        const up = n % 4 === 2 ? 12 : 0;
        discoBass(t, root + up, dur * 1.6, up ? .85 : 1);
      }
      if (bar < 23) {
        for (const [at, len] of [[0, 3], [3, 2], [6, 2], [10, 4]]) if (n === at) chord.forEach(m => epiano(t, m, len * dur, at ? .8 : 1, {to: 'synth'}));
      } else if (n === 0) {
        chord.forEach(m => epiano(t, m, 14 * dur, 1, {rev: .45}));
        chop(t, chord[3] + 12, 8 * dur, 'a', .9);
        crash(t, .7);
      }
      if (chorus) {
        if (n === 0) supersaw(t, chord.map(m => m + 12), 15 * dur, .5, .12);
        for (const [at, m, len] of this.hook[c]) if (n === at) pluck(t, m, len * dur, 1, {wave: 'square', open: 5000});
      }
      if ((bar >= 8 && bar < 20) && (n === 6 || n === 14)) chop(t, chord[n === 6 ? 2 : 3] + 12, dur * 1.5, n === 6 ? 'o' : 'a', .75);
    }},
  // Slow: lo-fi on a rainy evening, with a record's crackle and tape that wobbles.
  {title: 'Rainy Window', artist: 'Velvet Paws', bpm: 76, bars: 16, level: .72, vinyl: true, warmth: 5200,
    art: 'radial-gradient(circle at 70% 25%,#E9EEF8 0 3%,transparent 4%),radial-gradient(circle at 35% 60%,#E9EEF8 0 2%,transparent 3%),linear-gradient(160deg,#9DB4D9,#46507A)',
    chords: [[51, 55, 58, 62, 65], [51, 55, 58, 62], [56, 60, 63, 67], [56, 62, 67]], roots: [39, 36, 41, 34],
    melody: [
      [[2, 79, 4], [8, 82, 2], [10, 79, 2], [12, 77, 4]],
      [[0, 75, 6], [8, 72, 4], [12, 75, 4]],
      [[2, 77, 2], [4, 79, 2], [6, 80, 4], [12, 79, 2], [14, 77, 2]],
      [[0, 74, 8], [10, 77, 2], [12, 70, 4]]],
    play({n, bar, t, dur}) {
      // Swing: every other sixteenth comes late, as a drummer behind the beat plays it.
      if (n % 2) t += .3 * dur;
      t += (Math.random() - .5) * .008;
      const c = bar % 4, chord = this.chords[c], root = this.roots[c];
      const drums = bar >= 2 && bar !== 12 && bar !== 13 && bar < 15, brk = bar === 12 || bar === 13;
      if (drums) {
        if (n === 0) kick(t, .85, {decay: .5, click: .1});
        if (n === 7) kick(t, .35, {decay: .3, click: .05});
        if (n === 10) kick(t, .7, {decay: .45, click: .1});
        if (n === 4 || n === 12) snare(t, .75, {lofi: true, rev: .35, decay: .22});
        if (n % 2 === 0) hat(t, .45); else hat(t, .15, false, -.2);
        if (n === 14 && bar % 2) rim(t, .8);
      }
      if (brk) { if (n === 4 || n === 12) rim(t); if (n % 2 === 0) shaker(t, .9); }
      if (bar < 15) {
        if (n === 0) chord.forEach(m => epiano(t + Math.random() * .02, m, 7 * dur, .95, {bright: 1.6, rev: .3}));
        if (n === 10) chord.forEach(m => epiano(t + Math.random() * .02, m, 5 * dur, .7, {bright: 1.4, rev: .3}));
      } else if (n === 0) chord.forEach((m, k) => epiano(t + k * .05, m, 15 * dur, 1, {bright: 1.6, rev: .5}));
      if (bar >= 2 && bar < 15) {
        if (n === 0) sub(t, root, 6 * dur);
        if (n === 7) sub(t, root + 12, dur, .4);
        if (n === 10) sub(t, root + 7, 5 * dur, .8);
      }
      if ((bar >= 4 && bar < 12) || bar === 13 || bar === 14) for (const [at, m, len] of this.melody[c]) if (n === at) vibes(t, m, len * dur);
    }},
  // Fast: future bass at midnight: a build, a drop of breathing chords, rolling hats, a sliding 808 and lasers.
  {title: 'Midnight Zoomies', artist: 'Kit & the Kaboodles', bpm: 150, bars: 32, level: .85,
    art: 'radial-gradient(circle at 70% 30%,#FFE66D 0 10%,transparent 11%),linear-gradient(150deg,#2B1055,#7B2FF7 55%,#FF3CAC)',
    chords: [[61, 65, 68, 72], [63, 67, 70, 72], [60, 63, 67, 70], [60, 65, 68, 72]], roots: [37, 39, 36, 41],
    chops: [
      [[0, 72, 'a'], [3, 72, 'o'], [6, 75, 'a'], [10, 77, 'e'], [12, 75, 'a']],
      [[0, 75, 'a'], [3, 75, 'o'], [6, 79, 'e'], [10, 77, 'a'], [12, 75, 'o']],
      [[0, 72, 'a'], [3, 70, 'o'], [6, 75, 'e'], [10, 79, 'a'], [12, 77, 'o']],
      [[0, 77, 'a'], [3, 75, 'o'], [6, 72, 'a'], [8, 75, 'e'], [10, 80, 'a'], [12, 79, 'o'], [14, 77, 'a']]],
    play({n, bar, t, dur}) {
      const c = bar % 4, chord = this.chords[c], root = this.roots[c], next = this.roots[(c + 1) % 4];
      const build = bar < 4 || (bar >= 12 && bar < 16), drop = (bar >= 4 && bar < 12) || (bar >= 16 && bar < 28);
      const rolling = bar === 2 || bar === 3 || bar === 14 || bar === 15, outro = bar >= 28;
      if (n === 0 && (bar === 0 || bar === 12)) sweep(t, 450, 9000, 4 * 16 * dur);
      if (n === 0 && (bar === 4 || bar === 16)) { sweep(t, 9000, 9000, .01); impact(t); zap(t, 1, 3200); }
      if (n === 0 && bar === 28) sweep(t, 9000, 500, 4 * 16 * dur);
      if (n === 0 && (bar === 2 || bar === 14)) riser(t, 32 * dur, 1);
      if (build) {
        if (n === 0) supersaw(t, chord, 15 * dur, .8, .25);
        if (rolling && n % 4 === 0) { kick(t, .7); duck(t, .4, .2); }
        if (rolling) {
          const hits = bar % 2 === 0 ? (n % 2 ? 0 : 1) : n >= 12 ? 2 : 1, v = .25 + .6 * (n / 16) * (bar % 2 ? 1 : .6);
          for (let k = 0; k < hits; k++) snare(t + k * dur / hits, v, {rev: .3});
        }
        if (bar === 15 && n === 12) chop(t, 84, 3 * dur, 'e', 1);
        if (bar === 3 && n === 14) zap(t, .8, 1800);
      }
      if (drop) {
        if (n === 0 || n === 7 || n === 10) { kick(t, 1, {decay: .5}); duck(t, .15, .3); }
        if (n === 8) { snare(t, 1, {rev: .45}); clap(t, .8, .4); }
        const roll = (bar % 2 && n >= 12) ? 2 : (bar % 4 === 3 && n >= 14) ? 3 : n % 2 ? 0 : 1;
        for (let k = 0; k < roll; k++) hat(t + k * dur / roll, roll > 1 ? .45 : n % 4 ? .4 : .6);
        if (n === 6 || n === 14) hat(t, .45, true, -.15);
        for (const [at, len] of [[0, 3], [3, 3], [6, 2], [8, 3], [11, 2], [14, 2]]) if (n === at) supersaw(t, chord, len * dur * .9, 1);
        for (const [at, up, len, slide] of [[0, 0, 3], [3, 0, 2], [6, 12, 2], [10, 0, 3], [14, 0, 2, true]]) {
          if (n === at) bass808(t, root + up, len * dur, 1, slide ? next : null);
        }
        const arp = bar < 12 || bar >= 24, chops = bar >= 16;
        if (arp) pluck(t, chord[[0, 1, 2, 3, 2, 1, 0, 1][n % 8]] + 12, dur * .9, .55, {wave: 'square', del: .25, pan: n % 2 ? .35 : -.35});
        if (chops) for (const [at, m, vowel] of this.chops[c]) if (n === at) chop(t, m, dur * 2, vowel, .85);
        if (c === 3 && n === 15) zap(t, .7);
      }
      if (outro) {
        if (n === 0) supersaw(t, chord, 15 * dur, .7, .2);
        if (n === 0 && bar < 31) kick(t, .7);
        if (n % 2 === 0 && bar < 31) hat(t, .35);
        if (bar === 31 && n === 0) { impact(t, .8); chop(t, chord[3] + 12, 10 * dur, 'a', .8); }
      }
    }},
];

function play(i, step, sec) {
  if (!S || S.song !== songs[i]) return;
  if (ctx.state !== 'running') { ctx.resume(); return; }
  const song = songs[i];
  if (step >= song.bars * 16) return;
  song.play({n: step % 16, bar: Math.floor(step / 16), t: when(sec), dur: 60 / song.bpm / 4});
}

// How loud the music is in n bands from low to high, 0 to 1, for the player's bars.
const bins = new Uint8Array(256);
function levels(n) {
  if (!S || !analyser) return null;
  analyser.getByteFrequencyData(bins);
  const out = [];
  for (let i = 0; i < n; i++) {
    const lo = Math.floor(2 * 1.62 ** i), hi = Math.max(lo + 1, Math.floor(2 * 1.62 ** (i + 1)));
    let sum = 0;
    for (let k = lo; k < hi && k < bins.length; k++) sum += bins[k];
    out.push(sum / (hi - lo) / 255);
  }
  return out;
}

return {songs, unlock, begin, end, play, levels};
})();
