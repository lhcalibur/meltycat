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

// A face shape can stand off the face as one stiff piece at a depth; without one it lies on the face.
const lifted = {...plain(good), shapes: [{c: 'main', d: 'M 0 0 L 4 0 L 4 4 Z', depth: 19}, {c: 'main', d: 'M 0 0 L 1 1 Z'}]};
check(Wardrobe.checkItem(plain(lifted)).shapes[0].depth === 19, 'a face shape keeps its depth');
const liftedOn = Wardrobe.dress([{item: 'x'}], () => Wardrobe.checkItem(plain(lifted)));
check(liftedOn[0].depth === 19 && !('depth' in liftedOn[1]), `depth goes on the cat for that shape only: ${JSON.stringify(liftedOn.map(a => a.depth))}`);
try { MeltyCat.parseSkin(cat(liftedOn)); } catch (e) { check(false, `a lifted face shape on a cat: ${e.message}`); }
rejects({...plain(lifted), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', depth: 31}]}, /depth/, 'a depth past 30');
rejects({...plain(lifted), shapes: [{c: 'main', d: 'M 0 0 L 1 1 Z', depth: '19'}]}, /depth/, 'a depth that is not a number');
rejects({...plain(lifted), slot: 'neck'}, /depth/, 'a depth off the face');
const glasses = Wardrobe.ITEMS.find(i => i.id === 'glasses');
check(glasses.shapes.some(s => s.depth === 19) && glasses.shapes.some(s => !('depth' in s)), 'the round glasses stand off the face, their arms lie on it');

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
check(shapes.filter(s => s.outfit !== 0).every(s => !s.dome), 'only hats get a dome');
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
