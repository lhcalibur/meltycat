{
// The cat is drawn live with the app's own renderer and animation (cat.js), in cat units with 40 units of
// headroom above the app's canvas so a braced cat keeps its ears.
const FW = 224, FH = 230, PAD = 40, HEADROOM = 24;
// Words the script writes, by the page's language. Cat names match the app's own translations.
const TEXT = {
  en: {
    names: ['Uni', 'Orange Tabby', 'Tuxedo', 'Black', 'Li Hua', 'Ragdoll', 'Ragdoll Mix', 'Maine Coon', 'Siberian', 'Scottish Fold'],
    downloadWindows: 'Download for Windows', napping: 'Napping. Move to wake it.', hunting: 'Not now, it’s hunting.',
    holdStill: 'Hold still…', ask: '> tidy up the settings page', done: '● Done. The page is tidier now.',
    catLabel: name => `${name}, on the corner of the window`,
    play: 'Play', pause: 'Pause', previous: 'Previous song', next: 'Next song', soundOn: 'Turn the sound on', mute: 'Mute',
  },
  'zh-CN': {
    names: ['海胆（Uni）', '橘虎斑', '奶牛猫', '黑猫', '狸花猫', '布偶猫', '布偶混血', '缅因猫', '西伯利亚猫', '折耳猫'],
    downloadWindows: '下载 Windows 版', napping: '睡着了，动一动鼠标叫醒它。', hunting: '现在不行，它在捕猎。',
    holdStill: '先别动……', ask: '> 把设置页整理一下', done: '● 好了，设置页清爽多了。',
    catLabel: name => `${name}，趴在窗口的角上`,
    play: '播放', pause: '暂停', previous: '上一首', next: '下一首', soundOn: '打开声音', mute: '静音',
  },
}[document.documentElement.lang];
const SKINS = [['uni', 'tuxedo'], ['orange-tabby', 'orange-tabby'], ['tuxedo', 'classic-tuxedo'], ['black', 'black'], ['li-hua', 'li-hua'], ['ragdoll', 'ragdoll'], ['ragdoll-mix', 'ragdoll-mix'], ['maine-coon', 'maine-coon'], ['siberian', 'siberian'], ['scottish-fold', 'scottish-fold']].map(([id, file], i) => [id, TEXT.names[i], file]);
let skin = 'uni';
try { const saved = localStorage.getItem('meltycat-skin'); if (SKINS.some(([id]) => id === saved)) skin = saved; } catch (e) {}
const SPECS = {};
function spec(id) {
  if (!SPECS[id]) {
    const slot = SPECS[id] = {spec: null, text: null};
    fetch(`/skins/${SKINS.find(s => s[0] === id)[2]}.meltycat`).then(r => r.text()).then(t => { slot.spec = MeltyCat.parseSkin(t); slot.text = t; }).catch(() => {});
  }
  return SPECS[id].spec;
}
// The Skins act: the chosen cat wears what the reader tries on, dressed by the Skins page's own wardrobe code.
// One thing a slot, so a second hat swaps for the first.
const TRY = ['santa', 'scarf', 'glasses', 'wings', 'beret', 'tail-bell'].map(id => Wardrobe.ITEMS.find(i => i.id === id)).filter(Boolean);
let worn = ['santa', 'scarf'];
const DRESSED = {};
function dressedSpec(id) {
  const base = spec(id), key = `${id}|${worn.join()}`;
  if (!base || !SPECS[id].text) return base;
  if (!(key in DRESSED)) {
    try {
      const raw = JSON.parse(SPECS[id].text);
      raw.accessories = [...(raw.accessories || []), ...Wardrobe.dress(worn.map(item => ({item})))];
      DRESSED[key] = MeltyCat.parseSkin(JSON.stringify(raw));
    } catch (e) { DRESSED[key] = base; }
  }
  return DRESSED[key];
}
spec(skin);
const $ = id => document.getElementById(id);
const cat = $('cat'), crab = $('crab'), bubble = $('bubble'), win = $('win'), nav = $('nav');
const acts = [...document.querySelectorAll('.act')], panes = [...document.querySelectorAll('.pane')], skies = [...$('sky').children];
const reduce = matchMedia('(prefers-reduced-motion: reduce)').matches;
const MUSIC = panes.findIndex(p => p.classList.contains('player'));
const DRESS = panes.findIndex(p => p.classList.contains('dress'));
const NIGHT = acts.findIndex(a => a.classList.contains('n'));
// The page's height in px. On a phone it's measured when the page loads or its width changes (a rotation), never
// as toolbars slide; a desktop window is measured whenever it's resized.
let screenWidth = 0, screenHeight = 0;
function measureScreen() {
  if (innerWidth === screenWidth && screenHeight && matchMedia('(pointer: coarse)').matches) return;
  screenWidth = innerWidth; screenHeight = innerHeight;
  document.documentElement.style.setProperty('--vh', `${screenHeight / 100}px`);
}
measureScreen();

if (/Win/.test(navigator.userAgent)) {
  [['dl1', 'dl2'], ['dl3', 'dl4']].forEach(([a, b]) => {
    const x = $(a), y = $(b);
    [x.href, y.href] = [y.href, x.href];
    [x.textContent, y.textContent] = [a === 'dl1' ? TEXT.downloadWindows : 'Windows', 'macOS'];
  });
}

let k = 1, act = 0, drawn = '';
let mouse = null, lastInput = null, night = null, pose = null;
// Scribbling on a pad is slower work than shaking a mouse, so the page's cat takes the hunt's later stages twice as
// soon as the app's does.
MeltyCat.timing.levelTwoDelay /= 2;
MeltyCat.timing.levelThreeDelay /= 2;
const anim = new MeltyCat.Animation();
const ctx = cat.getContext('2d');
function sizeCat() {
  cat.width = Math.round(FW * k * devicePixelRatio);
  cat.height = Math.round(FH * k * devicePixelRatio);
  drawn = '';
  bubble.width = Math.round(34 * k * devicePixelRatio);
  bubble.height = Math.round(30 * k * devicePixelRatio);
}
// The crab's held breath, a port of CrabRenderer.drawBubble: crab units, origin at the footprint's top left.
const bctx = bubble.getContext('2d');
function rgba(hex, a) { return `rgba(${hex >> 16 & 255},${hex >> 8 & 255},${hex & 255},${Math.min(Math.max(a, 0), 1)})`; }
function drawBubble(g, age, pop) {
  const mouthX = 20.5, mouthY = 10.95, riseSeconds = 3.2, scale = 2.5, line = 1 + .2 * (scale - 1), PI = Math.PI;
  const ease = t => t * t * (3 - 2 * t);
  const rise = Math.min(1, age / riseSeconds), lift = ease(rise);
  const swayEnvelope = Math.sin(PI * rise), sway = .33 * Math.sin(2.4 * PI * rise) * swayEnvelope * swayEnvelope;
  const drift = lift * (1.40 + lift * (5.65 - 5.05 * lift));
  const bob = ease(Math.max(0, (rise - .57) / .43)), bobAngle = 2 * PI * age / 2.7;
  const strainTime = Math.max(0, age - (riseSeconds - .35)), strain = Math.tanh(strainTime / 2);
  const trembleX = strain * Math.sin(2 * PI * 3.6 * strainTime), trembleY = strain * Math.sin(2 * PI * 4.5 * strainTime);
  const radius = .58 + .97 * Math.tanh(age / 2.9) + .34 * strain * strain;
  const x = mouthX + .36 + drift + sway + .10 * bob * Math.sin(bobAngle) + .26 * trembleX;
  const floatY = mouthY - 8.68 * lift + .12 * bob * Math.cos(bobAngle) + .18 * trembleY;
  const restY = Math.max(radius * (1 - .06 * trembleX) + .35, floatY);
  const radiusX = scale * radius * (1 + .06 * trembleX), radiusY = scale * radius * (1 - .06 * trembleX);
  const y = restY - radiusY + radiusY / scale, opacity = Math.min(1, age / .18);
  g.lineCap = 'round';
  if (rise < .28 && pop === 0) {
    g.strokeStyle = rgba(0x683D38, 215 / 255 * opacity * (1 - rise / .28)); g.lineWidth = line * .52;
    g.beginPath(); g.moveTo(mouthX - 1.3, mouthY + .08);
    g.bezierCurveTo(mouthX - .86, mouthY + .48, mouthX - .39, mouthY + .47, mouthX, mouthY); g.stroke();
  }
  if (pop > 0) {
    const remaining = 1 - pop, snap = 1 - remaining * remaining * remaining;
    const burst = scale * radius * (1 + .25 * snap), fade = opacity * (1 - pop * pop);
    const skin = Math.max(0, 1 - pop / .2), rim = Math.max(0, 1 - pop / .35);
    g.beginPath(); g.arc(x, y, burst, 0, 2 * PI);
    g.fillStyle = rgba(0xF1FFF9, 248 / 255 * opacity * skin * skin); g.fill();
    g.strokeStyle = rgba(0x387780, opacity * rim * rim); g.lineWidth = line * .76; g.stroke();
    const inner = burst + .16 + .30 * pop, outer = inner + .92 + .38 * snap;
    g.strokeStyle = rgba(0x387780, 250 / 255 * fade); g.lineWidth = line * .55; g.beginPath();
    for (let i = 0; i < 8; i++) {
      const a = (i + .5) * PI / 4, dx = Math.cos(a), dy = Math.sin(a);
      g.moveTo(x + dx * inner, y + dy * inner); g.lineTo(x + dx * outer, y + dy * outer);
    }
    g.stroke();
    return;
  }
  g.beginPath(); g.ellipse(x, y, radiusX, radiusY, 0, 0, 2 * PI);
  g.fillStyle = rgba(0xDDF5EF, 190 / 255 * opacity); g.fill();
  g.strokeStyle = rgba(0x4B797E, 234 / 255 * opacity); g.lineWidth = line * .42; g.stroke();
  g.beginPath(); g.ellipse(x - .59 * radiusX + .35 * radiusX, y - .62 * radiusY + .265 * radiusY, .35 * radiusX, .265 * radiusY, 0, 0, 2 * PI);
  g.fillStyle = rgba(0xFFFDF3, 248 / 255 * opacity); g.fill();
}
// Cat-local units, y down from the top of the app's canvas, as Placement.localCursor gives them.
function local(p) {
  const r = cat.getBoundingClientRect();
  return {x: (p.x - r.left) / k, y: (p.y - r.top) / k - PAD};
}
function render(p) {
  const s = act === DRESS ? dressedSpec(skin) : spec(skin), key = s && JSON.stringify(p) + skin + cat.width + (act === DRESS ? worn.join() : '');
  if (!s || (key === drawn && !poof)) return;
  drawn = key;
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.clearRect(0, 0, cat.width, cat.height);
  const u = k * devicePixelRatio;
  ctx.setTransform(u, 0, 0, u, 0, PAD * u);
  MeltyCat.draw(ctx, p, s, HEADROOM);
  ctx.setTransform(1, 0, 0, 1, 0, 0);
}

function onScroll() {
  const mobile = innerWidth <= 820, line = screenHeight * (mobile ? .78 : .5);
  const mids = acts.map(a => { const r = a.getBoundingClientRect(); return r.top + r.height / 2; });
  let f = 0;
  for (let i = 0; i < mids.length - 1; i++) {
    if (line >= mids[i]) f = i + Math.min(1, (line - mids[i]) / (mids[i + 1] - mids[i]));
  }
  skies.forEach((s, i) => { s.style.opacity = i === 0 ? 1 : Math.max(0, Math.min(1, f - i + 1)); });
  const now = Math.min(acts.length - 1, Math.round(f));
  if (now !== act) setAct(now);
}

const SKY_TRACK = ['#F9B9AD', '#A8B6FF', '#DD7FA6', '#BA82C6', '#DACFCB', '#2F2866', '#FFD0AE'];
const SKY_THUMB = ['#D58F86', '#7C88DB', '#AE5480', '#8C5AA0', '#B39A9F', '#8F88CF', '#DDA27F'];
function setAct(i) {
  const was = act;
  act = i;
  panes.forEach((p, j) => p.classList.toggle('on', j === i));
  $('wtitle').textContent = acts[i].dataset.title;
  win.classList.toggle('dark', i === NIGHT);
  nav.classList.toggle('dark', i === NIGHT);
  document.documentElement.classList.toggle('night', i === NIGHT);
  // A classic scrollbar sits outside the fixed sky and over whatever hosts the page, so it gets opaque colours
  // of its own that follow the sky.
  const root = document.documentElement.style;
  root.backgroundColor = SKY_TRACK[i];
  root.scrollbarColor = `${SKY_THUMB[i]} ${SKY_TRACK[i]}`;
  if (i === NIGHT) startNight();
  else if (was === NIGHT) endNight();
  if (i === MUSIC && player.playing) startSong();
}

// Pointer, buttons, wheel and keys alike count as input, as the session's idle time does in the app.
addEventListener('pointermove', e => { mouse = {x: e.clientX, y: e.clientY}; lastInput = performance.now() / 1000; }, {passive: true});
['pointerdown', 'keydown', 'wheel'].forEach(t => addEventListener(t, () => { lastInput = performance.now() / 1000; }, {passive: true}));
addEventListener('scroll', onScroll, {passive: true});
// Phones only: past the first screen, scrolling down hides the bar and scrolling up brings it back.
let barY = scrollY;
addEventListener('scroll', () => {
  const y = scrollY, delta = y - barY;
  if (innerWidth > 820 || y < screenHeight * .6) { nav.classList.remove('away'); barY = y; return; }
  if (Math.abs(delta) < 8) return;
  nav.classList.toggle('away', delta > 0);
  barY = y;
}, {passive: true});
addEventListener('resize', () => { measureScreen(); k = parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--k')) || 1; sizeCat(); onScroll(); sizePad(); });

const ring = $('ring'), waitText = $('waitText');
function drawRing(now) {
  const p = anim.asleep ? 1 : Math.min(1, (now - anim.lastActivity) / 6);
  ring.setAttribute('stroke-dashoffset', (56.5 * (1 - p)).toFixed(1));
  const t = anim.asleep ? TEXT.napping : anim.huntStage !== 'ordinary' ? TEXT.hunting : TEXT.holdStill;
  if (waitText.textContent !== t) waitText.textContent = t;
}

// Scribbling on the pad is the shake; strokes fade on their own.
const pad = $('pad'), pen = pad.getContext('2d');
let last = null;
// The pad's pane is hidden when the page loads, so it is measured again whenever its size or the pixel ratio changes.
function sizePad() {
  const r = pad.getBoundingClientRect(), w = Math.round(r.width * devicePixelRatio), h = Math.round(r.height * devicePixelRatio);
  if (w && (pad.width !== w || pad.height !== h)) { pad.width = w; pad.height = h; }
}
pad.addEventListener('pointermove', e => {
  const r = pad.getBoundingClientRect(), p = {x: (e.clientX - r.left) * devicePixelRatio, y: (e.clientY - r.top) * devicePixelRatio};
  sizePad();
  if (last) {
    pen.strokeStyle = '#1d1b2e'; pen.lineWidth = 3 * devicePixelRatio; pen.lineCap = 'round';
    pen.beginPath(); pen.moveTo(last.x, last.y); pen.lineTo(p.x, p.y); pen.stroke();
  }
  last = p;
});
pad.addEventListener('pointerleave', () => { last = null; });
function fadePad() {
  pen.globalCompositeOperation = 'destination-out';
  pen.fillStyle = 'rgba(0,0,0,.06)';
  pen.fillRect(0, 0, pad.width, pad.height);
  pen.globalCompositeOperation = 'source-over';
}

const LINES = [['p', TEXT.ask], ['', '● Read(settings.tsx)'], ['', '● Edit(settings.tsx)'], ['d', '  ⎿ Updated 3 lines'], ['', '● Bash(npm test)'], ['d', '  ⎿ 48 passed'], ['', TEXT.done]];
let termAt = 0, termN = 0;
function drawTerm(now) {
  if (now - termAt < 1100) return;
  termAt = now;
  termN = termN >= LINES.length + 2 ? 1 : termN + 1;
  $('term').innerHTML = LINES.slice(0, Math.min(termN, LINES.length)).map(([c, t]) => `<div class="${c}">${t.replace(/</g, '&lt;')}</div>`).join('');
}

// The crab sneaks along the window's top edge, freezes while the cat peeks, and flees when it springs up.
// The cat takes the same requests the app's Encounters give it.
function startNight() {
  const startD = win.clientWidth / k - 152 + 4;
  night = {d: startD, start: startD, walk: 0, phase: 'wait', at: performance.now(), peeks: [startD * .62, startD * .3], age: 0, pop: 0, flee: false};
}
function endNight() {
  night = null;
  anim.releaseGuest();
  crab.style.opacity = 0; bctx.clearRect(0, 0, bubble.width, bubble.height);
}
function stepNight(now, dt) {
  const n = night, t = (now - n.at) / 1000;
  if (anim.huntStage !== 'ordinary') n.flee = true;
  if (n.flee && n.phase !== 'flee' && n.phase !== 'rest' && n.phase !== 'wait') { n.phase = 'flee'; n.at = now; n.age = n.pop = 0; }
  if (n.phase === 'wait' && t > 1.2) { n.phase = 'sneak'; n.at = now; }
  else if (n.phase === 'sneak') {
    const step = 13 * dt;
    n.d -= step; n.walk += step * .9;
    if (n.peeks.length && n.d <= n.peeks[0]) { n.peeks.shift(); n.phase = 'peek'; n.at = now; }
    else if (n.d <= 24) { n.phase = 'spring'; n.at = now; }
  } else if (n.phase === 'peek') {
    // The page's peek is shorter than a real held breath, so the bubble runs 1.6 times as fast to reach full size.
    n.age = 1.6 * t;
    if (t > 2.8) { n.phase = 'pop'; n.at = now; }
  } else if (n.phase === 'pop') {
    n.pop = Math.min(1, t / .16);
    if (t > .16) { n.age = n.pop = 0; n.phase = 'sneak'; n.at = now; }
  } else if (n.phase === 'spring' && t > .45) { n.phase = 'flee'; n.at = now; }
  else if (n.phase === 'flee') {
    const step = 150 * dt;
    n.d += step; n.walk += step * .9;
    if (n.d >= n.start) { n.phase = 'rest'; n.at = now; }
  } else if (n.phase === 'rest' && t > 3.2) {
    n.flee = false; n.d = n.start; n.peeks = [n.start * .62, n.start * .3]; n.phase = 'sneak'; n.at = now;
  }
  const x = win.clientWidth - (n.d + 30) * k, edge = Math.min(1, (n.start - n.d) / 14);
  crab.style.opacity = n.phase === 'wait' || n.phase === 'rest' ? 0 : Math.max(0, edge).toFixed(2);
  crab.style.left = x + 'px';
  const moving = n.phase === 'sneak' || n.phase === 'flee';
  const cf = n.phase === 'spring' ? 8 : moving ? Math.floor((n.walk % (2 * Math.PI)) / (2 * Math.PI) * 8) : 0;
  crab.style.backgroundPosition = `${-cf * 30 * k}px 0`;
  bctx.setTransform(1, 0, 0, 1, 0, 0);
  bctx.clearRect(0, 0, bubble.width, bubble.height);
  if (n.age > 0 && !reduce) {
    const u = k * devicePixelRatio;
    bubble.style.left = x - 2 * k + 'px';
    bctx.setTransform(u, 0, 0, u, 2 * u, 10 * u);
    drawBubble(bctx, n.age, n.pop);
  }
  const r = crab.getBoundingClientRect(), target = local({x: r.left + r.width / 2, y: r.top + r.height / 2});
  if (n.phase === 'peek') anim.dozeForGuest(target);
  else if (n.phase === 'spring' || n.phase === 'flee') anim.attendGuest(target, 2);
  else if (n.phase === 'rest' && t < 1.2) anim.attendGuest(target, 1);
  else anim.dozeForGuest(null);
}

// The cat gets beats at each song's tempo, as the app's beat tracker gives it Spotify's, and music.js plays the song
// on the same steps once the reader turns the sound on. A song opens with a sway while the beat is still being found,
// then the cat nods, as in the app.
const FIND_BEAT = 1.6, AHEAD = .3;
const groove = new MeltyCat.Groove(), bars = [...$('eq').children];
const player = {song: 0, playing: true, sound: false, started: 0, step: 0, nextStep: null, firstBeat: null};
const playIcon = $('playIcon'), soundButton = $('sound');
function showSong() {
  const {title, artist, bpm, art} = Band.songs[player.song];
  $('song').textContent = title;
  $('artist').textContent = `${artist} · ${bpm} BPM`;
  $('art').style.background = art;
  $('play').setAttribute('aria-label', player.playing ? TEXT.pause : TEXT.play);
  playIcon.setAttribute('d', player.playing ? 'M8 5h3v14H8zM14 5h3v14h-3z' : 'M8 5v14l11-7z');
  soundButton.setAttribute('aria-label', player.sound ? TEXT.mute : TEXT.soundOn);
  soundButton.classList.toggle('on', player.sound);
}
// A song starting wakes the cat, as music does in the app.
function startSong() {
  player.started = performance.now() / 1000; player.nextStep = null; player.step = 0;
  anim.lastActivity = player.started;
  if (player.sound) Band.begin(player.song);
}
function stopSong() {
  player.nextStep = null;
  Band.end();
}
function changeSong(by) {
  player.song = (player.song + by + Band.songs.length) % Band.songs.length; player.playing = true;
  showSong(); startSong();
}
// Any of the player's buttons turns the sound on: pressing one is the reader asking for music.
// Every press wakes the audio again, as a phone can suspend it at any time; turning the sound on lays the song's
// steps out afresh, so none are lost to audio that was still starting.
function hear() {
  if (!Band.unlock() || player.sound) return;
  player.sound = true;
  if (player.playing) { player.nextStep = null; Band.begin(player.song); }
  showSong();
}
$('prev').setAttribute('aria-label', TEXT.previous);
$('next').setAttribute('aria-label', TEXT.next);
$('prev').addEventListener('click', () => { hear(); changeSong(-1); });
$('next').addEventListener('click', () => { hear(); changeSong(1); });
$('play').addEventListener('click', () => {
  hear();
  player.playing = !player.playing;
  showSong();
  if (player.playing) startSong(); else stopSong();
});
soundButton.addEventListener('click', () => {
  if (player.sound) { player.sound = false; Band.end(); showSong(); } else hear();
});
showSong();
function stepMusic(now, dt) {
  const on = act === MUSIC && player.playing;
  const song = Band.songs[player.song], period = 60 / song.bpm;
  const length = song.bars * 4 * period;
  if (on) {
    if (player.firstBeat !== null && now >= player.firstBeat + length) changeSong(1);
    if (player.nextStep === null) { player.nextStep = now + .15; player.firstBeat = player.nextStep - player.step * period / 4; }
    while (player.nextStep <= now + AHEAD && player.step < song.bars * 16) {
      if (player.step % 4 === 0) groove.add([player.nextStep]);
      if (player.sound) Band.play(player.song, player.step, player.nextStep);
      player.step += 1; player.nextStep += period / 4;
    }
  } else if (player.nextStep !== null) stopSong();
  const mode = reduce || !on ? 'off' : now - player.started < FIND_BEAT ? 'sway' : 'nod';
  anim.groove = groove.update(now, mode);
  if (act !== MUSIC) return;
  const played = player.firstBeat === null ? 0 : Math.max(0, now - player.firstBeat);
  $('prog').style.width = `${Math.min(100, 100 * played / length).toFixed(2)}%`;
  const since = on && player.firstBeat !== null && now >= player.firstBeat ? now - player.firstBeat : -1;
  const beat = Math.floor(since / period), age = since - beat * period;
  const level = since >= 0 && !reduce ? Math.max(0, 1 - age / (.8 * period)) : 0;
  // With the sound on, the bars show the music itself; without it, a bounce on each beat.
  const heard = player.sound && on ? Band.levels(bars.length) : null;
  bars.forEach((b, i) => {
    if (heard) { b.style.transform = `scaleY(${(.08 + .92 * heard[i] ** 1.4).toFixed(3)})`; return; }
    const r = Math.abs(Math.sin(beat * 12.9898 + i * 78.233) * 43758.5453) % 1, h = .35 + .65 * r;
    b.style.transform = `scaleY(${(.15 + (on ? .3 : 0) + .55 * level * h).toFixed(3)})`;
  });
}

const tryOn = $('try'), lang = document.documentElement.lang;
function showTry() {
  tryOn.innerHTML = TRY.map(i => `<button type="button" data-id="${i.id}" aria-pressed="${worn.includes(i.id)}">${i.name[lang] || i.name.en}</button>`).join('');
}
tryOn.addEventListener('click', e => {
  const b = e.target.closest('button');
  if (!b) return;
  const item = TRY.find(i => i.id === b.dataset.id);
  worn = worn.includes(item.id) ? worn.filter(id => id !== item.id)
    : [...worn.filter(id => TRY.find(i => i.id === id).slot !== item.slot), item.id];
  showTry();
  drawn = '';
});
showTry();

const heads = $('heads');
heads.innerHTML = SKINS.map(([id, name], i) => `<button type="button" data-id="${id}" aria-label="${name}" title="${name}" aria-pressed="${id === skin}" style="background-position:${i * 100 / (SKINS.length - 1)}% 0"></button>`).join('');
heads.addEventListener('click', e => {
  const b = e.target.closest('button');
  if (!b) return;
  const to = b.dataset.id;
  if (to === (poof ? poof.to : skin)) return;
  spec(to);
  if (reduce) skin = to;
  else poof = {at: performance.now(), to};
  heads.querySelectorAll('button').forEach(x => x.setAttribute('aria-pressed', x === b));
  cat.setAttribute('aria-label', TEXT.catLabel(b.title));
  try { localStorage.setItem('meltycat-skin', to); } catch (e2) {}
});

// Changing cats goes through the app's own poof: the new cat is swapped in at the cloud's fullest.
const POOF_MS = 550, POOF_PEAK = .24, POOF_N = 18, FRAME_W = FW * 2, FRAME_H = FH * 2;
const poofImg = {bm: null}, poofSrc = new Image();
poofSrc.src = '/img/poof.webp';
poofSrc.decode().then(() => createImageBitmap(poofSrc)).then(bm => { poofImg.bm = bm; }).catch(() => {});
let poof = null;
function poofStep(now) {
  let p = (now - poof.at) / POOF_MS;
  if (p >= POOF_PEAK && skin !== poof.to) {
    if (spec(poof.to)) skin = poof.to;
    else { poof.at = now - POOF_PEAK * POOF_MS; p = POOF_PEAK; }
  }
  return p;
}
function drawPoof(p) {
  if (!poofImg.bm) return;
  const f = Math.min(POOF_N - 1, Math.round(p * (POOF_N - 1)));
  ctx.drawImage(poofImg.bm, f * FRAME_W, 0, FRAME_W, FRAME_H, 0, 0, cat.width, cat.height);
}

let prev = performance.now(), first = true;
function tick(ms) {
  const now = ms / 1000, dt = Math.min(.05, (ms - prev) / 1000);
  prev = ms;
  const s = spec(skin), screen = mouse || {x: innerWidth * .3, y: innerHeight * .45}, here = local(screen);
  const over = !!(s && pose) && MeltyCat.hitsPettingArea(here, pose, s, HEADROOM);
  anim.observe(now, screen, lastInput, k, over);
  // The page opens on a cat that is already awake, rather than one waiting for the pointer to rouse it.
  if (first) anim.lastActivity = now;
  if (night) stepNight(ms, dt);
  pose = anim.sample(now, here, 1, first);
  first = false;
  const pp = poof ? poofStep(ms) : 0;
  render(pose);
  if (act === 1) drawRing(now);
  if (act === 2) fadePad();
  if (act === NIGHT) drawTerm(ms);
  stepMusic(now, dt);
  if (poof) {
    drawPoof(pp);
    if (pp >= 1) { poof = null; drawn = ''; }
  }
  requestAnimationFrame(tick);
}
k = parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--k')) || 1;
sizeCat();
onScroll();
requestAnimationFrame(tick);
}

// A language picked from the menu is remembered, so the site stops choosing one by country or browser.
document.addEventListener('click', e => {
  const a = e.target.closest('a[hreflang]');
  if (a) document.cookie = `lang=${a.hreflang.startsWith('zh') ? 'zh' : 'en'}; path=/; max-age=31536000; samesite=lax; secure`;
});
