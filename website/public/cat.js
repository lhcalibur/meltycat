// The app's cat for the web: a line-for-line port of macos/Sources CatRenderer.swift, Animation.swift and the
// SkinSpec.swift parser. Keep it in step with those files; website/README.md says how to check it against them.
'use strict';
const MeltyCat = (() => {
const GEO = {width: 224, height: 190, topPadding: 24, cornerX: 152, cornerY: 72, foldedRight: 167};
const dreamLifetime = 1.8, dreamStagger = 0.32;
const chatterMarkLifetime = 0.48, chatterMarkStagger = 0.08;
const petSymbolLifetime = 1.55, petSymbolStagger = 0.23;

const pt = (x, y) => ({x, y});
const argb = (a, r, g, b) => ({a, r, g, b});
const css = c => `rgba(${c.r},${c.g},${c.b},${c.a / 255})`;
const degrees = v => v * Math.PI / 180;
const clamp01 = v => Math.min(Math.max(v, 0), 1);

function newPose(cursor) {
  return {cursor, swing: 0, curl: 0, eyeOpen: 1, tailDirection: 1, alert: 1, tailMotion: 1, dreamAge: 0,
    dreamCount: 0, hunt: 0, brace: 0, tailTwitch: 0, chatter: 0, chatterAge: -1, earTwitch: 0, chatterCode: '',
    squint: 0, petSymbolAge: 0, petSymbolCount: 0, pawTuckLeft: 0, pawTuckRight: 0, tailWave: 0, tailWavePhase: 0,
    petIsNote: false, grooveNod: 0, grooveTilt: 0};
}

// Affine transforms as CoreGraphics has them: x' = a x + c y + e, y' = b x + d y + f.
const apply = (m, p) => pt(m.a * p.x + m.c * p.y + m.e, m.b * p.x + m.d * p.y + m.f);
const rotation = t => ({a: Math.cos(t), b: Math.sin(t), c: -Math.sin(t), d: Math.cos(t), e: 0, f: 0});

// GDI+ cardinal spline: tangents are (next - previous) * tension / 3, clamped at the ends.
function cardinalControls(p, i, tension) {
  const k = tension / 3, before = p[Math.max(0, i - 1)], after = p[Math.min(p.length - 1, i + 2)];
  return [pt(p[i].x + k * (p[i + 1].x - before.x), p[i].y + k * (p[i + 1].y - before.y)),
    pt(p[i + 1].x - k * (after.x - p[i].x), p[i + 1].y - k * (after.y - p[i].y))];
}

// A CGMutablePath stand-in that remembers its points, for bounds and transformed copies.
class Path {
  constructor() { this.ops = []; this.cur = null; this.start = null; this.p2d = null; }
  get isEmpty() { return this.ops.length === 0; }
  move(p) { this.ops.push(['M', p]); this.cur = this.start = p; }
  line(p) { this.ops.push(['L', p]); this.cur = p; }
  curve(c1, c2, p) { this.ops.push(['C', c1, c2, p]); this.cur = p; }
  quad(c, p) { this.ops.push(['Q', c, p]); this.cur = p; }
  close() { this.ops.push(['Z']); this.cur = this.start; }
  // An open figure continues from its last point with a line, as in GraphicsPath.
  continueFigure(s) {
    if (this.isEmpty) this.move(s);
    else if (this.cur.x !== s.x || this.cur.y !== s.y) this.line(s);
  }
  addBeziers(p) {
    this.continueFigure(p[0]);
    for (let i = 1; i + 2 < p.length; i += 3) this.curve(p[i], p[i + 1], p[i + 2]);
  }
  addCardinal(p, tension, first = 0, segments = p.length - 1 - first) {
    this.continueFigure(p[first]);
    for (let i = first; i < first + segments; i++) {
      const [c1, c2] = cardinalControls(p, i, tension);
      this.curve(c1, c2, p[i + 1]);
    }
  }
  addLines(points) {
    this.move(points[0]);
    for (let i = 1; i < points.length; i++) this.line(points[i]);
  }
  transformed(m) {
    const copy = new Path();
    copy.ops = this.ops.map(([k, ...ps]) => [k, ...ps.map(p => apply(m, p))]);
    return copy;
  }
  // boundingBoxOfPath: control points included.
  maxX() {
    let m = -Infinity;
    for (const [, ...ps] of this.ops) for (const p of ps) m = Math.max(m, p.x);
    return m;
  }
  get path2d() {
    if (this.p2d) return this.p2d;
    const q = new Path2D();
    for (const [k, a, b, c] of this.ops) {
      if (k === 'M') q.moveTo(a.x, a.y);
      else if (k === 'L') q.lineTo(a.x, a.y);
      else if (k === 'C') q.bezierCurveTo(a.x, a.y, b.x, b.y, c.x, c.y);
      else if (k === 'Q') q.quadraticCurveTo(a.x, a.y, b.x, b.y);
      else q.closePath();
    }
    return this.p2d = q;
  }
}

function outline(p) {
  const path = new Path();
  path.addBeziers(p);
  path.close();
  return path;
}

// GraphicsPath defaults to FillModeAlternate; only the longhair plume winds.
function fill(g, color, path, winding = false) {
  g.fillStyle = css(color);
  g.fill(path.path2d, winding ? 'nonzero' : 'evenodd');
}
const clipTo = (g, path, winding = false) => g.clip(path.path2d, winding ? 'nonzero' : 'evenodd');
function clipOutside(g, path) {
  const q = new Path2D();
  q.rect(-10000, -10000, 20000, 20000);
  q.addPath(path.path2d);
  g.clip(q, 'evenodd');
}
function strokePath(g, path, color, width, cap = 'butt', join = 'miter') {
  g.strokeStyle = css(color);
  g.lineWidth = width;
  g.lineCap = cap;
  g.lineJoin = join;
  g.stroke(path.path2d);
}
function stroke(g, points, color, thickness) {
  const path = new Path();
  path.addBeziers(points);
  strokePath(g, path, color, thickness, 'round');
}
function fillEllipse(g, color, x, y, w, h) {
  g.fillStyle = css(color);
  g.beginPath();
  g.ellipse(x + w / 2, y + h / 2, Math.abs(w / 2), Math.abs(h / 2), 0, 0, 2 * Math.PI);
  g.fill();
}

function gazeAt(cursor, center, alert) {
  const dx = cursor.x - center.x, dy = cursor.y - center.y;
  const length = Math.sqrt(dx * dx + dy * dy + 80 * 80);
  const x = dx / length * alert, y = dy / length * alert, yaw = x * 0.31, pitch = y * 0.25;
  // Project features from the front of a shallow head volume onto the drawing plane.
  const project = (lx, ly, depth, pitchDepth = depth) => {
    const turnedDepth = pitchDepth * Math.cos(yaw) - lx * Math.sin(yaw);
    return pt(lx * Math.cos(yaw) + depth * Math.sin(yaw), ly * Math.cos(pitch) + turnedDepth * Math.sin(pitch));
  };
  return {x, y, yaw, pitch, project};
}

function pawPress(contact, direction, press) {
  const width = 1 + 0.14 * press, depth = 1 - 0.28 * press, spread = direction * 4.8 * press;
  const sine = Math.sin(-direction * 0.44 * press), cosine = Math.cos(0.44 * press);
  const foot = (x, y) => {
    const px = (x - contact.x) * width, py = (y - contact.y) * depth;
    return pt(contact.x + px * cosine - py * sine + spread, contact.y + px * sine + py * cosine);
  };
  // The foot space of skin marks: offsets from the contact point, x pointing away from the body's centre.
  foot.toe = (x, y) => foot(contact.x + direction * x, contact.y + y);
  return foot;
}

const faceCenter = pt(56, 53);
const fullHeadLift = 20, tailSegments = 24;
const farContact = pt(70, 90), nearContact = pt(107, 93);

// A front paw the skin leaves out stays fully tucked. The far paw is the cat's right, the near paw its left.
function pawTucks(pose, spec) {
  return {far: spec.missingFrontPaws.has('right') ? 1 : pose.pawTuckLeft,
    near: spec.missingFrontPaws.has('left') ? 1 : pose.pawTuckRight};
}

// Expects a y-down context in cat-local units, already offset by the top padding.
function draw(g, pose, spec, headroom) {
  const tucks = pawTucks(pose, spec);
  const brace = upperBodyBrace(pose, headroom);
  const body = bodyOutline(brace, spec);
  drawTail(g, pose, spec, brace);
  const farPaw = drawFarFrontPaw(g, spec, brace, pawPress(farContact, -1, pose.brace), tucks.far);
  drawAccessories(g, spec, 'body', false, bodyFrame(brace));
  drawBody(g, body, farPaw, spec, brace);
  // Worn over the body but under the near paw, so a cape's hem can reach the ledge.
  drawAccessories(g, spec, 'body', true, bodyFrame(brace));
  drawNearFrontPaw(g, body, spec, brace, pose.brace, tucks.near);
  if (spec.isLonghair) drawLonghairRuff(g, brace, spec);
  drawHead(g, pose, spec, brace * fullHeadLift);
  drawDreams(g, pose);
  drawPetSymbols(g, pose);
}

// 32 x 32 head for the menu bar, as DrawTrayIcon.
function drawTrayIcon(g, spec) {
  g.save();
  const scale = spec.isLonghair ? 0.33 : 0.36;
  g.scale(scale, scale);
  g.translate(spec.isLonghair ? -11 : -15.5, -2);
  // The icon is the cat's bare head: a hat would be cut off by the menu bar and squeeze the face.
  drawHead(g, newPose(faceCenter), {...spec, accessories: []}, 0);
  g.restore();
}

let hitContext = null;
function contains(path, p) {
  if (!hitContext) hitContext = document.createElement('canvas').getContext('2d');
  return hitContext.isPointInPath(path.path2d, p.x, p.y, 'evenodd');
}

function hitsPettingArea(cursor, pose, spec, headroom) {
  if (cursor.x < 0 || cursor.x > GEO.foldedRight + 4 || cursor.y < -headroom || cursor.y > 134) return false;
  const brace = upperBodyBrace(pose, headroom);
  const head = positionHead(pose, brace * fullHeadLift, spec.isLonghair);
  const angle = degrees(head.angle);
  const dx = cursor.x - head.center.x, dy = cursor.y - head.center.y;
  const local = pt(Math.cos(angle) * dx + Math.sin(angle) * dy, -Math.sin(angle) * dx + Math.cos(angle) * dy);
  if (Math.abs(local.x) <= 44 && local.y >= -48 && local.y <= 29) {
    if (spec.isLonghair) {
      if (contains(longhairFaceOutline(head.settle, spec.face), local)) return true;
      for (const side of [-1, 1]) if (contains(longhairEarOutline(side, pose.earTwitch, spec.ears), local)) return true;
    } else if (contains(shorthairHeadOutline(pose, head.settle, spec.ears), local)) {
      return true;
    }
  }
  if (cursor.x < 28 || cursor.y < 10) return false;
  if (contains(bodyOutline(brace, spec), cursor)) return true;
  if (cursor.y > 98) return false;
  const tucks = pawTucks(pose, spec);
  if (tucks.far < 0.5 && contains(farFrontPawOutline(brace, pawPress(farContact, -1, pose.brace)), cursor)) return true;
  if (tucks.near < 0.5 && contains(nearFrontPawOutline(brace, pawPress(nearContact, 1, pose.brace)), cursor)) return true;
  return spec.isLonghair && contains(longhairRuffOutline(brace), cursor);
}

// The resting ear silhouette already leaves a few pixels above it.
const upperBodyBrace = (pose, headroom) => pose.brace * Math.min(1, (headroom + 6) / fullHeadLift);

function drawFurOutline(g, path, spec) {
  if (spec.outline) strokePath(g, path, spec.outline, spec.isLonghair ? 1 : 0.8, 'butt', 'round');
}

// Skin marks

function drawMarks(g, marks, frame, include = () => true) {
  for (const mark of marks) {
    // Mirrored marks draw the left copy first, as the hand-written skins did.
    for (const mirrored of mark.mirror ? [true, false] : [false]) {
      if (include(mark, mirrored)) fill(g, mark.color, markPath(mark, mirrored, frame));
    }
  }
}

function markPath(mark, mirrored, frame) {
  const path = new Path();
  mark.path.forEach((command, index) => {
    const asleep = mark.asleep && mark.asleep[index].pts, braced = mark.braced && mark.braced[index].pts;
    const points = command.pts.map((base, j) => {
      let x = base.x, y = base.y;
      if (asleep) { x += frame.settle * (asleep[j].x - base.x); y += frame.settle * (asleep[j].y - base.y); }
      if (braced) { x += frame.brace * (braced[j].x - base.x); y += frame.brace * (braced[j].y - base.y); }
      if (mirrored) x = -x;
      return frame.place(mark, mirrored, pt(x, y));
    });
    switch (command.k) {
      case 'M': path.move(points[0]); break;
      case 'L': path.line(points[0]); break;
      case 'Q': path.quad(points[0], points[1]); break;
      case 'C': path.curve(points[0], points[1], points[2]); break;
      default: path.close();
    }
  });
  return path;
}

function drawAccessories(g, spec, part, front, frame) {
  drawMarks(g, spec.accessories.filter(a => a.mark.part === part && a.front === front).map(a => a.mark), frame);
}

// Tail accessories: x along the tail toward the tip, y across it, from the spine point they are tied at.
function drawTailAccessories(g, spine, spec) {
  const worn = spec.accessories.filter(a => a.mark.part === 'tail');
  for (const item of worn) {
    const i = Math.round(item.at);
    const before = spine[Math.max(0, i - 1)], after = spine[Math.min(tailSegments, i + 1)];
    g.save();
    g.translate(spine[i].x, spine[i].y);
    g.rotate(Math.atan2(after.y - before.y, after.x - before.x));
    drawMarks(g, [item.mark], {settle: 0, brace: 0, place: (mark, mirrored, p) => p});
    g.restore();
  }
}

const earSide = (mark, mirrored) => mirrored || (!mark.mirror && mark.side === 'left') ? -1 : 1;
const marksOf = (spec, parts) => spec.marks.filter(m => parts.includes(m.part));

// Tail

// The tail's centre line, base to tip, in cat units.
function tailSpine(pose, longhair) {
  const step = (longhair ? 68 : 59) / tailSegments;
  const restingAngle = pose.tailDirection < 0 ? 0.86 : 0.22;
  const raisedAngle = 1.77;
  const points = [longhair ? pt(152, 100) : pt(154, 122)];
  for (let i = 1; i <= tailSegments; i++) {
    const u = (i - 0.5) / tailSegments;
    const blend = Math.min(1, 5.5 * u);
    const wave = pose.tailWave * 0.75 * Math.pow(u, 0.7) * Math.sin(pose.tailWavePhase - 6.5 * u);
    const normalAngle = restingAngle * pose.tailMotion + pose.swing * (0.32 + 0.77 * u)
      + 7.3 * pose.curl * u * Math.sqrt(u) + wave;
    const tip = Math.max(0, (u - 0.65) / 0.35);
    const straightAngle = raisedAngle - 0.22 * (1 - blend);
    // Lift the short tail along a curve from the base so it does not straighten into a rigid line.
    let angle = blend * normalAngle * (1 - pose.brace) + (0.72 + 1.16 * u) * pose.brace;
    if (longhair) {
      const turn = u * u * (3 - 2 * u);
      const asleep = 0.07 + 0.49 * turn, awake = 0.62 + 2.34 * turn;
      const rest = asleep + (awake - asleep) * pose.tailMotion;
      const curl = rest + pose.swing * (0.28 + 0.36 * u) + 1.3 * pose.curl * u + wave;
      angle = blend * curl * (1 - pose.brace) + (straightAngle + 0.53 * turn) * pose.brace;
    }
    angle += pose.tailTwitch * tip * tip;
    const previous = points[i - 1];
    points.push(pt(previous.x + pose.tailDirection * step * Math.sin(angle), previous.y + step * Math.cos(angle)));
  }
  return points;
}

function drawTail(g, pose, spec, brace) {
  const longhair = spec.isLonghair;
  const points = tailSpine(pose, longhair);
  if (longhair) {
    drawLonghairTail(g, points, pose.tailDirection < 0, spec, brace);
    return;
  }

  const tension = 0.38;
  const tail = new Path();
  tail.addCardinal(points, tension);
  // Edged as the body is: the outline shows 0.8 wide beyond the fill, and the body hides it where the tail goes in.
  if (spec.outline) strokePath(g, tail, spec.outline, 9.2 + 2 * 0.8, 'round');
  strokePath(g, tail, spec.tail, 9.2, 'round');
  for (const band of spec.tailBands) {
    const stripe = new Path();
    stripe.addCardinal(points, tension, band.from, band.to - band.from);
    strokePath(g, stripe, band.color, 9.2);
    // Only the far end of a band that reaches the tip is rounded.
    if (band.to === tailSegments) {
      fillEllipse(g, band.color, points[band.to].x - 4.6, points[band.to].y - 4.6, 9.2, 9.2);
    }
  }
  drawTailAccessories(g, points, spec);
}

function drawLonghairTail(g, spine, inward, spec, brace) {
  const n = tailSegments;
  const front = new Array(n + 1), back = new Array(n + 1);
  for (let i = 0; i <= n; i++) {
    const previous = spine[Math.max(0, i - 1)], next = spine[Math.min(n, i + 1)];
    const dx = next.x - previous.x, dy = next.y - previous.y;
    const length = Math.hypot(dx, dy);
    const normal = pt(-dy / length, dx / length);
    const t = i / n;
    // A broad middle and a swept, tapered tip trace one continuous brush of fur.
    const radius = (1 - t) * 6.5 + 12.8 * Math.sin(Math.PI * t);
    const outerLock = Math.max(0, 1 - Math.abs(i - 16) / (i < 16 ? 5 : 1));
    const innerLock = Math.max(0, 1 - Math.abs(i - 19) / (i < 19 ? 5 : 1));
    const outer = radius * (1 + 0.14 * t) + 1.8 * outerLock;
    const inner = radius * (1 - 0.18 * t) + 1.5 * innerLock;
    front[i] = pt(spine[i].x + outer * normal.x, spine[i].y + outer * normal.y);
    back[n - i] = pt(spine[i].x - inner * normal.x, spine[i].y - inner * normal.y);
  }
  // Tail space: x runs along the spine in segments 0...24, y across it, ±1 at the plume's edges.
  const tuft = (mark, mirrored, p) => {
    const s = Math.min(Math.max(p.x, 0), n);
    const i = Math.min(Math.floor(s), n - 1), f = s - i;
    const lerp = (a, b) => pt(a.x + f * (b.x - a.x), a.y + f * (b.y - a.y));
    const center = lerp(spine[i], spine[i + 1]);
    const edge = p.y >= 0 ? lerp(front[i], front[i + 1]) : lerp(back[n - i], back[n - i - 1]);
    const amount = Math.abs(p.y);
    return pt(center.x + amount * (edge.x - center.x), center.y + amount * (edge.y - center.y));
  };
  // Follow the spine through the bend so the outer arc stays soft even at full curl.
  const plume = new Path();
  plume.addCardinal(front, 0.42);
  plume.addCardinal(back, 0.42);
  plume.close();

  g.save();
  // The plume is wider than the other tails, so reserve room for its edge when folded inward.
  if (inward) g.translate(-Math.max(0, plume.maxX() - (GEO.foldedRight - 1.5)), 0);
  fill(g, spec.tail, plume, true);
  g.save();
  clipTo(g, plume, true);
  drawMarks(g, marksOf(spec, ['tail']), {settle: 0, brace, place: tuft});
  g.restore();
  drawFurOutline(g, plume, spec);
  drawTailAccessories(g, spine, spec);
  g.restore();
}

// Head

// A longhair's fluffy body hangs lower than a shorthair's, so its sleeping head sinks further to lie level with
// the belly, like a loaf on the ledge.
const longhairSleepDrop = 3;

function positionHead(pose, lift, longhair) {
  const center = pt(faceCenter.x + lift * 0.12, faceCenter.y - lift);
  const gaze = gazeAt(pose.cursor, center, pose.alert);
  const droop = 1 - pose.alert;
  const settle = droop * droop;
  return {gaze,
    center: pt(center.x + gaze.x * 1.6 + settle * 5.5 + pose.grooveTilt * 1.2,
      center.y + gaze.y * 1.25 + droop * (5.8 + (longhair ? longhairSleepDrop : 0)) + pose.grooveNod * 2.4),
    angle: -4 * gaze.x - 17 * droop + 5 * pose.grooveTilt, settle};
}

function earPoint(side, x, y, twitch) {
  const flick = Math.max(0, side * twitch);
  const tip = Math.min(Math.max((-y - 22) / 17, 0), 1);
  return pt(x + side * 5.3 * flick * tip, y + 3.3 * flick * tip);
}

// How much wider a sleeping shorthair's lower cheek spreads than the original squash.
const cheekSpread = 1.8;

function easeStep(t) {
  const u = clamp01(t);
  return u * u * (3 - 2 * u);
}

// Asleep, the head tilts down to the left, but the ledge holds up the fur of the lower left cheek: whatever
// would sink below the chin's level is pressed back up to it and spreads sideways, so that edge stays level.
function longhairCheek(x, y, settle) {
  const contact = Math.max(y, 0) * settle;
  const p = pt(x - contact * 0.08, y - contact * 0.19);
  const droop = Math.sqrt(settle);
  const tilt = rotation(degrees(-17 * droop));
  const upright = apply(tilt, p);
  // The ledge meets the cheek at the level of this point on the lower left of the face.
  const below = upright.y - apply(tilt, pt(-28, 14)).y;
  if (!(below > 0 && droop > 0)) return p;
  // Only the left cheek rests on the ledge; the chin and the right side keep their shape.
  const press = below * 0.85 * droop * easeStep((-x - 8) / 14);
  return apply(rotation(-degrees(-17 * droop)), pt(upright.x - press * 0.6, upright.y - press));
}

// A worn thing's volume: each point stands out from its depth by the height of an ellipsoid over the dome's ellipse,
// so a hat's crown turns further than its rim. HEAD_DOME is the front of the head, flattening to nothing at its edge.
const HEAD_DOME = {cx: 0, cy: 0, rx: 32, ry: 30, h: 16};
const domeDepth = (d, p, base) => {
  const u = (p.x - d.cx) / d.rx, v = (p.y - d.cy) / d.ry;
  return base + d.h * Math.sqrt(Math.max(1 - u * u - v * v, 0));
};
function headFrame(pose, head) {
  return {settle: head.settle, brace: 0, place: (mark, mirrored, p) => {
    if (mark.space === 'skull') return longhairCheek(p.x, p.y, head.settle);
    if (mark.space === 'ear') return earPoint(earSide(mark, mirrored), p.x, p.y, pose.earTwitch);
    // Worn on the head with no depth of its own, a thing lies on the head's curved front.
    const base = q => mark.onHead ? domeDepth(HEAD_DOME, q, 0) : mark.depth;
    if (!mark.dome) return head.gaze.project(p.x, p.y, base(p));
    // A hat turns sideways with its curve but moves up and down as one piece, with the top of the head it sits on.
    // A dome with its own base turns and tips as one rigid piece on that base, so a brim low on the forehead doesn't
    // slide past a crown above the skull, and a small crown neither shears nor lifts off the head.
    const d = mark.dome, crown = pt(d.cx, d.cy - d.ry);
    return head.gaze.project(p.x, p.y, domeDepth(d, p, d.base ?? base(p)), d.base ?? base(crown));
  }};
}

function drawHead(g, pose, spec, lift) {
  const head = positionHead(pose, lift, spec.isLonghair);
  const gaze = head.gaze;
  const frame = headFrame(pose, head);
  g.save();
  g.translate(head.center.x, head.center.y);
  g.rotate(degrees(head.angle));
  drawAccessories(g, spec, 'head', false, frame);
  let silhouette;
  if (spec.isLonghair) {
    for (const side of [-1, 1]) {
      const ear = longhairEarOutline(side, pose.earTwitch, spec.ears);
      fill(g, spec.ear, ear);
      drawFurOutline(g, ear, spec);
      g.save();
      clipTo(g, ear);
      drawMarks(g, marksOf(spec, ['ear']), frame, (mark, mirrored) => earSide(mark, mirrored) === side);
      g.restore();
    }
    silhouette = longhairFaceOutline(head.settle, spec.face);
    fill(g, spec.faceColor, silhouette);
  } else {
    silhouette = shorthairHeadOutline(pose, head.settle, spec.ears);
    fill(g, spec.coat, silhouette);
  }
  g.save();
  clipTo(g, silhouette);
  drawMarks(g, marksOf(spec, ['head']), frame);
  g.restore();
  if (spec.isLonghair) {
    if (spec.faceOutline) strokePath(g, silhouette, spec.faceOutline, spec.faceOutlineWidth, 'butt', 'round');
  } else {
    drawFurOutline(g, silhouette, spec);
  }

  if (spec.ears === 'folded') {
    g.save();
    if (!spec.isLonghair) clipTo(g, silhouette);
    for (const side of [-1, 1]) {
      const offset = !spec.isLonghair && side < 0 ? -3 : 0;
      const p = (x, y) => earPoint(side, side * (x + offset), y, pose.earTwitch);
      if (spec.isLonghair) {
        stroke(g, [p(16, -25), p(20, -17), p(27, -16), p(28, -24)], spec.crease, 1.4);
      } else {
        stroke(g, [p(15, -23), p(18, -19), p(24, -17), p(28, -23)], spec.crease, 1.2);
      }
    }
    g.restore();
  }
  drawChatterMouth(g, gaze, pose, spec);
  for (const side of [-1, 1]) {
    drawEye(g, side, gaze, pose, spec);
    if (spec.isLonghair) {
      for (const row of [0, 1]) {
        const w = (x, y) => gaze.project(side * x, y, 10);
        stroke(g, [w(15 + row, 9 + 3 * row), w(20, 8 + 3 * row), w(26, 7 + 4 * row), w(32 - row, 8 + 5 * row)],
          spec.whisker, 0.65);
      }
    } else {
      drawWhiskers(g, side, gaze, side < 0 ? head.settle : 0, spec.whisker);
    }
  }
  drawChatterMarks(g, pose);
  drawAccessories(g, spec, 'head', true, frame);
  g.restore();
}

function drawEye(g, side, gaze, pose, spec) {
  const center = gaze.project(side * 13.6, -1, 15);
  const radiusX = 9.7 * (1 - side * gaze.x * 0.17);
  const radiusY = 9.1 * (1 - Math.abs(gaze.y) * 0.14);
  g.save();
  g.translate(center.x, center.y);
  g.rotate(degrees(side * 3.4 + gaze.x * 2));

  if (pose.eyeOpen < 0.18) {
    const lidAlert = spec.isLonghair && pose.squint > 0 ? 0 : pose.alert;
    const tint = (resting, awake) => Math.floor(resting + (awake - resting) * lidAlert);
    const lid = argb(255, tint(spec.eyelid.r, spec.iris.r), tint(spec.eyelid.g, spec.iris.g),
      tint(spec.eyelid.b, spec.iris.b));
    const lidWidth = radiusX * (0.77 + 0.23 * pose.alert);
    const lidCurve = 2.1 - 2.8 * pose.squint;
    stroke(g, [pt(-lidWidth, 0), pt(-lidWidth * 0.48, lidCurve), pt(lidWidth * 0.43, lidCurve), pt(lidWidth, 0)],
      lid, 1.35 + 0.4 * pose.squint);
    g.restore();
    return;
  }
  g.scale(1, pose.eyeOpen);
  fillEllipse(g, spec.iris, -radiusX, -radiusY, 2 * radiusX, 2 * radiusY);

  const pupilX = gaze.x * (2.1 - 1.0 * pose.hunt);
  const pupilY = gaze.y * (1.65 - 0.72 * pose.hunt);
  const huntPupil = Math.min(radiusX, radiusY) - Math.hypot(pupilX, pupilY) - 1.65;
  const slitX = radiusX * 0.24, slitY = radiusY * 0.72;
  const pupilRadiusX = slitX + (huntPupil - slitX) * pose.hunt;
  const pupilRadiusY = slitY + (huntPupil - slitY) * pose.hunt;
  fillEllipse(g, spec.pupil, pupilX - pupilRadiusX, pupilY - pupilRadiusY, 2 * pupilRadiusX, 2 * pupilRadiusY);
  const shine = Math.max(spec.eyeShine, (pose.hunt - 0.20) / 0.80);
  if (shine > 0) {
    const size = 2.7 * shine;
    fillEllipse(g, argb(Math.floor(237 * shine), 255, 255, 247), pupilX - 0.47 * pupilRadiusX,
      pupilY - 0.56 * pupilRadiusY, size, size);
  }
  g.restore();
}

function drawWhiskers(g, side, gaze, cheekPress, whisker) {
  for (let r = 0; r < 3; r++) {
    const y = 9 + r * 3.2 - cheekPress * (1.2 + 1.9 * r);
    const lift = 2.2 - r * (2.25 - 0.32 * cheekPress);
    stroke(g, [gaze.project(side * 18.7, y, 13), gaze.project(side * 22.2, y - lift * 0.6, 11),
      gaze.project(side * 25.4, y - lift, 9), gaze.project(side * (29.1 - r * 0.4 + 1.2 * cheekPress), y - lift, 7)],
    whisker, 0.85);
  }
}

function shorthairHeadOutline(pose, settle, ears) {
  const squash = settle * cheekSpread;
  const cheekEdge = -31 - 1.5 * squash;
  // The two lowest curves flatten and widen the cheek as the head settles onto the ledge.
  const ear = (side, x, y) => earPoint(side, x, y, pose.earTwitch);
  const path = new Path();
  const forehead = [pt(cheekEdge, 4), pt(-32, -5), pt(-28, -12), pt(-24, -17)];
  if (ears === 'folded') {
    path.addBeziers([...forehead,
      ear(-1, -27, -23), ear(-1, -25, -27), ear(-1, -20, -27),
      ear(-1, -16, -27), ear(-1, -13, -24), pt(-9, -23),
      pt(-3, -24), pt(6, -24), pt(12, -22),
      ear(1, 16, -24), ear(1, 22, -28), ear(1, 27, -28),
      ear(1, 32, -28), ear(1, 34, -24), pt(30, -15),
      pt(35, -10), pt(38, -3), pt(38, 5)]);
  } else {
    path.addBeziers([...forehead,
      ear(-1, -25, -24), ear(-1, -24, -34), ear(-1, -22, -39),
      ear(-1, -21, -42), ear(-1, -18, -41), ear(-1, -16, -38),
      ear(-1, -12, -33), ear(-1, -8.5, -26), pt(-5.5, -22),
      pt(0, -23.5), pt(7, -23.8), pt(12, -22),
      ear(1, 16, -28), ear(1, 23, -35), ear(1, 28, -37),
      ear(1, 31, -38.4), ear(1, 33, -36.4), ear(1, 33, -33),
      ear(1, 33, -26), pt(32, -20), pt(30, -15), pt(35, -10), pt(38, -3), pt(38, 5)]);
  }
  path.addBeziers([pt(38, 5), pt(38.5, 14), pt(33, 21.5), pt(25, 24),
    pt(10, 28 - 0.5 * settle), pt(-9 - 5 * squash, 27 - 8.3 * settle),
    pt(-20 - 3 * squash, 22 - 6 * settle), pt(-27 - 4 * squash, 19 - 5.5 * settle),
    pt(-31 - 6 * squash, 13 - 4 * settle), pt(cheekEdge, 4)]);
  path.close();
  return path;
}

function longhairEarOutline(side, twitch, ears) {
  const p = (x, y) => earPoint(side, x * side, y, twitch);
  if (ears === 'folded') {
    return outline([p(12, -20), p(15, -25), p(21, -33), p(28, -33),
      p(36, -33), p(37, -25), p(32, -17),
      p(28, -12), p(19, -14), p(12, -20)]);
  }
  if (ears === 'tufted') {
    return outline([p(10, -20), p(14, -27), p(23, -35), p(26, -39),
      p(27, -41), p(28, -43), p(28, -45),
      p(29, -44), p(29, -42), p(29, -41),
      p(31, -43), p(32, -46), p(32, -47),
      p(33, -42), p(31, -39), p(31, -36),
      p(32, -29), p(32, -21), p(29, -13),
      p(23, -14), p(16, -18), p(10, -20)]);
  }
  return outline([p(10, -20), p(14, -27), p(24, -39), p(28, -39),
    p(32, -38), p(32, -24), p(29, -13),
    p(23, -14), p(16, -18), p(10, -20)]);
}

function longhairFaceOutline(settle, face) {
  const c = (x, y) => longhairCheek(x, y, settle);
  if (face === 'round') {
    // Full, rounded cheeks with just two short locks at the sides.
    return outline([c(0, -28), c(18, -28), c(31, -18), c(35, -5),
      c(36, -2), c(37, 1), c(39, 3),
      c(37, 3), c(36, 3), c(35, 2),
      c(37, 7), c(38, 11), c(38, 14),
      c(36, 13), c(35, 13), c(33, 12),
      c(30, 23), c(15, 28), c(0, 28),
      c(-15, 28), c(-30, 23), c(-33, 12),
      c(-35, 13), c(-36, 13), c(-38, 14),
      c(-38, 11), c(-37, 7), c(-35, 2),
      c(-36, 3), c(-37, 3), c(-39, 3),
      c(-37, 1), c(-36, -2), c(-35, -5),
      c(-31, -18), c(-18, -28), c(0, -28)]);
  }
  return outline([c(-33, -9), c(-29, -21), c(-15, -28), c(-2, -28),
    c(14, -29), c(27, -22), c(32, -14),
    c(35, -10), c(36, -7), c(39, -5),
    c(38, -5), c(36, -5), c(35, -5),
    c(38, -2), c(39, 4), c(42, 9),
    c(40, 10), c(37, 9), c(35, 8),
    c(38, 15), c(35, 21), c(32, 24),
    c(32, 21), c(31, 19), c(30, 18),
    c(27, 22.5), c(22, 26), c(14, 27.3),
    c(9, 28.1), c(4.5, 28.4), c(0, 28.4),
    c(-8, 28.4), c(-21, 26), c(-28, 19),
    c(-29, 20), c(-30, 21), c(-30, 23),
    c(-35, 21), c(-38, 16), c(-37, 10),
    c(-38, 11), c(-40, 12), c(-42, 12),
    c(-42, 6), c(-39, 0), c(-36, -4),
    c(-37, -4), c(-38, -4), c(-39, -4),
    c(-37, -5), c(-34, -7), c(-33, -9)]);
}

function drawChatterMouth(g, gaze, pose, spec) {
  if (pose.chatter <= 0) return;
  const jawPulse = pose.chatterAge < 0 ? 0 : 0.5 + 0.5 * Math.sin(51 * pose.chatterAge);
  const jaw = pose.chatter * (3.3 + 1.6 * jawPulse);
  const opacity = Math.floor(255 * pose.chatter);
  const p = (x, y) => gaze.project(x, y, 16);
  fill(g, argb(opacity, spec.mouth.r, spec.mouth.g, spec.mouth.b),
    outline([p(-8, 15), p(-5, 14.2), p(5, 14.2), p(8, 15),
      p(7, 15 + jaw), p(3, 15.5 + jaw), p(0, 15.5 + jaw),
      p(-3, 15.5 + jaw), p(-7, 15 + jaw), p(-8, 15)]));
  for (const side of [-1, 1]) {
    const fang = new Path();
    fang.addLines([p(2.9 * side, 14.8), p(6.2 * side, 14.6), p(4.8 * side, 14.8 + 3.7 * pose.chatter)]);
    fang.close();
    fill(g, argb(opacity, 255, 246, 221), fang);
  }
}

function drawChatterMarks(g, pose) {
  let left = 45;
  [...pose.chatterCode].forEach((mark, i) => {
    const dash = mark === '-';
    const markWidth = dash ? 12.9 : 4.3;
    const center = left + markWidth * 0.5;
    left += markWidth + 3.4;
    const phase = (pose.chatterAge - i * chatterMarkStagger) / chatterMarkLifetime;
    if (phase <= 0 || phase >= 1) return;

    const opacity = pose.chatter * Math.sin(Math.PI * phase);
    const x = center + 4.8 * phase, y = -3 - 7 * phase;
    const edge = argb(Math.floor(160 * opacity), 63, 49, 57);
    const ink = argb(Math.floor(245 * opacity), 255, 226, 177);
    if (dash) {
      const line = [pt(x - 4.85, y), pt(x - 1.6, y), pt(x + 1.6, y), pt(x + 4.85, y)];
      stroke(g, line, edge, 3.2);
      stroke(g, line, ink, 1.75);
    } else {
      fillEllipse(g, edge, x - 2.15, y - 2.15, 4.3, 4.3);
      fillEllipse(g, ink, x - 1.42, y - 1.42, 2.84, 2.84);
    }
  });
}

// Body

const bodyFrame = brace => ({settle: 0, brace, place: (mark, mirrored, p) => p});

function bodyOutline(brace, spec) {
  if (spec.isLonghair) {
    return outline([pt(56, 60 - 19 * brace), pt(66, 36 - 20 * brace), pt(103, 33 - 9 * brace), pt(125, 39),
      pt(143, 43), pt(155, 54), pt(161, 68),
      pt(160, 68), pt(159, 68), pt(158, 68),
      pt(164, 77), pt(167, 88), pt(165, 100),
      pt(164, 98), pt(163, 97), pt(162, 96),
      pt(162, 106), pt(158, 113), pt(151, 117),
      pt(151, 115), pt(150, 114), pt(149, 113),
      pt(145, 114), pt(139, 110), pt(136, 104),
      pt(131, 92), pt(127, 83), pt(113, 84 + 3 * brace),
      pt(95, 86 + 2 * brace), pt(72, 91), pt(58, 78 - 5 * brace),
      pt(54, 74 - 11 * brace), pt(53, 65 - 15 * brace), pt(56, 60 - 19 * brace)]);
  }
  const path = new Path();
  path.addBeziers([pt(62, 52 - 22 * brace), pt(80, 42 - 22 * brace), pt(106, 43 - 12 * brace), pt(127, 46)]);
  path.addBeziers([pt(127, 46), pt(166.5, 51.64), pt(171, 107), pt(161.5, 127),
    pt(158.65, 133), pt(149, 133), pt(143, 127),
    pt(138, 122), pt(139, 111), pt(137, 101),
    pt(135, 91), pt(129, 84), pt(117, 81 + 4 * brace)]);
  path.addBeziers([pt(117, 81 + 4 * brace), pt(105, 78 + 8 * brace), pt(93, 80 + 5 * brace),
    pt(82, 79 + 3 * brace), pt(71, 78 + brace), pt(59, 79 - 5 * brace),
    pt(53, 76 - 12 * brace)]);
  path.addBeziers([pt(53, 76 - 12 * brace), pt(47, 73 - 19 * brace), pt(49, 66 - 20 * brace),
    pt(53, 60 - 22 * brace), pt(55, 56 - 22 * brace), pt(58, 54 - 22 * brace),
    pt(62, 52 - 22 * brace)]);
  path.close();
  return path;
}

function drawBody(g, body, farPaw, spec, brace) {
  fill(g, spec.coat, body);
  g.save();
  clipTo(g, body);
  drawMarks(g, marksOf(spec, ['body']), bodyFrame(brace));
  g.restore();
  g.save();
  if (farPaw) clipOutside(g, farPaw);
  drawFurOutline(g, body, spec);
  g.restore();
}

function longhairRuffOutline(brace) {
  // The collar is rooted at the moving shoulder and falls between the two planted paws.
  const p = (x, y) => pt(x, y - 22 * brace * Math.min(Math.max((100 - y) / 54, 0), 1));
  return outline([p(28, 62), p(31, 49), p(61, 35), p(80, 42),
    p(94, 44), p(98, 55), p(106, 62),
    p(104, 62), p(102, 62), p(101, 62),
    p(106, 68), p(108, 74), p(107, 80),
    p(106, 78), p(104, 76), p(102, 76),
    p(101, 84), p(94, 90), p(87, 92),
    p(88, 90), p(88, 88), p(87, 87),
    p(86, 91), p(82, 94), p(78, 96),
    p(77, 92), p(74, 88), p(71, 86),
    p(65, 85), p(60, 84), p(56, 81),
    p(57, 81), p(58, 80), p(58, 80),
    p(42, 83), p(30, 74), p(28, 62)]);
}

function drawLonghairRuff(g, brace, spec) {
  const bib = longhairRuffOutline(brace);
  fill(g, spec.ruff, bib);
  if (spec.ruffEdge) strokePath(g, bib, spec.ruffEdge, 0.9, 'butt', 'round');
  g.save();
  clipTo(g, bib);
  drawMarks(g, marksOf(spec, ['ruff']), bodyFrame(brace));
  g.restore();
}

// Paws

// Shrinks a paw toward the belly line, narrowing it as it retracts.
function tuckTransform(centerX, tuck) {
  const sx = 1 - 0.35 * tuck, sy = 1 - 0.95 * tuck;
  return {a: sx, b: 0, c: 0, d: sy, e: centerX - sx * centerX, f: 74 - sy * 74};
}
const invertScale = m => ({a: 1 / m.a, b: 0, c: 0, d: 1 / m.d, e: -m.e / m.a, f: -m.f / m.d});

function drawToeCreases(g, foot, crease) {
  stroke(g, [foot.toe(-4.3, -8), foot.toe(-4.3, -5.8), foot.toe(-3.5, -3.5), foot.toe(-2.4, -2.1)], crease, 0.9);
  stroke(g, [foot.toe(1.6, -8.5), foot.toe(1.6, -6.1), foot.toe(2.3, -3.9), foot.toe(3.6, -2.4)], crease, 0.9);
}

const pawFrame = (foot, lift) => ({settle: 0, brace: lift, place: (mark, mirrored, p) => mark.space === 'foot' ? foot.toe(p.x, p.y) : p});

function farFrontPawOutline(lift, foot) {
  return outline([pt(58, 65 - 17 * lift), pt(65, 59 - 18 * lift), pt(77, 62 - 14 * lift), pt(80, 70 - 13 * lift),
    pt(82, 74 - 7 * lift), pt(83, 77 - 3 * lift), foot(82, 79),
    foot(81, 85), foot(76, 90), foot(70, 90),
    foot(63, 90), foot(59, 85), foot(59, 79),
    pt(59, 75 - 5 * lift), pt(55, 70 - 11 * lift), pt(58, 65 - 17 * lift)]);
}

function nearFrontPawOutline(lift, foot) {
  return outline([pt(99, 65 - 19 * lift), pt(108, 61 - 17 * lift), pt(119 - 4 * lift, 65 - 12 * lift),
    pt(121 - 4 * lift, 75 - 9 * lift), pt(122 - 3 * lift, 82 - 5 * lift), foot(115, 92), foot(108, 93),
    foot(101, 95), foot(95, 90), foot(95, 84),
    pt(93 + 2 * lift, 80 - 4 * lift), pt(91 + 4 * lift, 73 - 10 * lift), pt(94 + 2 * lift, 69 - 15 * lift),
    pt(95 + 2 * lift, 67 - 17 * lift), pt(97, 66 - 18 * lift), pt(99, 65 - 19 * lift)]);
}

function paintPaw(g, paw, spec, parts, foot, lift) {
  fill(g, spec.coat, paw);
  g.save();
  clipTo(g, paw);
  drawMarks(g, marksOf(spec, parts), pawFrame(foot, lift));
  g.restore();
}

// Returns the painted paw outline so the body edge can skip it.
function drawFarFrontPaw(g, spec, lift, foot, tuck) {
  if (tuck >= 0.999) return null;
  const paw = farFrontPawOutline(lift, foot);
  const paint = () => {
    paintPaw(g, paw, spec, ['farPaw', 'paws'], foot, lift);
    drawFurOutline(g, paw, spec);
    drawToeCreases(g, foot, spec.crease);
  };
  if (tuck <= 0) {
    paint();
    return paw;
  }
  // The paw retracts into the belly; the body hides whatever has already gone inside.
  const fold = tuckTransform(70, tuck);
  g.save();
  g.transform(fold.a, fold.b, fold.c, fold.d, fold.e, fold.f);
  paint();
  g.restore();
  return paw.transformed(fold);
}

function drawNearFrontPaw(g, body, spec, lift, press, tuck) {
  if (tuck >= 0.999) return;
  const foot = pawPress(nearContact, 1, press);
  const paw = nearFrontPawOutline(lift, foot);
  const paint = bodyHere => {
    paintPaw(g, paw, spec, ['nearPaw', 'paws'], foot, lift);
    g.save();
    clipOutside(g, bodyHere);
    drawFurOutline(g, paw, spec);
    g.restore();
    drawToeCreases(g, foot, spec.crease);
  };
  if (tuck <= 0) {
    paint(body);
    return;
  }
  // The paw retracts into the belly; the body hides whatever has already gone inside.
  g.save();
  clipOutside(g, body);
  const fold = tuckTransform(107, tuck);
  g.transform(fold.a, fold.b, fold.c, fold.d, fold.e, fold.f);
  paint(body.transformed(invertScale(fold)));
  g.restore();
}

// Floating symbols

function drawDreams(g, pose) {
  for (let i = 0; i < pose.dreamCount; i++) {
    const phase = (pose.dreamAge - i * dreamStagger) / dreamLifetime;
    if (phase <= 0 || phase >= 1) continue;
    const opacity = Math.sin(Math.PI * phase);
    const x = 98 + 14 * i + 12 * phase;
    const y = 38 - 7 * i - 18 * phase;
    const size = 6.7 + 1.6 * i + 1.7 * phase;
    const letter = new Path();
    letter.addLines([pt(x, y), pt(x + size, y), pt(x, y + size), pt(x + size, y + size)]);
    strokePath(g, letter, argb(Math.floor(96 * opacity), 46, 53, 52), 2.5, 'butt', 'round');
    strokePath(g, letter, argb(Math.floor(163 * opacity), 235, 241, 227), 1.35, 'butt', 'round');
  }
}

function drawPetSymbols(g, pose) {
  for (let i = 0; i < pose.petSymbolCount; i++) {
    const phase = (pose.petSymbolAge - i * petSymbolStagger) / petSymbolLifetime;
    if (phase <= 0 || phase >= 1) continue;
    const opacity = Math.min(1, phase * 7) * Math.min(1, (1 - phase) * 2.6);
    const x = 102 + 13 * i + 9 * phase;
    const y = 32 - 7 * i - 19 * phase;
    const size = (i === 0 ? 5.2 : 4.2) * (0.76 + 0.24 * Math.min(1, phase * 6));
    const p = (dx, dy) => pt(x + size * dx, y + size * dy);
    const symbol = pose.petIsNote
      // One continuous eighth-note silhouette stays legible at desktop scale.
      ? outline([p(0, -1.25), p(0.18, -1.05), p(0.99, -0.95), p(0.81, -0.18),
        p(0.72, -0.43), p(0.47, -0.5), p(0.25, -0.54),
        p(0.25, -0.2), p(0.25, 0.26), p(0.25, 0.56),
        p(0.25, 1.08), p(-0.71, 1.32), p(-0.84, 0.85),
        p(-1.0, 0.42), p(-0.4, 0.09), p(0, 0.25),
        p(0, 0), p(0, -0.87), p(0, -1.25)])
      : outline([p(0, -0.29), p(-0.46, -1.09), p(-1.23, -0.67), p(-0.96, -0.04),
        p(-0.77, 0.43), p(-0.27, 0.70), p(0, 0.99),
        p(0.27, 0.70), p(0.77, 0.43), p(0.96, -0.04),
        p(1.23, -0.67), p(0.46, -1.09), p(0, -0.29)]);
    const fillAlpha = Math.floor(246 * opacity), edgeAlpha = Math.floor(220 * opacity);
    fill(g, pose.petIsNote ? argb(fillAlpha, 43, 43, 46) : argb(fillAlpha, 255, 151, 184), symbol);
    strokePath(g, symbol, pose.petIsNote ? argb(edgeAlpha, 115, 115, 119) : argb(edgeAlpha, 185, 82, 119), 0.85,
      'butt', 'round');
  }
}

// Animation: port of Animation.swift. Times are seconds on one monotonic clock.

const approach = (value, target, step) => value + Math.min(Math.max(target - value, -step), step);
const longAgo = -1e9;
const chatterWords = ['food', 'chicken', 'salmon', 'fish'];
const morseLetters = ['.-', '-...', '-.-.', '-..', '.', '..-.', '--.', '....', '..', '.---', '-.-', '.-..', '--',
  '-.', '---', '.--.', '--.-', '.-.', '...', '-', '..-', '...-', '.--', '-..-', '-.--', '--..'];
const A = {idleDuration: 6, inputPairWindow: 0.7, mouseWakeDistance: 20, huntSpeed: 1450, huntMotionTime: 0.115,
  sustainHuntSpeed: 700, sustainHuntMotionTime: 0.085, huntHold: 1.25, huntMotionGap: 0.24, levelTwoDelay: 2,
  levelThreeDelay: 3.5, levelTwoHold: 2, levelTwoResumeGrace: 0.12, huntRelease: 0.55, braceReleaseSpeed: 0.7,
  chatterLetterPause: 0.13, chatterWordPause: 0.62, tailFadeStarts: 5, tailStops: 12.5, earTwitchDuration: 0.15,
  earTwitchSpacing: 0.22, maxPetSpeed: 460, petStep: 2.5, minPetTravel: 8, petOnset: 3, petMotionGap: 0.4,
  petSlipGrace: 0.35, petSquintClose: 0.28, petSquintOpen: 1, pawTuckDuration: 0.7, pawUntuckDuration: 0.25,
  curlDuration: 2.2, blinkDuration: 0.16, waveCycleDuration: 1.1, waveFadeDuration: 1.4, inputJitter: 0.004,
  returnStillSeconds: 1.5, guestBraceTime: 0.19};
const letterCode = word => morseLetters[word.charCodeAt(0) - 97];

class Animation {
  constructor(random = Math.random) {
    this.random = random;
    this.lastObservation = null; this.stationaryInputAt = null; this.lastActivity = null; this.lastFrame = null;
    this.previousInputTime = null; this.previousCursor = pt(0, 0); this.mouseTravel = 0;
    this.fastMotionTime = 0; this.fastTravel = 0; this.fastDisplacement = pt(0, 0);
    this.huntStage = 'ordinary'; this.lastHuntMotion = longAgo; this.lastLevelTwoFastSample = longAgo;
    this.stageMotionTime = 0;
    this.petStarted = null; this.lastPetMotion = longAgo; this.lastPetEligible = longAgo; this.nextPetSymbol = longAgo;
    this.petAnchor = pt(0, 0); this.petTravel = 0; this.petting = false; this.squint = 0; this.nextPetIsNote = false;
    this.petIsNote = false; this.petSymbolsStarted = longAgo; this.petSymbolCount = 0;
    this.sleepStarted = 0; this.gaze = pt(0, 0); this.alert = 0; this.hunt = 0; this.brace = 0; this.chatter = 0;
    this.chatterAge = 0; this.chatterWord = 0; this.chatterLetter = 0; this.foodRepeats = 0; this.tailTipPhase = 0;
    this.tailMotion = 1; this.animationTime = 0; this.nextCurl = 0; this.nextBlink = 0; this.nextTailPose = 0;
    this.tailPoseStarted = -100; this.waveCycles = 1; this.nextDream = 0; this.dreamStarted = 0; this.dreamCount = 0;
    this.nextEarTwitch = 0; this.earTwitchStarted = 0; this.earTwitchSide = 0; this.earTwitchCount = 0;
    this.pawTuckAt = 0; this.tuckLeft = false; this.tuckRight = false; this.pawTuckLeft = 0; this.pawTuckRight = 0;
    // A guest only requests what the cat shows; it never touches the real-input state above.
    this.guestTarget = null; this.guestLevel = 1; this.guestDoze = false; this.guestPeek = null; this.peek = 0;
    this.followingPlayer = false; this.guestKeptAwake = false; this.presentedAwake = false;
    this.lastCursorMotion = longAgo;
    this.attentionOnGuest = false; this.bracedAtGuest = false; this.catLooking = false;
    this.groove = {nod: 0, tilt: 0}; this.grooveWeight = 0;
    this.nextCurl = this.uniform(10.5, 21);
    this.nextBlink = this.uniform(3, 7);
    this.nextTailPose = this.uniform(28, 52);
  }

  // Asleep by real idle, whatever a guest asks; only real waking ends it.
  get asleep() { return this.lastActivity === null; }

  uniform(lo, hi) { return lo + this.random() * (hi - lo); }
  integer(lo, hi) { return lo + Math.floor(this.random() * (hi - lo + 1)); }
  chance(p) { return this.random() < p; }

  attendGuest(point, level) {
    this.guestTarget = point;
    this.guestLevel = Math.min(Math.max(level, 0), 2);
    this.guestDoze = false;
    this.guestPeek = null;
  }

  // Look asleep whatever ordinary input does; with a target, crack the eyes open without stirring.
  dozeForGuest(target) {
    this.guestTarget = null;
    this.guestDoze = true;
    this.guestPeek = target;
  }

  releaseGuest() {
    this.guestTarget = null;
    this.guestDoze = false;
    this.guestPeek = null;
  }

  beginSleep(now) {
    this.sleepStarted = now;
    this.nextDream = A.tailStops + this.uniform(5, 8);
    this.dreamCount = 0;
    this.nextEarTwitch = this.nextDream + this.uniform(10, 15);
    this.earTwitchCount = 0;
    const roll = this.integer(0, 9);
    this.pawTuckAt = this.uniform(1.5, 4);
    // 40% of naps keep both paws out, 20% tuck the left, 20% the right and 20% both, all before the tail slows.
    this.tuckLeft = roll === 4 || roll === 5 || roll >= 8;
    this.tuckRight = roll === 6 || roll === 7 || roll >= 8;
  }

  observeHunt(now, elapsed, delta, distance) {
    const gap = now - this.lastHuntMotion;
    if (gap > A.huntMotionGap) {
      this.stageMotionTime = 0;
      if (this.huntStage === 'levelThree') this.huntStage = 'levelTwo';
    }
    if (this.huntStage === 'levelTwo' && gap >= A.levelTwoHold && now - this.lastLevelTwoFastSample > A.levelTwoResumeGrace) {
      this.huntStage = 'ordinary';
      this.fastMotionTime = 0;
      this.fastTravel = 0;
      this.fastDisplacement = pt(0, 0);
    }
    if (this.huntStage === 'levelOne' && gap >= A.huntHold) this.huntStage = 'ordinary';

    const recent = Math.exp(-elapsed / 0.22);
    this.fastMotionTime *= recent;
    this.fastTravel *= recent;
    this.fastDisplacement = pt(this.fastDisplacement.x * recent, this.fastDisplacement.y * recent);

    // Once the cat is hunting, ordinary changes of pace within a shake can sustain it.
    const hunting = this.huntStage !== 'ordinary';
    const speed = hunting ? A.sustainHuntSpeed : A.huntSpeed;
    if (elapsed <= 0 || elapsed > 0.08 || distance < speed * elapsed) return;

    // Give a shake that started just before the hold expired time to reverse direction.
    if (this.huntStage === 'levelTwo' && gap < A.levelTwoHold) this.lastLevelTwoFastSample = now;

    // A quick sweep in one direction has nearly the same travel and displacement.
    const weight = Math.min(1, 4200 * elapsed / distance);
    this.fastTravel += distance * weight;
    this.fastDisplacement = pt(this.fastDisplacement.x + delta.x * weight, this.fastDisplacement.y + delta.y * weight);
    this.fastMotionTime += Math.min(elapsed, 0.036);
    const motionTime = hunting ? A.sustainHuntMotionTime : A.huntMotionTime;
    const displacementRatio = hunting ? 0.86 : 0.72;
    if (this.fastMotionTime >= motionTime
      && Math.hypot(this.fastDisplacement.x, this.fastDisplacement.y) < displacementRatio * this.fastTravel) {
      if (this.huntStage === 'ordinary') {
        this.huntStage = 'levelOne';
      } else if (this.huntStage !== 'levelThree') {
        // Tolerate brief reversals, but only count samples that meet the hunt conditions.
        this.stageMotionTime += elapsed;
        const levelOne = this.huntStage === 'levelOne';
        if (this.stageMotionTime >= (levelOne ? A.levelTwoDelay : A.levelThreeDelay)) {
          this.huntStage = levelOne ? 'levelTwo' : 'levelThree';
          this.stageMotionTime = 0;
        }
      }
      this.lastHuntMotion = now;
    }
  }

  observePetting(now, cursor, scale, elapsed, distance, overCat) {
    const eligible = overCat && elapsed > 0 && elapsed <= 0.15 && distance <= A.maxPetSpeed * elapsed;
    if (eligible) this.lastPetEligible = now;
    // A stroke in progress forgives a brief slip off the head or a short pause.
    const slipped = !eligible && (this.petStarted === null || now - this.lastPetEligible > A.petSlipGrace);
    const motionGap = this.petStarted !== null ? A.petMotionGap + A.petSlipGrace : A.petMotionGap;
    if (slipped || (this.petStarted !== null && now - this.lastPetMotion > motionGap)) {
      this.petStarted = null;
      this.petting = false;
    }
    if (!eligible || distance === 0) return;

    if (this.petStarted === null) {
      this.petStarted = now;
      this.lastPetMotion = now;
      this.petAnchor = cursor;
      this.petTravel = 0;
      return;
    }
    // Measure from the last accepted position so single-pixel tremors cannot sustain a stroke.
    const step = Math.hypot((cursor.x - this.petAnchor.x) / scale, (cursor.y - this.petAnchor.y) / scale);
    if (step < A.petStep) return;
    this.lastPetMotion = now;
    this.petAnchor = cursor;
    if (!this.petting) {
      this.petTravel += step;
      if (this.petTravel < A.minPetTravel || now - this.petStarted < A.petOnset) return;
      this.petting = true;
      this.nextPetIsNote = false;
      this.nextPetSymbol = now + this.integer(4000, 6000) / 1000;
      return;
    }
    if (now < this.nextPetSymbol) return;
    this.petSymbolsStarted = now;
    this.petIsNote = this.nextPetIsNote;
    this.petSymbolCount = this.petIsNote ? 1 : this.integer(1, 2);
    this.nextPetIsNote = this.chance(0.2);
    const interval = this.integer(4000, 8000) / 1000;
    this.nextPetSymbol = now + interval + (this.chance(0.25) ? 4 : 0);
  }

  // cursor is in screen points with y down; inputTime is when the page last saw any input.
  observe(now, cursor, inputTime, scale, overCat) {
    if (this.lastObservation !== null) {
      const elapsed = now - this.lastObservation;
      const delta = pt((cursor.x - this.previousCursor.x) / scale, (cursor.y - this.previousCursor.y) / scale);
      const distance = Math.hypot(delta.x, delta.y);
      this.mouseTravel = this.mouseTravel * Math.exp(-elapsed / 0.38) + distance;
      if (distance > 0) this.lastCursorMotion = now;
      this.observePetting(now, cursor, scale, elapsed, distance, overCat);
      if (this.petting) {
        this.huntStage = 'ordinary';
        this.fastMotionTime = 0;
        this.fastTravel = 0;
        this.fastDisplacement = pt(0, 0);
        this.stageMotionTime = 0;
      } else {
        this.observeHunt(now, elapsed, delta, distance);
      }

      let newInput = false;
      if (inputTime !== null && this.previousInputTime !== null) newInput = inputTime > this.previousInputTime + A.inputJitter;
      const stationaryInput = newInput && distance === 0;
      const inputBurst = stationaryInput && this.stationaryInputAt !== null && now - this.stationaryInputAt <= A.inputPairWindow;
      if (stationaryInput) this.stationaryInputAt = now;

      if (this.lastActivity !== null && now - this.lastActivity >= A.idleDuration) {
        // A cat a guest has put to sleep is already napping; real idle time mustn't restart its nap.
        if (!this.guestDoze) this.beginSleep(this.lastActivity + A.idleDuration);
        this.lastActivity = null;
      }
      const mouseBurst = distance > 0 && this.mouseTravel >= A.mouseWakeDistance;
      if (this.petting || mouseBurst || inputBurst || (this.lastActivity !== null && (newInput || distance > 0))) {
        this.lastActivity = now;
      }
    } else {
      this.beginSleep(now);
    }
    this.previousCursor = cursor;
    if (inputTime !== null) this.previousInputTime = Math.max(this.previousInputTime ?? inputTime, inputTime);
    this.lastObservation = now;
  }

  advanceChatter(dt) {
    const word = chatterWords[this.chatterWord];
    const code = letterCode(word[this.chatterLetter]);
    const lastLetter = this.chatterLetter + 1 === word.length;
    const visibleTime = chatterMarkLifetime + chatterMarkStagger * (code.length - 1);
    const letterTime = visibleTime + (lastLetter ? A.chatterWordPause : A.chatterLetterPause);
    this.chatterAge += dt;
    if (this.chatterAge < visibleTime) return code;
    if (this.chatterAge < letterTime) return '';

    this.chatterAge -= letterTime;
    if (lastLetter) {
      this.chatterLetter = 0;
      this.foodRepeats += this.chatterWord === 0 ? 1 : 0;
      if (this.chatterWord === 0 && this.foodRepeats === 3) {
        this.chatterWord = this.integer(1, 3);
        this.foodRepeats = 0;
      } else {
        this.chatterWord = 0;
      }
    } else {
      this.chatterLetter += 1;
    }
    return letterCode(chatterWords[this.chatterWord][this.chatterLetter]);
  }

  sample(now, cursor, tailDirection, newPerch) {
    const elapsed = this.lastFrame === null ? 0 : now - this.lastFrame;
    const dt = Math.min(elapsed, 0.08);
    this.lastFrame = now;

    const realAwake = this.lastActivity !== null;
    const playerHasCat = this.petting || this.huntStage !== 'ordinary';
    // Only the hunt shake leaves the cat following the cursor; once petting ends, the request applies at once.
    // The cat eases out of its hunt before the request takes it, so a brace never drops straight into a doze.
    if (this.guestTarget === null && !this.guestDoze) {
      this.followingPlayer = false;
    } else if (this.huntStage !== 'ordinary') {
      this.followingPlayer = true;
    } else if (this.followingPlayer && now - this.lastCursorMotion >= A.returnStillSeconds && this.hunt === 0) {
      this.followingPlayer = false;
    }
    const yielded = playerHasCat || this.followingPlayer;
    const guest = yielded ? null : this.guestTarget;
    const dozing = this.guestDoze && !yielded;
    const awake = !dozing && (realAwake || this.guestTarget !== null || this.guestDoze);
    // Whenever a guest puts the cat to sleep, or stops keeping it up, the nap starts afresh.
    if (this.presentedAwake && !awake && (dozing || this.guestKeptAwake)) this.beginSleep(now);
    // A guest's doze keeps every paw out, so the cat looks the same each time it nods off again.
    if (dozing) {
      this.tuckLeft = false;
      this.tuckRight = false;
    }
    this.guestKeptAwake = awake && !realAwake;
    this.presentedAwake = awake;
    const hunting = guest !== null ? this.guestLevel >= 1 : awake && this.huntStage !== 'ordinary';
    const chattering = guest === null && awake && this.huntStage === 'levelThree';
    const bracing = guest !== null ? this.guestLevel === 2 : chattering || (awake && this.huntStage === 'levelTwo');
    const target = guest ?? cursor;

    if (newPerch) {
      this.gaze = target;
      this.squint = 0;
      this.petSymbolCount = 0;
      if (!awake) this.alert = 0;
      if (!hunting) this.hunt = 0;
      if (!bracing) this.brace = 0;
      if (!chattering) this.chatter = 0;
    }
    const follow = 1 - Math.exp(-19 * dt);
    this.gaze = pt(this.gaze.x + (target.x - this.gaze.x) * follow, this.gaze.y + (target.y - this.gaze.y) * follow);

    this.alert = approach(this.alert, awake ? 1 : 0, dt / (awake ? 0.24 : 0.48));
    const previousHunt = this.hunt;
    const release = this.brace > 0 ? A.huntRelease / A.braceReleaseSpeed : A.huntRelease;
    this.hunt = awake ? approach(this.hunt, hunting ? 1 : 0, dt / (hunting ? 0.18 : release)) : 0;
    const smoothHunt = this.hunt * this.hunt * (3 - 2 * this.hunt);
    if (bracing) {
      this.brace = approach(this.brace, 1, dt / (guest !== null ? A.guestBraceTime : 1.25));
    } else if (!hunting && previousHunt > 0) {
      // A partly raised body relaxes over the same interval as the pupils.
      this.brace *= this.hunt / previousHunt;
    } else {
      this.brace = approach(this.brace, 0, dt / release);
    }
    const smoothBrace = this.brace * this.brace * (3 - 2 * this.brace);
    const peeking = dozing && this.guestPeek !== null;
    this.peek = approach(this.peek, peeking ? 1 : 0, dt / (peeking ? 0.25 : 0.7));
    const smoothPeek = this.peek * this.peek * (3 - 2 * this.peek);
    this.catLooking = this.alert > 0.05 || this.peek > 0.05;
    this.attentionOnGuest = guest !== null;
    this.bracedAtGuest = guest !== null && this.guestLevel === 2 && this.brace >= 1;
    this.tailTipPhase = smoothBrace > 0 ? (this.tailTipPhase + dt * (5 + 15 * smoothBrace)) % (2 * Math.PI) : 0;
    const tailTwitch = 0.36 * smoothBrace * (0.45 + 0.55 * smoothBrace) * Math.sin(this.tailTipPhase);

    this.chatter = approach(this.chatter, chattering ? 1 : 0, dt / (chattering ? 0.16 : 0.23));
    let chatterCode = '';
    if (chattering) {
      chatterCode = this.advanceChatter(dt);
    } else {
      this.chatterAge = 0;
      this.chatterWord = 0;
      this.chatterLetter = 0;
      this.foodRepeats = 0;
    }

    let dreamAge = 0, visibleDreams = 0, earTwitch = 0, tuckPaws = false;
    if (awake) {
      this.tailMotion = approach(this.tailMotion, 1, dt / 0.35);
    } else {
      // A peeking cat holds perfectly still: its nap, tail settling included, waits until the eyes shut.
      if (this.peek > 0) this.sleepStarted += dt;
      const sleepAge = now - this.sleepStarted;
      const settle = clamp01((sleepAge - A.tailFadeStarts) / (A.tailStops - A.tailFadeStarts));
      this.tailMotion = 1 - settle * settle * (3 - 2 * settle);
      tuckPaws = sleepAge >= this.pawTuckAt;
      if (sleepAge >= this.nextDream) {
        this.dreamStarted = this.nextDream;
        this.dreamCount = this.integer(1, 3);
        this.nextDream = sleepAge + this.uniform(5, 8);
      }
      dreamAge = sleepAge - this.dreamStarted;
      if (this.dreamCount > 0 && dreamAge < dreamLifetime + (this.dreamCount - 1) * dreamStagger) {
        visibleDreams = this.dreamCount;
      }
      if (sleepAge >= this.nextEarTwitch) {
        this.earTwitchStarted = this.nextEarTwitch;
        this.nextEarTwitch = sleepAge + this.uniform(10, 15);
        this.earTwitchCount = this.integer(1, 2);
        this.earTwitchSide = this.chance(0.5) ? 1 : -1;
      }
      const twitchAge = sleepAge - this.earTwitchStarted;
      if (this.earTwitchCount > 0 && twitchAge < this.earTwitchCount * A.earTwitchSpacing) {
        const phase = (twitchAge % A.earTwitchSpacing) / A.earTwitchDuration;
        if (phase < 1) earTwitch = this.earTwitchSide * Math.sin(Math.PI * phase);
      }
      if (this.peek > 0) {
        earTwitch = 0;
        visibleDreams = 0;
      }
    }

    const tuckStep = dt / (tuckPaws ? A.pawTuckDuration : A.pawUntuckDuration);
    this.pawTuckLeft = approach(this.pawTuckLeft, tuckPaws && this.tuckLeft ? 1 : 0, tuckStep);
    this.pawTuckRight = approach(this.pawTuckRight, tuckPaws && this.tuckRight ? 1 : 0, tuckStep);
    const smooth = v => v * v * (3 - 2 * v);

    if (this.tailMotion > 0 && (awake || this.peek === 0)) this.animationTime += dt;
    const t = this.animationTime;
    if (t > this.nextCurl + A.curlDuration) this.nextCurl = t + this.uniform(10.5, 21);
    if (t > this.nextBlink + A.blinkDuration) this.nextBlink = t + this.uniform(3, 7);

    const curlPhase = clamp01((t - this.nextCurl) / A.curlDuration);
    const blinkPhase = clamp01((t - this.nextBlink) / A.blinkDuration);
    const curl = Math.sin(Math.PI * curlPhase);
    // Now and then the tail ripples once or twice, instead of its usual swing and curl.
    if (awake && t >= this.nextTailPose) {
      this.waveCycles = this.integer(1, 2);
      this.tailPoseStarted = t;
      this.nextTailPose = t + this.waveCycles * A.waveCycleDuration + A.waveFadeDuration + this.uniform(28, 52);
    }
    const poseDuration = this.waveCycles * A.waveCycleDuration + A.waveFadeDuration;
    const posePhase = (t - this.tailPoseStarted) / poseDuration;
    let poseAmount = 0;
    if (posePhase > 0 && posePhase < 1) {
      const edge = Math.min(1, Math.min(posePhase / 0.18, (1 - posePhase) / 0.4));
      poseAmount = edge * edge * (3 - 2 * edge) * this.tailMotion * (1 - curl * curl);
    }
    const swing = 0.53 * Math.sin(1.84 * t) + 0.23 * Math.sin(2.73 * t + 0.6);
    this.squint = approach(this.squint, this.petting ? 1 : 0, dt / (this.petting ? A.petSquintClose : A.petSquintOpen));
    const smoothSquint = this.squint * this.squint * (3 - 2 * this.squint);
    const blink = Math.sin(Math.PI * blinkPhase) * (1 - smoothHunt) * (1 - smoothSquint);
    const eyelid = this.alert * (1 - blink) * (1 - 0.93 * smoothSquint);
    let petSymbolAge = 0;
    if (this.petSymbolCount > 0) {
      petSymbolAge = now - this.petSymbolsStarted;
      if (petSymbolAge >= petSymbolLifetime + (this.petSymbolCount - 1) * petSymbolStagger) this.petSymbolCount = 0;
    }

    const pose = newPose(this.gaze);
    // While the tail ripples, the ordinary swing eases down to half its reach.
    pose.swing = swing * (1 - 0.5 * poseAmount) * this.tailMotion;
    pose.curl = curl * curl * this.tailMotion * this.alert;
    // A peek opens the eyes partway while the head and body stay asleep.
    pose.eyeOpen = Math.max(eyelid, 0.6 * smoothPeek);
    pose.tailDirection = tailDirection;
    pose.alert = this.alert;
    pose.tailMotion = this.tailMotion;
    pose.dreamAge = dreamAge;
    pose.dreamCount = visibleDreams;
    pose.hunt = smoothHunt;
    pose.brace = smoothBrace;
    pose.tailTwitch = tailTwitch;
    pose.chatter = this.chatter;
    pose.chatterAge = chatterCode === '' ? -1 : this.chatterAge;
    pose.earTwitch = earTwitch;
    pose.chatterCode = chatterCode;
    pose.squint = smoothSquint;
    pose.petSymbolAge = petSymbolAge;
    pose.petSymbolCount = this.petSymbolCount;
    pose.pawTuckLeft = smooth(this.pawTuckLeft);
    pose.pawTuckRight = smooth(this.pawTuckRight);
    pose.tailWave = poseAmount;
    pose.tailWavePhase = 2 * Math.PI * this.waveCycles * clamp01(posePhase);
    pose.petIsNote = this.petIsNote;
    const free = !playerHasCat && guest === null && !dozing && this.peek === 0;
    this.grooveWeight = approach(this.grooveWeight, free ? 1 : 0, dt / 0.25);
    const yielding = this.grooveWeight * (1 - smoothHunt) * (1 - smoothBrace) * (1 - smoothSquint);
    pose.grooveNod = this.groove.nod * yielding;
    pose.grooveTilt = this.groove.tilt * yielding;
    return pose;
  }
}

// The head's motion, from -1 to 1: a dip on each beat with a lean that swaps sides, or a slow sway of its own
// (Groove.swift). mode is 'off', 'sway' or 'nod'.
class Groove {
  constructor() {
    this.amount = 0; this.nodBlend = 0; this.pending = []; this.lastBeat = null; this.period = 0.5; this.count = 0;
    this.lastNow = null;
  }

  add(beats) {
    this.pending.push(...beats);
    this.pending.sort((a, b) => a - b);
  }

  update(now, mode) {
    const dt = Math.min(Math.max(now - (this.lastNow ?? now), 0), 0.1);
    this.lastNow = now;
    while (this.pending.length && this.pending[0] <= now) {
      const beat = this.pending.shift();
      if (this.lastBeat !== null) this.period = Math.min(Math.max(beat - this.lastBeat, 0.25), 1.5);
      this.lastBeat = beat;
      this.count += 1;
    }
    this.amount = approach(this.amount, mode === 'off' ? 0 : 1, dt / (mode === 'off' ? 0.6 : 0.8));
    this.nodBlend = approach(this.nodBlend, mode === 'nod' ? 1 : 0, dt / 0.5);
    if (!(this.amount > 0)) return {nod: 0, tilt: 0};
    const sway = Math.sin(2 * Math.PI * now / Groove.swayPeriod);
    let dip = 0, lean = 0;
    if (this.lastBeat !== null) {
      const age = now - this.lastBeat;
      const fall = 0.45 * this.period - Groove.attack;
      const raw = age < Groove.attack ? age / Groove.attack : Math.max(0, 1 - (age - Groove.attack) / fall);
      const u = clamp01(raw);
      dip = u * u * (3 - 2 * u);
      lean = (this.count % 2 === 0 ? 1 : -1) * Math.cos(Math.PI * Math.min(age / this.period, 1));
    }
    return {nod: this.amount * this.nodBlend * dip,
      tilt: this.amount * ((1 - this.nodBlend) * sway + this.nodBlend * 0.6 * lean)};
  }
}
Groove.swayPeriod = 2.6;
Groove.attack = 0.05;

// Skins: the .meltycat parser of SkinSpec.swift, format in skins/AI-GUIDE.md.

const coordinateLimit = 500;
const allowedSpaces = {head: ['head', 'skull', 'ear'], ear: ['ear'], body: ['body'], ruff: ['body'], tail: ['tail'],
  farPaw: ['body', 'foot'], nearPaw: ['body', 'foot'], paws: ['body', 'foot']};

function fields(object, prefix) {
  const get = (key, check, what) => {
    if (!(key in object)) return null;
    const value = object[key];
    if (!check(value)) throw new Error(`${prefix}${key}: must be ${what}`);
    return value;
  };
  return {
    prefix,
    string: key => get(key, v => typeof v === 'string', 'a string'),
    number: key => get(key, v => typeof v === 'number' && isFinite(v), 'a number'),
    bool: key => get(key, v => typeof v === 'boolean', 'true or false'),
    array: key => get(key, Array.isArray, 'an array'),
    // "#RRGGBB" or "#RRGGBBAA".
    color(key) {
      const text = this.string(key);
      if (text === null) return null;
      const hex = text.startsWith('#') ? text.slice(1) : '';
      if (!/^[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$/.test(hex)) {
        throw new Error(`${prefix}${key}: expected a colour like "#RRGGBB" or "#RRGGBBAA", got "${text}"`);
      }
      const n = i => parseInt(hex.slice(i, i + 2), 16);
      return argb(hex.length === 8 ? n(6) : 255, n(0), n(2), n(4));
    },
    choice(value, allowed, key) {
      if (!allowed.includes(value)) throw new Error(`${prefix}${key}: unknown value "${value}"`);
      return value;
    },
  };
}

// SVG path data with M, L, H, V, C, Q and Z, absolute or relative. Coordinates are clamped to ±500.
function parsePath(text, at) {
  if (text.length > 8000) throw new Error(`${at}: longer than 8000 characters`);
  const tokens = [];
  let number = '', previous = ' ';
  const flush = () => { if (number) { tokens.push(number); number = ''; } };
  for (const ch of text) {
    if (/\p{L}/u.test(ch) && ch !== 'e' && ch !== 'E') {
      flush();
      tokens.push(ch);
    } else if (ch === ',' || /\s/.test(ch)) {
      flush();
    } else if (ch === '-' || ch === '+') {
      if (previous !== 'e' && previous !== 'E') flush();
      number += ch;
    } else if (ch === '.' && number.includes('.') && !/[eE]/.test(number)) {
      flush();
      number += ch;
    } else {
      number += ch;
    }
    previous = ch;
  }
  flush();

  const commands = [];
  let index = 0, current = pt(0, 0), start = pt(0, 0), command = null;
  const value = () => {
    const token = tokens[index];
    const parsed = /^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?$/.test(token ?? '') ? Number(token) : NaN;
    if (!isFinite(parsed)) {
      throw new Error(`${at}: expected a number${index < tokens.length ? ` but found "${token}"` : ' at the end'}`);
    }
    index += 1;
    return Math.min(Math.max(parsed, -coordinateLimit), coordinateLimit);
  };
  const point = relative => {
    const x = value(), y = value();
    return relative ? pt(current.x + x, current.y + y) : pt(x, y);
  };
  while (index < tokens.length) {
    const token = tokens[index];
    if (token.length === 1 && /\p{L}/u.test(token)) {
      command = token;
      index += 1;
    } else if (command === null) {
      throw new Error(`${at}: must start with M`);
    }
    if (command === null) break;
    const relative = command === command.toLowerCase() && command !== command.toUpperCase();
    switch (command.toUpperCase()) {
      case 'M':
        current = point(relative);
        start = current;
        commands.push({k: 'M', pts: [current]});
        command = relative ? 'l' : 'L';
        break;
      case 'L':
        current = point(relative);
        commands.push({k: 'L', pts: [current]});
        break;
      case 'H':
        current = pt((relative ? current.x : 0) + value(), current.y);
        commands.push({k: 'L', pts: [current]});
        break;
      case 'V':
        current = pt(current.x, (relative ? current.y : 0) + value());
        commands.push({k: 'L', pts: [current]});
        break;
      case 'C': {
        const c1 = point(relative), c2 = point(relative), end = point(relative);
        current = end;
        commands.push({k: 'C', pts: [c1, c2, end]});
        break;
      }
      case 'Q': {
        const control = point(relative), end = point(relative);
        current = end;
        commands.push({k: 'Q', pts: [control, end]});
        break;
      }
      case 'Z':
        commands.push({k: 'Z', pts: []});
        current = start;
        command = null;
        break;
      default:
        throw new Error(`${at}: unsupported command "${command}" (use M, L, H, V, C, Q, Z)`);
    }
    if (commands.length > 400) throw new Error(`${at}: more than 400 commands`);
  }
  if (!commands.length || commands[0].k !== 'M') throw new Error(`${at}: must start with M`);
  return commands;
}

function parseMark(f, body) {
  const at = f.prefix;
  const partName = f.string('part');
  if (partName === null) throw new Error(`${at}part: required`);
  const part = f.choice(partName, Object.keys(allowedSpaces), 'part');
  const spaceName = f.string('space');
  if (spaceName === null) throw new Error(`${at}space: required`);
  const space = f.choice(spaceName, ['head', 'skull', 'ear', 'body', 'foot', 'tail'], 'space');
  if (!allowedSpaces[part].includes(space)) {
    throw new Error(`${at}space: part "${partName}" takes space ${[...allowedSpaces[part]].sort().join(', ')}`);
  }
  if (body === 'shorthair' && (part === 'ear' || part === 'ruff' || part === 'tail')) {
    throw new Error(`${at}part: "${partName}" exists only on longhair bodies`);
  }
  const color = f.color('color');
  if (color === null) throw new Error(`${at}color: required`);
  const pathText = f.string('path');
  if (pathText === null) throw new Error(`${at}path: required`);
  const path = parsePath(pathText, `${at}path`);
  const morph = key => {
    const text = f.string(key);
    if (text === null) return null;
    const target = parsePath(text, `${at}${key}`);
    if (target.length !== path.length || target.some((c, i) => c.k !== path[i].k)) {
      throw new Error(`${at}${key}: must use the same commands as path, only with different numbers`);
    }
    return target;
  };
  const mirror = f.bool('mirror') ?? false;
  if (mirror && !(space === 'head' || space === 'skull' || space === 'ear')) {
    throw new Error(`${at}mirror: only head, skull and ear spaces can be mirrored`);
  }
  const sideName = f.string('side');
  const side = sideName === null ? 'right' : f.choice(sideName, ['left', 'right'], 'side');
  const depth = f.number('depth');
  return {part, space, color, path, asleep: morph('asleep'), braced: morph('braced'), mirror,
    depth: depth === null ? 14 : Math.min(Math.max(depth, 0), 30), side};
}

function parseSkin(text) {
  if (new TextEncoder().encode(text).length > 512 * 1024) throw new Error('file is larger than 512 KB');
  let root;
  try { root = JSON.parse(text); } catch (e) { throw new Error('not valid JSON'); }
  if (root === null || typeof root !== 'object' || Array.isArray(root)) throw new Error('the top level must be a JSON object');
  const f = fields(root, '');
  const format = f.string('format');
  if (format !== null && format !== 'meltycat-skin') throw new Error('format: expected "meltycat-skin"');
  const version = f.number('formatVersion');
  if (version === null) throw new Error('formatVersion: required');
  if (version > 1) throw new Error(`formatVersion ${Math.trunc(version)} needs a newer meltycat`);
  if (version !== 1) throw new Error('formatVersion: expected 1');

  const name = (f.string('name') ?? '').trim();
  if (!name) throw new Error('name: required');
  const bodyName = f.string('body');
  if (bodyName === null) throw new Error('body: required (shorthair or longhair)');
  const body = f.choice(bodyName, ['shorthair', 'longhair'], 'body');
  const earsName = f.string('ears'), faceName = f.string('face');
  const width = f.number('faceOutlineWidth'), shine = f.number('eyeShine');
  const missing = (f.array('missingFrontPaws') ?? []).map((item, index) => {
    if (item !== 'left' && item !== 'right') throw new Error(`missingFrontPaws[${index}]: expected "left" or "right"`);
    return item;
  });

  if (!('palette' in root)) throw new Error('palette: required');
  if (root.palette === null || typeof root.palette !== 'object' || Array.isArray(root.palette)) {
    throw new Error('palette: must be an object');
  }
  const palette = fields(root.palette, 'palette.');
  const coat = palette.color('coat');
  if (coat === null) throw new Error('palette.coat: required');
  const iris = palette.color('iris');
  if (iris === null) throw new Error('palette.iris: required');
  const outlineColor = palette.color('outline');
  const darkCoat = (0.2126 * coat.r + 0.7152 * coat.g + 0.0722 * coat.b) / 255 < 0.5;
  const spec = {
    name: [...name].slice(0, 40).join(''),
    author: [...(f.string('author') ?? '').trim()].slice(0, 40).join(''),
    body,
    ears: earsName === null ? 'plain' : f.choice(earsName, ['plain', 'tufted', 'folded'], 'ears'),
    face: faceName === null ? 'fluffy' : f.choice(faceName, ['fluffy', 'round'], 'face'),
    faceOutlineWidth: width === null ? 1 : Math.min(Math.max(width, 0.5), 2),
    eyeShine: shine === null ? 0 : Math.min(Math.max(shine, 0), 1),
    missingFrontPaws: new Set(missing),
    coat, iris,
    faceColor: palette.color('face') ?? coat,
    ear: palette.color('ear') ?? coat,
    tail: palette.color('tail') ?? coat,
    ruff: palette.color('ruff') ?? coat,
    outline: outlineColor,
    ruffEdge: palette.color('ruffEdge') ?? outlineColor,
    faceOutline: palette.color('faceOutline') ?? outlineColor,
    pupil: palette.color('pupil') ?? argb(255, 25, 25, 29),
    eyelid: palette.color('eyelid') ?? argb(255, Math.round(iris.r * 0.7), Math.round(iris.g * 0.7), Math.round(iris.b * 0.7)),
    whisker: palette.color('whisker') ?? (darkCoat ? argb(240, 159, 162, 165) : argb(180, 161, 139, 132)),
    crease: palette.color('crease') ?? (darkCoat ? argb(215, 131, 138, 140) : argb(195, 145, 122, 116)),
    mouth: palette.color('mouth') ?? argb(255, 14, 12, 17),
    isLonghair: body === 'longhair',
  };

  const markList = f.array('marks') ?? [];
  if (markList.length > 200) throw new Error('marks: at most 200');
  spec.marks = markList.map((item, index) => {
    if (item === null || typeof item !== 'object' || Array.isArray(item)) throw new Error(`marks[${index}]: must be an object`);
    return parseMark(fields(item, `marks[${index}].`), bodyName);
  });

  const accessoryList = f.array('accessories') ?? [];
  if (accessoryList.length > 200) throw new Error('accessories: at most 200');
  spec.accessories = accessoryList.map((item, index) => {
    if (item === null || typeof item !== 'object' || Array.isArray(item)) throw new Error(`accessories[${index}]: must be an object`);
    const at = `accessories[${index}].`;
    const af = fields(item, at);
    // Every body has a tail to tie something to, so tail accessories skip the longhair-only check of marks.
    const onTail = af.string('part') === 'tail';
    const mark = parseMark(af, onTail ? 'longhair' : bodyName);
    if (!['head', 'body', 'tail'].includes(mark.part)) throw new Error(`${at}part: accessories go on head, body or tail`);
    // Worn things sit on the head, so they turn with it instead of floating in front of its curve.
    if (mark.part === 'head' && af.number('depth') === null) { mark.depth = 0; mark.onHead = true; }
    if (item.dome !== undefined) {
      if (mark.part !== 'head' || mark.space !== 'head') throw new Error(`${at}dome: only for head accessories in head space`);
      const d = item.dome, bad = () => new Error(`${at}dome: expected {"center": [x, y], "radius": [rx, ry], "height": h} with radii of at least 1`);
      const pair = v => Array.isArray(v) && v.length === 2 && v.every(n => typeof n === 'number' && isFinite(n));
      if (!d || typeof d !== 'object' || !pair(d.center) || !pair(d.radius) || typeof d.height !== 'number' || !isFinite(d.height) || d.radius[0] < 1 || d.radius[1] < 1) throw bad();
      const c = v => Math.min(Math.max(v, -500), 500);
      mark.dome = {cx: c(d.center[0]), cy: c(d.center[1]), rx: Math.min(d.radius[0], 500), ry: Math.min(d.radius[1], 500), h: Math.min(Math.max(d.height, 0), 30)};
      if (typeof d.base === 'number' && isFinite(d.base)) mark.dome.base = Math.min(Math.max(d.base, 0), 30);
    }
    const layer = af.string('layer') ?? 'front';
    if (layer !== 'front' && layer !== 'back') throw new Error(`${at}layer: expected front or back`);
    const segment = af.number('at');
    return {mark, front: layer === 'front', at: segment === null ? 20 : Math.min(Math.max(segment, 0), 24)};
  });

  const bandList = f.array('tailBands') ?? [];
  if (bandList.length && body === 'longhair') {
    throw new Error('tailBands: only for shorthair bodies; draw longhair tail markings as marks with part "tail"');
  }
  if (bandList.length > 24) throw new Error('tailBands: at most 24');
  spec.tailBands = bandList.map((item, index) => {
    if (item === null || typeof item !== 'object' || Array.isArray(item)) throw new Error(`tailBands[${index}]: must be an object`);
    const band = fields(item, `tailBands[${index}].`);
    const span = band.array('span');
    if (!span || span.length !== 2 || typeof span[0] !== 'number' || typeof span[1] !== 'number') {
      throw new Error(`tailBands[${index}].span: expected [from, to] with segments 0 to 24`);
    }
    const from = Math.min(Math.max(Math.trunc(span[0]), 0), 24), to = Math.min(Math.max(Math.trunc(span[1]), 0), 24);
    if (from >= to) throw new Error(`tailBands[${index}].span: from must be less than to`);
    const color = band.color('color');
    if (color === null) throw new Error(`tailBands[${index}].color: required`);
    return {from, to, color};
  });
  return spec;
}

return {GEO, newPose, draw, drawTrayIcon, hitsPettingArea, Animation, Groove, parseSkin, parsePath, timing: A};
})();
