import {offered, parseHit, record} from '../../website/edge/counts.js';

const MAX_BODY = 512;

export async function onRequestPost({request, env}) {
  if (!env.COUNTS) return new Response(null, {status: 503});
  const text = await request.text();
  let hit = null;
  if (text.length <= MAX_BODY) { try { hit = parseHit(JSON.parse(text)); } catch (e) {} }
  if (!hit || !(await offered(hit))) return new Response(null, {status: 400});
  await record(env.COUNTS, hit);
  return new Response(null, {status: 204});
}
