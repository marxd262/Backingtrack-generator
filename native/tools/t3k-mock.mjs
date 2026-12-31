// A stand-in for TONE3000's API (native/app/Tone3000.h) on 127.0.0.1, for the UI tests: the app gets its address as BTG_T3K_BASE. The select
// page answers at once with the callback (a code, the state it was given, tone 42), as if the user had picked that tone; the token, the tone, its
// models and the model's file follow the API's shapes as far as the app reads them. `mode`: "ok", "cancel" (the user closed the picker), "noModel",
// "badUrl" (the tone's address is no https address), "slowLoad" (load_tone answers after 1.5 s), "slowPicker" (the open picker is never answered). `byTone`: a model text per tone id (other tones than 42 are "Testamp <id>"); `picks`: how many
// select_tone pickers answer (the manager's window shows the picker again after each choice: those stay open); load_tone always answers with its tone.
//   import { startMock } from '../../tools/t3k-mock.mjs'; const mock = await startMock(modelText); ... mock.base ... mock.log ... await mock.close();
import { createServer } from 'node:http';

export function startMock(modelText, mode = 'ok', byTone = {}, picks = 2) {
  const log = [];
  const server = createServer(async (req, res) => {
    const url = new URL(req.url, 'http://127.0.0.1');
    log.push(`${req.method} ${url.pathname}`);
    const json = (status, body) => { res.writeHead(status, { 'Content-Type': 'application/json' }); res.end(JSON.stringify(body)); };
    const authorized = req.headers.authorization === 'Bearer token-1';
    if (url.pathname === '/api/v1/oauth/authorize') {
      const prompt = url.searchParams.get('prompt'), asked = url.searchParams.get('tone_id');
      log.push(`authorize ${prompt}${asked ? ` tone_id=${asked}` : ''}${url.searchParams.get('architecture') ? ` architecture=${url.searchParams.get('architecture')}` : ''}`);
      // the manager's window comes back to the picker after each choice: the second and later pickers are answered only when `picks` allows
      picked += prompt === 'select_tone' ? 1 : 0;
      if (prompt === 'select_tone' && picked > picks) {
        if (mode === 'slowPicker') return;
        res.writeHead(200, { 'Content-Type': 'text/html' });
        return res.end('<p>picker</p>');
      }
      if (mode === 'slowLoad' && prompt === 'load_tone') await new Promise((r) => setTimeout(r, 1500)); // a load still on its way while the test acts
      const back = new URL(url.searchParams.get('redirect_uri'));
      back.searchParams.set('state', url.searchParams.get('state'));
      back.searchParams.set('code', 'code-1');
      if (mode === 'cancel') back.searchParams.set('canceled', 'true');
      else back.searchParams.set('tone_id', prompt === 'load_tone' ? asked : '42');
      res.writeHead(302, { Location: back.toString() });
      return res.end();
    }
    if (url.pathname === '/api/v1/oauth/token' && req.method === 'POST') {
      let body = '';
      req.on('data', (c) => { body += c; });
      req.on('end', () => {
        const form = new URLSearchParams(body);
        log.push(`token ${form.get('grant_type')} ${form.get('code')} verifier ${form.get('code_verifier')?.length ?? 0}`);
        if (form.get('code') !== 'code-1') return json(400, { error: 'invalid_grant' });
        json(200, { access_token: 'token-1', refresh_token: 'refresh-1', token_type: 'bearer', expires_in: 3600 });
      });
      return;
    }
    if (!authorized) return json(401, { error: 'unauthorized' });
    const tone = url.pathname.match(/^\/api\/v1\/tones\/(\d+)$/)?.[1];
    if (tone && tone !== '42') return json(200, { id: Number(tone), title: `Testamp ${tone}`, gear: 'amp-cab', license: 't3k', url: `https://www.tone3000.com/tones/testamp-${tone}`, images: [], tags: [], user: { username: 'testperson' } });
    if (url.pathname === '/api/v1/tones/42') {
      return json(200, { id: 42, title: 'Testamp Crunch', gear: 'amp-cab', license: 'cc-by', url: mode === 'badUrl' ? 'javascript:alert(1)' : 'https://www.tone3000.com/tones/testamp-42',
        images: [], tags: [{ id: 1, name: 'clean' }, { id: 2, name: 'crunch' }], user: { username: 'testperson', display_name: null, avatar_url: null } });
    }
    if (url.pathname === '/api/v1/models') {
      if (mode === 'noModel') return json(200, { data: [], page: 1, total: 0 });
      const of = url.searchParams.get('tone_id') ?? '42';
      return json(200, { data: [{ id: 1, name: 'Crunch', size: 'standard', architecture_version: '2', model_url: `${base}/files/${of}.nam` }], page: 1, total: 1 });
    }
    const file = url.pathname.match(/^\/files\/(\d+)\.nam$/)?.[1];
    if (file) { res.writeHead(200, { 'Content-Type': 'application/octet-stream' }); return res.end(byTone[file] ?? modelText); }
    json(404, { error: 'not found' });
  });
  let base = '', picked = 0; // the picker answers `picks` times (a test's choices); later ones (the manager's window back at the picker) stay open
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => {
    base = `http://127.0.0.1:${server.address().port}`;
    resolve({ base, log, close: () => new Promise((r) => { server.close(r); server.closeAllConnections(); }) });
  }));
}
