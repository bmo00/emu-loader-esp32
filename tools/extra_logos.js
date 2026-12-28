// Draws the logos of the extra emulators of docs/en/extra-emulators.md that publish none: a small
// drawing and the name, made for this project. Writes
// docs/extra-emulators/logos/<folder>.png (transparent, to upload from the web page or to give to
// tools/make_logo.py) and out/assets/<folder>.img, the same logo as the web page makes it, for
// tools/preview.js.
//   node tools/extra_logos.js
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');

const ROOT = path.join(__dirname, '..');
const DOCS = path.join(ROOT, 'docs', 'extra-emulators', 'logos');
const ASSETS = path.join(ROOT, 'out', 'assets');

// logos the emulators publish themselves: only for tools/preview.js, not copied to the docs (the
// page links to them)
const PUBLISHED = { especcy: 'https://raw.githubusercontent.com/SplinterGU/ESPeccy/master/logos/ESPeccy.png' };

// pieces of the drawings, on a grid of 92x28: a rectangle, a shape and the keys of a keyboard
const r = (x, y, w, h, c) => `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${c}"/>`;
const p = (d, c) => `<path d="${d}" fill="${c}"/>`;
const [W, G, D, K, CR, B] = ['#ffffff', '#aaaaaa', '#555555', '#000000', '#ffffaa', '#aa5500'];
const keys = (x, y, n, m, c, h = 2) => {
  let s = '';
  for (let j = 0; j < m; j++) for (let i = 0; i < n; i++) s += r(x + i * 3, y + j * 3, 2, h, c);
  return s;
};
const ball = () => {
  let s = '<clipPath id="b"><circle cx="13" cy="14" r="12"/></clipPath><g clip-path="url(#b)">' + r(0, 0, 28, 28, W);
  for (let j = 0; j < 6; j++) for (let i = 0; i < 6; i++) if ((i + j) % 2) s += r(-1 + i * 5, j * 5, 5, 5, '#ff0000');
  return s + '</g>';
};

