// The website draws skins with its own port of the renderer (website/public/cat.js). This checks that it reads the
// built-in skins and the accessory test skins the way the apps do. Run: node tests/website-skins.mjs
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import {fileURLToPath} from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const context = {TextEncoder, TextDecoder};
vm.createContext(context);
vm.runInContext(`${fs.readFileSync(path.join(root, 'website/public/cat.js'), 'utf8')};globalThis.MeltyCat = MeltyCat;`, context);
const {parseSkin} = context.MeltyCat;

let failures = 0;
const check = (ok, message) => { if (!ok) { failures++; console.log(`FAIL: ${message}`); } };
const rejects = (text, pattern, message) => {
  try { parseSkin(text); check(false, `${message}: accepted`); } catch (e) { check(pattern.test(e.message), `${message}: ${e.message}`); }
};

const files = [
  ...fs.readdirSync(path.join(root, 'skins')).filter(f => f.endsWith('.meltycat')).map(f => path.join(root, 'skins', f)),
  ...fs.readdirSync(path.join(root, 'tests/skins')).filter(f => f.endsWith('.meltycat')).map(f => path.join(root, 'tests/skins', f))];
for (const file of files) {
  const text = fs.readFileSync(file, 'utf8'), raw = JSON.parse(text), name = path.basename(file);
  let spec;
  try { spec = parseSkin(text); } catch (e) { check(false, `${name}: ${e.message}`); continue; }
  check(Array.isArray(spec.accessories) && spec.accessories.length === (raw.accessories || []).length, `${name}: every accessory is read`);
  (raw.accessories || []).forEach((item, i) => {
    const read = spec.accessories?.[i];
    if (!read) return;
    check(read.front === (item.layer !== 'back'), `${name} accessories[${i}]: layer`);
    if (item.part === 'tail') check(read.at === Math.min(Math.max(item.at ?? 20, 0), 24), `${name} accessories[${i}]: tied at its segment`);
    if (item.part === 'head') check(!!read.mark.onHead === (item.depth === undefined), `${name} accessories[${i}]: lies on the head unless it has a depth`);
    if (item.dome) check(read.mark.dome?.base === item.dome.base, `${name} accessories[${i}]: dome base`);
  });
}

const skin = accessory => JSON.stringify({formatVersion: 1, name: 'T', body: 'shorthair', palette: {coat: '#202020', iris: '#00FF00'},
  accessories: [{part: 'head', space: 'head', color: '#FF0000', path: 'M 0 0 L 4 0 L 4 4 Z', ...accessory}]});
rejects(skin({part: 'ear', space: 'ear'}), /part/, 'an accessory on the ear');
rejects(skin({layer: 'middle'}), /layer/, 'an unknown layer');
rejects(skin({part: 'body', space: 'body', dome: {center: [0, 0], radius: [4, 4], height: 2}}), /dome/, 'a dome off the head');
rejects(skin({dome: {center: [0, 0], radius: [0, 4], height: 2}}), /dome/, 'a dome without a size');
check((() => { try { return parseSkin(skin({part: 'tail', space: 'tail'})).accessories[0].at === 20; } catch (e) { return false; } })(),
  'a tail accessory on a shorthair is tied at segment 20 by default');

console.log(failures ? `${failures} failed` : `ok: ${files.length} skins`);
process.exit(failures ? 1 : 0);
