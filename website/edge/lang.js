// Which Chinese page, if any, a visitor to an English page is sent to. Mainland China and Simplified Chinese browsers go
// to /zh/; Hong Kong, Macau and Taiwan stay in English until there is a Traditional Chinese page. A language picked
// from the site's menu (the `lang` cookie) wins.
const PAGES = {'/': '/zh/', '/index.html': '/zh/', '/skins': '/zh/skins/', '/skins/': '/zh/skins/', '/skins/index.html': '/zh/skins/'};
const TRADITIONAL = new Set(['HK', 'MO', 'TW']);

const chosen = cookie => /(?:^|;\s*)lang=(en|zh)(?:;|$)/.exec(cookie || '')?.[1] || null;

// The browser's first choice, by q-value.
function firstLanguage(header) {
  const tags = String(header || '').split(',').map((part, i) => {
    const [tag, ...params] = part.trim().split(';');
    const q = params.map(p => /^\s*q=([\d.]+)\s*$/.exec(p)).find(Boolean);
    return {tag: tag.toLowerCase(), q: q ? +q[1] : 1, i};
  }).filter(t => t.tag && t.tag !== '*' && t.q > 0);
  tags.sort((a, b) => b.q - a.q || a.i - b.i);
  return tags[0]?.tag || '';
}
const simplified = tag => tag === 'zh' || /^zh-(cn|sg|hans)(-|$)/.test(tag);

export function langTarget({pathname, country, acceptLanguage, cookie}) {
  const target = PAGES[pathname];
  if (!target) return null;
  const pick = chosen(cookie);
  if (pick) return pick === 'zh' ? target : null;
  if (TRADITIONAL.has(country)) return null;
  return country === 'CN' || simplified(firstLanguage(acceptLanguage)) ? target : null;
}
