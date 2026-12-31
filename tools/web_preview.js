// Serves main/net/page.html with a simulated API (same answers as main/net/web*.cpp), drives it in a
// browser (tabs, files with what each one is, uploads recognised before sending, the dialogs of the
// page, zip entries, versions on GitHub, loader updates, settings, screenshots) and saves
// out/preview/web-<lang>.png, web-zip-<lang>.png, web-sd-<lang>.png, web-versions-<lang>.png, web-loader-<lang>.png
// and web-phone-<lang>.png. It checks the page, not the board: the API of the board is tested on
// the hardware.
// Usage: node tools/web_preview.js [en|es|pt|it|fr]
const { execFileSync } = require('child_process');
const fs = require('fs');
const http = require('http');
const os = require('os');
const path = require('path');
const zlib = require('zlib');
const crypto = require('crypto');
const { chromium } = require('playwright');
const ROOT = path.join(__dirname, '..');
// as the loader has it: minified where the packages are installed (tools/make_page.py)
const page = execFileSync('python3', [path.join(__dirname, 'make_page.py'), path.join(ROOT, 'main/net/page.html')]);
let lang = process.argv[2] || 'en';
// the simulated fault and the notices of the checks, out of the screenshots of the documentation
const CLEAN = '#faultnote, #toasts { display: none !important; }';
const EMU = ['espectrum', 'cpcesp', 'mspx'];
// path -> [size, time, what the menu knows of it]
const files = new Map([
  [
    'espectrum/Stable/ESPectrum.1.4.11.bin',
    [1572864, 1735000000, { v: '1.4.11', stage: 4, check: 3, origin: 1, loaded: true, fit: 0 }],
  ],
  [
    'espectrum/Betas/ESPectrum.1.5.rc6.bin',
    [1616000, 1764000000, { v: '1.5.rc6', stage: 3, check: 3, origin: 4, fit: 0 }],
  ],
  [
    'espectrum/Beta/firmware-1.5pr2-1.5pr3.upg',
    [1290000, 1760000000, { v: '1.5.pr3', stage: 2, check: 3, origin: 4, upg: true, fit: -1 }],
  ],
  ['cpcesp/CPCESP-1.0.zip', [812000, 1763000000, {}]],
  ['cpcesp/all.zip', [5400000, 1764800000, {}]],
  ['mspx/MSPX.0.27.683.1.alpha.bin', [1426000, 1762000000, { v: '0.27.683.1.alpha', stage: 0, check: 0, origin: 0 }]],
]);
const valid = p => {
  const a = p.split('/');
  return EMU.includes(a[0]) && a.length >= 2 && a.length <= 5 && a.slice(1).every(x => x && !x.startsWith('.'));
};
// contents of the zip entries the page can download: compressed here, decompressed by the page
const entryData = name => Buffer.from(name.repeat(4000));
const zips = new Map([
  ['cpcesp/CPCESP-1.0.zip', [['CPCESP-1.0.bin', 1822384, true, { v: '1.0', stage: 4, check: 3, origin: 3 }]]],
  [
    'cpcesp/all.zip',
    [
      ['Prereleases/CPCESP.0.90.pr4.bin', 934896, true, { v: '0.90.pr4', stage: 2, check: 3, origin: 2 }],
      ['Prereleases/CPCESP.0.90.pr5.bin', 988192, true, { v: '0.90.pr5', stage: 2, check: 2, origin: 4 }],
      ['readme.txt', 1200, true, {}],
    ],
  ],
]);
// the version of version.txt runs on the board; the next minor one is "new" on GitHub
const CUR = (process.env.PREVIEW_VERSION || fs.readFileSync(path.join(ROOT, 'version.txt'), 'utf8').trim()).replace(
  /-.*/,
  '',
);
const NEXT = CUR.replace(/^(\d+)\.(\d+)\..*/, (m, a, b) => `${a}.${Number(b) + 1}.0`);
// versions on GitHub, as /api/github/scan answers
const offers = [
  {
    target: 'loader',
    repo: 'bmo00/emu-loader-esp32',
    tag: `v${NEXT}`,
    version: `${NEXT}`,
    asset: `loader-${NEXT}.bin`,
    size: 369248,
    date: '2026-12-20',
    prerelease: false,
    sha256: true,
    state: 'new',
  },
  {
    target: 'espectrum',
    repo: 'EremusOne/ESPectrum',
    tag: 'v1.4.15',
    version: '1.4.15',
    asset: 'ESPectrum.1.4.15.bin',
    size: 1655840,
    date: '2026-03-01',
    prerelease: false,
    sha256: true,
    state: 'new',
  },
  {
    target: 'espectrum',
    repo: 'EremusOne/ESPectrum',
    tag: 'v1.4.11',
    version: '1.4.11',
    asset: 'ESPectrum.1.4.11.bin',
    size: 1649312,
    date: '2025-08-11',
    prerelease: false,
    sha256: true,
    state: 'on_card',
  },
  {
    // from the manifest of a web installer: no size, date or notes
    target: 'espectrum',
    repo: 'https://example.com/firmware/espectrum/manifest.json',
    tag: '1.5',
    version: '1.5',
    asset: 'ESPectrum.1.5.bin',
    size: 0,
    date: '',
    prerelease: false,
    sha256: false,
    web: true,
    state: 'new',
  },
  {
    target: 'cpcesp',
    repo: 'EremusOne/CPCESP',
    tag: '0.85',
    version: '0.85',
    asset: 'CPCESP.0.85.bin',
    size: 926128,
    date: '2025-06-13',
    prerelease: false,
    sha256: true,
    state: 'on_card',
  },
  {
    target: 'cpcesp',
    repo: 'EremusOne/CPCESP',
    tag: '0.84.1',
    version: '0.84.1',
    asset: 'CPCESP.0.84.1.bin',
    size: 930096,
    date: '2024-07-07',
    prerelease: false,
    sha256: false,
    state: 'new',
    fit: 2, // it needs PSRAM: red, asked before it is downloaded
  },
].map((o, id) => ({ id, ...o }));
// test images: an ESPectrum and a CPCESP the database knows, one it does not, and a zip with the CPCESP
const image = seed => Buffer.concat([Buffer.from([0xe9, 4, 2, 0x20]), Buffer.alloc(200000, seed)]);
const knownZx = image(1),
  knownCpc = image(2),
  unknownImg = image(3);
const sha = b => crypto.createHash('sha256').update(b).digest('hex');
const db = [
  [sha(knownZx), 'espectrum', '1.5', 1, 1],
  [sha(knownCpc), 'cpcesp', '0.90.pr9', 1, 2],
];
// the piece of a file a request asks for (at= and len=), as the board gives it
const partOf = (data, q) => (q('len') ? data.subarray(+q('at'), +q('at') + +q('len')) : data);
const FOLDER_KEYS = ['folder_spectrum', 'folder_cpc', 'folder_msx', 'folder_roms'];
let settings = {
  folders: ['SPECTRUM', 'CPC', 'MSX', 'SPECTRUM/ROMS'],
  video_modes: [
    ['vga400_60', 'VGA 400x300 60Hz'],
    ['crt384', 'CRT 384x288 50Hz'],
  ],
  video_own: { espectrum: '', cpcesp: '', mspx: '' },
  language: lang,
  theme: 'grafito',
  menu: 'cards',
  autoboot: 3,
  screensaver: 5,
  verify: 1,
  video_sync: 1,
  joystick_sync: 1,
  board_sync: 1,
  start_msg_off: 0,
  audio_in: 0,
  audio_on: 0,
  audio_pins: [0, 34, 39, 26, 27],
  loader_offer: 1,
  wifi_start: 1,
  wifi_menu: 0,
  bluetooth: 1,
  bluetooth_share: 1,
  log: 0,
  prereleases: 0,
  update_check: 0,
  scan_seconds: 4,
  db_update: 1,
  ftp: 0,
  serial_control: 0,
  ftp_user: '',
  ftp_password: 0,
  // the number keys: a version, one of a zip, one that is gone and an emulator alone
  keys: ['espectrum/ESPectrum.1.4.11', 'cpcesp/CPCESP-1.0', '', 'espectrum/1.4.pr6', 'mspx', '', '', '', ''],
  key_presets: ['', '', '', '', '', '', '', '', ''],
};
// the presets of each emulator, as its file of the card, and where the versions of each keep their settings
const presetFiles = new Map([['mspx', '[0.27] MSX2 turbo\nset\tespectrum\tturbo\tu8\t1\n']]);
const presetSpace = (emu, v) =>
  emu === 'espectrum' ? (/^1\.[0-4](\.|$)/.test(v) ? 'storage' : 'espectrum') : emu === 'mspx' ? 'espectrum' : '';
let shots = ['screen-0001.bmp', 'screen-0002.bmp'];
const bmp = () => {
  const w = 32,
    h = 24,
    row = w * 3,
    b = Buffer.alloc(54 + row * h);
  b.write('BM');
  b.writeUInt32LE(b.length, 2);
  b.writeUInt32LE(54, 10);
  b.writeUInt32LE(40, 14);
  b.writeInt32LE(w, 18);
  b.writeInt32LE(h, 22);
  b.writeUInt16LE(1, 26);
  b.writeUInt16LE(24, 28);
  for (let i = 54; i < b.length; i += 3) {
    b[i] = 255;
    b[i + 1] = (i / 7) & 255;
  }
  return b;
};
// the whole card, for the explorer: path -> null (folder) or contents
let fault = {
  version: '1.0.0',
  elf: '0123456789abcdef',
  where: 'wifi',
  reason: 4,
  trace: 'core 0, exception 4, at 40081c65 40093739 400978a5 401b3d7a',
  count: 2,
};
const card = new Map([
  ['.loader', null],
  ['.loader/firmwares', null],
  ['loader.ini', Buffer.from('autoboot=3\nwifi_ssid=Home\nwifi_password=first\nvideo=vga400_60\n')],
  ['Games', null],
  ['Games/Manic Miner.tap', Buffer.alloc(41000, 7)],
  ['Games/Head over Heels.dsk', Buffer.alloc(194816, 1)],
  ['Games/Batman.z80', Buffer.alloc(30000, 2)],
  ['Games/notes.txt', Buffer.from('hi')],
  ['Games/ROMs', null],
  ['Games/ROMs/128 Spanish.rom', Buffer.alloc(32768, 4)],
  ['Games/ROMs/Derby menu.rom', Buffer.alloc(16384, 6)],
  ['Games/ROMs/Diagnostics.rom', Buffer.alloc(8192, 5)],
  ['Games/ROMs/no basic.rom', Buffer.alloc(16384, 7)],
  ['Games/ROMs/notes.txt', Buffer.from('hi')],
  ['.mspx', null],
  ['.mspx/rom', null],
]);
const cardRo = p => /^\.loader(\/|$)/i.test(p);
const parentOf = p => (p.includes('/') ? p.slice(0, p.lastIndexOf('/')) : '');
let scanned = false,
  limited = false, // GitHub takes no more questions
  scanning = 0,
  loaded = 'espectrum/ESPectrum.1.4.11',
  // the slots of a board with 16 MB: [KB, use (swap.h, SlotUse), version]
  slots = [
    [1920, 4, ''],
    [1920, 3, 'espectrum/ESPectrum.1.4.11'],
    [1920, 2, 'cpcesp/CPCESP-1.0'],
    [1920, 1, 'mspx/MSPX.0.27.683.1.alpha'],
    [1920, 0, ''],
    [1920, 0, ''],
    [2240, 0, ''],
    [2304, 0, ''],
  ],
  bootSlot = null,
  logCleared = false,
  booted = '';