// folder: the drawing at the left (28x28) and the name, in pieces of [text, colour]
const LOGOS = {
  coco: [
    r(0, 8, 28, 14, G) +
      r(0, 8, 28, 3, W) +
      r(18, 9, 2, 1, '#ff0000') +
      r(21, 9, 2, 1, '#00ff00') +
      r(24, 9, 2, 1, '#0000ff') +
      keys(2, 12, 8, 3, K) +
      r(0, 22, 28, 1, D),
    [['CoCo', '#00ff00']],
  ],
  appleii: [
    r(5, 1, 18, 13, CR) +
      r(7, 3, 14, 9, K) +
      r(9, 5, 2, 1, '#00ff00') +
      r(9, 5, 1, 5, '#00ff00') +
      r(9, 9, 2, 1, '#00ff00') +
      r(13, 5, 4, 5, '#00ff00') +
      r(1, 15, 26, 5, CR) +
      p('M1 20H27L28 26H0Z', CR) +
      keys(3, 21, 8, 1, B) +
      keys(4, 24, 7, 1, B, 1) +
      r(3, 16, 7, 1, '#00aa00'),
    [
      ['Apple', W],
      ['][', '#00ff00'],
    ],
  ],
  pcxt: [
    r(5, 1, 18, 13, G) +
      r(7, 3, 14, 9, K) +
      r(8, 4, 6, 1, '#55ffff') +
      r(8, 6, 9, 1, '#ff55ff') +
      r(8, 8, 4, 1, W) +
      r(0, 15, 28, 8, G) +
      r(14, 17, 12, 4, K) +
      r(15, 18, 10, 1, D) +
      r(2, 17, 5, 2, '#5555ff') +
      r(1, 24, 26, 3, W) +
      r(2, 25, 24, 1, D),
    [
      ['PC', '#55ffff'],
      ['/XT', '#ff55ff'],
    ],
  ],
  macplus: [
    r(4, 1, 20, 24, CR) +
      r(6, 3, 16, 12, D) +
      r(7, 4, 14, 10, W) +
      r(11, 6, 1, 3, K) +
      r(16, 6, 1, 3, K) +
      r(11, 11, 6, 1, K) +
      r(10, 10, 1, 1, K) +
      r(17, 10, 1, 1, K) +
      r(14, 19, 8, 1, K) +
      r(6, 18, 2, 2, '#00aaff') +
      r(5, 25, 18, 2, G),
    [
      ['Mac', W],
      ['Plus', G],
    ],
  ],
  mc1000: [
    p('M2 7H26L28 21H0Z', W) + r(3, 8, 22, 2, '#5555ff') + keys(3, 12, 8, 3, D) + r(0, 21, 28, 1, G),
    [
      ['MC', '#ffff55'],
      ['1000', '#55aaff'],
    ],
  ],
  'esp32-c64-fabgl2': [
    p('M2 8Q2 6 4 6H24Q26 6 26 8L28 22H0Z', CR) +
      p('M2 8Q2 6 4 6H24Q26 6 26 8L26 10H2Z', B) +
      r(4, 7, 2, 2, '#ff0000') +
      r(6, 7, 2, 2, '#ffaa00') +
      r(8, 7, 2, 2, '#ffff00') +
      r(10, 7, 2, 2, '#00aa00') +
      r(12, 7, 2, 2, '#0055ff') +
      r(23, 7, 1, 1, '#ff0000') +
      keys(2, 12, 8, 3, B) +
      r(0, 22, 28, 1, D),
    [
      ['C', W],
      ['64', '#55aaff'],
    ],
  ],
  classic99: [
    r(0, 8, 28, 14, G) +
      r(1, 9, 26, 12, '#555555') +
      r(17, 9, 10, 5, K) +
      r(18, 10, 8, 3, D) +
      keys(2, 12, 5, 3, W) +
      keys(17, 15, 3, 2, W) +
      r(2, 10, 9, 1, '#ffaa00') +
      r(0, 22, 28, 1, W),
    [
      ['TI', W],
      ['99/4A', '#ffaa00'],
    ],
  ],
  amiga: [
    ball(),
    [
      ['Amiga', W],
      ['500', '#ff5500'],
    ],
  ],
  nes: [
    r(0, 7, 28, 15, G) +
      r(1, 9, 26, 10, K) +
      r(4, 11, 2, 6, G) +
      r(2, 13, 6, 2, G) +
      r(10, 13, 3, 1, G) +
      r(14, 13, 3, 1, G) +
      r(10, 16, 7, 1, D) +
      r(18, 13, 4, 4, '#ff0000') +
      r(23, 13, 4, 4, '#ff0000') +
      r(10, 10, 7, 1, '#aa0000'),
    [['NES', '#ff5555']],
  ],
  sms: [
    p('M3 8H25L28 21H0Z', D) +
      r(1, 17, 26, 1, '#ff0000') +
      r(5, 10, 18, 4, K) +
      r(6, 11, 16, 1, '#ff0000') +
      r(3, 19, 4, 2, K) +
      r(9, 19, 4, 2, K) +
      r(22, 15, 3, 1, W) +
      r(0, 21, 28, 1, G),
    [
      ['Master', '#ff5555'],
      ['System', W],
    ],
  ],
  'ttgo-vga32-atari800': [
    p('M2 5H26L28 22H0Z', CR) +
      r(4, 6, 20, 5, B) +
      r(6, 7, 16, 1, K) +
      r(6, 9, 16, 1, K) +
      keys(2, 13, 7, 3, K) +
      r(24, 12, 2, 2, '#ffaa00') +
      r(24, 15, 2, 2, '#ffaa00') +
      r(24, 18, 2, 2, '#ffaa00') +
      r(0, 22, 28, 1, B),
    [
      ['Atari', '#ff5500'],
      ['800', W],
    ],
  ],
  vectrex: [
    r(4, 0, 20, 28, D) +
      r(6, 2, 16, 18, K) +
      '<g fill="none" stroke="#55ffff" stroke-width="1"><path d="M14 6L18 15L14 13L10 15Z"/></g>' +
      r(8, 4, 1, 1, W) +
      r(19, 7, 1, 1, W) +
      r(8, 17, 1, 1, W) +
      r(19, 17, 1, 1, W) +
      r(5, 22, 18, 5, K) +
      r(7, 23, 3, 3, W) +
      r(13, 24, 2, 1, '#ff0000') +
      r(16, 24, 2, 1, '#ff0000') +
      r(19, 24, 2, 1, '#ff0000'),
    [['Vectrex', '#55ffff']],
  ],
  doom: [
    r(1, 3, 26, 20, D) +
      p('M3 5L11 11V17L3 21Z', B) +
      p('M25 5L17 11V17L25 21Z', B) +
      r(11, 11, 6, 6, K) +
      p('M3 5H25L17 11H11Z', G) +
      p('M3 21H25L17 17H11Z', CR) +
      r(13, 12, 2, 2, '#ff0000') +
      r(1, 24, 26, 2, G),
    [['Doom', '#ff5555']],
  ],
  msx: [
    r(0, 8, 28, 14, D) +
      r(1, 9, 26, 3, K) +
      r(20, 10, 5, 1, '#ff0000') +
      keys(2, 13, 6, 3, W) +
      r(21, 14, 5, 5, '#5555ff') +
      r(23, 13, 1, 7, '#5555ff') +
      r(0, 22, 28, 1, K),
    [['MSX', '#5555ff']],
  ],
  msx2: [
    r(0, 8, 28, 14, K) +
      r(1, 9, 26, 3, D) +
      r(20, 10, 5, 1, '#00ff00') +
      keys(2, 13, 6, 3, G) +
      r(21, 14, 5, 5, '#ff5555') +
      r(23, 13, 1, 7, '#ff5555') +
      r(0, 22, 28, 1, G),
    [
      ['MSX', '#ff5555'],
      ['2', W],
    ],
  ],
  markiii: [
    r(1, 9, 26, 13, W) +
      r(1, 9, 26, 3, '#5555ff') +
      r(9, 8, 10, 3, K) +
      r(3, 14, 9, 5, K) +
      r(16, 14, 3, 3, '#ffaa00') +
      r(21, 14, 3, 3, '#ffaa00') +
      r(0, 22, 28, 1, G),
    [
      ['Mark', W],
      ['III', '#5555ff'],
    ],
  ],
  megadrive: [
    p('M2 9H26L28 21H0Z', K) +
      p('M2 9H26L28 21H0Z', '#555555') +
      '<circle cx="11" cy="14" r="6" fill="#000000"/><circle cx="11" cy="14" r="4" fill="#555555"/>' +
      r(7, 13, 8, 2, K) +
      r(20, 12, 4, 2, '#ff0000') +
      r(20, 16, 4, 2, W) +
      r(0, 21, 28, 1, G),
    [
      ['Mega', W],
      ['Drive', '#ff5555'],
    ],
  ],
  pcengine: [
    r(5, 5, 18, 18, W) +
      r(5, 5, 18, 2, G) +
      r(9, 8, 10, 8, G) +
      r(10, 9, 8, 6, '#ff5500') +
      r(7, 18, 4, 2, K) +
      r(13, 18, 8, 1, D) +
      r(13, 20, 8, 1, D) +
      r(5, 22, 18, 1, G),
    [
      ['PC', W],
      ['Engine', '#ff5500'],
    ],
  ],
  pc88: [
    r(5, 1, 18, 12, CR) +
      r(7, 3, 14, 8, K) +
      r(8, 4, 8, 1, '#00ff00') +
      r(8, 6, 5, 1, '#00ff00') +
      r(1, 14, 26, 7, CR) +
      r(4, 16, 8, 1, K) +
      r(15, 16, 8, 1, K) +
      r(4, 18, 8, 1, K) +
      r(15, 18, 8, 1, K) +
      r(1, 23, 26, 4, G) +
      keys(3, 24, 8, 1, K),
    [['PC-88', '#00ff00']],
  ],
  x1: [
    r(5, 1, 18, 14, '#ff0000') +
      r(7, 3, 14, 9, K) +
      r(9, 5, 4, 2, '#55ffff') +
      r(13, 7, 4, 2, '#ffff55') +
      r(9, 9, 8, 1, '#00ff00') +
      r(1, 16, 26, 5, '#ff0000') +
      r(4, 18, 10, 1, K) +
      r(0, 23, 28, 4, G) +
      keys(2, 24, 9, 1, K),
    [
      ['Sharp', W],
      ['X1', '#ff5555'],
    ],
  ],
  x1turbo: [
    r(5, 1, 18, 14, D) +
      r(7, 3, 14, 9, K) +
      r(9, 5, 4, 2, '#55ffff') +
      r(13, 7, 4, 2, '#ffff55') +
      r(9, 9, 8, 1, '#00ff00') +
      r(1, 16, 26, 5, D) +
      r(3, 18, 9, 1, K) +
      r(15, 18, 9, 1, K) +
      r(0, 23, 28, 4, G) +
      keys(2, 24, 9, 1, K),
    [
      ['X1', W],
      ['turbo', '#ffaa00'],
    ],
  ],
  mz2500: [
    r(4, 1, 20, 13, G) +
      r(6, 3, 16, 9, K) +
      r(8, 5, 5, 3, '#ff55ff') +
      r(15, 5, 5, 3, '#55ffff') +
      r(8, 9, 12, 1, W) +
      r(0, 15, 28, 7, G) +
      r(3, 17, 10, 1, K) +
      r(15, 17, 10, 1, K) +
      r(3, 19, 10, 1, K) +
      r(2, 24, 24, 3, W) +
      keys(3, 25, 7, 1, D),
    [
      ['MZ', W],
      ['2500', '#55ffff'],
    ],
  ],
  // not an emulator: a dancing paper doll
  drespcast: [
    '<g stroke="#000000" stroke-width="1" paint-order="stroke"><circle cx="14" cy="5" r="4" fill="#ffffff"/>' +
      p('M11 9H17V18H11Z', W) +
      p('M11 9L3 3L1 5L11 14Z', W) +
      p('M17 9L25 13L27 10.5L17 7.5Z', W) +
      p('M11 17L5 26H9L14 19Z', W) +
      p('M17 17L25 21L23 24.5L13 19Z', W) +
      '</g>' +
      r(12, 4, 1, 1, K) +
      r(15, 4, 1, 1, K) +
      r(12, 6, 4, 1, '#ff5500'),
    [
      ['DrESP', W],
      ['cast', '#ff5500'],
    ],
  ],
};

