// The site's Cloudflare Pages Functions (functions/, website/edge/): the language redirect and the Skins page's
// download counts, against node:sqlite standing in for D1. Run: node tests/website-functions.mjs
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import {DatabaseSync} from 'node:sqlite';
import {fileURLToPath} from 'node:url';
import {langTarget} from '../website/edge/lang.js';
import {BUILT_IN_ITEMS, parseHit} from '../website/edge/counts.js';
import {onRequest as middleware} from '../functions/_middleware.js';
import {onRequestPost as hit} from '../functions/api/hit.js';
import {onRequestGet as counts} from '../functions/api/counts.js';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
let failures = 0;
const check = (ok, message) => { if (!ok) { failures++; console.log(`FAIL: ${message}`); } };

// Who goes to the Chinese pages.
const to = (pathname, {country = 'US', lang = '', cookie = ''} = {}) => langTarget({pathname, country, acceptLanguage: lang, cookie});
check(to('/', {country: 'CN'}) === '/zh/', 'mainland China goes to /zh/');
check(to('/skins/', {country: 'CN'}) === '/zh/skins/', 'and to /zh/skins/');
check(to('/skins', {country: 'CN'}) === '/zh/skins/', '/skins without the slash too');
check(to('/index.html', {country: 'CN'}) === '/zh/', '/index.html too');
check(to('/', {lang: 'zh-CN,zh;q=0.9,en;q=0.8'}) === '/zh/', 'a Simplified Chinese browser anywhere');
check(to('/', {lang: 'zh-Hans-US,en;q=0.5'}) === '/zh/', 'zh-Hans');
check(to('/', {lang: 'zh'}) === '/zh/', 'bare zh');
check(to('/', {lang: 'en-US,en;q=0.9,zh-CN;q=0.8'}) === null, 'English first stays');
check(to('/', {lang: 'zh-TW,zh;q=0.9'}) === null, 'Traditional Chinese browser stays (no zh-Hant page yet)');
check(to('/', {lang: 'zh-HK'}) === null, 'zh-HK stays');
check(to('/', {lang: 'zh-Hant'}) === null, 'zh-Hant stays');
for (const c of ['HK', 'MO', 'TW']) check(to('/', {country: c, lang: 'zh-CN'}) === null, `${c} stays in English for now`);
check(to('/', {country: 'CN', cookie: 'a=1; lang=en'}) === null, 'having chosen English, stays');
check(to('/', {cookie: 'lang=zh'}) === '/zh/', 'having chosen Chinese, goes');
check(to('/', {country: 'CN', cookie: 'xlang=en'}) === '/zh/', 'only the lang cookie counts');
check(to('/zh/', {country: 'CN'}) === null, 'already Chinese');
check(to('/cat.js', {country: 'CN'}) === null, 'files are left alone');
check(to('/skins/items.js', {country: 'CN'}) === null, 'files under /skins/ too');
check(to('/', {}) === null, 'no country, no language: English');

// The middleware keeps the query, redirects only GET and HEAD, and is never cached.
const next = () => new Response('page');
const req = (url, init = {}) => new Request(url, init);
const viaMiddleware = async (url, {country, lang, method = 'GET'} = {}) => {
  const request = req(url, {method, headers: lang ? {'accept-language': lang} : {}});
  Object.defineProperty(request, 'cf', {value: country ? {country} : undefined});
  return middleware({request, next});
};
{
  const r = await viaMiddleware('https://meltycat.app/skins/?cat=uni', {country: 'CN'});
  check(r.status === 302 && r.headers.get('location') === '/zh/skins/?cat=uni', `redirect keeps the query: ${r.status} ${r.headers.get('location')}`);
  check(/no-store/.test(r.headers.get('cache-control') || ''), 'redirect is not cached');
  check(/Accept-Language/i.test(r.headers.get('vary') || ''), 'redirect varies by Accept-Language');
  check((await (await viaMiddleware('https://meltycat.app/', {country: 'US'})).text()) === 'page', 'others get the page');
  check((await viaMiddleware('https://meltycat.app/', {country: 'CN', method: 'POST'})).status === 200, 'POST passes');
}