const hidden = new Set(); // ids of the versions left out of the menu of the board
const idOf = (p, entry) =>
  p.split('/')[0] +
  '/' +
  (entry || p)
    .split('/')
    .pop()
    .replace(/[.][^.]*$/, '');
let version = `${CUR}`,
  down = 0; // down: the board is restarting until then (a new loader being installed)
// logos (/api/logo): those of the card, and a simple one built in for the built-in emulators
const logos = new Map();
const roms = [
  { slot: '48k', title: '48K', max: 16384, whole: false, name: '', size: 0 },
  { slot: '128k', title: '128K', max: 32768, whole: true, name: '', size: 0 },
  { slot: 'tk', title: 'TK', max: 16384, whole: false, name: '', size: 0 },
];
// those of out/assets when tools/make_assets.js has run (IMG1: header and a byte per pixel), else a bar
const builtInLogo = key => {
  const f = path.join(ROOT, 'out/assets', key + '.img');
  if (!fs.existsSync(f)) return Buffer.from([73, 77, 71, 50, 40, 0, 12, 0, 240, 0xf3, 240, 0xf3]);
  const raw = fs.readFileSync(f),
    out = [73, 77, 71, 50, ...raw.subarray(4, 8)];
  for (let i = 8; i < raw.length;) {
    let n = 1;
    while (i + n < raw.length && n < 255 && raw[i + n] === raw[i]) n++;
    out.push(n, raw[i]);
    i += n;
  }
  return Buffer.from(out);
};
const logoOk = b => {
  if (b.length < 10 || b.toString('latin1', 0, 4) !== 'IMG2' || b.length % 2) return false;
  const w = b.readUInt16LE(4),
    h = b.readUInt16LE(6);
  let n = 0;
  for (let i = 8; i < b.length; i += 2) {
    if (!b[i]) return false;
    n += b[i];
  }
  return w >= 1 && h >= 1 && w <= 96 && h <= 32 && n === w * h;
};
const json = (res, code, body) => {
  res.writeHead(code, { 'Content-Type': 'application/json' });
  res.end(JSON.stringify(body));
};

// the settings of the emulators: the flash, and the copies of two versions (changed by the editor)
const NVS = {
  flash: [
    { s: 'storage', k: 'CenterH', t: 'i8', v: '0' },
    { s: 'storage', k: 'arch', t: 'str', v: '128K' },
    { s: 'storage', k: 'videomode', t: 'u8', v: '2' },
  ],
  'espectrum/ESPectrum.1.4.11': [
    { s: 'storage', k: 'CenterH', t: 'i8', v: '-2' },
    { s: 'storage', k: 'arch', t: 'str', v: '128K' },
    { s: 'storage', k: 'scanlines', t: 'u8', v: '1' },
    { s: 'storage', k: 'videomode', t: 'u8', v: '2' },
  ],
  'espectrum/ESPectrum.1.5.rc6': [{ s: 'espectrum', k: 'btKbdMAC', t: 'blob', v: '6 bytes, sha256 a1b2c3d4e5f6' }],
};
let nvsUndo = null;
// the same settings as the files a backup takes: the whole partition, in the flash and in the copy of each version
const NVS_SIZE = 217088;
const nvsRaw = new Map([
  ['flash', Buffer.alloc(NVS_SIZE, 0xff).fill(1, 0, 64)],
  ['espectrum/ESPectrum.1.4.11', Buffer.alloc(NVS_SIZE, 0xff).fill(2, 0, 64)],
  ['espectrum/ESPectrum.1.5.rc6', Buffer.alloc(NVS_SIZE, 0xff).fill(3, 0, 64)],
]);
const restoring = new Map(); // what a restore has sent, until it is applied
let restoreSent = 0;