// Two words go in two lines. The letters have a dark edge: they are read on a light page too.
function svg([icon, name]) {
  const two = name.length === 2 && name[0][0].length + name[1][0].length > 6;
  const text = (two ? name.map(x => [x]) : [name])
    .map((parts, i) => {
      const size = two ? 15 : 24;
      const y = two ? [12.5, 26][i] : 14 + size * 0.36;
      return (
        `<text x="32" y="${y}" font-family="DejaVu Sans Mono,monospace" font-weight="900" font-size="${size}" stroke="#000000" stroke-width="1" paint-order="stroke">` +
        parts.map(([t, c]) => `<tspan fill="${c}">${t}</tspan>`).join('') +
        '</text>'
      );
    })
    .join('');
  return `<svg xmlns="http://www.w3.org/2000/svg" width="368" height="112" viewBox="0 0 92 28" shape-rendering="crispEdges">${icon}${text}</svg>`;
}

// in the browser: each line of text as big as fits at the right of the drawing
function fit(source) {
  document.body.innerHTML = source;
  const texts = document.querySelectorAll('text');
  for (const t of texts) {
    let size = +t.getAttribute('font-size');
    while (t.getBBox().width > 58) t.setAttribute('font-size', (size -= 0.25));
    if (texts.length === 1) t.setAttribute('y', 14 + size * 0.36);
  }
  return document.body.innerHTML;
}