// What a count is.
check(JSON.stringify(parseHit({kind: 'cat', id: 'li-hua', how: 'download'})) === '{"kind":"cat","id":"li-hua","how":"download"}', 'a cat download');
check(parseHit({kind: 'item', id: 'santa', how: 'copy'})?.how === 'copy', 'an item copy');
for (const bad of [null, 'x', {}, {kind: 'dog', id: 'a', how: 'copy'}, {kind: 'cat', id: 'A B', how: 'copy'},
  {kind: 'cat', id: 'a', how: 'share'}, {kind: 'cat', id: 'x'.repeat(65), how: 'copy'}, {kind: 'cat', id: '', how: 'copy'}]) {
  check(parseHit(bad) === null, `rejects ${JSON.stringify(bad)}`);
}

// The built-in items the function knows are the page's own.
const context = {TextEncoder, TextDecoder};
vm.createContext(context);
vm.runInContext(`${fs.readFileSync(path.join(root, 'website/public/cat.js'), 'utf8')};globalThis.MeltyCat = MeltyCat;`, context);
vm.runInContext(`${fs.readFileSync(path.join(root, 'website/public/skins/items.js'), 'utf8')};globalThis.Wardrobe = Wardrobe;`, context);
const pageItems = context.Wardrobe.ITEMS.map(i => i.id).sort();
check(JSON.stringify([...BUILT_IN_ITEMS].sort()) === JSON.stringify(pageItems), `built-in items match items.js: ${pageItems.join(',')}`);

// Counting, with node:sqlite as D1.
function d1() {
  const db = new DatabaseSync(':memory:');
  const statement = (sql, args = []) => ({
    bind: (...a) => statement(sql, a),
    run: async () => { db.prepare(sql).run(...args); return {success: true}; },
    all: async () => ({results: db.prepare(sql).all(...args).map(r => ({...r}))}),
  });
  return {prepare: sql => statement(sql), exec: async sql => { db.exec(sql); return {}; }};
}
const INDEX = {cats: [{id: 'uni'}, {id: 'li-hua'}], accessories: [{id: 'gallery-bow'}]};
globalThis.fetch = async url => {
  check(String(url) === 'https://data.meltycat.app/index.json', `fetches the gallery index: ${url}`);
  return new Response(JSON.stringify(INDEX));
};
const env = {COUNTS: d1()};
const post = body => hit({request: req('https://meltycat.app/api/hit', {method: 'POST', body: typeof body === 'string' ? body : JSON.stringify(body)}), env});
for (const [body, status] of [
  [{kind: 'cat', id: 'uni', how: 'download'}, 204],
  [{kind: 'cat', id: 'uni', how: 'download'}, 204],
  [{kind: 'cat', id: 'uni', how: 'copy'}, 204],
  [{kind: 'item', id: 'santa', how: 'download'}, 204],
  [{kind: 'item', id: 'gallery-bow', how: 'copy'}, 204],
  [{kind: 'cat', id: 'not-in-gallery', how: 'download'}, 400],
  [{kind: 'item', id: 'uni', how: 'download'}, 400],
  ['{not json', 400],
  ['x'.repeat(2000), 400],
]) {
  const r = await post(body);
  check(r.status === status, `POST ${String(typeof body === 'string' ? body : JSON.stringify(body)).slice(0, 40)} → ${r.status}, want ${status}`);
}
check((await hit({request: req('https://meltycat.app/api/hit', {method: 'POST', body: '{"kind":"cat","id":"uni","how":"copy"}'}), env: {}})).status === 503, 'no database bound: 503');
{
  const r = await counts({env});
  const body = await r.json();
  check(JSON.stringify(body.cats.uni) === '{"download":2,"copy":1}', `uni counted: ${JSON.stringify(body.cats.uni)}`);
  check(body.items.santa?.download === 1 && body.items['gallery-bow']?.copy === 1, `items counted: ${JSON.stringify(body.items)}`);
  check(!('li-hua' in body.cats), 'nothing for what was never taken');
  check(/max-age=/.test(r.headers.get('cache-control') || ''), 'counts are cached briefly');
  check(r.headers.get('content-type')?.startsWith('application/json'), 'counts are JSON');
}

if (failures) { console.log(`${failures} failed`); process.exit(1); }
console.log('website functions: ok');