const pieces = new Map(); // files that come in pieces: address without at= -> what came
const server = http.createServer(function answer(req, res) {
  const u = new URL(req.url, 'http://x'),
    q = k => u.searchParams.get(k) || '';
  // a file in pieces: answered one by one, and attended as one request with the last
  if (req.method === 'POST' && u.searchParams.has('total')) {
    const at = Number(q('at')),
      key = u.href.replace(/&at=\d+/, ''),
      parts = [];
    req.on('data', d => parts.push(d));
    req.on('end', () => {
      const before = at ? pieces.get(key) : Buffer.alloc(0);
      pieces.delete(key);
      if (!before || before.length !== at) return json(res, 400, { error: 'net' });
      const all = Buffer.concat([before, ...parts]);
      if (all.length < Number(q('total'))) {
        pieces.set(key, all);
        return json(res, 200, {});
      }
      const whole = require('stream').Readable.from(all.length ? [all] : []);
      whole.method = 'POST';
      whole.url = req.url.replace(/&at=\d+&total=\d+/, '');
      whole.headers = req.headers;
      answer(whole, res);
    });
    return;
  }
  // the new name of a file comes in the body
  if ((u.pathname === '/api/rename' || q('op') === 'rename') && req.to === undefined) {
    const parts = [];
    req.on('data', d => parts.push(d));
    req.on('end', () => {
      req.to = Buffer.concat(parts).toString();
      answer(req, res);
    });
    return;
  }
  if (Date.now() < down) return req.socket.destroy();
  if (u.pathname === '/') {
    res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' });
    return res.end(page);
  }
  if (u.pathname === '/api/info')
    return json(res, 200, {
      version,
      board: 'TTGO VGA32',
      psram: 4096,
      network: { ap: false, ssid: 'Home', rssi: -54 },
      loaded,
      shots: shots.length,
      lang: settings.language,
      free: 7.1e9,
      total: 7.9e9,
      emulators: [
        { key: 'espectrum', title: 'ESPectrum' },
        { key: 'cpcesp', title: 'CPCESP' },
        { key: 'mspx', title: 'MSPX' },
        { key: 'coco', title: 'CoCo', extra: true },
      ],
    });
  if (u.pathname === '/api/list')
    return json(
      res,
      200,
      [...files]
        .filter(([p]) => p.startsWith(q('emu') + '/'))
        .sort()
        .map(([p, [size, time, what]]) =>
          zips.has(p)
            ? {
                path: p,
                size,
                time,
                entries: zips.get(p).map(([name, size, ok, w]) => ({ name, size, ok, id: w.v && idOf(p, name), ...w })),
              }
            : { path: p, size, time, id: idOf(p), ...what, loaded: idOf(p) === loaded, hidden: hidden.has(idOf(p)) },
        ),
    );
  // the last fault of the loader (faultlog.h), deleted from the page
  if (u.pathname === '/api/fault') {
    if (req.method === 'POST' && q('op') === 'clear') fault = null;
    return json(res, 200, { fault });
  }
  if (u.pathname === '/api/stats')
    // the diagnosis panel: memory, load of the cores, the stacks closest to their end
    return json(res, 200, {
      ram: 114688,
      ramLargest: 65536,
      ramMin: 100352,
      psram: true,
      ps: 4089446,
      psLargest: 4063232,
      cpu: [12, 34],
      mhz: 240,
      levels: [0, 0, 1],
      stacks: [
        { name: 'httpd', free: 900 },
        { name: 'main', free: 2150 },
      ],
    });
  if (u.pathname === '/api/db') return json(res, 200, db);
  if (u.pathname === '/api/nvs') {
    const from = q('from');
    if (!from && req.method === 'GET')
      return json(res, 200, [
        { id: 'flash', loaded },
        { id: 'espectrum/ESPectrum.1.4.11', prev: true },
        { id: 'espectrum/ESPectrum.1.5.rc6', prev: false },
      ]);
    if (from === 'flash' && q('raw') === '1') {
      res.writeHead(200, { 'Content-Type': 'application/octet-stream' });
      return res.end(nvsRaw.get('flash'));
    }
    // a backup restored: kept apart, checked whole, then applied
    if (req.method === 'POST' && ['begin', 'put', 'apply'].includes(q('op'))) {
      const parts = [];
      req.on('data', c => parts.push(c));
      req.on('end', () => {
        const body = Buffer.concat(parts);
        if (q('op') === 'begin') {
          restoring.clear();
        } else if (q('op') === 'put') {
          ++restoreSent;
          const whole = Buffer.concat([+q('at') ? restoring.get(from) : Buffer.alloc(0), body]);
          restoring.set(from, whole);
          if (whole.length < +q('total')) return json(res, 200, {});
          if (from !== 'ini' && whole.length !== NVS_SIZE) return json(res, 422, { error: 'restore' });
          if (zlib.crc32(whole).toString(16).padStart(8, '0') !== q('crc')) return json(res, 422, { error: 'crc_net' });
        } else {
          const ids = body.toString().split('\n').filter(Boolean);
          if (!ids.every(id => restoring.has(id))) return json(res, 409, { error: 'restore' });
          if (q('check') !== '1')
            for (const id of ids) {
              if (id === 'ini') card.set('loader.ini', restoring.get(id));
              else nvsRaw.set(id === loaded ? 'flash' : id, restoring.get(id));
              restoring.delete(id);
            }
        }
        json(res, 200, {});
      });
      return;
    }
    if (!NVS[from]) return json(res, 404, { error: 'missing' });
    if (req.method === 'POST') {
      // the editor: op=save with the changes in the body, written at once (all sources alike here)
      if (q('op') === 'undo') {
        if (!nvsUndo) return json(res, 409, { error: 'nvsundo' });
        NVS.flash = nvsUndo;
        nvsUndo = null;
        return json(res, 200, {});
      }
      const parts = [];
      req.on('data', c => parts.push(c));
      req.on('end', () => {
        if (from === 'flash') nvsUndo = NVS[from].map(x => ({ ...x }));
        for (const line of Buffer.concat(parts).toString().split('\n').filter(Boolean)) {
          const [op, s, k, type, v] = line.split('\t');
          NVS[from] = NVS[from].filter(x => x.s !== s || x.k !== k);
          if (op === 'set') NVS[from].push({ s, k, t: type, v });
        }
        NVS[from].sort((a, b) => (a.s + a.k).localeCompare(b.s + b.k));
        json(res, 200, {});
      });
      return;
    }
    return json(res, 200, { undo: from === 'flash' && !!nvsUndo, settings: NVS[from] });
  }
  if (u.pathname === '/api/logo') {
    const key = q('emu');
    if (!EMU.includes(key)) return json(res, 400, { error: 'path' });
    if (req.method === 'GET') {
      const data = logos.get(key) || builtInLogo(key);
      res.writeHead(200, {
        'Content-Type': 'application/octet-stream',
        'X-Logo': logos.has(key) ? 'card' : 'built-in',
      });
      return res.end(data);
    }
    if (q('op') === 'delete') return logos.delete(key) ? json(res, 200, {}) : json(res, 404, { error: 'missing' });
    const parts = [];
    req.on('data', c => parts.push(c));
    return req.on('end', () => {
      const b = Buffer.concat(parts);
      if (!logoOk(b)) return json(res, 400, { error: 'logo' });
      logos.set(key, b);
      json(res, 200, {});
    });
  }
  if (u.pathname === '/api/roms') {
    if (req.method === 'GET') return json(res, 200, roms);
    const s = roms.find(s => s.slot === q('slot')),
      at = q('path'),
      fits = n => (s.whole ? n === s.max || n === s.max / 2 : n > 0 && n <= s.max);
    if (!s) return json(res, 400, { error: 'path' });
    if (q('op') === 'delete') Object.assign(s, { name: '', size: 0, joined: false });
    else if (q('op') === 'choose') {
      if (!card.get(at)) return json(res, 404, { error: 'missing' });
      if (!fits(card.get(at).length)) return json(res, 422, { error: 'romsize' });
      // a half is completed with the 48 BASIC of an ESPectrum of the card
      const joined = s.whole && card.get(at).length < s.max;
      if (joined && at.includes('no basic')) return json(res, 422, { error: 'rombasic' });
      Object.assign(s, { name: at.split('/').pop(), size: joined ? s.max : card.get(at).length, joined });
    } else {
      const parts = [];
      req.on('data', c => parts.push(c));
      return req.on('end', () => {
        const b = Buffer.concat(parts);
        if (!fits(b.length)) return json(res, 422, { error: 'romsize' });
        if (zlib.crc32(b).toString(16).padStart(8, '0') !== q('crc')) return json(res, 422, { error: 'crc_net' });
        Object.assign(s, { name: at, size: s.whole ? s.max : b.length, joined: s.whole && b.length < s.max });
        json(res, 200, {});
      });
    }
    return json(res, 200, {});
  }
  if (u.pathname === '/api/sd') {
    const op = q('op'),
      at = q('path');
    if (req.method === 'GET' && op === 'list') {
      const dir = q('dir');
      if (dir && card.get(dir) !== null) return json(res, 404, { error: 'missing' });
      const out = [...card]
        .filter(([k]) => parentOf(k) === dir && k !== dir)
        .map(([k, v]) => ({
          name: k.split('/').pop(),
          ...(v === null ? { dir: true, size: 0 } : { size: v.length }),
          time: 1765000000,
        }))
        .sort((a, b) => (a.dir ? 0 : 1) - (b.dir ? 0 : 1) || a.name.toLowerCase().localeCompare(b.name.toLowerCase()));
      return json(res, 200, out);
    }
    if (req.method === 'GET' && op === 'get') {
      const copy = /^\.loader\/settings\/(.+)\/nvs\.bin$/.exec(at);
      if (copy && nvsRaw.has(copy[1])) return res.end(nvsRaw.get(copy[1]));
      if (!card.get(at)) return json(res, 404, { error: 'missing' });
      res.writeHead(200, { 'Content-Disposition': `attachment; filename="${at.split('/').pop()}"` });
      return res.end(partOf(card.get(at), q));
    }
    if (cardRo(at) || (op === 'rename' && cardRo(req.to))) return json(res, 400, { error: 'readonly' });
    if (op === 'upload') {
      const parts = [];
      req.on('data', d => parts.push(d));
      req.on('end', () => {
        if (card.has(at) && q('replace') !== '1') return json(res, 409, { error: 'exists' });
        const b = Buffer.concat(parts);
        if (zlib.crc32(b).toString(16).padStart(8, '0') !== q('crc')) return json(res, 422, { error: 'crc_net' });
        for (let d = parentOf(at); d; d = parentOf(d)) if (!card.has(d)) card.set(d, null);
        card.set(at, b);
        json(res, 200, {});
      });
      return;
    }
    if (op === 'mkdir') {
      if (card.has(at)) return json(res, 409, { error: 'exists' });
      card.set(at, null);
      return json(res, 200, {});
    }
    if (op === 'delete') {
      if (!card.has(at)) return json(res, 404, { error: 'missing' });
      for (const k of [...card.keys()]) if (k === at || k.startsWith(at + '/')) card.delete(k);
      return json(res, 200, {});
    }
    if (op === 'rename') {
      const to = req.to;
      if (!card.has(at)) return json(res, 404, { error: 'missing' });
      if (card.has(to)) return json(res, 409, { error: 'exists' });
      for (const k of [...card.keys()])
        if (k === at || k.startsWith(at + '/')) {
          card.set(to + k.slice(at.length), card.get(k));
          card.delete(k);
        }
      for (let d = parentOf(to); d; d = parentOf(d)) if (!card.has(d)) card.set(d, null);
      return json(res, 200, {});
    }
    return json(res, 400, { error: 'path' });
  }
  if (u.pathname === '/api/log' && req.method === 'GET') {
    res.writeHead(200, { 'Content-Type': 'text/plain' });
    return res.end(
      logCleared ? '' : '     913 ms  version 1.0.0, autoboot 3 s, video 1, try -1\n    2310 ms  boot keys: none\n',
    );
  }
  if (u.pathname === '/api/log' && req.method === 'POST') {
    logCleared = true;
    return json(res, 200, {});
  }
  if (u.pathname === '/api/slots') {
    if (req.method === 'POST') {
      if (![1, 2].includes(slots[q('slot')][1])) return json(res, 409, { error: 'slot' });
      slots[q('slot')] = [slots[q('slot')][0], 0, ''];
    }
    return json(
      res,
      200,
      slots.map(([kb, use, id], n) => ({ n, name: String(n), size: kb * 1024, use, id })),
    );
  }
  if (u.pathname === '/api/boot') {
    bootSlot = q('slot');
    // the menu flashes it after a restart; then=flash comes back to the WiFi mode with it loaded
    if (!files.has(q('path'))) return json(res, 404, { error: 'missing' });
    const id = idOf(q('path'), q('entry'));
    json(res, 200, { id, version: id.split('/')[1] });
    if (q('then') === 'boot') {
      booted = id;
      down = Date.now() + 3600000;
      return;
    }
    down = Date.now() + 3000;
    setTimeout(() => {
      loaded = id;
    }, 3000);
    return;
  }
  if (u.pathname === '/api/settings') {
    if (req.method === 'POST')
      for (const [k, v] of u.searchParams)
        if (/^key_[1-9]$/.test(k)) settings.keys[k[4] - 1] = v;
        else if (/^preset_[1-9]$/.test(k)) settings.key_presets[k[7] - 1] = v;
        else if (FOLDER_KEYS.includes(k)) settings.folders[FOLDER_KEYS.indexOf(k)] = v;
        else if (/^video_(espectrum|cpcesp|mspx)$/.test(k)) settings.video_own[k.slice(6)] = v;
        else if (k in settings)
          settings[k] = k === 'ftp_password' ? (v ? 1 : 0) : /^(language|theme|menu|ftp_user)$/.test(k) ? v : Number(v);
    return json(res, 200, settings);
  }
  if (u.pathname === '/api/presets') {
    const emu = q('emu'),
      parts = [];
    if (req.method === 'GET')
      return json(res, 200, { text: presetFiles.get(emu) || '', max: 8192, space: presetSpace(emu, q('v') || '') });
    req.on('data', d => parts.push(d));
    req.on('end', () => {
      const text = Buffer.concat(parts).toString();
      if (text && !/^(\[\d+\.\d+\] [^\n]+\n(set\t[^\n]*\n)+)+$/.test(text)) return json(res, 422, { error: 'preset' });
      if (text) presetFiles.set(emu, text);
      else presetFiles.delete(emu);
      json(res, 200, {});
    });
    return;
  }
  if (u.pathname === '/api/shots') {
    if (!q('name'))
      return json(
        res,
        200,
        shots.map(name => ({ name, size: 230454, time: 1765000000 })),
      );
    if (!shots.includes(q('name'))) return json(res, 404, { error: 'missing' });
    if (req.method === 'POST') {
      shots = shots.filter(s => s !== q('name'));
      return json(res, 200, {});
    }
    res.writeHead(200, { 'Content-Type': 'image/bmp' });
    return res.end(bmp());
  }
  const entry = q('entry');
  if (entry && u.pathname === '/api/download') {
    const data = entryData(entry),
      packed = zlib.deflateRawSync(data);
    res.writeHead(200, {
      'X-Zip-Method': '8',
      'X-Zip-Size': String(data.length),
      'X-Zip-Crc': zlib.crc32(data).toString(16).padStart(8, '0'),
    });
    return res.end(packed);
  }
  if (entry && (u.pathname === '/api/delete' || u.pathname === '/api/rename')) {
    const list = zips.get(q('path')),
      i = list ? list.findIndex(e => e[0] === entry) : -1;
    if (i < 0) return json(res, 404, { error: 'missing' });
    if (u.pathname === '/api/delete') list.splice(i, 1);
    else if (list.some(e => e[0] === req.to)) return json(res, 422, { error: 'zipedit' });
    else list[i][0] = req.to;
    if (!list.length) {
      zips.delete(q('path'));
      files.delete(q('path'));
    }
    return json(res, 200, {});
  }
  if (u.pathname === '/api/upload') {
    const p = q('path'),
      parts = [];
    req.on('data', d => parts.push(d));
    req.on('end', () => {
      const b = Buffer.concat(parts);
      if (!valid(p) || !/\.(bin|upg|zip)$/i.test(p)) return json(res, 400, { error: 'path' });
      if (files.has(p) && q('replace') !== '1') return json(res, 409, { error: 'exists' });
      if (/\.(bin|upg)$/i.test(p) && b[0] !== 0xe9) return json(res, 422, { error: 'content' });
      if (q('crc') && zlib.crc32(b).toString(16).padStart(8, '0') !== q('crc'))
        return json(res, 422, { error: 'crc_net' });
      const known = db.find(d => d[0] === sha(b));
      files.set(p, [
        b.length,
        Number(q('mtime')),
        known ? { v: known[2], stage: 4, check: 3, origin: known[4] } : { check: 1 },
      ]);
      json(res, 200, {});
    });
    return;
  }
  if (u.pathname === '/api/system') {
    const parts = [];
    req.on('data', d => parts.push(d));
    req.on('end', () => {
      const b = Buffer.concat(parts),
        text = (from, n) =>
          b
            .subarray(from, from + n)
            .toString()
            .replace(/\0.*$/s, '');
      const project = text(80, 32),
        v = text(48, 32);
      // the menu installs it after a restart and comes back to the WiFi mode with the new version
      if (project !== 'emu-loader-esp32') return json(res, 422, { error: 'project' });
      json(res, 200, { kind: 'loader', version: v });
      down = Date.now() + 3000;
      setTimeout(() => {
        version = v;
      }, 3000);
    });
    return;
  }
  if (u.pathname === '/api/github/scan') {
    // POST starts a search that takes two more questions (GET), with its steps
    if (req.method === 'POST') {
      scanning = 2;
      scanned = true;
    }
    const running = req.method === 'GET' ? scanning > 0 && scanning-- > 0 : q('start') === '1';
    const steps = [
      { what: 'clock', repo: 'pool.ntp.org', state: 'done', bytes: 0, offers: 0, fresh: 0 },
      { what: 'loader', repo: 'bmo00/emu-loader-esp32', state: 'done', bytes: 21000, offers: 2, fresh: 2 },
      {
        what: 'espectrum',
        repo: 'EremusOne/ESPectrum',
        state: running ? 'working' : 'done',
        bytes: 46000,
        offers: 2,
        fresh: 1,
      },
      {
        what: 'espectrum',
        repo: 'https://example.com/firmware/espectrum/manifest.json',
        state: running ? 'waiting' : 'done',
        bytes: 300,
        offers: 1,
        fresh: 1,
      },
      {
        what: 'cpcesp',
        repo: 'EremusOne/CPCESP',
        state: running ? 'waiting' : 'done',
        bytes: 0,
        offers: 2,
        fresh: 1,
      },
    ];
    if (limited) steps.filter(s => !s.repo.includes('.')).forEach(s => Object.assign(s, { state: 'failed', limited }));
    return json(res, 200, {
      running,
      wait: limited ? 43 : 0,
      fresh: offers.filter(o => o.state === 'new').length,
      offers: scanned ? offers.filter(o => !limited || o.web) : [],
      errors: limited ? ['search_limit'] : [],
      steps,
    });
  }
  if (u.pathname === '/api/github/get') {
    const o = offers[Number(q('id'))];
    if (!o) return json(res, 404, { error: 'missing' });
    if (o.target === 'loader') {
      o.state = 'installed';
      json(res, 200, { done: 'update' });
      down = Date.now() + 3000;
      setTimeout(() => {
        version = o.version;
      }, 3000);
      return;
    }
    o.state = 'on_card';
    files.set(o.target + '/' + o.asset, [o.size, 1767000000, { v: o.version, stage: 4, check: 3, origin: 1 }]);
    return json(res, 200, { done: 'saved' });
  }
  if (u.pathname === '/api/hide') {
    q('hide') === '0' ? hidden.delete(q('id')) : hidden.add(q('id'));
    return json(res, 200, {});
  }
  if (u.pathname === '/api/delete')
    return files.delete(q('path')) ? json(res, 200, {}) : json(res, 404, { error: 'missing' });
  if (u.pathname === '/api/rename') {
    const from = q('path'),
      to = req.to;
    if (!valid(to)) return json(res, 400, { error: 'path' });
    if (files.has(to)) return json(res, 409, { error: 'exists' });
    files.set(to, files.get(from));
    files.delete(from);
    return json(res, 200, {});
  }
  json(res, 404, { error: 'missing' });
});

