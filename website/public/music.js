// The music act's three songs, played by a small synth in the page: no audio files, and nothing sounds until the
// reader presses a button. Each song is a four-bar loop of sixteenth-note steps; site.js calls play() a little ahead
// of each step, at the same times it hands the cat its beats.
'use strict';
const Band = (() => {
const all = [...Array(16).keys()], eighths = all.filter(n => n % 2 === 0);
const songs = [
  {title: 'Window Seat', artist: 'The Tabbies', bpm: 84, art: 'linear-gradient(150deg,#FFD3A1,#F7A3B5)',
    chords: [[53, 57, 60, 64], [52, 55, 59, 62], [50, 53, 57, 60], [48, 52, 55, 59]], roots: [41, 40, 38, 36],
    kick: [0, 7, 10], snare: [4, 12], hat: {steps: eighths, gain: .03, accent: .05},
    bass: {pattern: [[0, 0, 6], [10, 0, 4], [14, 7, 2]], type: 'triangle', cutoff: 600, gain: .3},
    keys: {steps: [0, 9], len: 7, type: 'triangle', cutoff: 1400, gain: .06, attack: .01},
    lead: {type: 'sine', cutoff: 3000, gain: .09, notes: [
      [0, 2, 72, 2], [0, 4, 69, 2], [0, 6, 72, 4], [0, 12, 76, 4], [1, 2, 74, 2], [1, 4, 71, 2], [1, 6, 67, 6],
      [2, 2, 69, 2], [2, 4, 72, 2], [2, 6, 77, 4], [2, 12, 76, 2], [2, 14, 74, 2], [3, 0, 72, 8], [3, 12, 67, 4]]}},
  {title: 'Tail Up', artist: 'Velvet Paws', bpm: 118, art: 'linear-gradient(150deg,#8FC8FF,#B9A6FF)',
    chords: [[57, 60, 64, 67], [54, 57, 60, 64], [53, 57, 60, 64], [52, 56, 59, 62]], roots: [33, 38, 41, 40],
    kick: [0, 4, 8, 12], snare: [4, 12], hat: {steps: all, gain: .02, accent: .05},
    bass: {pattern: [[0, 0, 2], [3, 12, 1], [6, 0, 2], [8, 0, 1], [10, 12, 1], [11, 0, 2], [14, 7, 2]],
      type: 'sawtooth', cutoff: 700, gain: .14},
    keys: {steps: [3, 6, 11, 14], len: 1, type: 'square', cutoff: 1800, gain: .03},
    lead: {type: 'triangle', cutoff: 3000, gain: .08, notes: [
      [0, 0, 76, 2], [0, 3, 74, 1], [0, 4, 72, 2], [0, 8, 69, 2], [0, 11, 72, 3], [1, 0, 74, 3], [1, 4, 72, 1],
      [1, 6, 69, 2], [1, 10, 66, 4], [2, 0, 72, 2], [2, 3, 69, 1], [2, 4, 72, 2], [2, 8, 76, 3], [2, 12, 77, 2],
      [3, 0, 76, 6], [3, 8, 74, 2], [3, 10, 71, 2], [3, 12, 68, 4]]}},
  {title: 'Midnight Zoomies', artist: 'Kit & the Kaboodles', bpm: 146, art: 'linear-gradient(150deg,#3E2B6E,#E88AAE)',
    chords: [[50, 53, 57], [46, 50, 53], [48, 53, 57], [48, 52, 55]], roots: [38, 34, 41, 36],
    kick: [0, 8, 10], snare: [4, 12], hat: {steps: all, gain: .02, accent: .045},
    bass: {pattern: eighths.map(n => [n, n % 4 ? 12 : 0, 1]), type: 'sawtooth', cutoff: 900, gain: .11},
    keys: {steps: [0], len: 16, type: 'sawtooth', cutoff: 900, gain: .025, attack: .08},
    arp: {type: 'square', cutoff: 2500, gain: .03}},
];

let ctx = null, master = null, bus = null, noise = null;
const hz = m => 440 * 2 ** ((m - 69) / 12);

// Called from a click: browsers only let a page make sound after the reader asks for it.
function unlock() {
  if (!ctx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (!AC) return false;
    ctx = new AC();
    // On an iPhone, page audio follows the silent switch unless it says it is playback.
    try { if (navigator.audioSession) navigator.audioSession.type = 'playback'; } catch (e) {}
    const squash = ctx.createDynamicsCompressor();
    squash.connect(ctx.destination);
    master = ctx.createGain();
    master.gain.value = .55;
    master.connect(squash);
    noise = ctx.createBuffer(1, ctx.sampleRate, ctx.sampleRate);
    const d = noise.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  }
  if (ctx.state !== 'running') ctx.resume();
  // WebKit lets a page sound only once something has played inside the tap itself: a silent blip is enough.
  const blip = ctx.createBufferSource();
  blip.buffer = ctx.createBuffer(1, 1, ctx.sampleRate);
  blip.connect(ctx.destination);
  blip.start(0);
  return true;
}

// Each stretch of playing gets its own bus, so stopping fades out the notes already scheduled ahead.
function begin() {
  if (!ctx) return;
  end();
  bus = ctx.createGain();
  bus.connect(master);
}
function end() {
  if (!bus) return;
  const b = bus, t = ctx.currentTime;
  bus = null;
  b.gain.setValueAtTime(1, t);
  b.gain.linearRampToValueAtTime(0, t + .08);
  setTimeout(() => b.disconnect(), 600);
}

// performance.now() seconds to the context's clock, so a drum lands when the cat's head dips.
// A browser that has only just started its audio can report a stale output timestamp, so it is only trusted when it
// roughly agrees with the plain estimate.
function when(sec) {
  const plain = ctx.currentTime + sec - performance.now() / 1000 - (ctx.outputLatency || ctx.baseLatency || 0);
  const ts = ctx.getOutputTimestamp && ctx.getOutputTimestamp();
  const stamped = ts && ts.performanceTime ? ts.contextTime + (sec * 1000 - ts.performanceTime) / 1000 : plain;
  return Math.max(Math.abs(stamped - plain) < .5 ? stamped : plain, ctx.currentTime);
}
function envelope(t, peak, attack, decay) {
  const g = ctx.createGain();
  g.gain.setValueAtTime(0, t);
  g.gain.linearRampToValueAtTime(peak, t + attack);
  g.gain.exponentialRampToValueAtTime(.0001, t + attack + decay);
  g.connect(bus);
  return g;
}
function tone(t, m, len, type, cutoff, gain, attack = .005) {
  const o = ctx.createOscillator(), f = ctx.createBiquadFilter();
  o.type = type; o.frequency.value = hz(m); f.frequency.value = cutoff;
  o.connect(f).connect(envelope(t, gain, attack, len));
  o.start(t); o.stop(t + attack + len + .05);
}
function hiss(t, type, freq, gain, decay) {
  const s = ctx.createBufferSource(), f = ctx.createBiquadFilter();
  s.buffer = noise; f.type = type; f.frequency.value = freq;
  s.connect(f).connect(envelope(t, gain, .001, decay));
  s.start(t, Math.random() * .5); s.stop(t + decay + .05);
}
function kick(t) {
  const o = ctx.createOscillator();
  o.frequency.setValueAtTime(150, t);
  o.frequency.exponentialRampToValueAtTime(45, t + .12);
  o.connect(envelope(t, .9, .002, .32));
  o.start(t); o.stop(t + .4);
}
function snare(t) {
  hiss(t, 'highpass', 1200, .3, .16);
  tone(t, 54, .07, 'triangle', 4000, .12);
}

function play(i, step, sec) {
  if (!bus) return;
  if (ctx.state !== 'running') { ctx.resume(); return; }
  const s = songs[i], t = when(sec), dur = 60 / s.bpm / 4, n = step % 16, bar = Math.floor(step / 16) % 4;
  const chord = s.chords[bar];
  if (s.kick.includes(n)) kick(t);
  if (s.snare.includes(n)) snare(t);
  if (s.hat.steps.includes(n)) hiss(t, 'highpass', 7000, n % 4 === 2 ? s.hat.accent : s.hat.gain, .04);
  for (const [at, up, len] of s.bass.pattern) if (at === n) tone(t, s.roots[bar] + up, len * dur, s.bass.type, s.bass.cutoff, s.bass.gain);
  if (s.keys.steps.includes(n)) for (const m of chord) tone(t, m, s.keys.len * dur, s.keys.type, s.keys.cutoff, s.keys.gain, s.keys.attack);
  if (s.arp) tone(t, chord[[0, 1, 2, 1][n % 4] % chord.length] + 12, dur * .9, s.arp.type, s.arp.cutoff, s.arp.gain);
  if (s.lead) for (const [b, at, m, len] of s.lead.notes) if (b === bar && at === n) tone(t, m, len * dur, s.lead.type, s.lead.cutoff, s.lead.gain, .01);
}

return {songs, unlock, begin, end, play};
})();
