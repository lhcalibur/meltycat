// The Skins page's wardrobe (website/public/skins/items.js): checking an accessory item, reading a skin's outfit and
// dressing a cat. The Cattery data repo checks submitted items with the same code. Run: node tests/website-wardrobe.mjs
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import {fileURLToPath} from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const context = {TextEncoder, TextDecoder};
vm.createContext(context);
vm.runInContext(`${fs.readFileSync(path.join(root, 'website/public/cat.js'), 'utf8')};globalThis.MeltyCat = MeltyCat;`, context);
vm.runInContext(`${fs.readFileSync(path.join(root, 'website/public/skins/items.js'), 'utf8')};globalThis.Wardrobe = Wardrobe;`, context);
const {MeltyCat, Wardrobe} = context;

let failures = 0;
const check = (ok, message) => { if (!ok) { failures++; console.log(`FAIL: ${message}`); } };
const rejects = (item, pattern, message) => {
  try { Wardrobe.checkItem(item); check(false, `${message}: accepted`); } catch (e) { check(pattern.test(e.message), `${message}: ${e.message}`); }
};
const plain = v => JSON.parse(JSON.stringify(v));
const cat = accessories => JSON.stringify({formatVersion: 1, name: 'T', body: 'shorthair', palette: {coat: '#C0C0C0', iris: '#00AA00'}, accessories});

check(Wardrobe.MAX_WORN === 8, 'eight things worn at most');
check(Wardrobe.MAX_SHAPES === 40, 'forty shapes an item at most');

// Every built-in item is a valid item, and each dresses a cat the site can draw.
for (const item of Wardrobe.ITEMS) {
  const {id, name, ...body} = item;
  try { Wardrobe.checkItem(plain(body)); } catch (e) { check(false, `${id}: ${e.message}`); }
  try { MeltyCat.parseSkin(cat(Wardrobe.dress([{item: id}]))); } catch (e) { check(false, `${id} on a cat: ${e.message}`); }
}

// Everything on the head or face can be turned on the cat.
for (const item of Wardrobe.ITEMS.filter(i => i.slot === 'head' || i.slot === 'face')) check(item.tilt === true, `${item.id} can be turned`);

const good = {slot: 'face', roles: {main: '#FF0000'}, anchor: [0, 0], shapes: [{c: 'main', d: 'M 0 0 L 4 0 L 4 4 Z'}]};
const item = Wardrobe.checkItem(plain(good));
check(item.slot === 'face' && item.shapes.length === 1, 'a small item is read');
check(Wardrobe.checkItem({...plain(good), shapes: [{c: ['main', -.2], d: 'M0,0 L4,0 C 5,1 6,2 7,3 Q8,8 9,9 Z'}]}).shapes[0].d ===
  'M 0 0 L 4 0 C 5 1 6 2 7 3 Q 8 8 9 9 Z', 'commas and tight letters are spaced out');
check(Wardrobe.checkItem({...plain(good), name: 'Star'}).name === 'Star', 'a name may come along');