(async () => {
  await new Promise(r => server.listen(0, r));
  const url = `http://127.0.0.1:${server.address().port}/`;
  const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'web-preview-'));
  const put = (name, data) => {
    const f = path.join(tmp, name);
    fs.writeFileSync(f, data);
    return f;
  };
  const good = put('ESPectrum.1.5.bin', knownZx),
    cpc = put('CPCESP.0.90.pr9.bin', knownCpc);
  const mine = put('mine.bin', unknownImg),
    bad = put('notes.bin', 'hello');
  // app images: header, app description with version and project name
  const appImage = (project, v) => {
    const b = Buffer.alloc(4096);
    b[0] = 0xe9;
    b.writeUInt32LE(0xabcd5432, 32);
    b.write(v, 48);
    b.write(project, 80);
    return b;
  };
  // a new loader, and an image of something else
  const newLoader = put(`loader-${NEXT}.bin`, appImage('emu-loader-esp32', `${NEXT}`));
  const other = put(`network-${NEXT}.bin`, appImage('loader-network', `${NEXT}`));
  fs.mkdirSync(path.join(ROOT, 'out/preview'), { recursive: true });
  const browser = await chromium.launch();
  const p = await browser.newPage({ viewport: { width: 1000, height: 780 }, deviceScaleFactor: 2 });
  const errors = [];
  p.on('pageerror', e => {
    errors.push(e.message);
    if (process.env.DEBUG) console.log('pageerror', e.message);
  });
  p.on('dialog', d => {
    errors.push('native dialog: ' + d.message());
    d.dismiss();
  });
  const check = (ok, what) => {
    console.log((ok ? 'ok   ' : 'FAIL ') + what);
    if (!ok) process.exitCode = 1;
  };
  const paths = () => p.$$eval('#files .path', t => t.map(x => x.textContent));
  const shows = text =>
    p.waitForFunction(n => [...document.querySelectorAll('#files .path')].some(t => t.textContent === n), text);
  const gone = text =>
    p.waitForFunction(n => ![...document.querySelectorAll('#files .path')].some(t => t.textContent === n), text);
  // clicks go by selector, which waits for the element: the page draws its lists again after each
  // change, and a handle taken before that is of an element no longer there
  const rowSel = text => `#files .item:has(.path:text-is("${text}"))`;
  const row = text => p.$(rowSel(text));
  // answers the dialog of the page: fields filled in order, then yes or no
  const answer = async (yes, ...fields) => {
    await p.waitForSelector('#dlg[open]');
    const question = await p.textContent('#dq');
    const inputs = await p.$$('#dfields input, #dfields select');
    for (let i = 0; i < fields.length; i++)
      if (fields[i] !== null)
        await ((await inputs[i].evaluate(e => e.tagName)) === 'SELECT'
          ? inputs[i].selectOption(fields[i])
          : inputs[i].fill(fields[i]));
    await p.click(yes ? '#dyes' : '#dno');
    await p.waitForSelector('#dlg[open]', { state: 'detached' });
    return question;
  };
  const tab = n => p.click(`#tabs button:nth-child(${n})`);
  // a part of a tab, by its place in the second row; an emulator, by its place in the list
  const part = (of, n) => p.click(`#parts_${of} button:nth-child(${n})`);
  const emulator = n => p.selectOption('#emu', { index: n - 1 });
  const toastText = () => p.$$eval('.toast', t => t.map(x => x.textContent).join(' | '));

  await p.goto(url);
  await p.waitForSelector('#files .item');
  await p.waitForSelector('#faultnote:not([hidden])');
  check(true, 'a line at the top when the loader stopped after a fault');
  check((await paths()).includes('Betas/ESPectrum.1.5.rc6.bin'), 'list with folders');
  check(
    (await p.$eval('#files .item:first-child .v', e => e.textContent)) === '1.5.rc6',
    'newest version first, by the version the board knows',
  );
  check(
    !!(await p.$('#files .item:has(.path:text-is("Stable/ESPectrum.1.4.11.bin")) .loaded')),
    'the loaded version is marked',
  );
  check(
    !!(await p.$('#files .item:has(.path:text-is("Beta/firmware-1.5pr2-1.5pr3.upg")) .cyan')),
    'an update file says what it updates',
  );
  check(!!(await p.$('#files svg.px title')), 'origin marks');
  check(
    (await p.textContent('#status')).includes('Home') && (await p.textContent('#status')).includes('TTGO VGA32'),
    'status of the board',
  );

  // uploads: recognised before sending
  await p.setInputFiles('#pick', [good]);
  await shows('ESPectrum.1.5.bin');
  check(true, 'a known image is recognised and sent at once');
  await p.setInputFiles('#pick', [mine]);
  await p.waitForSelector('#queue .q button');
  check((await p.textContent('#queue')).length > 0, 'an unknown image waits for a decision');
  await p.click('#queue .q button.main');
  await shows('mine.bin');
  check(true, 'an unknown image sent when asked');
  await p.setInputFiles('#pick', [bad]);
  await p.click('#queue .q button.main');
  await p.waitForSelector('#queue .q .bad');
  check(true, 'a file that is not an image is refused by the board and said so');
  await p.evaluate(() => {
    document.getElementById('queue').textContent = '';
  });
  await p.setInputFiles('#pick', [cpc]);
  await p.waitForSelector('#queue .q button');
  check((await p.textContent('#queue')).includes('CPCESP'), 'an image of another emulator is told');
  await p.click('#queue .q button.main');
  await p.waitForFunction(() => document.getElementById('queue').childElementCount === 0);
  check([...files.keys()].includes('cpcesp/CPCESP.0.90.pr9.bin'), 'sent to its own emulator');
  await p.setInputFiles('#pick', [good]);
  check((await answer(true)).includes('ESPectrum.1.5.bin'), 'replacing asked in a dialog of the page');
  await p.waitForFunction(() => document.getElementById('queue').childElementCount === 0);
  check((await toastText()).length > 0, 'saved, said in a message');

  // rename and delete from the menu of a row, with the dialogs of the page
  await p.click(`${rowSel('Stable/ESPectrum.1.4.11.bin')} .menu > button`);
  await p.click(`${rowSel('Stable/ESPectrum.1.4.11.bin')} .pop .act-ren`);
  await answer(true, 'ESPectrum.1.4.11.bin', 'Betas');
  await shows('Betas/ESPectrum.1.4.11.bin');
  check(true, 'moved to another folder');
  await p.click(`${rowSel('mine.bin')} .menu > button`);
  await p.click(`${rowSel('mine.bin')} .pop .act-erase`);
  check((await answer(true)).includes('mine'), 'deleting asked');
  await gone('mine.bin');
  check(true, 'deleted');
  // a version out of the menu of the board, and back in it
  const hideRow = rowSel('Betas/ESPectrum.1.4.11.bin');
  await p.click(`${hideRow} .menu > button`);
  await p.click(`${hideRow} .pop .act-hide`);
  await p.waitForSelector(`${hideRow}.hid .is-hidden`);
  check(hidden.size === 1, 'a version hidden in the menu of the board, shown in grey');
  await p.click(`${hideRow} .menu > button`);
  await p.click(`${hideRow} .pop .act-hide`);
  await p.waitForSelector(`${hideRow}:not(.hid)`);
  check(hidden.size === 0, 'and shown in it again');
  await p.fill('#search', '1.5');
  check(
    (await paths()).every(x => x.includes('1.5')),
    'search',
  );
  await p.fill('#search', '');
  await p.dispatchEvent('#search', 'input');

  // a version of the card flashed from the page, staying in the WiFi mode
  const isLoaded = name =>
    p.evaluate(
      n =>
        [...document.querySelectorAll('#files .item')].some(
          i => i.querySelector('.path') && i.querySelector('.path').textContent === n && i.querySelector('.loaded'),
        ),
      name,
    );
  await p.click(`${rowSel('Betas/ESPectrum.1.5.rc6.bin')} .menu > button`);
  await p.click(`${rowSel('Betas/ESPectrum.1.5.rc6.bin')} .pop .act-flash`);
  await p.selectOption('#dfields select', '4');
  await answer(true);
  await p.waitForFunction(
    n =>
      [...document.querySelectorAll('#files .item')].some(
        i => i.querySelector('.path') && i.querySelector('.path').textContent === n && i.querySelector('.loaded'),
      ),
    'Betas/ESPectrum.1.5.rc6.bin',
    { timeout: 40000 },
  );
  check(
    loaded === 'espectrum/ESPectrum.1.5.rc6' && (await isLoaded('Betas/ESPectrum.1.5.rc6.bin')),
    'flashed from the page, back in the WiFi mode with it loaded',
  );
  check(!(await p.isVisible('#banner')), 'no banner once it is back');
  check(bootSlot === '4', 'flashed in the slot chosen');

  // the board, and the versions that do not run on it
  check((await p.textContent('#fitbox')).includes('PSRAM'), 'what the board has');
  check((await p.$$('#fitbox .item')).length === 0, 'only the versions with something to say of the board');
  // on an ESPectrum without PSRAM, with a version of each kind
  await p.evaluate(() => {
    const keep = [files, last];
    last = { ...last, board: 'ESPectrum', psram: 0, zx: true };
    files = [
      ['1.4.11', 0],
      ['1.4.15', 0],
      ['1.0rc1', 1],
      ['1.5', 2],
      ['1.5.rc6', 2],
      ['1.3', 3],
      ['1.6', -1],
    ].map(([v, fit]) => ({ path: 'espectrum/' + v + '.bin', v, fit }));
    fitDraw();
    [files, last] = keep;
  });
  check((await p.$$('#fitbox .item')).length === 3, 'the versions that do not run there, and why');
  await p.locator('#fitbox').screenshot({ path: path.join(ROOT, `out/preview/web-fits-${lang}.png`) });
  await p.evaluate(() => fitDraw());
  await emulator(4);
  await p.waitForFunction(() => document.querySelectorAll('#fitbox p.hint').length === 2);
  check(true, 'an extra emulator has no integrations, said there');
  await emulator(1);
  await p.waitForFunction(() => document.querySelectorAll('#fitbox p.hint').length === 1);
  // the slots: what each one has, and one emptied
  await tab(4);
  await part('loader', 3);
  await p.waitForSelector('#slots .item');
  check((await p.$$('#slots .item')).length === 8, 'a row for each slot');
  check((await p.$$('#slots .slot-empty')).length === 3, 'the loader cannot be emptied');
  await p.locator('#l_slots').screenshot({ path: path.join(ROOT, `out/preview/web-slots-${lang}.png`) });
  await p.click('#slots .item:nth-child(3) .slot-empty');
  await p.waitForFunction(() => document.querySelectorAll('#slots .slot-empty').length === 2);
  check(slots[2][1] === 0, 'a slot emptied');
  await part('loader', 1);
  await tab(1);

  // logo of the emulator: an image of the computer fitted and saved, then removed
  await part('emus', 4);
  await p.waitForFunction(() => document.getElementById('logoset').textContent);
  check(!(await p.isVisible('#logodel')), 'the logo built in cannot be removed');
  await p.setInputFiles('#logopick', [path.join(ROOT, 'docs/images/menu.png')]);
  await p.waitForSelector('#logodel:not([hidden])');
  const lg = logos.get('espectrum');
  check(
    !!lg &&
      logoOk(lg) &&
      lg.readUInt16LE(4) <= 92 &&
      lg.readUInt16LE(6) <= 28 &&
      (lg.readUInt16LE(4) === 92 || lg.readUInt16LE(6) === 28),
    'an image fitted in 92x28 and saved as a logo',
  );
  await p.click('#logodel');
  await p.waitForSelector('#logodel', { state: 'hidden' });
  check(!logos.has('espectrum'), 'logo removed');

  // custom ROMs: sent, chosen on the card (one of another size cannot be), removed; only of ESPectrum
  await part('emus', 3);
  await p.waitForSelector('#roms .item');
  check((await p.$$('#roms .item')).length === 3, 'a line for each place of a ROM');
  const romFile = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'rom-')), 'Gosh Wonderful.rom');
  fs.writeFileSync(romFile, Buffer.alloc(16384, 3));
  const [chooser] = await Promise.all([p.waitForEvent('filechooser'), p.click('#roms .item:nth-child(1) .rom-up')]);
  await chooser.setFiles([romFile]);
  await p.waitForSelector('#roms .item:nth-child(1) .rom-del');
  fs.rmSync(path.dirname(romFile), { recursive: true });
  check(roms[0].name === 'Gosh Wonderful.rom', 'a ROM sent');
  await p.click('#roms .item:nth-child(2) .rom-card');
  await p.click('#rompick button.name:has-text("Games")');
  await p.click('#rompick button.name:has-text("ROMs")');
  await p.waitForSelector('#rompick button.name:has-text("128")');
  check(await p.isDisabled('#rompick button.name:has-text("Diagnostics")'), 'a ROM of another size cannot be chosen');
  check(!(await p.textContent('#rompick')).includes('notes'), 'only folders and .rom files');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-roms-${lang}.png`), fullPage: true, style: CLEAN });
  await p.click('#rompick button.name:has-text("128")');
  await p.waitForSelector('#roms .item:nth-child(2) .rom-del');
  check(roms[1].name === '128 Spanish.rom', 'a ROM of the card chosen');
  const pick128 = async name => {
    await p.click('#roms .item:nth-child(2) .rom-card');
    await p.click(`#rompick button.name:has-text("${name}")`);
  };
  await pick128('no basic');
  await p.waitForSelector('#toasts .bad:has-text("BASIC")');
  check(roms[1].name === '128 Spanish.rom', 'a ROM that cannot be completed leaves the one there');
  await pick128('Derby');
  await p.waitForFunction(() =>
    document.querySelector('#roms .item:nth-child(2)').innerText.includes('16 KB + BASIC 48'),
  );
  check(roms[1].joined, 'a 128K ROM of 16 KB, completed with the 48 BASIC');
  await p.click('#roms .item:nth-child(1) .rom-del');
  await p.waitForSelector('#roms .item:nth-child(1) .rom-del', { state: 'detached' });
  check(!roms[0].name && roms[1].name, 'a ROM removed');
  await emulator(2);
  check(
    (await p.$$('#parts_emus button')).length === 3 && (await p.isHidden('#e_roms')),
    'no custom ROMs in another emulator',
  );
  await emulator(1);
  await p.waitForFunction(() => document.querySelectorAll('#parts_emus button').length === 4);
  await p.waitForSelector('#files .item');

  // picture: a transfer in progress
  await p.evaluate(() => {
    const row = document.createElement('div');
    row.className = 'q';
    row.innerHTML =
      '<div>ESPectrum.1.5.rc7.bin — <span class="ok">ESPectrum 1.5.rc7</span></div><progress max="1" value="0.4"></progress><div class="count">620 KB / 1.5 MB · 124 KB/s</div>';
    document.getElementById('queue').append(row);
  });
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-${lang}.png`), fullPage: true, style: CLEAN });
  await p.evaluate(() => {
    document.getElementById('queue').textContent = '';
  });

  // entries of a zip
  await emulator(2);
  await p.waitForSelector('#files .item.zip');
  check(true, 'emulators');
  await p.click('#files .item.zip:has-text("all.zip") button.v');
  await shows('Prereleases/CPCESP.0.90.pr4.bin');
  check(true, 'zip opened as a subtree');
  const [dl] = await Promise.all([
    p.waitForEvent('download'),
    p.click(`${rowSel('Prereleases/CPCESP.0.90.pr5.bin')} .acts > button`),
  ]);
  const got = fs.readFileSync(await dl.path());
  check(
    dl.suggestedFilename() === 'CPCESP.0.90.pr5.bin' && got.equals(entryData('Prereleases/CPCESP.0.90.pr5.bin')),
    'entry downloaded, decompressed and checked by the page',
  );
  await p.click(`${rowSel('Prereleases/CPCESP.0.90.pr4.bin')} .menu > button`);
  await p.click(`${rowSel('Prereleases/CPCESP.0.90.pr4.bin')} .pop .act-ren`);
  await answer(true, 'Old/CPCESP.0.90.pr4.bin');
  await shows('Old/CPCESP.0.90.pr4.bin');
  check(true, 'entry renamed');
  await p.click(`${rowSel('readme.txt')} .menu > button`);
  await p.click(`${rowSel('readme.txt')} .pop .act-erase`);
  await answer(true);
  await gone('readme.txt');
  check(true, 'entry deleted');
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-zip-${lang}.png`), style: CLEAN });
  await emulator(1);

  // the explorer of the card
  await tab(2);
  await p.waitForSelector('#sdlist .item');
  const names = () => p.$$eval('#sdlist .item .what', w => w.map(x => x.textContent));
  check((await names()).join('|') === '.loader|.mspx|Games|loader.ini', 'the card, folders first');
  check(
    (await p.textContent('#sdlist .item:has-text(".loader")')).includes(await p.evaluate(() => T.readonly[lang])),
    'the files of the loader, read only',
  );
  await p.click('#sdlist button.name:text-is("Games")');
  await p.waitForSelector('#sdlist .item:has-text("Manic Miner.tap")');
  check((await p.textContent('#crumbs')).includes('Games'), 'into a folder, with its path');
  const fmt = name =>
    p.$eval(`#sdlist .item:has-text("${name}")`, i => (i.querySelector('.fmt') || { textContent: '' }).textContent);
  check(
    (await fmt('Manic Miner.tap')).includes('ESPectrum') &&
      (await fmt('Head over Heels.dsk')).includes('CPCESP') &&
      (await fmt('Head over Heels.dsk')).includes('ESPectrum 1.5+') &&
      (await fmt('notes.txt')) === '',
    'the emulators that read each file',
  );
  await p.click('#t_formats');
  await p.waitForSelector('#fmtable table');
  check((await p.$$('#fmtable tr')).length > 10, 'table of the files each emulator reads');
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-formats-${lang}.png`), fullPage: true });
  await p.click('#t_formats');
  await p.click('#sdnew');
  await answer(true, 'Spectrum');
  await p.waitForSelector('#sdlist button.name:text-is("Spectrum")');
  check(card.get('Games/Spectrum') === null, 'folder made');
  await p.click('#sdlist button.name:text-is("Spectrum")');
  await p.waitForSelector('#sdlist .hint');
  await p.setInputFiles('#sdpick', [mine, bad]);
  await p.waitForSelector('#sdlist .item:has-text("notes.bin")');
  check(
    card.has('Games/Spectrum/mine.bin') && card.get('Games/Spectrum/notes.bin').toString() === 'hello',
    'any file uploaded where the explorer is',
  );
  await p.click('#sdlist .item:has-text("notes.bin") .menu > button');
  await p.click('#sdlist .item:has-text("notes.bin") .pop .act-ren');
  await answer(true, 'readme.txt');
  await p.waitForSelector('#sdlist .item:has-text("readme.txt")');
  check(card.has('Games/Spectrum/readme.txt'), 'renamed in its folder');
  // a name as long as the card takes, with an accent apart from its letter as macOS gives it
  const long = 'Compilacio\u0301n_de_juegos_'.repeat(9);
  await p.click('#sdlist .item:has-text("mine.bin") .menu > button');
  await p.click('#sdlist .item:has-text("mine.bin") .pop .act-ren');
  await answer(true, long);
  const joined = long.normalize('NFC');
  await p.waitForSelector(`#sdlist .item:has-text("${joined}")`);
  check(card.has('Games/Spectrum/' + joined), 'a long name, its accents with their letters');
  const wide = p.viewportSize();
  await p.setViewportSize({ width: 390, height: 844 });
  check(await p.evaluate(() => document.documentElement.scrollWidth <= 392), 'a long name fits on a phone');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-long-${lang}.png`) });
  await p.setViewportSize(wide);
  await p.click(`#sdlist .item:has-text("${joined}") .menu > button`);
  await p.click(`#sdlist .item:has-text("${joined}") .pop .act-ren`);
  await answer(true, 'mine.bin');
  await p.waitForSelector('#sdlist .item:has-text("mine.bin")');
  await p.click('#sdlist .item:has-text("readme.txt") .menu > button');
  await p.click('#sdlist .item:has-text("readme.txt") .pop .act-ren');
  await answer(true, 'Docs/readme.txt');
  await p.waitForFunction(
    () => ![...document.querySelectorAll('#sdlist .item')].some(i => i.textContent.includes('readme.txt')),
  );
  check(card.has('Docs/readme.txt'), 'moved by a path from the root');
  const [got2] = await Promise.all([p.waitForEvent('download'), p.click('#sdlist .item:has-text("mine.bin") a')]);
  check(fs.readFileSync(await got2.path()).equals(unknownImg), 'a file downloaded');
  await p.click('#crumbs button:nth-child(3)');
  await p.waitForSelector('#sdlist .item:has-text("Manic Miner.tap")');
  await p.click('#sdlist .item:has(button.name:text-is("Spectrum")) .menu > button');
  await p.click('#sdlist .item:has(button.name:text-is("Spectrum")) .pop .act-erase');
  check((await answer(true)).includes('Spectrum'), 'deleting a folder asked');
  await p.waitForFunction(
    () => ![...document.querySelectorAll('#sdlist button.name')].some(b => b.textContent === 'Spectrum'),
  );
  check(![...card.keys()].some(k => k.startsWith('Games/Spectrum')), 'folder deleted with what it held');
  await p.click('#crumbs button:first-child');
  await p.click('#sdlist button.name:text-is(".loader")');
  await p.waitForSelector('#sdlist .item:has-text("firmwares")');
  check((await p.isDisabled('#sdup')) && (await p.isDisabled('#sdnew')), 'nothing changed inside /.loader');
  await p.click('#crumbs button:first-child');
  await p.waitForSelector('#sdlist .item:has-text("Games")');
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-sd-${lang}.png`), fullPage: true, style: CLEAN });

  // games sent each one to the folder of its emulator: a list first, nothing sent until it is confirmed
  const game = (name, size, head = '') => ({
    name,
    mimeType: 'application/octet-stream',
    buffer: Buffer.concat([Buffer.from(head, 'latin1'), Buffer.alloc(size)]).subarray(0, Math.max(size, head.length)),
  });
  // a zip with one stored entry of nothing
  const zipOf = inside => {
    const n = Buffer.from(inside),
      local = Buffer.alloc(30),
      dir = Buffer.alloc(46),
      end = Buffer.alloc(22);
    local.writeUInt32LE(0x04034b50, 0);
    local.writeUInt16LE(n.length, 26);
    dir.writeUInt32LE(0x02014b50, 0);
    dir.writeUInt16LE(n.length, 28);
    end.writeUInt32LE(0x06054b50, 0);
    end.writeUInt16LE(1, 8);
    end.writeUInt16LE(1, 10);
    end.writeUInt32LE(46 + n.length, 12);
    end.writeUInt32LE(30 + n.length, 16);
    return Buffer.concat([local, n, dir, n, end]);
  };
  const sgTo = name => p.$eval(`#sglist .sg:has-text("${name}") select`, e => e.selectedOptions[0].textContent);
  const sgOn = name => p.isChecked(`#sglist .sg:has-text("${name}") input`);
  const cardBefore = card.size;
  await p.setInputFiles('#sgpick', [
    game('Jet Set Willy.tap', 3000),
    game('zx.sna', 49179),
    game('cpc.sna', 65792, 'MV - SNA'),
    game('one.dsk', 2000),
    game('two.dsk', 2000),
    game('cart.rom', 16384, 'AB'),
    game('48.rom', 16384),
    game('odd one.rom', 5000),
    game('todo.md', 10),
    { name: 'tapes.zip', mimeType: 'application/zip', buffer: zipOf('side a.tzx') },
  ]);
  await p.waitForSelector('#sglist .sg:has-text("tapes.zip")');
  check(card.size === cardBefore, 'games listed, nothing sent yet');
  check(
    (await sgTo('Jet Set Willy.tap')).endsWith('/SPECTRUM') &&
      (await sgTo('zx.sna')).startsWith('ESPectrum') &&
      (await sgTo('cpc.sna')).endsWith('/CPC') &&
      (await sgTo('tapes.zip')).endsWith('/SPECTRUM'),
    'each game with its emulator, a snapshot and a zip by what they have inside',
  );
  check(
    (await sgTo('cart.rom')).endsWith('/MSX') && (await sgTo('48.rom')).endsWith('/SPECTRUM/ROMS'),
    'a .rom proposed as an MSX cartridge or as a ROM of the Spectrum',
  );
  check(
    !(await sgOn('one.dsk')) && !(await sgOn('odd one.rom')) && !(await sgOn('todo.md')) && (await sgOn('zx.sna')),
    'what has to be asked or nobody reads is not ticked',
  );
  check((await p.$$('#sglist .sg:has-text("todo.md") .hint')).length === 1, 'a file nobody reads is told');
  await p.selectOption('#sglist .sg:has-text("one.dsk") select', '1');
  check((await sgOn('two.dsk')) && (await sgTo('two.dsk')).endsWith('/CPC'), 'a disk asked once for all of them');
  await p.click('#t_sgfolders');
  await p.fill('#sgdir2', '../x');
  check(await p.isDisabled('#sgsend'), 'a folder that cannot be is not taken');
  await p.fill('#sgdir2', 'Carts/MSX');
  check((await sgTo('cart.rom')).endsWith('/Carts/MSX'), 'a folder changed in the list');
  const narrow = p.viewportSize();
  await p.setViewportSize({ width: 390, height: 844 });
  check(await p.evaluate(() => document.documentElement.scrollWidth <= 392), 'the list of games fits on a phone');
  await p.locator('#sgbox').screenshot({ path: path.join(ROOT, `out/preview/web-games-${lang}.png`), style: CLEAN });
  await p.setViewportSize(narrow);
  await p.click('#sgsend');
  await p.waitForSelector('#sglist .sg:has-text("48.rom") .hint');
  await p.waitForSelector('#sgcancel:enabled');
  check(
    card.has('SPECTRUM/Jet Set Willy.tap') &&
      card.has('SPECTRUM/zx.sna') &&
      card.has('SPECTRUM/tapes.zip') &&
      card.has('CPC/cpc.sna') &&
      card.has('CPC/one.dsk') &&
      card.has('CPC/two.dsk') &&
      card.has('Carts/MSX/cart.rom') &&
      card.has('SPECTRUM/ROMS/48.rom'),
    'each game sent to its folder',
  );
  check(![...card.keys()].some(k => /todo\.md|odd one\.rom/.test(k)), 'what was not ticked is not sent');
  check(settings.folders[2] === 'Carts/MSX' && settings.folders[0] === 'SPECTRUM', 'the folder changed is kept');
  await p.waitForSelector('#sdlist button.name:text-is("SPECTRUM")');
  await p.click('#sgcancel');
  check(await p.isHidden('#sgbox'), 'the list closed');
  // a file that is there: asked, for one or for all
  await p.setInputFiles('#sgpick', [game('Jet Set Willy.tap', 4000), game('zx.sna', 49179, 'x'), game('new.tap', 10)]);
  await p.waitForSelector('#sglist .sg:has-text("new.tap")');
  await p.click('#sgsend');
  await p.click('#sglist .sg:has-text("Jet Set Willy.tap") .row button:nth-child(3)');
  await p.click('#sglist .sg:has-text("zx.sna") .row button:nth-child(2)');
  await p.waitForSelector('#sglist .sg:has-text("new.tap") .hint');
  await p.waitForSelector('#sgcancel:enabled');
  check(
    card.get('SPECTRUM/Jet Set Willy.tap').length === 3000 && card.get('SPECTRUM/zx.sna')[0] === 120,
    'a game that is there: skipped or replaced as it is answered',
  );
  check(card.has('SPECTRUM/new.tap'), 'the rest go on');
  await p.click('#sgcancel');
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });

  // versions on GitHub: search, by what they are for, get one, get all the new ones
  await tab(3);
  limited = true;
  await p.click('#vscan');
  await p.waitForSelector('#vlist .offer');
  check(
    (await p.textContent('#vstate')).includes('43') && (await p.$$('#vlist .offer')).length === 1,
    'the limit of GitHub with its minutes, and what the web installers gave',
  );
  limited = false;
  await p.click('#vscan');
  await p.waitForSelector('#vlist .offer:has-text("CPCESP")');
  await p.waitForSelector('#vlist .offer');
  check(
    (await p.$$eval('#vlist h4', h => h.map(x => x.firstChild.textContent.trim()))).join('|') ===
      'Loader|ESPectrum|ESPectrum|CPCESP',
    'versions grouped by what they are for and where they come from',
  );
  check((await p.textContent('#tabs')).includes('4'), 'news counted on the tab');
  const web = await p.$('#vlist .offer:has-text("ESPectrum.1.5.bin")');
  check(
    (await p.textContent('#vlist')).includes('example.com') &&
      !(await web.$('a')) &&
      !(await web.textContent()).includes('0 B'),
    'a version from a web installer: its site, no notes, no size',
  );
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-versions-${lang}.png`), fullPage: true, style: CLEAN });
  // a version the board cannot run (it needs PSRAM): in red, and asked before it is downloaded
  const unfit = await p.$('#vlist .offer:has-text("CPCESP.0.84.1.bin")');
  check(
    !!(await unfit.$('.v.fit-no')) && !!(await unfit.$('.st.fit-no')),
    'a version that does not suit the board is red',
  );
  await p.click('#vlist .offer:has-text("CPCESP.0.84.1.bin") button');
  await p.waitForSelector('#dlg[open]');
  check(/PSRAM/.test(await p.textContent('#dsub')), 'it says why before downloading it');
  await p.click('#dyes');
  await p.waitForFunction(() => document.querySelectorAll('.toast').length > 0);
  check(offers[5].state === 'on_card' && files.has('cpcesp/CPCESP.0.84.1.bin'), 'emulator version saved to its folder');
  // by selector: the list is drawn again after the download before, and a handle of it would be stale
  await p.click('#vlist .offer:has-text("ESPectrum.1.4.15.bin") button');
  await p.waitForFunction(() =>
    /ESPectrum.1.4.15/.test([...document.querySelectorAll('.toast')].map(t => t.textContent).join()),
  );
  check(offers[1].state === 'on_card', 'another one');

  // the loader tab: its settings first, then the other parts
  await tab(4);
  await p.waitForSelector('#settings .set');
  check(await p.isHidden('#l_diag'), 'the board tab opens on its settings');
  if (lang !== 'en')
    check(
      !(await p.textContent('#set_autoboot')).includes('off') && (await p.$$('#settings .setsec')).length === 7,
      'settings in seven sections, values in the language of the page',
    );
  await p.evaluate(() => {
    document.getElementById('toasts').textContent = '';
    // a setting the documentation does not show
    document.getElementById('set_easter_eggs').closest('.set').hidden = true;
  });
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-loader-${lang}.png`), fullPage: true, style: CLEAN });
  await p.evaluate(() => {
    document.getElementById('set_easter_eggs').closest('.set').hidden = false;
  });
  // the user and the password of FTP: typed, kept, and the password never comes back
  for (const [id, value] of [
    ['ftp_user', 'nano'],
    ['ftp_password', 'a b&c'],
  ]) {
    await p.fill('#set_' + id, value);
    await p.press('#set_' + id, 'Tab');
    await p.waitForFunction(() => document.querySelector('.toast'));
    await p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  }
  check(settings.ftp_user === 'nano' && settings.ftp_password === 1, 'user and password of FTP saved');
  await tab(3);
  await tab(4);
  await p.waitForFunction(() => document.getElementById('set_ftp_password')?.value === '********');
  check(
    await p.$eval('#set_wifi_start', i => i.disabled && !i.checked),
    'no WiFi behind the menu on a board that cannot, even if loader.ini has it',
  );
  // the number keys: what each one has, one that is gone, and another chosen
  await part('loader', 2);
  await p.waitForFunction(() => document.querySelectorAll('#numbers select').length === 14);
  const shown = await p.$$eval('#numbers .number', rows =>
    rows.map(r => [...r.querySelectorAll('select')].map(s => s.selectedOptions[0].textContent).join(' ')),
  );
  check(shown[0] === 'ESPectrum 1.4.11' && shown[1] === 'CPCESP 1.0', 'the version of a number, also in a zip');
  check(shown[2].endsWith(': MSPX'), 'the first numbers with nothing are of the emulators built in');
  check(shown[5] && !shown[5].includes(':') && shown[5] === shown[8], 'the others are not assigned');
  check((await p.$$('#numbers select.bad')).length === 1 && shown[3] === 'ESPectrum 1.4.pr6', 'a version that is gone');
  check(shown[4].startsWith('MSPX ') && settings.keys[4] === 'mspx', 'an emulator alone, written by hand');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-numbers-${lang}.png`), fullPage: true, style: CLEAN });
  // the preset a number starts with: one of the release line of its version
  await p.selectOption('#numbers .number:nth-child(5) select:nth-of-type(3)', 'MSX2 turbo');
  await p.waitForFunction(() => document.getElementById('toasts').textContent.length > 0);
  check(
    settings.key_presets[4] === 'MSX2 turbo' && settings.keys[4] === 'mspx',
    'a preset next to the version of a number',
  );
  await p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  await p.selectOption('#numbers .number:nth-child(3) select', 'cpcesp');
  await p.waitForFunction(() => document.querySelectorAll('#numbers .number:nth-child(3) select').length === 2);
  check(/^cpcesp\/./.test(settings.keys[2]), 'an emulator chosen: its newest version');
  await p.selectOption('#numbers .number:nth-child(4) select:nth-of-type(2)', 'espectrum/ESPectrum.1.5.rc6');
  await p.waitForFunction(() => !document.querySelector('#numbers select.bad'));
  check(settings.keys[3] === 'espectrum/ESPectrum.1.5.rc6', 'another version chosen');
  await p.selectOption('#numbers .number:nth-child(1) select', '');
  await p.waitForFunction(() => document.querySelectorAll('#numbers .number:nth-child(1) select').length === 1);
  check(settings.keys[0] === '', 'a number left without anything');
  await p.selectOption('#numbers .number:nth-child(1) select', 'coco');
  await p.waitForFunction(() => !document.querySelector('#numbers .number:nth-child(1) select').disabled);
  check(settings.keys[0] === '', 'nothing saved for an emulator without versions');
  await p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  await part('loader', 1);

  // settings of the emulators, in the tab of the emulators
  await tab(1);
  await part('emus', 2);
  // the video mode of its own of the emulator, kept as soon as it is chosen
  const vownOf = await p.$eval('#emu', e => e.value);
  await p.waitForSelector('#vownrow:not([hidden])');
  await p.selectOption('#vown', 'crt384');
  await p.waitForFunction(() => document.getElementById('toasts').textContent.length > 0);
  check(settings.video_own[vownOf] === 'crt384', 'a video mode of its own for the emulator');
  await p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  await p.selectOption('#vown', '');
  await p.waitForFunction(() => document.getElementById('toasts').textContent.length > 0);
  check(settings.video_own[vownOf] === '' && (await p.$eval('#vown', e => e.value)) === '', 'and as the menu again');
  await p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  await p.waitForFunction(() => document.getElementById('nvsb').options.length > 2);
  // presets: one made with the form of the model, kept in the file of its emulator
  const quiet = () => p.evaluate(() => (document.getElementById('toasts').textContent = ''));
  const said = () => p.waitForFunction(() => document.getElementById('toasts').textContent.length > 0);
  const TAB = String.fromCharCode(9);
  const lines128 = space =>
    [
      ['arch', '128K'],
      ['pref_arch', '128K'],
      ['romSet', '+2es'],
      ['pref_romSet_128', '+2es'],
    ]
      .map(([k, v]) => ['set', space, k, 'str', v].join(TAB) + '\n')
      .join('');
  check((await p.$$('#prelist .pre')).length === 0, 'an emulator without presets says so');
  await p.click('#prenew');
  await p.waitForSelector('#prename');
  check((await p.$eval('#preline', e => e.value)) === '1.5', 'a new preset is for the line of the newest version');
  await p.selectOption('#premodel', '128K');
  await p.waitForFunction(() => document.querySelectorAll('#preout table tr').length === 6);
  await p.selectOption('#premodel + select', '+2es');
  await p.fill('#prename', 'bad]name');
  await p.click('#preout .nvsbar .main');
  await said();
  check(!presetFiles.has('espectrum'), 'a name that cannot be one is refused');
  await quiet();
  await p.fill('#prename', 'Plus 2');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-presets-${lang}.png`), fullPage: true, style: CLEAN });
  await p.click('#preout .nvsbar .main');
  await said();
  check(presetFiles.get('espectrum') === '[1.5] Plus 2\n' + lines128('espectrum'), 'a preset made by the model');
  await quiet();
  // duplicated, taken to another line with a setting of a version more: its settings go where that line keeps them
  await p.click('#prelist .pre button:nth-of-type(2)');
  await p.waitForSelector('#prename');
  await p.selectOption('#preline', '1.4');
  await p.fill('#prename', 'Plus 2');
  await p.selectOption('#preout .row:has(+ .pretake) select', 'espectrum/ESPectrum.1.4.11');
  await p.click('#preout .row:has(+ .pretake) button');
  await p.waitForSelector('.pretake input');
  await p.check('.pretake label:has-text("scanlines") input');
  await p.click('.pretake button');
  await p.click('#preout .nvsbar .main');
  await said();
  const two = '[1.4] Plus 2\n' + lines128('storage') + ['set', 'storage', 'scanlines', 'u8', '1'].join(TAB) + '\n';
  check(
    presetFiles.get('espectrum') === '[1.5] Plus 2\n' + lines128('espectrum') + two,
    'a copy for another line, with settings taken from a version',
  );
  await quiet();
  // renamed: the number that starts with it follows
  settings.keys[0] = 'espectrum/1.4.11';
  settings.key_presets[0] = 'Plus 2';
  await p.click('#prelist .pre:nth-child(2) button:nth-of-type(1)');
  await p.waitForSelector('#prename');
  await p.fill('#prename', 'Plus 2 ES');
  await p.click('#preout .nvsbar .main');
  await said();
  check(
    presetFiles.get('espectrum').includes('[1.4] Plus 2 ES\n') && settings.key_presets[0] === 'Plus 2 ES',
    'a preset renamed, and the number that starts with it',
  );
  await quiet();
  await p.click('#prelist .pre:nth-child(2) button:nth-of-type(3)');
  await answer(true);
  await said();
  check(
    presetFiles.get('espectrum') === '[1.5] Plus 2\n' + lines128('espectrum') && settings.key_presets[0] === '',
    'a preset deleted, and the number left without it',
  );
  await quiet();
  await p.click('#prelist .pre button:nth-of-type(3)');
  await answer(true);
  await said();
  check(!presetFiles.has('espectrum'), 'the last one deleted: no file left');
  await quiet();
  await p.click('#nvsshow');
  await p.waitForSelector('#nvsout table');
  check((await p.$$('#nvsout tr')).length === 5, 'settings of the emulator loaded, and a row for a new key');
  // the editor: a value out of its range cannot be saved; a right one, a deletion and a new key can
  const fields = await p.$$('#nvsout tr:not(.new) td input, #nvsout tr:not(.new) td select');
  await fields[2].fill('300');
  check(await p.$eval('#nvsout .nvsbar .main', b => b.disabled), 'a value out of its range is not saved');
  await fields[2].fill('1');
  await p.click('#nvsout tr:nth-child(2) .icon');
  await p.fill('#nvsout tr.new td:nth-child(2) input', 'scanlines');
  await p.fill('#nvsout tr.new td:nth-child(4) input', '1');
  await p.click('#nvsout tr.new .icon');
  check((await p.textContent('#nvsout .nvsbar .main')).includes('3'), 'three changes to save');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-nvsedit-${lang}.png`), fullPage: true });
  await p.click('#nvsout .nvsbar .main');
  await p.waitForFunction(() => {
    const s = document.getElementById('nvsout').textContent;
    return s.includes('scanlines') && !s.includes('CenterH');
  });
  check(true, 'the changes are saved');
  await p.click('#nvsout .nvsbar button:nth-child(3)');
  await p.waitForFunction(() => !document.getElementById('nvsout').textContent.includes('scanlines'));
  check(true, 'undo puts the settings back');
  await p.selectOption('#nvsb', 'espectrum/ESPectrum.1.4.11');
  await p.click('#nvscmp');
  await p.waitForSelector('#nvsout .added');
  const diff = await p.$$eval('#nvsout tr', rows => rows.map(r => r.className));
  check(
    diff.filter(c => c === 'changed').length === 1 && diff.filter(c => c === 'added').length === 1,
    'differences of two sources',
  );
  check((await p.textContent('#nvsout')).includes('2'), 'the settings that are the same are counted');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-nvs-${lang}.png`), fullPage: true, style: CLEAN });

  // the update part: a new version on GitHub
  await part('emus', 1);
  await tab(3);
  await part('news', 2);
  await p.waitForSelector('#sysnew button');
  check((await p.textContent('#sysnew')).includes(NEXT), 'new loader offered in its part of the news');
  check(
    (await p.textContent('#loadernotice')).includes(NEXT) && !(await p.$eval('#loadernotice', n => n.hidden)),
    'notice of the new loader at the top of the page',
  );
  await p.click('#sysnew button');
  await p.waitForFunction(v => document.getElementById('ver').textContent.includes(v), NEXT, { timeout: 30000 });
  await p.waitForFunction(() => document.querySelectorAll('#sysstate .ok').length === 3, null, { timeout: 30000 });
  check(version === NEXT, 'loader from GitHub: the page waits for the restart');
  version = CUR;

  // update of the loader with a file
  await p.setInputFiles('#syspick', bad);
  await p.waitForSelector('#sysstate.bad');
  check(true, 'other files refused before sending');
  await p.setInputFiles('#syspick', other);
  await p.waitForSelector('#sysstate.bad');
  check(true, 'an app that is not the loader refused before sending');
  await p.setInputFiles('#syspick', newLoader);
  const q = await answer(true);
  check(q.includes(CUR) && q.includes(NEXT), 'loader update asked with versions');
  await p.waitForFunction(() => document.querySelectorAll('#sysstate .ok').length === 3, null, { timeout: 30000 });
  check(true, 'the page waits for the restart');

  // settings, then the log and the screenshots of the diagnosis part
  await part('news', 1);
  await tab(4);
  await p.waitForSelector('#set_bluetooth');
  await p.uncheck('#set_bluetooth');
  await p.waitForFunction(() => document.querySelectorAll('.toast').length > 0);
  check(settings.bluetooth === 0, 'a setting saved');
  await p.selectOption('#set_autoboot', '10');
  await p.waitForFunction(() => true);
  await new Promise(r => setTimeout(r, 300));
  check(settings.autoboot === 10, 'a value saved');

  // the backup: a zip with loader.ini and the settings of each version, without the passwords
  await part('loader', 4);
  const [copy] = await Promise.all([p.waitForEvent('download'), p.click('#bkget')]);
  const zipPath = await copy.path(),
    zip = fs.readFileSync(zipPath);
  const inZip = name => {
    // the entries in order, deflated, each with its sizes in its header
    for (let at = 0; zip.readUInt32LE(at) === 0x04034b50;) {
      const size = zip.readUInt32LE(at + 18),
        nameLen = zip.readUInt16LE(at + 26),
        from = at + 30 + nameLen + zip.readUInt16LE(at + 28);
      if (zip.toString('utf8', at + 30, at + 30 + nameLen) === name)
        return zlib.inflateRawSync(zip.subarray(from, from + size));
      at = from + size;
    }
    return null;
  };
  const about = JSON.parse(inZip('backup.json'));
  check(
    about.format === 1 && about.board === 'TTGO VGA32' && about.files.length === 2 && zip.length < 4400,
    'a backup downloaded: what it is, and a version for each copy',
  );
  check(
    inZip('loader.ini').toString() === 'autoboot=3\nwifi_ssid=Home\nvideo=vga400_60\n',
    'loader.ini in it, without the passwords',
  );
  check(
    inZip('settings/espectrum/ESPectrum.1.5.rc6/nvs.bin').equals(nvsRaw.get('flash')) &&
      inZip('settings/espectrum/ESPectrum.1.4.11/nvs.bin').equals(nvsRaw.get('espectrum/ESPectrum.1.4.11')),
    'the settings of the version loaded come from the flash, the others from the card',
  );
  check(
    about.presets.join() === 'mspx' && inZip('presets/mspx.txt').toString() === presetFiles.get('mspx'),
    'the presets of each emulator in it',
  );
  // a copy that is cut changes nothing
  const cut = path.join(tmp, 'cut.zip');
  fs.writeFileSync(cut, zip.subarray(0, zip.length - 300));
  await p.setInputFiles('#bkpick', cut);
  await p.waitForSelector('#bkstate.bad');
  check((await p.isHidden('#bkbox')) && restoreSent === 0, 'a backup that is cut is refused, and nothing is sent');
  // restored on a board that has changed since: its network, its passwords and, if asked, its picture stay
  const before = [nvsRaw.get('flash'), nvsRaw.get('espectrum/ESPectrum.1.4.11')];
  nvsRaw.set('flash', Buffer.alloc(NVS_SIZE, 9));
  nvsRaw.set('espectrum/ESPectrum.1.4.11', Buffer.alloc(NVS_SIZE, 8));
  card.set('loader.ini', Buffer.from('autoboot=9\nwifi_ssid=Other\nwifi_password=second\nvideo=crt384\n'));
  const turbo = presetFiles.get('mspx');
  presetFiles.delete('mspx');
  await p.setInputFiles('#bkpick', zipPath);
  await p.waitForSelector('#bkbox:not([hidden])');
  check(
    (await p.textContent('#bkhas')).includes('ESPectrum.1.4.11') && !(await p.isChecked('#bkkeep')),
    'the page says what the backup has; the picture is not kept if it comes from the same board',
  );
  await p.check('#bkkeep');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-backup-${lang}.png`), fullPage: true, style: CLEAN });
  await p.click('#bkdo');
  await answer(true);
  await p.waitForSelector('#bkbox', { state: 'hidden' });
  check(
    nvsRaw.get('flash').equals(before[0]) && nvsRaw.get('espectrum/ESPectrum.1.4.11').equals(before[1]),
    'the settings of each version restored, those of the one loaded to the flash',
  );
  check(presetFiles.get('mspx') === turbo, 'and the presets');
  const ini = card.get('loader.ini').toString().split('\n');
  check(
    ini.includes('autoboot=3') &&
      ini.includes('wifi_ssid=Other') &&
      ini.includes('wifi_password=second') &&
      ini.includes('video=crt384') &&
      !ini.includes('video=vga400_60') &&
      !ini.includes('wifi_ssid=Home'),
    'loader.ini restored, with the network, the passwords and the picture of this board',
  );
  await part('loader', 5);
  // the last fault: what a report needs, ready to copy, and where to report it
  await p.waitForSelector('#fault:not([hidden])');
  const report = await p.inputValue('#faulttext');
  check(
    report.includes('1.0.0 (ELF 0123456789abcdef)') &&
      report.includes('40081c65 40093739') &&
      report.includes('WiFi mode'),
    'the last fault, ready to copy',
  );
  check(
    (await p.getAttribute('#faultissue', 'href')).startsWith('https://github.com/bmo00/emu-loader-esp32/issues/new?') &&
      (await p.getAttribute('#faultdebug', 'href')).endsWith('/v1.0.0/debug-1.0.0.zip'),
    'reported on GitHub, with the debug files of its version',
  );
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-fault-${lang}.png`), fullPage: true });
  await p.click('#faultclear');
  await p.waitForSelector('#fault[hidden]', { state: 'attached' });
  check(fault === null && (await p.isHidden('#faultnote')), 'the fault deleted');
  await p.waitForFunction(() => document.getElementById('logbox').value.includes('version 1.0.0'));
  await p.waitForFunction(() => document.getElementById('stats').textContent.includes('112K/64K'));
  check(
    (await p.textContent('#stats')).includes('httpd') && (await p.$$('#stats .warn')).length === 1,
    'diagnosis panel live, the stack that runs short in amber',
  );
  check(true, 'the log in its box');
  // the screenshots, with the card
  await tab(2);
  await part('sd', 2);
  await p.waitForSelector('#shots figure');
  check((await p.$$('#shots figure')).length === 2, 'screenshots listed');
  check(
    (await p.$$('#shots figure a[download]')).length === 2 && !(await p.$('#shots figure > a')),
    'a download link by each screenshot, the picture is not one',
  );
  await p.click('#shots figure img');
  await p.waitForSelector('#shotview[open]');
  check((await p.$eval('#shotimg', i => i.getBoundingClientRect().width)) > 400, 'a screenshot opens enlarged');
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-shot-${lang}.png`) });
  await p.click('#shotclose');
  await p.waitForSelector('#shotview:not([open])', { state: 'attached' });
  await p.click('#shots figure button');
  await answer(true);
  await p.waitForFunction(() => document.querySelectorAll('#shots figure').length === 1);
  check(shots.length === 1, 'screenshot deleted');
  await part('sd', 1);
  await tab(4);
  await p.click('#logclear');
  await answer(true);
  for (let i = 0; i < 50 && !logCleared; i++) await new Promise(r => setTimeout(r, 100));
  check(logCleared, 'log cleared');
  await p.waitForFunction(() => !document.getElementById('logbox').value.includes('version 1.0.0'));
  check(true, 'the box shows the log cleared');

  // the same on a phone: nothing wider than the screen
  await tab(1);
  await p.waitForSelector('#files .item');
  await p.setViewportSize({ width: 390, height: 844 });
  check(await p.evaluate(() => document.documentElement.scrollWidth <= 392), 'no horizontal scroll on a phone');
  // as before the update of the loader tested above, which is what the documentation shows
  await p.evaluate(v => {
    document.getElementById('toasts').textContent = '';
    document.getElementById('ver').textContent = `v${v}`;
    document.getElementById('loadernotice').hidden = true;
  }, CUR);
  await p.screenshot({ path: path.join(ROOT, `out/preview/web-phone-${lang}.png`), fullPage: true });
  await p.setViewportSize({ width: 1000, height: 780 });

  // a version started from the page: the board leaves the WiFi mode, the page says so
  await p.click(`${rowSel('Betas/ESPectrum.1.4.11.bin')} .menu > button`);
  await p.click(`${rowSel('Betas/ESPectrum.1.4.11.bin')} .pop .act-boot`);
  await answer(true);
  await p.waitForSelector('#banner.on');
  check(
    booted === 'espectrum/ESPectrum.1.4.11' && (await p.textContent('#banner')).includes('1.4.11'),
    'booted from the page, said in the banner',
  );

  check(errors.length === 0, 'no script errors, no native dialogs ' + errors.join(' '));
  await browser.close();
  server.close();
  fs.rmSync(tmp, { recursive: true });
})().catch(e => {
  console.error(e.stack);
  process.exit(1);
});
