// ET: Legacy browser loader
// Downloads the game data listed in files.json into the virtual file system,
// keeps the user's config in IndexedDB, then starts the engine.
'use strict';

const BASEPATH = '/et';
const HOMEPATH = '/home/player';
const params = new URLSearchParams(location.search);
const showLog = params.has('log');

const $ = (id) => document.getElementById(id);
const logEl = $('log');
function log(line) {
  line = String(line).replace(/\x1b\[[0-9;]*m/g, '');
  console.log(line);
  if (showLog) {
    logEl.textContent += line + '\n';
    logEl.scrollTop = logEl.scrollHeight;
  }
}
function status(text, progress) {
  $('status').textContent = text;
  if (progress !== undefined) $('bar').firstElementChild.style.width = (progress * 100).toFixed(1) + '%';
}

// Fetch with progress, cached with the Cache API so later visits skip the download.
async function fetchCached(url, size, onProgress) {
  const cache = 'caches' in self ? await caches.open('etl-data-v1') : null;
  let res = cache && await cache.match(url);
  if (res) { onProgress(size); return new Uint8Array(await res.arrayBuffer()); }
  res = await fetch(url);
  if (!res.ok) throw new Error(`${url}: HTTP ${res.status}`);
  const reader = res.body.getReader();
  const chunks = [];
  let received = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    chunks.push(value);
    received += value.length;
    onProgress(received);
  }
  const data = new Uint8Array(received);
  let off = 0;
  for (const c of chunks) { data.set(c, off); off += c.length; }
  if (cache) await cache.put(url, new Response(data)).catch(() => {});
  return data;
}

async function downloadAll(files) {
  const total = files.reduce((n, f) => n + f.size, 0);
  const done = new Map();
  const report = () => {
    const got = [...done.values()].reduce((a, b) => a + b, 0);
    status(`Downloading game files… ${(got / 1048576).toFixed(0)} / ${(total / 1048576).toFixed(0)} MB`, got / total);
  };
  // Large files may be split into parts (CDNs often cap file size, and parts
  // download in parallel and cache individually).
  return Promise.all(files.map(async (f) => {
    const parts = f.parts || [{ url: f.url, size: f.size }];
    const blobs = await Promise.all(parts.map((p, i) =>
      fetchCached(p.url, p.size, (n) => { done.set(f.path + '#' + i, n); report(); })));
    if (blobs.length === 1) return { path: f.path, data: blobs[0] };
    const data = new Uint8Array(f.size);
    let off = 0;
    for (const b of blobs) { data.set(b, off); off += b.length; }
    return { path: f.path, data };
  }));
}

function mkdirp(FS, path) {
  let cur = '';
  for (const part of path.split('/').filter(Boolean)) {
    cur += '/' + part;
    try { FS.mkdir(cur); } catch (e) { /* exists */ }
  }
}

function syncHome(FS, populate) {
  return new Promise((resolve) => FS.syncfs(populate, (err) => { if (err) log('syncfs: ' + err); resolve(); }));
}

async function main() {
  status('Fetching file list…');
  const manifest = await (await fetch('files.json', { cache: 'no-cache' })).json();
  const files = await downloadAll(manifest.files);

  status('Starting engine…', 1);
  const canvas = $('canvas');
  const Module = {
    canvas,
    noInitialRun: true,
    print: log,
    printErr: log,
    // The engine polls its text console on stdin; without this Emscripten
    // would answer every read with a window.prompt() popup.
    stdin: () => null,
    locateFile: (p) => p,
    onAbort: (what) => status('The game crashed: ' + what),
  };
  window.Module = Module;

  await new Promise((resolve, reject) => {
    Module.onRuntimeInitialized = resolve;
    const s = document.createElement('script');
    s.src = 'etl.js';
    s.onerror = () => reject(new Error('could not load etl.js'));
    document.body.appendChild(s);
  });

  const FS = Module.FS;
  for (const f of files) {
    const full = BASEPATH + '/' + f.path;
    mkdirp(FS, full.substring(0, full.lastIndexOf('/')));
    FS.writeFile(full, f.data);
  }
  // Configs, screenshots and extracted mod libraries live in IndexedDB-backed storage.
  mkdirp(FS, HOMEPATH);
  FS.mount(Module.IDBFS, {}, HOMEPATH);
  await syncHome(FS, true);
  setInterval(() => syncHome(FS, false), 10000);
  addEventListener('beforeunload', () => FS.syncfs(false, () => {}));

  // Browsers only allow audio and pointer lock after a click.
  status('Ready');
  $('play').hidden = false;
  await new Promise((r) => $('play').addEventListener('click', r, { once: true }));
  $('overlay').classList.add('hidden');
  canvas.focus();

  const args = [
    '+set', 'fs_basepath', BASEPATH,
    '+set', 'fs_homepath', HOMEPATH,
    '+set', 'ttycon', '0',
    '+set', 'r_mode', '-2',          // use the canvas/desktop size
    '+set', 'r_fullscreen', '0',
    '+set', 'com_hunkmegs', '256',
  ];
  for (const [k, v] of params) if (k.startsWith('set.')) args.push('+set', k.slice(4), v);
  if (params.has('map')) args.push('+devmap', params.get('map'));
  Module.callMain(args);

  // Console commands from the page, e.g. window.etl.command('connect example.com')
  window.etl = { command: (text) => Module.ccall('etl_command', null, ['string'], [text]) };
}

main().catch((e) => { status('Error: ' + e.message); log(e.stack || String(e)); });
