// Screenshot of a URL with Brave headless via CDP. Usage: node tools/shot.js URL out.png [waitMs] [full]
const { spawn } = require('child_process');
const http = require('http');
const [url, out, wait = '4000', full] = process.argv.slice(2);
const port = 9333 + Math.floor(Math.random() * 500);
const brave = spawn('/Applications/Brave Browser.app/Contents/MacOS/Brave Browser',
  ['--headless=new', '--no-first-run', '--no-default-browser-check', '--user-data-dir=' + __dirname + '/../captures/brave-profile',
   '--remote-debugging-port=' + port, '--window-size=1400,1000', 'about:blank'], { stdio: 'ignore' });
const get = p => new Promise((res, rej) => http.get({ host: '127.0.0.1', port, path: p }, r => { let d = ''; r.on('data', c => d += c); r.on('end', () => res(JSON.parse(d))); }).on('error', rej));
(async () => {
  let tabs; for (let i = 0; i < 40; i++) { try { tabs = await get('/json'); break; } catch (e) { await new Promise(r => setTimeout(r, 250)); } }
  const t = tabs.find(x => x.type === 'page'); const ws = new WebSocket(t.webSocketDebuggerUrl);
  await new Promise(r => ws.onopen = r);
  let id = 0; const pend = {}; ws.onmessage = m => { const j = JSON.parse(m.data); if (j.id && pend[j.id]) pend[j.id](j.result); };
  const send = (method, params = {}) => new Promise(r => { const i = ++id; pend[i] = r; ws.send(JSON.stringify({ id: i, method, params })); });
  await send('Page.enable'); await send('Page.navigate', { url });
  await new Promise(r => setTimeout(r, +wait));
  let clip; if (full) { const m = await send('Page.getLayoutMetrics'); clip = { x: 0, y: 0, width: m.cssContentSize.width, height: m.cssContentSize.height, scale: 1 }; }
  const s = await send('Page.captureScreenshot', { format: 'png', captureBeyondViewport: !!full, ...(clip && { clip }) });
  require('fs').writeFileSync(out, Buffer.from(s.data, 'base64'));
  ws.close(); brave.kill(); process.exit(0);
})().catch(e => { console.error(e); brave.kill(); process.exit(1); });
