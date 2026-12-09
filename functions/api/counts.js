import {totals} from '../../website/edge/counts.js';

export async function onRequestGet({env}) {
  if (!env.COUNTS) return new Response(null, {status: 503});
  return new Response(JSON.stringify(await totals(env.COUNTS)), {headers: {'content-type': 'application/json; charset=utf-8',
    'cache-control': 'public, max-age=300', 'access-control-allow-origin': '*'}});
}