// in the browser: the PNG of the logo, and the logo of the menu as the web page makes it (without
// the transparent margins, fitted in 92x28, 2 bits per colour and alpha)
async function render(src) {
  const img = new Image();
  img.src = src;
  await img.decode();
  const c = document.createElement('canvas');
  c.width = img.width;
  c.height = img.height;
  let g = c.getContext('2d');
  g.drawImage(img, 0, 0);
  const png = c.toDataURL('image/png');
  const all = g.getImageData(0, 0, c.width, c.height).data;
  let x0 = c.width,
    y0 = c.height,
    x1 = -1,
    y1 = -1;
  for (let y = 0; y < c.height; y++)
    for (let x = 0; x < c.width; x++)
      if (all[(y * c.width + x) * 4 + 3] > 100) {
        x0 = Math.min(x0, x);
        x1 = Math.max(x1, x);
        y0 = Math.min(y0, y);
        y1 = Math.max(y1, y);
      }
  const sw = x1 - x0 + 1,
    sh = y1 - y0 + 1,
    k = Math.min(92 / sw, 28 / sh);
  const w = Math.max(1, Math.round(sw * k)),
    h = Math.max(1, Math.round(sh * k));
  const t = document.createElement('canvas');
  t.width = w;
  t.height = h;
  g = t.getContext('2d');
  g.imageSmoothingQuality = 'high';
  g.drawImage(c, x0, y0, sw, sh, 0, 0, w, h);
  const d = g.getImageData(0, 0, w, h).data,
    px = [];
  for (let i = 0; i < d.length; i += 4) {
    const a = d[i + 3] / 255,
      q = v => Math.round((v * a) / 85);
    px.push(a < 0.4 ? 0 : q(d[i]) | (q(d[i + 1]) << 2) | (q(d[i + 2]) << 4) | 0xc0);
  }
  return { png, w, h, px };
}