rejects({...plain(good), slot: 'ear'}, /slot/, 'an unknown slot');
rejects({...plain(good), roles: {}}, /roles/, 'no colours');
rejects({...plain(good), roles: {a: '#000000', b: '#000000', c: '#000000', d: '#000000'}}, /roles/, 'four colours');
rejects({...plain(good), roles: {main: 'red'}}, /roles/, 'a colour that is not hex');
rejects({...plain(good), shapes: []}, /shapes/, 'no shapes');
rejects({...plain(good), shapes: Array(41).fill(good.shapes[0])}, /shapes/, 'forty-one shapes');
rejects({...plain(good), shapes: [{c: 'trim', d: 'M 0 0 L 1 1 Z'}]}, /colour/, 'a shape whose colour is not one of the roles');
rejects({...plain(good), shapes: [{c: 'constructor', d: 'M 0 0 L 1 1 Z'}]}, /colour/, 'a colour named after an object key');
rejects({...plain(good), shapes: [{c: ['main', 2], d: 'M 0 0 L 1 1 Z'}]}, /colour/, 'a tone past white');
rejects({...plain(good), shapes: [{c: 'main', d: 'm 0 0 l 1 1 z'}]}, /path/, 'relative path commands');
rejects({...plain(good), shapes: [{c: 'main', d: 'M 0 0 H 4 Z'}]}, /path/, 'H in a path');
rejects({...plain(good), shapes: [{c: 'main', d: 'M 0 0 L 1 Z'}]}, /path/, 'a point missing its y');
rejects({...plain(good), shapes: [{c: 'main', d: 'M 0 0 L 900 0 Z'}]}, /path/, 'a point far off the cat');
rejects({...plain(good), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', layer: 'top'}]}, /layer/, 'an unknown layer');
rejects({...plain(good), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', glow: 1}]}, /glow/, 'an unknown shape key');
rejects({...plain(good), sparkle: true}, /sparkle/, 'an unknown item key');
rejects({...plain(good), slot: 'tail', at: 30}, /at/, 'a tail item tied past the tip');
rejects({...plain(good), anchor: [0]}, /anchor/, 'an anchor without y');
rejects('{}', /object/, 'text instead of an item');

// Face shapes marked lift stand off the face together, as one gently curved piece: one dome over all of them, highest
// in the middle and lower toward its edges, so touching parts never come apart. Shapes without it lie on the face.
const lifted = {...plain(good), shapes: [{c: 'main', d: 'M -20 -4 L 20 -4 L 20 4 L -20 4 Z', lift: true},
  {c: 'main', d: 'M 20 -2 L 32 -6 L 32 -4 Z', lift: true}, {c: 'main', d: 'M -6 6 L 6 6 L 0 10 Z'}]};
check(Wardrobe.checkItem(plain(lifted)).shapes[0].lift === true, 'a face shape keeps its lift');
const liftedOn = Wardrobe.dress([{item: 'x'}], () => Wardrobe.checkItem(plain(lifted)));
const [front, arm, flat] = liftedOn;
check(front.dome && JSON.stringify(front.dome) === JSON.stringify(arm.dome), 'lifted shapes share one dome');
check(front.dome && front.dome.base > 8 && front.dome.base < 16 && front.dome.height > 0, `the dome rests near the eyes and rises: ${JSON.stringify(front.dome)}`);
check(front.dome && front.dome.center[0] - front.dome.radius[0] <= -20 && front.dome.center[0] + front.dome.radius[0] >= 32,
  `the dome spans everything lifted: ${JSON.stringify(front.dome)}`);
check(!flat.dome, 'a shape without lift lies on the face');
check(liftedOn.every(a => !('lift' in a)), 'lift stays on the item, not on the cat');
try { MeltyCat.parseSkin(cat(liftedOn)); } catch (e) { check(false, `a lifted face item on a cat: ${e.message}`); }
rejects({...plain(lifted), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', lift: 'yes'}]}, /lift/, 'a lift that is not true, false or "arm"');
rejects({...plain(lifted), slot: 'neck'}, /lift/, 'a lift off the face');
rejects({...plain(lifted), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', depth: 19}]}, /depth/, 'depth is not an item key');
// An arm joins the lifted piece at one end and comes back down to the face at the other: its own dome has no base, so
// each point stands out from the face by the dome's rise there, which matches the piece where it joins and is nothing
// at its tip. It works whichever way it runs.
const surface = (x, y) => 16 * Math.sqrt(Math.max(1 - (x / 32) ** 2 - (y / 30) ** 2, 0));
const rise = (d, x, y) => d.height * Math.sqrt(Math.max(1 - ((x - d.center[0]) / d.radius[0]) ** 2 - ((y - d.center[1]) / d.radius[1]) ** 2, 0));
for (const [label, armPath, inner, tip] of [['sideways', 'M 20 -2 L 32 -6 L 32 -4 L 20 0 Z', [20, -1], [32, -5]],
  ['hanging down', 'M 4 4 L 6 4 L 7 24 L 5 24 Z', [5, 4], [6, 24]]]) {
  const withArm = Wardrobe.checkItem({...plain(good), shapes: [{c: 'main', d: 'M -20 -4 L 20 -4 L 20 4 L -20 4 Z', lift: true}, {c: 'main', d: armPath, lift: 'arm'}]});
  check(withArm.shapes[1].lift === 'arm', `${label}: an arm is read`);
  const [piece, armOn] = Wardrobe.dress([{item: 'x'}], () => withArm);
  check(armOn.dome && armOn.dome.base === undefined, `${label}: an arm rises from the face itself`);
  if (armOn.dome && piece.dome) {
    const joined = piece.dome.base + rise(piece.dome, ...inner), atJoin = surface(...inner) + rise(armOn.dome, ...inner);
    check(Math.abs(joined - atJoin) < .3, `${label}: the arm meets the piece (${atJoin.toFixed(2)} vs ${joined.toFixed(2)})`);
    check(rise(armOn.dome, ...tip) < .3, `${label}: the arm's tip is on the face (rises ${rise(armOn.dome, ...tip).toFixed(2)})`);
  }
  try { MeltyCat.parseSkin(cat([piece, armOn])); } catch (e) { check(false, `${label}: an item with an arm on a cat: ${e.message}`); }
  check(Wardrobe.bake(withArm, {}).shapes[1].lift === 'arm', `${label}: baking keeps the arm`);
}
const lonely = Wardrobe.checkItem({...plain(good), shapes: [{c: 'main', d: 'M 20 -2 L 32 -6 L 32 -4 Z', lift: 'arm'}]});
check(Wardrobe.dress([{item: 'x'}], () => lonely).every(a => !a.dome), 'an arm with nothing lifted to join lies on the face');
const glasses = Wardrobe.ITEMS.find(i => i.id === 'glasses');
check(glasses.shapes.filter(s => s.lift === 'arm').length === 2 && glasses.shapes.every(s => s.lift === true || s.lift === 'arm'),
  'the round glasses stand off the face, their arms come back to it');
check(Wardrobe.dress([{item: 'star-clip'}]).every(a => !a.dome), 'face items without lift lie on the face as before');

// Outfits: the older form keyed by slot reads as a list in slot order; the list keeps its order.
const old = Wardrobe.cleanOutfit({head: {item: 'santa', size: 9}, 'face-1': {item: 'glasses'}, neck: {item: 'bow-tie', tucked: true}});
check(JSON.stringify(old.map(w => w.item)) === '["santa","glasses","bow-tie"]', `older outfit reads as a list: ${JSON.stringify(old)}`);
check(old[0].size === 1.6, 'size is clamped');
check(old[2].tucked === true, 'a tucked neck item stays tucked');
const list = Wardrobe.cleanOutfit([{item: 'bow-tie'}, {item: 'santa'}, {item: 'santa'}, {item: 'nope'}, null]);
check(JSON.stringify(list.map(w => w.item)) === '["bow-tie","santa"]', `unknown and repeated items drop out: ${JSON.stringify(list)}`);
const many = Wardrobe.cleanOutfit(Wardrobe.ITEMS.map(i => ({item: i.id})));
check(many.length === 8, `eight at most: ${many.length}`);
check(Wardrobe.cleanOutfit('x').length === 0 && Wardrobe.cleanOutfit(undefined).length === 0, 'no outfit is an empty list');
const mine = {id: 'my-star', ...item};
check(Wardrobe.cleanOutfit([{item: 'my-star'}], id => id === 'my-star' ? mine : null).length === 1, 'items from elsewhere are found by the lookup');

// Dressing: each shape says which worn thing it came from; back things go under, hats on top, whatever the list order.
const shapes = Wardrobe.dress([{item: 'santa'}, {item: 'wings'}, {item: 'glasses'}]);
const from = shapes.map(s => s.outfit);
check(from.every(n => [0, 1, 2].includes(n)), 'each shape names its place in the outfit');
check(from.indexOf(1) < from.indexOf(2) && from.indexOf(2) < from.indexOf(0), 'drawn back, face, head');
check(shapes.filter(s => s.outfit === 0).every(s => s.dome && s.dome.base > 0), 'a hat gets a dome');
check(Wardrobe.dress([{item: 'santa', flat: true}]).every(s => s.dome.height === 0), 'a flat hat has no height');
check(shapes.filter(s => s.outfit === 1).every(s => !s.dome), 'only hats and lifted face things get a dome');
check(shapes.filter(s => s.outfit === 2).every(s => s.dome), 'the round glasses are lifted');
try { MeltyCat.parseSkin(cat(Wardrobe.dress(many))); } catch (e) { check(false, `eight things on a cat: ${e.message}`); }

// An item can say which gallery or built-in item it was changed from.
check(Wardrobe.checkItem({...plain(good), from: 'santa'}).from === 'santa', 'from names an item');
rejects({...plain(good), from: 'Santa Hat'}, /from/, 'from that is not an id');

// Baking: what's worn, as an item of its own. Worn plain, it looks just as it did.
const paths = list => list.map(a => [a.path, a.asleep, a.braced, a.layer, a.color, a.at, a.depth, JSON.stringify(a.dome)].join('|'));
for (const [id, wear] of [['santa', {size: 1.3, dx: 4, dy: -2, tilt: 12, colors: {main: '#2E7D5B'}}],
  ['scarf', {size: .8, dx: -3, dy: 1.5, tucked: true}], ['capelet', {size: 1.1, dx: 2, dy: 3, colors: {trim: '#FFFFFF'}}],
  ['tail-bell', {at: 20, size: 1.2}], ['glasses', {}]]) {
  const item = Wardrobe.ITEMS.find(i => i.id === id);
  const baked = Wardrobe.bake(item, wear);
  check(JSON.stringify(Object.keys(baked)) === JSON.stringify(['name', 'slot', 'roles', ...['anchor', 'tilt', 'at'].filter(k => k in item), 'shapes']), `${id}: baked keys ${Object.keys(baked)}`);
  try { Wardrobe.checkItem(plain(baked)); } catch (e) { check(false, `${id}: baked item is valid: ${e.message}`); }
  const before = paths(Wardrobe.dress([{item: id, ...wear}])), after = paths(Wardrobe.dress([{item: 'x'}], () => Wardrobe.checkItem(plain(baked))));
  check(JSON.stringify(before) === JSON.stringify(after), `${id}: baked looks the same worn plain\n${before[0]}\n${after[0]}`);
}
check(Wardrobe.bake(Wardrobe.ITEMS[0], {}, 'beret').from === 'beret', 'baking can note where it came from');
check(!('from' in Wardrobe.bake(Wardrobe.ITEMS[0], {})), 'no from unless given');

if (failures) { console.log(`${failures} failed`); process.exit(1); }
console.log('wardrobe ok');
