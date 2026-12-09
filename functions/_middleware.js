import {langTarget} from '../website/edge/lang.js';

export async function onRequest({request, next}) {
  if (request.method === 'GET' || request.method === 'HEAD') {
    const url = new URL(request.url);
    const target = langTarget({pathname: url.pathname, country: request.cf?.country,
      acceptLanguage: request.headers.get('accept-language'), cookie: request.headers.get('cookie')});
    if (target) {
      return new Response(null, {status: 302, headers: {location: target + url.search, 'cache-control': 'private, no-store',
        vary: 'Accept-Language, Cookie'}});
    }
  }
  return next();
}