(async () => {
  fs.mkdirSync(DOCS, { recursive: true });
  fs.mkdirSync(ASSETS, { recursive: true });
  const browser = await chromium.launch();
  const page = await browser.newPage();
  for (const [key, url] of Object.entries(PUBLISHED)) {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`${url}: HTTP ${r.status}`);
    const src = 'data:image/png;base64,' + Buffer.from(await r.arrayBuffer()).toString('base64');
    const x = await page.evaluate(render, src);
    const head = Buffer.alloc(8);
    head.write('IMG1');
    head.writeUInt16LE(x.w, 4);
    head.writeUInt16LE(x.h, 6);
    fs.writeFileSync(path.join(ASSETS, `${key}.img`), Buffer.concat([head, Buffer.from(x.px)]));
    console.log(`${key}: ${x.w}x${x.h} (its own logo)`);
  }
  for (const [key, logo] of Object.entries(LOGOS)) {
    const src = 'data:image/svg+xml;base64,' + Buffer.from(await page.evaluate(fit, svg(logo))).toString('base64');
    const r = await page.evaluate(render, src);
    fs.writeFileSync(path.join(DOCS, `${key}.png`), Buffer.from(r.png.split(',')[1], 'base64'));
    const head = Buffer.alloc(8);
    head.write('IMG1');
    head.writeUInt16LE(r.w, 4);
    head.writeUInt16LE(r.h, 6);
    fs.writeFileSync(path.join(ASSETS, `${key}.img`), Buffer.concat([head, Buffer.from(r.px)]));
    console.log(`${key}: ${r.w}x${r.h}`);
  }
  await browser.close();
})().catch(e => {
  console.error(e.message);
  process.exit(1);
});
