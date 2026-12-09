// The Skins page's download counts: a cat or accessory taken home (downloaded or copied), per day. Nothing about the
// visitor is kept. Only cats and accessories the page offers are counted, so the public totals hold no made-up names.
export const BUILT_IN_ITEMS = ['beret', 'santa', 'crown', 'head-bow', 'ear-flower', 'glasses', 'star-clip', 'bow-tie',
  'bell-collar', 'scarf', 'capelet', 'wings', 'tail-ribbon', 'tail-bell'];
const INDEX = 'https://data.meltycat.app/index.json';
const ID = /^[a-z0-9-]{1,64}$/;

export function parseHit(body) {
  if (!body || typeof body !== 'object') return null;
  const {kind, id, how} = body;
  if (!['cat', 'item'].includes(kind) || !['download', 'copy'].includes(how) || typeof id !== 'string' || !ID.test(id)) return null;
  return {kind, id, how};
}

export async function offered({kind, id}) {
  if (kind === 'item' && BUILT_IN_ITEMS.includes(id)) return true;
  const res = await fetch(INDEX, {cf: {cacheTtl: 300, cacheEverything: true}});
  if (!res.ok) return false;
  const index = await res.json();
  return (kind === 'cat' ? index.cats : index.accessories || []).some(e => e.id === id);
}

const SCHEMA = 'CREATE TABLE IF NOT EXISTS counts (day TEXT NOT NULL, kind TEXT NOT NULL, id TEXT NOT NULL, how TEXT NOT NULL, n INTEGER NOT NULL, PRIMARY KEY (day, kind, id, how))';
let ready = null;
const ensure = db => ready ??= db.prepare(SCHEMA).run().catch(e => { ready = null; throw e; });

export async function record(db, {kind, id, how}, day = new Date().toISOString().slice(0, 10)) {
  await ensure(db);
  await db.prepare('INSERT INTO counts (day, kind, id, how, n) VALUES (?, ?, ?, ?, 1) ON CONFLICT (day, kind, id, how) DO UPDATE SET n = n + 1')
    .bind(day, kind, id, how).run();
}

export async function totals(db) {
  await ensure(db);
  const {results} = await db.prepare('SELECT kind, id, how, SUM(n) AS n FROM counts GROUP BY kind, id, how ORDER BY kind, id, how').all();
  const out = {cats: {}, items: {}};
  for (const r of results) {
    const group = out[r.kind === 'cat' ? 'cats' : 'items'];
    group[r.id] ??= {download: 0, copy: 0};
    group[r.id][r.how] = Number(r.n);
  }
  return out;
}
