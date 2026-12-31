// Renders the menu on the PC, using the real strings, artwork and FabGL fonts.
// It mirrors the layout of main/ui*.cpp; it is a simulation, not a hardware capture.
// Needs out/assets (make_assets.js and extra_logos.js) and components/fabgl. Output: out/preview/*.png
const fs = require('fs');
const path = require('path');
const { chromium } = require('playwright');
const ROOT = path.join(__dirname, '..');
const read = p => fs.readFileSync(path.join(ROOT, p));
// the version the screens show: version.txt, or PREVIEW_VERSION (README screenshots of a release)
const VERSION = process.env.PREVIEW_VERSION || read('version.txt').toString().trim();

const LANGS = ['en', 'es', 'pt', 'it', 'fr'];
const i18n = read('main/common/i18n.h').toString();
const names = i18n.match(/enum Str \{([\s\S]*?)S_COUNT/)[1].match(/S_\w+/g);
// a long text is in two pieces in the source (clang-format)
const joined = src => src.replace(/"\s*\n\s*"/g, '');
const texts = joined(read('main/common/i18n.cpp').toString());
const table = texts.slice(texts.indexOf('STRINGS['));
const rows = [...table.matchAll(/^\s*T\(((?:"[^"]*",?\s*)+)\),/gm)].map(m =>
  [...m[1].matchAll(/"([^"]*)"/g)].map(s => s[1]),
);
const STR = Object.fromEntries(names.map((n, i) => [n, rows[i]]));
// strings of the WiFi mode
const netI18n = read('main/net/net_i18n.h').toString();
const netNames = netI18n.match(/enum NStr \{([\s\S]*?)N_COUNT/)[1].match(/N_\w+/g);
const netTexts = joined(read('main/net/net_i18n.cpp').toString());
const netRows = [...netTexts.slice(netTexts.indexOf('NSTRINGS[')).matchAll(/^\s*T\(((?:"[^"]*",?\s*)+)\),/gm)].map(m =>
  [...m[1].matchAll(/"([^"]*)"/g)].map(s => s[1]),
);
netNames.forEach((n, i) => {
  STR[n] = netRows[i];
});

function font(name, w, h) {
  const src = read(`components/fabgl/src/fonts/${name}.h`).toString();
  const body = src.match(/_DATA\[\] = \{([\s\S]*?)\};/)[1].replace(/\/\/.*$/gm, '');
  return { w, h, data: body.match(/0x[0-9a-f]+/gi).map(Number) };
}
const BIG = font('font_8x13', 8, 13),
  SMALL = font('font_6x10', 6, 10);
function img(name) {
  const b = read(`out/assets/${name}.img`);
  return { w: b.readUInt16LE(4), h: b.readUInt16LE(6), data: b.subarray(8) };
}

// the parts of the screens in the colours of the theme (screen.h, Theme); set by setTheme
let BLACK, WHITE, GREY, DARK, CYAN, AMBER, DIM, SELTEXT, SELLINE, PANEL, BAR, BARLINE, T;
const RED = [255, 0, 0],
  YELLOW = [255, 255, 0],
  GREEN = [0, 255, 0],
  INK = [0, 0, 0],
  PURE_WHITE = [255, 255, 255],
  PURE_AMBER = [255, 170, 0],
  LGREEN = [85, 255, 85];
// as THEMES in main/screen/screen.cpp: bg, text, sub, sel, selText, selLine, accent, hi, line, bar, barLine, panel
const THEMES = {
  grafito: {
    c: [
      [0, 0, 0],
      [255, 255, 255],
      [170, 170, 170],
      [0, 85, 170],
      [255, 255, 255],
      [0, 255, 255],
      [0, 255, 255],
      [255, 170, 0],
      [85, 85, 85],
      [0, 0, 0],
      [85, 85, 85],
      [0, 0, 0],
    ],
  },
  noche: {
    c: [
      [0, 0, 85],
      [255, 255, 255],
      [170, 170, 255],
      [85, 0, 170],
      [255, 255, 255],
      [255, 85, 255],
      [255, 85, 255],
      [255, 255, 0],
      [85, 85, 170],
      [0, 0, 0],
      [85, 85, 255],
      [0, 0, 0],
    ],
  },
  grises: {
    grey: true,
    c: [
      [0, 0, 0],
      [255, 255, 255],
      [170, 170, 170],
      [85, 85, 85],
      [255, 255, 255],
      [255, 255, 255],
      [255, 255, 255],
      [255, 255, 255],
      [85, 85, 85],
      [0, 0, 0],
      [170, 170, 170],
      [0, 0, 0],
    ],
  },
  spectrum: {
    stripes: [
      [255, 0, 0],
      [255, 255, 0],
      [0, 255, 0],
      [0, 255, 255],
    ],
    diagonal: true,
    c: [
      [0, 0, 0],
      [255, 255, 255],
      [170, 170, 170],
      [0, 0, 170],
      [255, 255, 255],
      [255, 255, 255],
      [0, 255, 255],
      [255, 255, 0],
      [0, 0, 255],
      [0, 0, 0],
      [0, 0, 170],
      [0, 0, 0],
    ],
  },
  amstrad: {
    stripes: [
      [255, 0, 0],
      [0, 255, 0],
      [0, 85, 255],
    ],
    c: [
      [0, 0, 170],
      [255, 255, 0],
      [255, 255, 170],
      [0, 0, 85],
      [255, 255, 0],
      [255, 255, 0],
      [255, 255, 0],
      [255, 170, 0],
      [85, 85, 255],
      [0, 0, 85],
      [0, 0, 85],
      [0, 0, 85],
    ],
  },
  msx: {
    c: [
      [85, 85, 255],
      [255, 255, 255],
      [255, 255, 255],
      [0, 0, 170],
      [255, 255, 255],
      [255, 255, 255],
      [85, 255, 255],
      [255, 255, 85],
      [170, 170, 255],
      [0, 0, 170],
      [0, 0, 170],
      [0, 0, 170],
    ],
  },
};
function setTheme(name) {
  T = THEMES[name];
  [BLACK, WHITE, GREY, DARK, SELTEXT, SELLINE, CYAN, AMBER, DIM, BAR, BARLINE, PANEL] = T.c;
}
setTheme(process.env.PREVIEW_THEME || 'grafito');
// Screen ink(): in grey themes every colour is one of four greys
const ink = c => {
  if (!T.grey) return c;
  const v = Math.floor((Math.floor((c[0] * 30 + c[1] * 59 + c[2] * 11) / 100) + 42) / 85) * 85;
  return [v, v, v];
};

function screen(lang) {
  const px = Buffer.alloc(320 * 240 * 3);
  const set = (x, y, c) => {
    if (x >= 0 && x < 320 && y >= 0 && y < 240) px.set(ink(c), (y * 320 + x) * 3);
  };
  const fill = (x, y, w, h, c) => {
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) set(x + i, y + j, c);
  };
  fill(0, 0, 320, 240, BLACK); // Screen::clear: the background of the theme
  const box = (x, y, w, h, f, b, t = 1) => {
    fill(x, y, w, h, b);
    fill(x + t, y + t, w - 2 * t, h - 2 * t, f);
  };
  const text = (x, y, s, c, small) => {
    const f = small ? SMALL : BIG;
    [...s].forEach((ch, n) => {
      const code = ch.charCodeAt(0);
      for (let j = 0; j < f.h; j++)
        for (let i = 0; i < f.w; i++) if (f.data[code * f.h + j] & (0x80 >> i)) set(x + n * f.w + i, y + j, c);
    });
  };
  const centered = (cx, y, s, c, small) => text(cx - Math.floor((s.length * (small ? 6 : 8)) / 2), y, s, c, small);
  // text drawn only between x0 and x1 (the scroller of the models)
  const clipped = (x, y, s, c, x0, x1) => {
    [...s].forEach((ch, n) => {
      const code = ch.charCodeAt(0);
      for (let j = 0; j < SMALL.h; j++)
        for (let i = 0; i < SMALL.w; i++) {
          const px = x + n * SMALL.w + i;
          if (px >= x0 && px < x1 && SMALL.data[code * SMALL.h + j] & (0x80 >> i)) set(px, y + j, c);
        }
    });
  };
  const image = (x, y, m) => {
    for (let j = 0; j < m.h; j++)
      for (let i = 0; i < m.w; i++) {
        const p = m.data[j * m.w + i];
        if (p >> 6) set(x + i, y + j, [(p & 3) * 85, ((p >> 2) & 3) * 85, ((p >> 4) & 3) * 85]);
      }
  };
  const tri = (cx, cy, dir, c) => {
    for (let i = 0; i < 5; i++) {
      const o = dir === 0 || dir === 2 ? i - 2 : 2 - i;
      if (dir < 2) fill(cx + o, cy - i, 1, 2 * i + 1, c);
      else fill(cx - i, cy + o, 2 * i + 1, 1, c);
    }
  };
  const tr = s => STR[s][LANGS.indexOf(lang)];
  return { px, fill, box, text, centered, clipped, image, tri, tr, lang };
}

// Screen::header: the bar at the top (theme Grafito)
function header(s, right, color = PURE_AMBER) {
  s.fill(0, 0, 320, 22, BAR);
  s.fill(0, 22, 320, 1, BARLINE);
  s.fill(6, 4, 14, 11, CYAN);
  s.fill(8, 6, 10, 5, BAR);
  s.fill(9, 15, 8, 3, CYAN);
  for (let i = 0; i < 4; i++) s.fill(10 + i * 2, 16, 1, 2, BAR);
  s.text(26, 5, 'EMU', CYAN);
  s.text(54, 5, 'LOADER', WHITE);
  s.text(106, 7, 'ESP32', GREY, true);
  // at the right, up to 29 small characters; the stripes of the theme where they leave room
  const r = right && right.length > 29 ? right.slice(0, 28) + '~' : right || '';
  if (314 - r.length * 6 >= 190)
    (T.stripes || []).forEach((c, i) => {
      for (let j = 0; j < 16; j++) s.fill(142 + i * 7 + (T.diagonal ? 15 - j : 0), 3 + j, 5, 1, c);
    });
  if (r) s.text(314 - r.length * 6, 7, r, color, true);
}

// Same version rules as main/card/catalog.cpp
const numbers = s => {
  const m = s.match(/^\d+(\.\d+)*/);
  return m ? m[0].split('.').map(Number) : [];
};
function parseVersion(v) {
  const s = v.toLowerCase();
  const k = { release: numbers(s), pre: [], stage: 4, hotfix: Number((s.match(/hotfix(\d+)/) || [])[1] || 0) };
  const tags = ['alpha', 'beta', 'pr', 'rc'];
  for (let i = 0; i < 4; i++) {
    const p = s.indexOf(tags[i]);
    if (p >= 0) {
      k.stage = i;
      k.pre = numbers(s.slice(p + tags[i].length));
      break;
    }
  }
  return k;
}
const cmpList = (a, b) => {
  for (let i = 0; i < Math.min(a.length, b.length); i++) if (a[i] !== b[i]) return a[i] - b[i];
  return a.length - b.length;
};
function newerFirst(a, b) {
  const x = parseVersion(a),
    y = parseVersion(b);
  return (
    cmpList(y.release, x.release) ||
    y.stage - x.stage ||
    cmpList(y.pre, x.pre) ||
    y.hotfix - x.hotfix ||
    a.length - b.length ||
    (a < b ? -1 : 1)
  );
}

const SAMPLE = {
  // file names used for the preview
  espectrum: `1.0beta1 1.0beta2 1.0beta3 1.0beta4 1.0beta5.1 1.0beta5.2 1.0beta5.3 1.0beta5 1.0rc1 1.0rc1.1.villena
    1.0rc1.villena 1.0rc2 1.0rc3 1.3.pr3 1.3.pr6 1.4.pr1 1.5.pr1 1.5.pr2 1.5.pr3 1.5.pr4 1.5.rc1 1.5.rc2.1 1.5.rc3 1.5.rc4
    1.5.rc5 1.5.rc6 1.0 1.1 1.2 1.3.2 1.4.11`.split(/\s+/),
  cpcesp: [
    '0.84',
    '0.84.1 alpha',
    '0.85',
    '0.85.pr1',
    '0.85.pr2',
    '0.85.pr3',
    '0.86.pr1',
    '0.90.pr1.1',
    '0.90.pr1.2',
    '0.90.pr1',
    '0.90.pr2',
    '0.90.pr3',
    '0.90.pr4',
    '0.90.pr5',
    '0.90.pr8',
    '0.90.pr9',
  ],
  mspx: ['0.1.alpha', '0.27.683.1.alpha', '0.27.683.alpha'],
};
const SYSTEM = { espectrum: 'ZX Spectrum', cpcesp: 'Amstrad CPC', mspx: 'MSX' };
// releases published up to 1.0 need SPIFFS (checked with tools/check_firmware.py)
const incompatible = (key, v) => key === 'espectrum' && /^1\.0($|beta|rc)/.test(v);
// the computers each emulator emulates, as in main/card/catalog.cpp
const MODELS = {
  espectrum: '48K · 128K · +2 · +2A · +3 · Pentagon · TK90X · TK95 · ZX81 (ROM)',
  cpcesp: 'CPC 464 · 664 · 6128',
  mspx: 'MSX1 PAL · NTSC',
};
const LIST = Object.keys(SAMPLE).map(key => ({
  key,
  system: SYSTEM[key],
  versions: [...SAMPLE[key]].sort(newerFirst),
}));
// extra emulators of loader.ini, with the logos of tools/extra_logos.js (docs/en/extra-emulators.md)
const EXTRA = LIST.concat([
  {
    key: 'especcy',
    system: 'ZX Spectrum',
    models: '48K · 128K · +2A · Pentagon · TK90X · TK95 · ZX81 (ROM)',
    versions: ['2606232359', '2606232359.nopsram', '2606171645'],
  },
  { key: 'coco', system: 'Tandy CoCo', models: 'CoCo 2 · CoCo 3', versions: ['0.24.0', '0.23.0', '0.22.0'] },
  { key: 'appleii', system: 'Apple II', models: 'II · II+ · IIe', versions: ['0.10.0', '0.9.2', '0.9.1'] },
  { key: 'pcxt', system: 'IBM PC/XT', models: 'CGA · Hercules · EGA', versions: ['1.0'] },
  { key: 'macplus', system: 'Macintosh', models: '', versions: ['0.2.0', '0.1.0'] },
  { key: 'mc1000', system: 'CCE MC-1000', models: '', versions: ['0.0.9'] },
  { key: 'esp32-c64-fabgl2', system: 'Commodore 64', models: '', versions: ['0.19.2-app', '0.19.1-app'] },
  { key: 'classic99', system: 'TI-99/4A', models: '', versions: ['0.2.0-standalone-app'] },
  { key: 'amiga', system: 'Amiga', models: '', versions: ['build-20261105-8c5ad37'] },
  { key: 'nes', system: 'Nintendo NES', models: '', versions: ['last'] },
  { key: 'sms', system: 'Sega 8 bits', models: 'Master System · Game Gear', versions: ['last'] },
  { key: 'ttgo-vga32-atari800', system: 'Atari 8 bits', models: '', versions: ['1.0.0'] },
  { key: 'vectrex', system: 'Vectrex', models: '', versions: ['1.0'] },
  { key: 'doom', system: 'PC', models: 'Doom · Doom II · Freedoom', versions: ['2026-10-16'] },
  { key: 'msx', system: 'MSX', models: 'MSX1', versions: ['1.0.8'] },
  { key: 'msx2', system: 'MSX', models: 'MSX2 · MSX2+', versions: ['1.0.8'] },
  { key: 'markiii', system: 'Sega 8 bits', models: 'Mark III · Master System · SG-1000', versions: ['1.0.8'] },
  { key: 'megadrive', system: 'Sega Mega Drive', models: '', versions: ['1.0.8'] },
  { key: 'pcengine', system: 'NEC PC Engine', models: '', versions: ['1.0.8'] },
  { key: 'pc88', system: 'NEC PC-8801', models: 'PC-8801mkIISR', versions: ['1.0.8'] },
  { key: 'x1', system: 'Sharp X1', models: '', versions: ['1.0.8'] },
  { key: 'x1turbo', system: 'Sharp X1', models: 'X1turbo', versions: ['1.0.8'] },
  { key: 'mz2500', system: 'Sharp MZ', models: 'MZ-2500', versions: ['1.0.8'] },
]);
const index = (n, v) => {
  const i = LIST[n].versions.indexOf(v);
  if (i < 0) throw new Error(v);
  return i;
};

// fingerprint marks of Ui::icon
// Ui::icon: fingerprint marks, and the origin of the image (8x8)
// in layers of one colour
const ORIGIN_ART = {
  github: [[WHITE, [0xc3, 0xc3, 0x42, 0x44, 0x48, 0x70, 0xc0, 0xc0]]],
  patreon: [
    [
      [255, 85, 85],
      [0x9c, 0xbe, 0xbe, 0xbe, 0x9c, 0x80, 0x80, 0x80],
    ],
  ],
  web: [
    [
      [0, 0, 0],
      [0x00, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x00, 0x00],
    ],
    [
      [0, 255, 255],
      [0x7e, 0x81, 0x81, 0x81, 0x81, 0x81, 0x7e, 0x00],
    ],
    [
      [0, 85, 255],
      [0x00, 0x38, 0x24, 0x38, 0x28, 0x24, 0x00, 0x00],
    ],
    [
      [0, 170, 170],
      [0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3c],
    ],
  ],
  private: [
    [
      [170, 255, 85],
      [0x00, 0xff, 0xc3, 0xa5, 0x99, 0x81, 0xff, 0x00],
    ],
  ],
};
function icon(s, x, y, mark, c) {
  if (mark.startsWith('origin:')) {
    for (const [color, rows] of ORIGIN_ART[mark.slice(7)])
      for (let r = 0; r < 8; r++)
        for (let i = 0; i < 8; i++) if ((rows[r] >> (7 - i)) & 1) s.fill(x + i, y + r, 1, 1, color);
    return;
  }
  if (mark === 'ok' || mark === 'known')
    [
      [0, 4],
      [1, 5],
      [2, 6],
      [3, 5],
      [4, 4],
      [5, 3],
      [6, 2],
      [7, 1],
    ].forEach(([i, j]) => s.fill(x + i, y + j, 1, 2, c));
  else if (mark === 'bad')
    for (let i = 0; i < 7; i++) {
      s.fill(x + i, y + i, 2, 1, c);
      s.fill(x + 6 - i, y + i, 2, 1, c);
    }
  else for (let i = 0; i < 3; i++) s.fill(x + i * 3, y + 6, 1, 1, c);
}

function menu(
  s,
  {
    list = LIST,
    tick = 0,
    sel,
    ver,
    loaded,
    countdown,
    video = 'VGA 400x300 60Hz',
    board = 'TTGO VGA32',
    check,
    keyboard = false,
    membrane = false,
    btKeyboard = false,
    pads = 0,
    mouse = false,
    keys = 'kbd',
    filter, // how many versions it lets through
    bt = 0,
    btConnected = 0,
    card, // the space of the card (foot)
    problem = '', // of the version, in the list
    origin,
    upg,
    date,
    layout = 'list',
    versions = false, // the list: the arrows are on the versions
  },
) {
  header(s);
  if (!list.length) {
    // no images on the card (as Ui::menu): what to do where the cards go, and no version box
    s.centered(160, 92, s.tr('S_NO_BIN'), AMBER);
    s.centered(160, 112, s.tr('S_NO_BIN_HINT'), GREY, true);
    footer(s, {
      keys,
      board,
      video,
      keyboard,
      membrane,
      btKeyboard,
      pads,
      mouse,
      bt,
      btConnected,
      card,
      countdown,
    });
    return;
  }
  if (layout === 'cards' || layout === 'minimal') {
    // minimal: the cards without "Select an emulator" nor the keys, taller, and a taller version box
    const M = layout === 'minimal',
      cy = M ? 32 : 69,
      ch = M ? 118 : 82,
      by = M ? 160 : 157,
      bh = M ? 46 : 36,
      l1 = by + (M ? 8 : 4),
      l2 = by + (M ? 26 : 20);
    if (!M) s.centered(160, 41, s.tr('S_SELECT'), GREY);
    // a card per emulator with images, up to three centred, scrolling when there are more (as Ui::menu)
    const first = Math.max(0, Math.min(sel - 1, list.length - 3));
    const shown = Math.min(list.length, 3);
    const x0 = Math.floor((320 - (shown * 100 + (shown - 1) * 4)) / 2);
    list.slice(first, first + 3).forEach((e, i) => {
      const n = first + i,
        x = x0 + i * 104,
        on = n === sel,
        art = img(e.key),
        nv = e.versions.length;
      s.box(x, cy, 100, ch, on ? DARK : BLACK, on ? SELLINE : DIM, on ? 3 : 1);
      s.image(x + Math.floor((100 - art.w) / 2), cy + (M ? 14 : 6) + Math.floor((32 - art.h) / 2), art);
      const small = !M || e.system.length > 11;
      s.centered(x + 50, cy + (M ? 60 : 44) + (small ? 1 : 0), e.system, on ? WHITE : GREY, small);
      // the selected card: the computers it emulates, scrolling from right to left
      if (on && (e.models || MODELS[e.key])) {
        const loop = (e.models || MODELS[e.key]) + ' · ',
          w = loop.length * 6,
          start = x + 96 - (tick % w);
        for (let k = -1; k <= 2; k++) s.clipped(start + k * w, cy + (M ? 80 : 54), loop, CYAN, x + 4, x + 96);
      }
      s.centered(
        x + 50,
        cy + (M ? 98 : 66),
        s.tr(nv === 1 ? 'S_VERSIONS_ONE' : 'S_VERSIONS_MANY').replace('%d', nv),
        on ? CYAN : GREY,
        true,
      );
    });
    s.tri(1, cy + ch / 2, 0, first > 0 ? WHITE : BLACK);
    s.tri(318, cy + ch / 2, 1, first + 3 < list.length ? WHITE : BLACK);
    const e = list[sel];
    s.box(4, by, 312, bh, BLACK, AMBER);
    if (e.versions.length > 1) {
      s.tri(14, by + bh / 2 - 6, 2, AMBER);
      s.tri(14, by + bh / 2 + 6, 3, AMBER);
    }
    // Ui::positionBar: where the version is among them
    if (e.versions.length > 1) {
      const H = bh - 7,
        thumb = Math.max(3, Math.floor(H / e.versions.length)),
        top = by + 4 + Math.floor(((H - thumb) * ver) / (e.versions.length - 1));
      s.fill(307, by + 4, 3, H, DIM);
      s.fill(307, top, 3, thumb, AMBER);
    }
    // as Ui::menu: first line centred, the origin icon and the version with its date (yyyymmdd in the database)
    const CX = 160;
    const title = date
      ? `${e.versions[ver]} (${String(date).slice(6, 8)}-${String(date).slice(4, 6)}-${String(date).slice(0, 4)})`
      : e.versions[ver];
    const titleShown = title.slice(0, 34 - (origin ? 2 : 0));
    let x1 = 24 + Math.floor((Math.max(24, CX - (titleShown.length + (origin ? 2 : 0)) * 4) - 24) / 8) * 8;
    if (origin) {
      icon(s, x1, l1 + 3, 'origin:' + origin, WHITE);
      x1 += 16;
    }
    s.text(x1, l1, titleShown, WHITE);
    const v = e.versions[ver],
      bad = incompatible(e.key, v),
      isLoaded = loaded === `${e.key}-${v}`;
    const stageName = s.tr(
      ['S_STAGE_ALPHA', 'S_STAGE_BETA', 'S_STAGE_PRERELEASE', 'S_STAGE_RC', 'S_STAGE_RELEASE'][parseVersion(v).stage],
    );
    // second line, as Ui::menu: the position on the left; centred, kind, problem or (upg), loaded, mark
    const pos = filter
      ? `${Math.min(ver + 1, filter)}/${filter} (${e.versions.length})`
      : `${ver + 1}/${e.versions.length}`;
    s.text(22, l2, pos, filter ? AMBER : GREY, true);
    const pieces = [[stageName[0].toUpperCase() + stageName.slice(1), WHITE]];
    if (bad) pieces.push([s.tr('S_INCOMPATIBLE'), RED]);
    else if (upg) pieces.push(['(upg)', CYAN]);
    if (isLoaded) pieces.push([s.tr('S_LOADED'), GREEN]);
    if (check)
      pieces.push(['  ', check === 'ok' ? GREEN : check === 'known' ? AMBER : check === 'bad' ? RED : GREY, check]);
    const gap = (p, i) => (i === 0 ? 0 : p[2] ? 6 : 18);
    const width = pieces.reduce((n, p, i) => n + p[0].length * 6 + gap(p, i), 0);
    let x = Math.max(22 + pos.length * 6 + 12, CX - Math.floor(width / 2));
    x = 22 + Math.floor((x - 22 + 5) / 6) * 6;
    pieces.forEach(([t, c, mark], i) => {
      if (i && !mark) s.text(x, l2, ' - ', GREY, true);
      x += gap([t, c, mark], i);
      if (mark) icon(s, x + 2, l2 + 1, mark, c);
      else s.text(x, l2, t, c, true);
      x += t.length * 6;
    });
  } else {
    const e = list[sel];
    // as Ui::versionRow: name, origin, fingerprint mark, kind and date of one version
    const rowOf = (key, v, i) => {
      const st = parseVersion(v).stage;
      return {
        v,
        stage: st,
        origin: st === 4 ? 'github' : 'patreon',
        check: check || 'ok',
        // dates going back a few weeks a version, newest first (the database has the real ones)
        date: (() => {
          const d = new Date(Date.UTC(2026, 11, 11) - i * 17 * 86400000);
          return [d.getUTCDate(), d.getUTCMonth() + 1, d.getUTCFullYear() % 100]
            .map(n => String(n).padStart(2, '0'))
            .join('/');
        })(),
        loaded: loaded === `${key}-${v}`,
      };
    };
    const STAGE_SHORT = ['Alpha', 'Beta', 'Pre', 'RC', 'Release'];
    const checkColor = c => (c === 'ok' ? GREEN : c === 'known' ? AMBER : c === 'bad' ? RED : GREY);
    // marks: the carousel; the list does not have them
    const versionRow = (x0, y, w, r, selected, marks = true, lit = true) => {
      const on = selected && lit;
      s.box(x0, y - 3, w, 15, on ? DARK : PANEL, on ? SELLINE : selected ? DIM : PANEL, selected ? 1 : 0);
      const room = marks ? 10 : 14;
      const name =
        r.v.length > room ? r.v.slice(0, Math.ceil(room / 2)) + '~' + r.v.slice(-Math.floor((room - 1) / 2)) : r.v;
      s.text(x0 + 6, y, name, on ? SELTEXT : r.loaded ? GREEN : selected ? WHITE : GREY, true);
      if (marks) {
        icon(s, x0 + 70, y + 1, 'origin:' + r.origin);
        icon(s, x0 + 80, y + 1, r.check, checkColor(r.check));
      }
      s.text(x0 + 92, y, STAGE_SHORT[r.stage], on ? SELTEXT : r.stage === 4 ? LGREEN : PURE_AMBER, true);
      s.text(x0 + 142, y, r.date, on ? SELTEXT : GREY, true);
    };
    const v = e.versions[ver],
      bad = incompatible(e.key, v);
    let detail = `${ver + 1}/${e.versions.length}  ${v}`;
    if (bad) detail += ' · ' + s.tr('S_INCOMPATIBLE');
    else if (upg) detail += ' (upg)';
    if (loaded === `${e.key}-${v}`) detail += ' · ' + s.tr('S_LOADED');
    const centredIn = (x, chars, y, str, c) => {
      const t = str.slice(0, chars);
      s.text(x + Math.floor((chars - t.length) / 2) * 6, y, t, c, true);
    };
    if (layout === 'list') {
      // Ui::menuList: the emulators in a column, the versions of the selected one in a table
      const first = Math.max(0, Math.min(sel - 1, list.length - 3));
      list.slice(first, first + 3).forEach((em, i) => {
        const n = first + i,
          y = 28 + i * 53,
          on = n === sel,
          lit = on && !versions,
          art = img(em.key),
          num = String(em.versions.length);
        s.box(2, y, 104, 51, lit ? DARK : PANEL, on ? SELLINE : DIM, lit ? 2 : 1);
        s.fill(6, y + 3, 96, 33, INK);
        s.image(6 + Math.floor((96 - art.w) / 2), y + 3 + Math.floor((33 - art.h) / 2), art);
        s.text(
          8,
          y + 38,
          em.system.length + num.length > 15 ? em.system.slice(0, 14 - num.length) : em.system,
          lit ? SELTEXT : on ? WHITE : GREY,
          true,
        );
        s.text(100 - num.length * 6, y + 38, num, lit ? SELTEXT : CYAN, true);
      });
      // Ui::scrollBar: where the selected emulator is, when there are more than fit
      if (list.length > 3) {
        const thumb = Math.max(4, Math.floor((142 * 3) / list.length));
        s.fill(108, 28, 2, 142, DIM);
        s.fill(108, 28 + Math.floor(((142 - thumb) * sel) / (list.length - 1)), 2, thumb, CYAN);
      }
      s.box(112, 28, 204, 157, PANEL, DIM);
      s.text(118, 32, s.tr('S_COL_VERSION'), CYAN, true);
      s.text(204, 32, s.tr('S_COL_TYPE'), CYAN, true);
      s.text(254, 32, s.tr('S_COL_DATE'), CYAN, true);
      s.fill(116, 43, 196, 1, DIM);
      const ROWS = 8,
        top = Math.max(0, Math.min(ver - 3, e.versions.length - ROWS));
      for (let r = 0; r < ROWS && top + r < e.versions.length; r++)
        versionRow(114, 50 + r * 16, 192, rowOf(e.key, e.versions[top + r], top + r), top + r === ver, false, versions);
      if (e.versions.length > 1) {
        const H = 133,
          thumb = Math.min(H, Math.max(4, Math.floor((H * ROWS) / e.versions.length)));
        s.fill(310, 47, 2, H, DIM);
        s.fill(310, 47 + Math.floor(((H - thumb) * ver) / (e.versions.length - 1)), 2, thumb, CYAN);
      }
      // Ui::versionLine: the position on the left; against the right edge, what keeps it from starting
      const pos = filter
        ? `${Math.min(ver + 1, filter)}/${filter} (${e.versions.length})`
        : `${ver + 1}/${e.versions.length}`;
      s.text(112, 188, pos, filter ? AMBER : GREY, true);
      const why = bad ? s.tr('S_INCOMPATIBLE') : problem;
      if (why) s.text(316 - why.length * 6, 188, why, bad ? RED : AMBER, true);
    } else {
      // Ui::menuCarousel: one big card, the ones next to it at the edges, three versions under it
      if (sel > 0) s.box(-1, 36, 22, 76, PANEL, DIM);
      if (sel + 1 < list.length) s.box(299, 36, 22, 76, PANEL, DIM);
      if (sel > 0) s.tri(28, 74, 0, CYAN);
      if (sel + 1 < list.length) s.tri(291, 74, 1, CYAN);
      s.box(36, 28, 248, 92, DARK, SELLINE, 2);
      s.fill(110, 33, 100, 31, INK);
      const art = img(e.key);
      s.image(110 + Math.floor((100 - art.w) / 2), 33 + Math.floor((31 - art.h) / 2), art);
      s.centered(160, 67, e.system, SELTEXT);
      const models = e.models || MODELS[e.key] || '';
      if (models.length * 6 <= 240) s.centered(160, 86, models, SELTEXT, true);
      else s.clipped(40 - (tick % (models.length * 6)), 86, models + ' · ' + models, CYAN, 40, 280);
      const nv = e.versions.length;
      s.centered(160, 104, s.tr(nv === 1 ? 'S_VERSIONS_ONE' : 'S_VERSIONS_MANY').replace('%d', nv), SELTEXT, true);
      const dx = Math.min(8, Math.floor(240 / list.length)),
        x = 160 - Math.floor((list.length * dx) / 2);
      list.forEach((_, i) => s.fill(x + i * dx + 1, 123, dx - 3, 3, i === sel ? CYAN : DIM));
      for (let r = -1; r <= 1; r++) {
        const i = ver + r;
        if (i < 0 || i >= e.versions.length) continue;
        versionRow(64, 147 + r * 15, 192, rowOf(e.key, e.versions[i], i), r === 0);
      }
      centredIn(28, 44, 176, detail, WHITE);
    }
  }
  if (countdown) {
    const t = s.tr('S_BOOT_IN').replace('%d', countdown);
    s.text(314 - t.length * 6, 7, t, PURE_AMBER, true);
  }
  if (layout === 'minimal') {
    foot(s, { board, video, keyboard, membrane, btKeyboard, pads, mouse, bt, btConnected, card });
  } else
    footer(s, {
      keys,
      board,
      video,
      keyboard,
      membrane,
      btKeyboard,
      pads,
      mouse,
      bt,
      btConnected,
      card,
    });
}
const panel = s => s.box(20, 70, 280, 110, PANEL, SELLINE, 2);
function ask(s, from) {
  panel(s);
  s.centered(160, 96, s.tr('S_COPY_Q').replace('%s', from.slice(0, 18)), WHITE, true);
  s.centered(160, 142, s.tr('S_YES_NO'), AMBER);
}
// Ui::confirmReplace, with the most emulators a slot can take the place of
function askReplace(s) {
  panel(s);
  const words = s.tr('S_Q_REPLACE').split(' '),
    lines = [''];
  for (const w of words)
    if ((lines.at(-1) + w).length > 44) lines.push(w + ' ');
    else lines[lines.length - 1] += w + ' ';
  lines.forEach((l, i) => s.centered(160, 76 + i * 10, l.trim(), WHITE, true));
  ['NES.#last', 'Master System.SMS', 'TTGO-VGA32-Atari800-v0.3.1-standalone', 'Vectrex.2022-06-27'].forEach((n, i) =>
    s.centered(160, 100 + i * 10, n, CYAN, true),
  );
  s.centered(160, 142, s.tr('S_YES_NO'), AMBER);
}
function keepMode(s) {
  panel(s);
  s.centered(160, 92, s.tr('S_KEEP_MODE'), WHITE);
  s.centered(160, 118, 'CRT 384x288 50Hz', CYAN);
  s.centered(160, 142, s.tr('S_YES_NO'), AMBER);
  s.centered(160, 163, '8 s', GREY, true);
}

// Ui::help: the sections as marks on the left, the one in use on the right (section 0 keys, 1 pads,
// 2 marks of the foot, 3 marks of the versions)
// list: with the list on, what the arrows do is different
function help(s, section = 0, list = false, brand = 'bt') {
  const RX = 40,
    TOP = 28,
    TITLES = ['S_HS_KEYS', 'S_HS_PADS', 'S_HS_ICONS', 'S_HS_VERSIONS'];
  header(s, s.tr(TITLES[section]), WHITE);
  s.fill(36, 26, 1, 184, DIM);
  TITLES.forEach((_, i) => {
    const y = TOP + i * 30;
    s.box(4, y, 29, 26, i === section ? DARK : PANEL, i === section ? SELLINE : DIM);
    if (i === 0) kbdMark(s, 13, y + 9);
    else if (i === 1) megaDriveMark(s, 14, y + 10);
    else if (i === 2) {
      mouseMark(s, 10, y + 8, false);
      padMark(s, 21, y + 8);
    } else {
      icon(s, 9, y + 9, 'origin:github', WHITE);
      icon(s, 20, y + 9, 'ok', GREEN);
    }
  });
  const ARROWS = (x, y, a, b) => {
    s.tri(x + 4, y + 5, a, CYAN);
    s.tri(x + 16, y + 5, b, CYAN);
  };
  if (section === 0) {
    const keys = [
      ['', 'S_H_EMULATOR'],
      ['', 'S_H_VERSION'],
      ['PgUp PgDn', 'S_H_JUMP'],
      ['Home End', 'S_H_ENDS'],
      ['ENTER', 'S_H_BOOT'],
      ['1-9', 'S_H_NUMBER'],
      ['1-4+Q/W/E', 'S_H_BOOT_KEYS'],
      ['N', 'S_H_NUMBERS'],
      ['O', 'S_H_OPTIONS'],
      ['W', 'S_H_WIFI'],
      ['V', 'S_H_VIDEO'],
      ['F', 'S_H_FILTER'],
      ['B', 'S_H_BLUETOOTH'],
      ['R', 'S_H_ROMS'],
      ['S', 'S_H_SLOTS'],
      ['I', 'S_H_INFO'],
      ['X', 'S_H_STATS'],
      ['C', 'S_H_CREDITS'],
      ['DEL', 'S_H_RESET'],
      ['PrtScr', 'S_H_CAPTURE'],
      ['Ctrl+Alt+Del', 'S_H_RESTART'],
    ];
    keys.forEach(([k, what], i) => {
      const y = TOP - 3 + i * 9;
      if (i < 2) ARROWS(RX, y, i === 0 ? 0 : 2, i === 0 ? 1 : 3);
      else s.text(RX, y, k, CYAN, true);
      const label = list && i < 4 ? ['S_HL_COLUMN', 'S_HL_MOVE', 'S_HL_PAGE', 'S_HL_ENDS'][i] : what;
      const of = what === 'S_H_ROMS' ? ' (ESPectrum)' : '';
      s.text(RX + 78, y, s.tr(label) + of, i % 2 ? GREY : WHITE, true);
    });
  } else if (section === 1) {
    const COL = [186, 230, 274];
    megaDriveMark(s, COL[0] + 8, TOP + 3);
    padMark(s, COL[1] + 10, TOP + 1);
    btPadMark(s, COL[2] + 8, TOP + 3);
    s.fill(RX, TOP + 13, 316 - RX, 1, DIM);
    // Mega Drive pad, Atari joystick, and the Bluetooth pad in use
    const bt = buttons(brand);
    const rows = [
      [list ? 'S_HL_COLUMN' : 'S_H_EMULATOR', '<>', '<>', '<>'],
      [list ? 'S_HL_MOVE' : 'S_H_VERSION', '^v', '^v', '^v'],
      ['S_H_BOOT', 'A', '1', bt.boot],
      ['S_H_VIDEO', null, '2+v', null],
      ['S_H_OPTIONS', 'START', '2', bt.options],
      ['S_H_WIFI', 'MODE', '2+^', bt.wifi],
      ['S_H_BLUETOOTH', 'Y', '2+>', bt.bluetooth],
      ['S_H_FILTER', 'Z', '2+<', bt.filter],
      ['S_H_CAPTURE', 'C', '2+1', bt.capture],
      ['S_HP_ACCEPT', 'A', '1', bt.boot],
      ['S_HP_BACK', 'B', '2', bt.back],
    ];
    rows.forEach(([label, ...names], r) => {
      const y = TOP + 18 + r * 15;
      let l = s.tr(label);
      if (l.length > 23) l = l.slice(0, 22) + '~';
      s.text(RX, y, l, WHITE, true);
      names.forEach((n, k) => {
        const name = n || '-'; // none; Nintendo has a button "-"
        signed(s, COL[k] + 20 - name.length * 3, y, name, n ? PURE_AMBER : DIM);
      });
    });
  } else if (section === 2) {
    let y = TOP + 2;
    const row = k => {
      s.text(RX + 30, y + 1, s.tr(k), WHITE, true);
      y += 16;
    };
    (kbdMark(s, RX + 6, y + 2, 'ps2'), row('S_HI_PS2'));
    (kbdMark(s, RX + 6, y + 2, 'zx'), row('S_HI_MEMBRANE'));
    (kbdMark(s, RX + 6, y + 2, 'bt'), row('S_HI_BTKEYB'));
    (mouseMark(s, RX + 8, y, false), row('S_HI_MOUSE'));
    (mouseMark(s, RX + 8, y, true), row('S_HI_BTMOUSE'));
    (padMark(s, RX + 8, y), row('S_HI_ATARI'));
    (megaDriveMark(s, RX + 6, y + 1), row('S_HI_MEGADRIVE'));
    (btPadMark(s, RX + 6, y + 1), row('S_HI_BTPAD'));
    (btRune(s, RX + 8, y, GREY), row('S_HI_BT'));
    (btRune(s, RX + 4, y, CYAN), s.text(RX + 13, y, '2', CYAN, true), row('S_HI_BTCONN'));
    (battery(s, RX + 6, y + 2, 60), row('S_HI_BATTERY'));
  } else {
    let y = TOP + 2;
    const row = k => {
      s.text(RX + 30, y, s.tr(k), WHITE, true);
      y += 16;
    };
    ['github', 'patreon', 'web', 'private'].forEach((o, i) => {
      icon(s, RX + 8, y + 1, 'origin:' + o, WHITE);
      row(['S_HV_GITHUB', 'S_HV_PATREON', 'S_HV_WEB', 'S_HV_PRIVATE'][i]);
    });
    (icon(s, RX + 8, y + 1, 'ok', GREEN), row('S_HV_OFFICIAL'));
    (icon(s, RX + 8, y + 1, 'known', AMBER), row('S_HV_KNOWN'));
    (icon(s, RX + 8, y + 1, 'bad', RED), row('S_HV_UNKNOWN'));
    (icon(s, RX + 8, y + 1, 'pending', GREY), row('S_HV_PENDING'));
    (s.text(RX, y, '1.5', GREEN, true), row('S_HV_LOADED'));
    s.text(RX + 30, y, 'Release', LGREEN, true);
    s.text(RX + 78, y, 'RC Pre Beta Alpha', PURE_AMBER, true);
    s.text(RX + 30, y + 12, s.tr('S_HV_KINDS'), WHITE, true);
  }
  s.fill(0, 214, 320, 26, BAR);
  s.fill(0, 214, 320, 1, BARLINE);
  s.text(4, 222, s.tr('S_HELP_NAV'), GREY, true);
  versionLabel(s);
}

// The buttons of each pad in the menu, and back in the other screens (main/board/pad.cpp)
function buttons(pad) {
  const ALL = {
    pad: ['A', 'START', 'MODE', 'Y', 'Z', 'C', 'B'],
    atari: ['1', '2', '2+^', '2+>', '2+<', '2+1', '2'],
    bt: ['A', 'START', 'SELECT', 'Y', 'X', 'CAPTURE', 'B'],
    xbox: ['A', '≡', '⧉', 'Y', 'X', 'SHARE', 'B'],
    nintendo: ['A', '+', '-', 'Y', 'X', 'CAPTURE', 'B'],
    ps3: ['✕', 'START', 'SELECT', '△', '□', null, '○'],
    ps4: ['✕', '≡', 'SHARE', '△', '□', null, '○'],
    ps5: ['✕', '≡', '⚟', '△', '□', 'MUTE', '○'],
  };
  const [boot, options, wifi, bluetooth, filter, capture, back] = ALL[pad];
  return { boot, options, wifi, bluetooth, filter, capture, back };
}

// A text of the small font with arrows ('<>', '^v') and the signs of the pads: Screen::signs
function signed(s, x, y, str, color) {
  const DIR = { '^': 2, v: 3, '<': 0, '>': 1 };
  const SIGNS = {
    '✕': [0x41, 0x22, 0x14, 0x08, 0x14, 0x22, 0x41],
    '○': [0x1c, 0x22, 0x41, 0x41, 0x41, 0x22, 0x1c],
    '□': [0x7f, 0x41, 0x41, 0x41, 0x41, 0x41, 0x7f],
    '△': [0x08, 0x08, 0x14, 0x14, 0x22, 0x22, 0x7f],
    '≡': [0x00, 0x7f, 0x00, 0x7f, 0x00, 0x7f, 0x00],
    '⧉': [0x7c, 0x44, 0x5f, 0x55, 0x7d, 0x11, 0x1f],
    '⚟': [0x08, 0x49, 0x2a, 0x00, 0x00, 0x00, 0x00],
  };
  [...str].forEach((c, i) => {
    const left = x + i * 6,
      cx = left + 2,
      cy = y + 4,
      d = DIR[c];
    if (SIGNS[c])
      SIGNS[c].forEach((row, j) => {
        for (let b = 0; b < 7; b++) if ((row >> (6 - b)) & 1) s.fill(left + b, y + 1 + j, 1, 1, color);
      });
    else if (d === undefined) s.text(left, y, c, color, true);
    else
      for (let q = 0; q < 3; q++) {
        if (d === 2) s.fill(cx - q, cy - 1 + q, 2 * q + 1, 1, color);
        if (d === 3) s.fill(cx - q, cy + 1 - q, 2 * q + 1, 1, color);
        if (d === 0) s.fill(cx - 1 + q, cy - q, 1, 2 * q + 1, color);
        if (d === 1) s.fill(cx + 1 - q, cy - q, 1, 2 * q + 1, color);
      }
  });
}

// Screen::keysRow and placeKeys (main/screen/layout.cpp): [key, what it does]
function keysRow(s, cells) {
  const width = cells.reduce((n, [key, label]) => n + (key.length + label.length) * 6 + 5, 0),
    gap = Math.max(6, Math.min(48, Math.floor((316 - width) / (cells.length - 1))));
  let x = Math.max(2, Math.floor((320 - width - (cells.length - 1) * gap) / 2));
  s.fill(0, 199, 320, 14, BLACK);
  for (const [key, label] of cells) {
    signed(s, x, 201, key, CYAN);
    x += key.length * 6 + 5;
    s.text(x, 201, label, GREY, true);
    x += label.length * 6 + gap;
  }
}

function scan(s) {
  s.fill(0, 0, 320, 240, BLACK);
  s.box(0, 0, 320, 240, BLACK, WHITE, 2);
  header(s);
  s.centered(160, 62, s.tr('S_SCAN_TITLE'), GREY, true);
  s.centered(160, 100, 'VGA 720x576 50Hz', CYAN);
  s.centered(160, 120, '4+W', GREY, true);
  const t = s.tr('S_SCAN_PRESS');
  s.centered(160, 150, t, YELLOW, t.length > 33);
  s.centered(160, 186, s.tr('S_SCAN_NEXT').replace('%d', 2), GREY, true);
}

const versionLabel = s => {
  const v = 'v' + VERSION;
  s.text(318 - v.length * 6, 229, v, GREY, true);
};
const checkbox = (s, x, y, on, usable = true) => {
  s.box(x, y, 10, 10, BLACK, usable ? WHITE : GREY);
  if (on) s.fill(x + 2, y + 2, 6, 6, GREEN);
};

// Ui::options: the sections on the left, the options of the one in use on the right, and what the
// selected one does under them. sel: the line, in the order of the firmware; inside: the arrows are on
// the options, not on the sections; moving: they move the picture
const OPTIONS = [
  [0, 'lang', 'S_OPT_LANGUAGE', null, 'S_HELP_LANGUAGE'],
  [0, 'value', 'S_OPT_AUTOBOOT', s => '3 s', 'S_HELP_AUTOBOOT'],
  [0, 'check', 'S_SHORT_LOG', false, 'S_HELP_LOG'],
  [0, 'link', 'S_H_NUMBERS', null, 'S_HELP_NUMBERS'],
  [0, 'link', 'S_OPT_HELP_LINK', null, 'S_HELP_HELP_LINK'],
  [1, 'value', 'S_OPT_THEME', s => s.tr('S_THEME_GRAFITO'), 'S_HELP_THEME'],
  [1, 'value', 'S_OPT_MENU', s => s.tr('S_MENU_LIST'), 'S_HELP_MENU'],
  [1, 'value', 'S_OPT_VERSIONS', s => s.tr('S_F_ALL'), 'S_HELP_VERSIONS'],
  [1, 'value', 'S_OPT_SAVER', s => s.tr('S_MINUTES').replace('%d', 5), 'S_HELP_SAVER'],
  [2, 'value', 'S_H_VIDEO', s => 'VGA 400x300 60Hz', 'S_HELP_VIDEO_MODE'],
  [2, 'value', 'S_SHORT_SCAN', s => '3 s', 'S_HELP_SCAN'],
  [2, 'check', 'S_SHORT_CSYNC', false, 'S_HELP_CSYNC'],
  [2, 'center', 'S_SHORT_CENTER_X', s => '+0', 'S_HELP_CENTER'],
  [2, 'center', 'S_SHORT_CENTER_Y', s => '+0', 'S_HELP_CENTER'],
  [3, 'check', 'S_SHORT_SYNC', true, 'S_HELP_SYNC', 'S_SEC_VIDEO'],
  [3, 'value', 'S_SHORT_AUDIO_IN', s => 'GPIO 34', 'S_HELP_AUDIO_IN', 'S_GROUP_AUDIO'],
  [3, 'check', 'S_SHORT_AUDIO_ON', false, 'S_HELP_AUDIO_ON', 'S_GROUP_AUDIO'],
  [3, 'check', 'S_SHORT_JOYSYNC', true, 'S_HELP_JOYSYNC', 'S_GROUP_PADS'],
  [3, 'check', 'S_SHORT_BOARD_SYNC', true, 'S_HELP_BOARD_SYNC', 'S_GROUP_BOARD'],
  [3, 'check', 'S_SHORT_STARTMSG', true, 'S_HELP_STARTMSG', 'S_GROUP_BOARD'],
  [3, 'check', 'S_SHORT_RSTOFF', false, 'S_HELP_RSTOFF', 'S_GROUP_BOARD'],
  [3, 'link', 'S_H_ROMS', null, 'S_HELP_ROMS', 'S_GROUP_ROMS'],
  [4, 'check', 'S_SEC_BLUETOOTH', true, 'S_HELP_BT_ON'],
  [4, 'check', 'S_BT_SHARE', true, 'S_HELP_BT_SHARE'],
  [4, 'link', 'S_H_BLUETOOTH', null, 'S_HELP_BLUETOOTH'],
  [5, 'check', 'S_SHORT_FTP', true, 'S_HELP_FTP'],
  [5, 'value', 'S_FTP_ACCESS', s => s.tr('S_FTP_WITH_USER'), 'S_HELP_FTP_ACCESS'],
  [5, 'value', 'S_FTP_USER', s => 'retro', 'S_HELP_FTP_USER'],
  [5, 'value', 'S_FTP_PASSWORD', s => '******', 'S_HELP_FTP_PASSWORD'],
  [6, 'check', 'S_SHORT_LOADER_OFFER', true, 'S_HELP_LOADER_OFFER'],
  [6, 'check', 'S_SHORT_UPDATE_CHECK', false, 'S_HELP_UPDATE_CHECK'],
  [6, 'check', 'S_SHORT_PRERELEASES', false, 'S_HELP_PRERELEASES'],
  [6, 'check', 'S_SHORT_DB_UPDATE', true, 'S_HELP_DB_UPDATE'],
  [6, 'check', 'S_SHORT_VERIFY', true, 'S_HELP_VERIFY'],
  [7, 'link', 'S_H_INFO', null, 'S_HELP_INFO'],
  [7, 'check', 'S_H_STATS', false, 'S_HELP_STATS'],
  [7, 'link', 'S_H_CREDITS', null, 'S_HELP_CREDITS'],
  [7, 'link', 'S_RESET', null, 'S_HELP_RESET'],
  [7, 'link', 'S_H_SLOTS', null, 'S_HELP_SLOTS'],
];
const SECTIONS = [
  'S_SEC_GENERAL',
  'S_SEC_LOOK',
  'S_SEC_VIDEO',
  'S_SEC_INTEGRATIONS',
  'S_SEC_BLUETOOTH',
  'S_SEC_FTP',
  'S_SEC_UPDATES',
  'S_SEC_SYSTEM',
];
function options(s, sel, { inside = true, moving = false, crt = moving } = {}) {
  const NAMES = { en: 'English', es: 'Español', pt: 'Português', it: 'Italiano', fr: 'Français' };
  const TOP = 30,
    STEP = 18,
    RX = 106,
    section = OPTIONS[sel][0];
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_OPTIONS'), WHITE);
  s.fill(101, 26, 1, 184, DIM);
  SECTIONS.forEach((name, i) => {
    const y = TOP + i * STEP,
      on = i === section;
    if (on) s.box(4, y - 4, 94, 17, inside ? BLACK : DARK, inside ? DIM : SELLINE);
    s.text(9, y + 1, s.tr(name), !on ? GREY : inside ? WHITE : SELTEXT, true);
  });
  // the integrations, in groups, scroll: as place() and side() of the firmware
  const lines = OPTIONS.filter(l => l[0] === section),
    groups = !!lines[0][5],
    right = groups ? 302 : 312,
    at = OPTIONS.indexOf(lines[0]);
  let first = 0;
  const named = n => n === first || lines[n][5] !== lines[n - 1][5];
  const place = n => {
    if (!groups) return TOP + n * STEP;
    let y = TOP - 4;
    for (let j = first; j <= n; j++) y += 17 + (named(j) ? 14 : 0);
    return n < first || y > 153 ? -1 : y - 13;
  };
  while (place(sel - at) < 0) first++;
  if (groups) {
    let last = first;
    for (let n = first; n < lines.length && place(n) >= 0; n++) {
      last = n;
      if (!named(n)) continue;
      const name = s.tr(lines[n][5]),
        x = RX + name.length * 6 + 5;
      s.text(RX, place(n) - 14, name, CYAN, true);
      s.fill(x, place(n) - 10, 304 - x, 1, DIM);
    }
    const bar = n => Math.floor((122 * n) / lines.length);
    s.fill(312, TOP - 2, 2, 122, DIM);
    s.fill(311, TOP - 2 + bar(first), 4, bar(last - first + 1), CYAN);
  }
  lines.forEach(([, kind, label, value], n) => {
    const y = place(n);
    if (y < 0) return;
    const i = OPTIONS.findIndex(l => l[2] === label),
      on = inside && (moving ? kind === 'center' : i === sel),
      usable = crt || (kind !== 'center' && label !== 'S_SHORT_CSYNC'),
      fg = on ? SELTEXT : usable ? WHITE : DIM;
    if (on) s.box(RX - 4, y - 4, right + 8 - RX, 17, DARK, SELLINE);
    if (kind === 'check') {
      checkbox(s, RX, y, value && usable, usable);
      s.text(RX + 16, y + 1, s.tr(label), value && usable ? fg : on ? SELTEXT : usable ? GREY : DIM, true);
      return;
    }
    if (kind === 'link') {
      s.text(RX, y + 1, s.tr(label), fg, true);
      s.tri(right - 6, y + 5, 1, on ? SELTEXT : CYAN);
      return;
    }
    let lx = RX,
      v;
    if (kind === 'lang') {
      s.image(RX, y - 2, img(`flag_${s.lang}`));
      lx += 26;
      v = NAMES[s.lang];
    } else v = value(s);
    s.text(lx, y + 1, s.tr(label), fg, true);
    if (moving && kind === 'center') v = `< ${v} >`;
    s.text(right - v.length * 6, y + 1, v, on ? SELTEXT : usable ? CYAN : DIM, true);
  });
  // what the selected option does: up to four lines of 34 characters
  const note = !inside && SECTIONS[section] === 'S_SEC_INTEGRATIONS';
  if (inside || note) s.box(RX - 4, 155, 320 - RX - 2, 53, PANEL, DIM);
  let all = inside ? s.tr(OPTIONS[sel][4]) : note ? s.tr('S_HELP_INTEGRATIONS') : '',
    y = 160;
  while (all && y < 200) {
    let n = all.length <= 34 ? all.length : all.lastIndexOf(' ', 34);
    if (n <= 0) n = Math.min(34, all.length);
    s.text(RX + 2, y, all.slice(0, n), GREY, true);
    all = all.slice(n).trimStart();
    y += 12;
  }
  s.fill(0, 214, 320, 26, BAR);
  s.fill(0, 214, 320, 1, BARLINE);
  s.text(4, 222, s.tr(moving ? 'S_OPT_MOVE_HELP' : 'S_OPT_HELP'), GREY, true);
}

// The language of the first start, after the video mode, as Ui::firstLanguage (the texts follow the
// flag chosen; left: seconds before the one chosen is kept)
function bigImage(s, x, y, m, k) {
  for (let j = 0; j < m.h; j++)
    for (let i = 0; i < m.w; i++) {
      const p = m.data[j * m.w + i];
      if (p >> 6) s.fill(x + i * k, y + j * k, k, k, [(p & 3) * 85, ((p >> 2) & 3) * 85, ((p >> 4) & 3) * 85]);
    }
}
function firstLanguage(s, sel, left) {
  const CODES = ['en', 'es', 'pt', 'it', 'fr'];
  const NAMES = ['English', 'Español', 'Português', 'Italiano', 'Français'];
  const [title, help, count] = ['S_FIRST_LANG_TITLE', 'S_FIRST_LANG_HELP', 'S_FIRST_LANG_LEFT'].map(k => s.tr(k));
  s.fill(0, 0, 320, 240, BLACK);
  header(s, title, WHITE);
  // the flag chosen, big, in its pixels as an 8-bit game would draw it
  bigImage(s, 160 - 42, 34, img(`flag_${CODES[sel]}`), 4);
  s.centered(160, 98, NAMES[sel], WHITE);
  // all of them, the one chosen in a frame
  CODES.forEach((c, i) => {
    const x = 22 + i * 58;
    if (i === sel) s.box(x - 4, 124, 50, 36, DARK, CYAN, 2);
    bigImage(s, x, 128, img(`flag_${c}`), 2);
  });
  s.centered(160, 176, help, GREY, true);
  // the time left, as a bar that empties
  const w = Math.round((200 * left) / 10);
  s.box(60, 196, 200, 6, BLACK, DIM, 1);
  s.fill(60, 196, w, 6, AMBER);
  s.centered(160, 208, count.replace('%d', left), AMBER, true);
  versionLabel(s);
}

// Bluetooth controllers (B), as Ui::bluetooth. pads: [name, seat (-1 not connected, 2 keyboard),
// keyboard, battery or -1]; left: seconds of pairing
function bluetooth(s, { pads = [], sel = 0, left = 0, state } = {}) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_H_BLUETOOTH'), WHITE);
  s.text(26, 68, s.tr('S_BT_PAIRED'), CYAN, true);
  if (!pads.length) s.text(44, 89, s.tr('S_BT_NONE'), GREY, true);
  const rowY = i => (i < 1 ? 40 : 88 + (i - 1) * 16);
  for (let i = 0; i < 1 + pads.length; i++) {
    const y = rowY(i);
    if (i === sel) s.box(12, y - 4, 296, 16, DARK, CYAN);
    if (i === 0) {
      s.text(44, y + 1, s.tr('S_BT_PAIR'), !state ? WHITE : GREY, true);
      if (left) s.text(300 - `${left} s`.length * 6, y + 1, `${left} s`, AMBER, true);
    } else {
      const [name, seat, kbd, bat] = pads[i - 1],
        live = seat >= 0;
      if (kbd) kbdMark(s, 26, y + 1, 'bt');
      else btPadMark(s, 27, y + 1);
      s.text(44, y + 1, name, live ? WHITE : GREY, true);
      const t = !live
        ? s.tr('S_BT_NOT_CONNECTED')
        : seat === 2
          ? s.tr('S_BT_CONNECTED')
          : `${s.tr('S_BT_CONNECTED')} (${seat + 1})`;
      let tx = 300 - t.length * 6;
      if (live && bat >= 0) {
        tx -= 16;
        battery(s, 289, y + 1, bat);
      }
      s.text(tx, y + 1, t, live ? GREEN : GREY, true);
    }
  }
  if (state) s.centered(160, 190, s.tr(state), state === 'S_BT_FAILED' ? RED : AMBER, true);
  else if (left) s.centered(160, 190, s.tr('S_BT_PAIR_HINT'), AMBER, true);
  s.centered(160, 212, s.tr(sel >= 1 ? 'S_BT_HELP_FORGET' : 'S_BT_HELP'), GREY, true);
  versionLabel(s);
}

// The information screen (I), as Ui::info
function info(s, d) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_H_INFO'), WHITE);
  const WIDE = 154;
  let x0, y;
  const panel = (x, top, w, h, title) => {
    s.box(x, top, w, h, PANEL, DIM);
    s.text(x + 5, top + 3, s.tr(title), CYAN, true);
    x0 = x;
    y = top + 14;
  };
  const row = (label, value, color = WHITE) => {
    s.text(x0 + 5, y, label, GREY, true);
    s.text(x0 + WIDE - 5 - value.length * 6, y, value, color, true);
    y += 10;
  };
  panel(4, 27, WIDE, 77, 'S_I_BOARD');
  s.text(x0 + 5, y, d.board, WHITE, true);
  y += 10;
  row('Chip', d.chip);
  row('CPU', '2 x 240 MHz');
  row('Flash', d.flash);
  row(s.tr('S_I_KEYBOARD'), d.keyboard);
  row(s.tr('S_I_VIDEO'), d.video);

  panel(4, 107, WIDE, 57, 'S_I_MEMORY');
  const free = s.tr('S_SLOT_FREE');
  row(`RAM, ${free}`, d.ram[0]);
  row(s.tr('S_I_LOWEST'), d.ram[1]);
  if (d.psram) {
    row('PSRAM', d.psram[0], GREEN);
    row(`PSRAM, ${free}`, d.psram[1]);
  } else row('PSRAM', s.tr('S_OFF'), AMBER);

  panel(162, 27, WIDE, 77, 'S_I_CARD');
  s.text(x0 + 5, y, d.card, WHITE, true);
  s.text(x0 + WIDE - 5 - d.made.length * 6, y, d.made, GREY, true);
  y += 10;
  row(s.tr('S_I_SIZE'), d.size);
  row(s.tr('S_I_USED'), `${d.used} (${d.percent}%)`);
  row(s.tr('S_I_FREE'), d.free, GREEN);
  row('FAT32', d.bus);
  row(s.tr('S_I_EMULATORS'), d.emulators);
  const bx = x0 + 11 + s.tr('S_I_CARD').length * 6,
    bw = x0 + WIDE - 5 - bx;
  s.box(bx, 32, bw, 6, PANEL, DIM);
  s.fill(bx + 1, 33, Math.floor(((bw - 2) * d.percent) / 100), 4, CYAN);

  panel(162, 107, WIDE, 57, 'S_I_NETWORK');
  if (d.wifi) {
    row('WiFi', d.wifi[0], GREEN);
    row('IP', d.wifi[1]);
    row(s.tr('S_I_SIGNAL'), `${d.wifi[2]} dBm`, GREEN);
    row(s.tr('S_I_CHANNEL'), d.wifi[3]);
  } else {
    row('WiFi', s.tr('S_OFF'), GREY);
    s.text(x0 + 5, y, s.tr('S_I_WIFI_ONLY'), GREY, true);
    y += 10;
    row('MAC', d.mac);
  }

  panel(4, 167, WIDE, 58, 'S_I_INPUTS');
  d.inputs.forEach(([label, what]) =>
    row(
      label,
      what.replace(/S_\w+/, k => s.tr(k)),
      /OFF|PRESS/.test(what) ? GREY : GREEN,
    ),
  );

  panel(162, 167, WIDE, 58, 'S_SEC_BLUETOOTH');
  if (!d.bt) s.text(x0 + WIDE - 5 - s.tr('S_OFF').length * 6, 170, s.tr('S_OFF'), GREY, true);
  (d.bt || []).forEach(([name, on, battery]) => {
    row('', !on ? '-' : battery ? `${battery}%` : 'OK', on ? GREEN : GREY);
    s.text(x0 + 5, y - 10, name, on ? GREEN : GREY, true);
  });
  versionLabel(s);
}
const INFO_PLUS = {
  board: 'ESPectrum+',
  chip: 'D0WD-V3 rev. 3',
  flash: '16 MB (A14018)',
  keyboard: 'ZX (MCP23017)',
  video: 'CRT 768x288 50Hz',
  ram: ['46K', '44K'],
  psram: ['4.0M', '3.8M'],
  card: 'SanDisk SL08G',
  made: '03/2019',
  size: '5.3 GB (8 GB)',
  emulators: '26 (103 ver.)',
  used: '1.1 GB',
  percent: 21,
  free: '4.1 GB',
  bus: '19 MHz, GPIO 35',
  wifi: ['Home', '192.168.1.57', -50, '6'],
  inputs: [
    ['PS/2 1', 'DB9'],
    ['DB9 1', 'Mega Drive'],
    ['DB9 2', 'S_I_PRESS'],
  ],
  bt: [
    ['8BitDo SN30 Pro', true, 80],
    ['Logitech K380', false],
  ],
};
const INFO_SMALL = {
  board: 'ESPectrum (No PSRAM)',
  chip: 'D0WDQ6 rev. 1',
  flash: '4 MB (5E4016)',
  keyboard: 'ZX',
  video: 'VGA 400x300 60Hz',
  ram: ['62K', '48K'],
  card: 'SanDisk SU16G',
  made: '07/2021',
  size: '14.9 GB (16 GB)',
  emulators: '26 (103 ver.)',
  used: '4.5 GB',
  percent: 30,
  free: '10.3 GB',
  bus: '20 MHz, GPIO 2',
  mac: '24:0A:C4:12:34:56',
  inputs: [
    ['PS/2 1', 'S_I_KEYBOARD'],
    ['DB9 1', 'S_I_PRESS'],
    ['DB9 2', 'S_I_PRESS'],
  ],
};

// The custom ROMs of ESPectrum (R), as Ui::customRoms: [name, size] of each place, null without one
function customRoms(s, roms, sel) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_H_ROMS'), WHITE);
  ['48K', '128K', 'TK'].forEach((title, i) => {
    const y = 40 + i * 22,
      on = i === sel;
    if (on) s.box(12, y - 6, 296, 20, DARK, SELLINE);
    s.text(26, y, title, on ? SELTEXT : CYAN);
    if (!roms[i]) return s.text(74, y + 1, s.tr('S_ROM_NONE'), GREY, true);
    const [name, size] = roms[i];
    s.text(74, y + 1, name, on ? SELTEXT : WHITE, true);
    s.text(300 - size.length * 6, y + 1, size, GREEN, true);
  });
  let rest = s.tr('S_ROM_NOTE');
  for (let y = 122; rest; y += 10) {
    let n = rest.length;
    if (n > 46) n = Math.max(...[' ', '/', '.', '_', '-'].map(c => rest.lastIndexOf(c, 45))) + 1;
    s.centered(160, y, rest.slice(0, n).trimEnd(), GREY, true);
    rest = rest.slice(n);
  }
  s.centered(160, 212, s.tr(roms[sel] ? 'S_ROM_HELP' : 'S_BT_HELP'), GREY, true);
  versionLabel(s);
}

// The slots of the flash (S), as Ui::slots. list: [KB, use, emulator, version]; use as SlotUse (swap.h)
const SLOTS = [
  [1920, 4, '', VERSION],
  [1920, 3, 'espectrum', '1.5'],
  [1920, 2, 'cpcesp', '1.0'],
  [1920, 2, 'mspx', '0.27.683'],
  [1920, 1, 'espectrum', '1.4.15'],
  [1920, 5],
  [1088, 2, 'nes', '1.3', '6a'],
  [1152, 0, '', '', '6b'],
  [2304, 2, 'coco', '0.24.0', '7'],
];
const SLOT_TITLE = { espectrum: 'ESPectrum', cpcesp: 'CPCESP', mspx: 'MSPX', coco: 'CoCo', nes: 'NES' };
// The logo of the loader in a slot, as Screen::smallLogo
function smallLogo(s, x, y, back, name) {
  s.fill(x, y, 26, 20, CYAN);
  s.fill(x + 4, y + 4, 18, 9, back);
  s.fill(x + 4, y + 20, 18, 7, CYAN);
  for (let i = 0; i < 4; i++) s.fill(x + 6 + i * 4, y + 23, 2, 4, back);
  s.text(x + 34, y, 'EMU', CYAN);
  s.text(x + 34, y + 14, 'LOADER', name);
}
function slots(s, sel, actions, at = -1) {
  const USE = ['S_SLOT_FREE', 'S_SLOT_BEFORE', 'S_FLASHED', 'S_LOADED', '', 'S_SLOT_SPARE'],
    COLOR = [GREY, AMBER, CYAN, GREEN, WHITE, GREY];
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_H_SLOTS'), WHITE);
  s.tri(312, 194, 3, CYAN); // more slots below
  SLOTS.slice(0, 8).forEach(([kb, use, key, v, name], i) => {
    const x = 4 + (i % 2) * 158,
      y = 28 + (i >> 1) * 40,
      on = i === sel;
    s.box(x, y, 154, 38, on ? DARK : key ? PANEL : BLACK, on ? SELLINE : DIM, on ? 2 : 1);
    const logo = key && !['coco', 'nes'].includes(key) && img(key);
    if (use === 4) smallLogo(s, x + 11, y + 5, on ? DARK : BLACK, on ? SELTEXT : WHITE);
    else if (!use || use === 5) s.centered(x + 52, y + 15, name || String(i), DIM);
    else if (logo) s.image(x + 4 + ((96 - logo.w) >> 1), y + 3 + ((32 - logo.h) >> 1), logo);
    else s.centered(x + 52, y + 15, SLOT_TITLE[key], WHITE);
    const side = (dy, t, color) => s.text(x + 103, y + dy, t.slice(0, 8), on ? SELTEXT : color, true);
    side(4, use === 4 ? 'loader' : s.tr(USE[use]), COLOR[use]);
    if (key || use === 4) side(15, v, WHITE);
    side(26, `${kb} KB`, GREY);
  });
  const [kb, , key, v, name = String(sel)] = SLOTS[sel];
  s.centered(
    160,
    190,
    s.tr('S_SLOT_N').replace('%s', name) + ` · ${kb} KB` + (key ? ` · ${SLOT_TITLE[key]} ${v}` : ''),
    WHITE,
    true,
  );
  const say = a => s.tr(a).replace('%s', 'CPCESP 1.0');
  if (actions.length === 1) s.centered(160, 201, say(actions[0]), AMBER, true);
  s.centered(160, 212, s.tr('S_BT_HELP'), GREY, true);
  versionLabel(s);
  if (at < 0) return;
  s.box(20, 70, 280, 110, PANEL, SELLINE, 2);
  actions.forEach((a, i) => {
    if (i === at) s.box(40, 87 + i * 20, 240, 18, DARK, SELLINE);
    s.text(50, 92 + i * 20, say(a), i === at ? SELTEXT : WHITE, true);
  });
}

// Ui::numberKeys. rows: [emulator, version, stage], stage -1 for one that is not on the card; the name of an
// emulator alone, or nothing, for a key without anything
function numberKeys(s, rows, sel) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_H_NUMBERS'), WHITE);
  s.centered(160, 27, s.tr('S_NUM_WHAT'), GREY, true);
  rows.forEach((r, i) => {
    const y = 46 + i * 18,
      on = i === sel,
      set = Array.isArray(r);
    if (on) s.box(8, y - 5, 304, 18, DARK, SELLINE);
    s.box(14, y - 3, 15, 14, PANEL, !set ? DIM : on ? SELLINE : CYAN);
    s.text(19, y - 1, String(i + 1), set ? WHITE : GREY, true);
    if (!set) {
      const what = r ? s.tr('S_NUM_AUTO').replace('%s', r) : s.tr('S_NUM_NONE');
      return s.text(40, y, what, on ? SELTEXT : r ? GREY : DIM, true);
    }
    const [title, version, stage] = r,
      gone = stage < 0,
      kind = s.tr(
        gone
          ? 'S_NUM_MISSING'
          : ['S_STAGE_ALPHA', 'S_STAGE_BETA', 'S_STAGE_PRERELEASE', 'S_STAGE_RC', 'S_STAGE_RELEASE'][stage],
      ),
      right = 306 - kind.length * 6;
    s.text(40, y, title, on ? SELTEXT : gone ? RED : CYAN, true);
    s.text(112, y, version, on ? SELTEXT : gone ? RED : WHITE, true);
    s.text(right, y, kind, gone ? RED : on ? SELTEXT : stage === 4 ? LGREEN : PURE_AMBER, true);
  });
  s.fill(0, 214, 320, 26, BAR);
  s.fill(0, 214, 320, 1, BARLINE);
  s.centered(160, 222, s.tr(Array.isArray(rows[sel]) ? 'S_ROM_HELP' : 'S_BT_HELP'), GREY, true);
}

// Ui::chooseNumber: the emulators with how many versions, and those of the first one, [version, stage, date]
function chooseNumber(s, n, emulators, list, sel) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_NUM_KEY').replace('%d', n), WHITE);
  s.text(12, 30, s.tr('S_H_EMULATOR'), CYAN, true);
  s.fill(105, 28, 1, 182, DIM);
  s.text(116, 30, s.tr('S_COL_VERSION'), CYAN, true);
  s.text(202, 30, s.tr('S_COL_TYPE'), CYAN, true);
  s.text(252, 30, s.tr('S_COL_DATE'), CYAN, true);
  s.fill(110, 42, 204, 1, DIM);
  emulators.forEach(([title, count], i) => {
    const y = 50 + i * 16;
    if (!i) s.box(6, y - 3, 92, 15, BLACK, DIM);
    s.text(12, y, title, i ? GREY : WHITE, true);
    s.text(94 - String(count).length * 6, y, String(count), i ? GREY : CYAN, true);
  });
  [null, ...list].forEach((v, i) => {
    const y = 50 + i * 16,
      on = i === sel;
    if (on) s.box(110, y - 3, 196, 15, DARK, SELLINE);
    if (!v) return s.text(116, y, s.tr('S_ROM_NONE'), on ? SELTEXT : GREY, true);
    s.text(116, y, v[0], on ? SELTEXT : GREY, true);
    s.text(202, y, v[1], on ? SELTEXT : v[1] === 'Release' ? LGREEN : PURE_AMBER, true);
    s.text(252, y, v[2], on ? SELTEXT : GREY, true);
  });
  s.fill(0, 214, 320, 26, BAR);
  s.fill(0, 214, 320, 1, BARLINE);
  s.centered(160, 222, s.tr('S_NUM_HELP'), GREY, true);
}
const NUMBER_ROWS = [
  ['ESPectrum', '1.5', 4],
  ['ESPectrum', '1.4.12', 4],
  'MSPX',
  ['CPCESP', '1.0', 4],
  ['ESPectrum', '1.4.pr6', -1],
  ...Array(4).fill(null),
];
const NUMBER_EMULATORS = [
  ['ESPectrum', 6],
  ['CPCESP', 9],
  ['MSPX', 3],
  ['CoCo', 3],
];
const NUMBER_VERSIONS = [
  ['1.5', 'Release', '20/12/26'],
  ['1.5.rc6', 'RC', '24/11/26'],
  ['1.4.15', 'Release', '01/03/26'],
  ['1.4.12', 'Release', '02/10/25'],
  ['1.4.11', 'Release', '11/08/25'],
  ['1.4.10', 'Release', '20/06/25'],
];

// Its explorer of the card, as Ui::chooseRom. list: [name, size], the size empty for a folder and `bad`
// for a ROM that does not fit
function chooseRom(s, { title, path, list, sel, none = false }) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, `${s.tr('S_H_ROMS')}: ${title}`, WHITE);
  s.text(14, 30, path, AMBER, true);
  s.text(306 - `${list.length}`.length * 6, 30, `${list.length}`, GREY, true);
  const rows = [...(none ? [[s.tr('S_ROM_NONE'), null]] : []), ['..', null], ...list];
  rows.forEach(([name, size, bad], i) => {
    const y = 46 + i * 12,
      on = i === sel;
    if (on) s.box(12, y - 2, 296, 12, DARK, SELLINE);
    if (size === '') s.tri(19, y + 4, 1, on ? SELTEXT : CYAN);
    s.text(26, y, name, bad ? DIM : on ? SELTEXT : size ? WHITE : CYAN, true);
    if (size) s.text(300 - size.length * 6, y, size, bad ? DIM : GREEN, true);
  });
  s.centered(160, 208, s.tr('S_ROM_PICK_HELP'), GREY, true);
  versionLabel(s);
}

// list of video modes (V), as Ui::chooseVideo. who: the emulator the mode is for, the menu without it; current: its
// mode, -1 as the menu
function videoModes(s, sel, current, sync, who) {
  const MODES = [
    ['1+Q', 'VGA 384x288 60Hz'],
    ['2+Q', 'VGA 400x300 60Hz'],
    ['3+Q', 'VGA 720x288 60Hz'],
    ['1+W', 'VGA 384x288 50Hz'],
    ['2+W', 'VGA 400x300 50Hz'],
    ['3+W', 'VGA 720x288 50Hz'],
    ['1+E 2+E', 'CRT 384x288 50Hz'],
    ['3+E', 'CRT 768x288 50Hz'],
    ['4+W', 'VGA 720x576 50Hz'],
  ];
  // Screen::triangle, to the left (0) or to the right (1)
  const triangle = (cx, cy, dir) => {
    for (let i = 0; i < 5; ++i) s.fill(cx + (dir ? 2 - i : i - 2), cy - i, 1, 2 * i + 1, CYAN);
  };
  const rows = who ? [['', s.tr('S_VIDEO_AS_MENU')], ...MODES] : MODES;
  const name = who || s.tr('S_VIDEO_MENU');
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('S_VIDEO_TITLE'), WHITE);
  s.box(24, 28, 272, 14, PANEL, DIM);
  s.text(36, 31, s.tr('S_VIDEO_FOR'), GREY, true);
  triangle(100, 35, 0);
  s.text(110, 31, name, WHITE, true);
  triangle(114 + name.length * 6, 35, 1);
  rows.forEach(([keys, text], n) => {
    const y = 48 + n * 14,
      i = who ? n - 1 : n;
    if (i === sel) s.box(24, y - 2, 272, 13, DARK, SELLINE);
    s.text(36, y, keys, i === sel ? CYAN : GREY, true);
    s.text(96, y, text, i === current ? GREEN : WHITE, true);
  });
  if (!who) {
    checkbox(s, 30, 178, sync);
    s.text(48, 179, s.tr('S_VIDEO_SYNC'), sync ? WHITE : GREY, true);
  }
  s.centered(160, 198, s.tr(who ? 'S_VIDEO_OWN_HELP' : 'S_VIDEO_HELP'), GREY, true);
  s.centered(160, 212, s.tr(who ? 'S_VIDEO_OWN_NOTE' : 'S_VIDEO_BOOTKEYS'), GREY, true);
  versionLabel(s);
}

// Screen::foot: Spectrum stripe, marks of keyboard and joysticks, board and version; video mode and site
// Screen::bluetoothMark, Screen::batteryMark, Screen::padMark, Screen::keyboardMark
function btRune(s, x, y, c) {
  [0x08, 0x0c, 0x2a, 0x1c, 0x08, 0x1c, 0x2a, 0x0c, 0x08].forEach((r, j) => {
    for (let i = 0; i < 7; i++) if ((r >> (6 - i)) & 1) s.fill(x + i, y + j, 1, 1, c);
  });
}
function battery(s, x, y, percent) {
  const c = percent <= 20 ? RED : percent <= 40 ? AMBER : GREEN;
  s.box(x, y, 10, 6, PANEL, GREY);
  s.fill(x + 10, y + 2, 1, 2, GREY);
  const w = Math.floor((percent * 8 + 50) / 100);
  if (w > 0) s.fill(x + 1, y + 1, w, 4, c);
}
function padMark(s, x, y) {
  s.fill(x + 2, y, 3, 2, CYAN);
  s.fill(x + 3, y + 2, 1, 4, GREY);
  s.fill(x, y + 6, 7, 3, CYAN);
  s.fill(x + 5, y + 5, 1, 1, RED);
}
// Screen::roundBox
function roundBox(s, x, y, w, h, frame) {
  s.fill(x + 1, y, w - 2, h, frame);
  s.fill(x, y + 1, w, h - 2, frame);
  s.fill(x + 1, y + 1, w - 2, h - 2, PANEL);
}
// Screen::megaDriveMark, btPadMark, mouseMark
function megaDriveMark(s, x, y) {
  roundBox(s, x, y, 10, 7, CYAN);
  s.fill(x + 2, y + 3, 3, 1, WHITE);
  s.fill(x + 3, y + 2, 1, 3, WHITE);
  for (let b = 0; b < 3; b++) s.fill(x + 5 + b, y + 4 - (b === 1 ? 1 : 0), 1, 1, RED);
}
function btPadMark(s, x, y) {
  const blue = [85, 170, 255];
  s.box(x, y, 10, 5, PANEL, blue);
  s.fill(x, y + 5, 3, 2, blue);
  s.fill(x + 7, y + 5, 3, 2, blue);
  s.fill(x + 2, y + 2, 2, 1, WHITE);
  s.fill(x + 6, y + 1, 1, 1, WHITE);
  s.fill(x + 7, y + 2, 1, 1, WHITE);
}
function mouseMark(s, x, y, bluetooth) {
  const frame = bluetooth ? [85, 170, 255] : GREY;
  roundBox(s, x, y, 7, 9, frame);
  s.fill(x + 3, y + 1, 1, 3, frame);
  s.fill(x + 1, y + 4, 5, 1, frame);
  s.fill(x + 3, y + 2, 1, 1, WHITE);
}
// Screen::keyboardMark: 'ps2' grey, 'zx' the membrane (grey, rainbow), 'bt' Bluetooth (blue)
function kbdMark(s, x, y, kind = 'ps2') {
  const frame = kind === 'bt' ? [85, 170, 255] : GREY;
  s.box(x, y, 12, 7, PANEL, frame);
  for (let r = 0; r < 2; r++) for (let k = 0; k < 4; k++) s.fill(x + 2 + k * 2 + r, y + 2 + r * 2, 1, 1, WHITE);
  if (kind === 'zx') {
    [RED, YELLOW, GREEN, CYAN].forEach((c, i) => s.fill(x + 7 + i, y + 5 - (i >= 2 ? 1 : 0), 1, 1, c));
    s.fill(x + 2, y + 5, 4, 1, WHITE);
  } else s.fill(x + 3, y + 5, 6, 1, WHITE);
}

// Screen::statsPanel: the diagnosis panel (X), small font, top right corner, over whatever screen is
// shown. rows: [label, value, colour]
function statsPanel(s, rows) {
  const w = 158,
    h = rows.length * 10 + 5,
    x = 320 - w - 2,
    y = 12;
  s.box(x, y, w, h, BLACK, AMBER);
  rows.forEach(([label, value, color], i) => {
    s.text(x + 4, y + 3 + i * 10, label, GREY, true);
    s.text(x + 4 + 4 * 6, y + 3 + i * 10, value, color || WHITE, true);
  });
}

// bt: 0 none, 1 on, 2 pairing; btConnected: devices connected
function foot(
  s,
  {
    board = 'TTGO VGA32',
    video = 'VGA 400x300 60Hz',
    keyboard = false,
    membrane = false,
    btKeyboard = false,
    pads = 0,
    mouse = false,
    bt = 0,
    btConnected = 0,
    card = ['4.2 GB', 5], // free, and rows of the icon filled
    footLeft = 108,
  } = {},
) {
  // pads: a number of joysticks (Atari type), or what each one is: 'atari', 'md' or 'bt'
  const types = Array.isArray(pads) ? pads : Array(pads).fill('atari');
  s.fill(0, 214, 320, 26, BAR);
  s.fill(0, 214, 320, 1, BARLINE);
  // foot (Screen::foot): the board and the video mode on the left; on the right, against the edge,
  // the marks (keyboards: membrane, PS/2, Bluetooth; joysticks; Bluetooth) and the version under them
  s.text(2, 220, board, WHITE, true);
  s.text(2, 230, video, GREY, true);
  const kbs = [
    [membrane, 'zx'],
    [keyboard, 'ps2'],
    [btKeyboard, 'bt'],
  ].filter(([on]) => on);
  const count = btConnected ? String(btConnected) : '';
  const width =
    kbs.length * 14 +
    (mouse ? 10 : 0) +
    types.reduce((w, k) => w + (k === 'atari' ? 10 : 13), 0) +
    (bt ? 7 + (count ? 2 + count.length * 6 : 0) : 0);
  let mx = 318 - width + (bt ? 0 : 2);
  // the space of the card (Screen::cardMark): red with less than 50 MB, amber with less than 10 %
  if (card) {
    const [number, rows, level] = card;
    const color = level === 'full' ? RED : level === 'short' ? AMBER : CYAN;
    const x = width ? mx - 13 : 309;
    // only the number where the word does not fit
    const word = `${number} ${s.tr('S_FOOT_FREE')}`;
    const free = x - 3 - word.length * 6 < Math.max(footLeft, 8 + board.length * 6) ? number : word;
    s.box(x, 218, 9, 11, PANEL, GREY);
    s.fill(x + 1, 228 - rows, 7, rows, color);
    s.fill(x + 7, 218, 2, 1, BAR);
    s.fill(x + 8, 219, 1, 1, BAR);
    s.fill(x + 7, 219, 1, 1, GREY);
    s.text(x - 3 - free.length * 6, 220, free, level ? color : GREY, true);
  }
  for (const [, kind] of kbs) {
    kbdMark(s, mx, 221, kind);
    mx += 14;
  }
  if (mouse) {
    mouseMark(s, mx, 220, false);
    mx += 10;
  }
  for (const k of types) {
    if (k === 'md') megaDriveMark(s, mx, 221);
    else if (k === 'bt') btPadMark(s, mx, 221);
    else padMark(s, mx, 220);
    mx += k === 'atari' ? 10 : 13;
  }
  if (bt) {
    const c = bt === 2 ? AMBER : btConnected ? CYAN : GREY;
    btRune(s, mx, 219, c);
    if (count) s.text(mx + 9, 220, count, c, true);
  }
  const version = 'v' + VERSION;
  s.text(318 - version.length * 6, 230, version, GREY, true);
}

// WiFi mode, mirrors main/net/netui.cpp
function netFrame(s) {
  header(s);
  s.centered(160, 48, s.tr('N_TITLE'), AMBER);
  foot(s, { keyboard: true });
}
// NetUi::searching: the steps of a search on GitHub
// NetUi::searching: one line a group (emulator, loader, database, clock), its sources as tags, and
// how far it is. groups: [title, state ('done', 'work', 'wait', 'fail'), text, sources [[name, state]]]
function stateMark(s, x, y, st) {
  if (st === 'done') icon(s, x, y, 'ok', GREEN);
  else if (st === 'work') {
    s.fill(x, y + 3, 2, 2, PURE_AMBER);
    s.fill(x + 3, y + 3, 2, 2, PURE_AMBER);
    s.fill(x + 6, y + 3, 2, 2, DIM);
  } else if (st === 'fail') icon(s, x, y, 'bad', RED);
  else {
    s.box(x, y, 8, 8, PANEL, DIM);
    s.fill(x + 3, y + 2, 1, 3, DIM);
    s.fill(x + 4, y + 4, 2, 1, DIM);
  }
}
function searching(s, groups) {
  header(s, s.tr('N_SEARCHING'), WHITE);
  foot(s, { keyboard: true });
  const ended = groups.filter(g => g[1] === 'done' || g[1] === 'fail').length;
  s.text(8, 30, s.tr('N_SCAN_OF').replace('%d', ended).replace('%d', groups.length), WHITE, true);
  s.box(120, 29, 192, 10, PANEL, DIM);
  s.fill(122, 31, Math.floor((188 * ended) / groups.length), 6, CYAN);
  s.box(4, 44, 312, 164, PANEL, DIM);
  groups.slice(0, 7).forEach(([title, st, text, sources = []], i) => {
    const y = 51 + i * 22,
      on = st === 'work';
    if (on) s.box(6, y - 4, 300, 20, DARK, SELLINE);
    stateMark(s, 12, y + 2, st);
    s.text(26, y, title, on ? SELTEXT : st === 'wait' ? GREY : WHITE);
    let x = 26 + title.length * 8 + 8;
    sources.forEach(([name, ss]) => {
      const w = name.length * 6 + 5;
      s.box(
        x,
        y + 1,
        w,
        11,
        ss === 'done' ? [0, 85, 0] : ss === 'work' ? [85, 85, 0] : ss === 'fail' ? [85, 0, 0] : PANEL,
        DIM,
      );
      s.text(x + 3, y + 2, name, on ? SELTEXT : GREY, true);
      x += w + 3;
    });
    s.text(
      300 - text.length * 6,
      y + 2,
      text,
      st === 'done' ? GREEN : st === 'work' ? YELLOW : st === 'fail' ? RED : GREY,
      true,
    );
  });
  if (groups.length > 7) {
    const h = 154,
      t = Math.max(8, Math.floor((h * 7) / groups.length));
    s.fill(310, 47, 2, h, DIM);
    s.fill(310, 47, 2, t, CYAN);
  }
}
// NetUi::searchSummary: what each one found, ENTER for the versions
function searchSummary(s, groups) {
  header(s, s.tr('N_SEARCHING'), WHITE);
  foot(s, { keyboard: true });
  s.fill(0, 215, 200, 25, BAR);
  s.text(4, 222, s.tr('N_SUM_KEYS'), GREY, true);
  s.centered(160, 28, s.tr('N_SUM_TITLE'), GREEN);
  s.box(4, 46, 312, 164, PANEL, DIM);
  groups.slice(0, 8).forEach(([title, st, what], i) => {
    const y = 52 + i * 20;
    stateMark(s, 12, y + 2, st);
    s.text(26, y, title, WHITE);
    const c = st === 'fail' ? RED : /^[1-9]/.test(what) ? GREEN : GREY;
    s.text(306 - what.length * 6, y + 2, what, c, true);
    s.fill(10, y + 16, 298, 1, DIM);
  });
}

// a download from the versions screen: NetUi::message, then NetUi::transfer
function download(s, name, percent, line) {
  netFrame(s);
  s.centered(160, 110, s.tr('N_DOWNLOADING').replace('%s', name), WHITE);
  s.box(40, 140, 240, 12, PANEL, DIM);
  s.fill(42, 142, Math.floor((236 * percent) / 100), 8, CYAN);
  s.centered(160, 158, line, GREY);
}

// NetUi::qr: the modules of a QR code from tools/qr_preview.c (built once, with main/net/qrcodegen.c)
let qrTool;
function qrModules(text) {
  const { execFileSync } = require('child_process');
  if (!qrTool) {
    qrTool = path.join(ROOT, 'out', 'qr_preview');
    const zig = path.join(ROOT, '.tools/host/bin/python');
    const cc = fs.existsSync(zig) ? [zig, '-m', 'ziglang', 'cc'] : ['cc'];
    execFileSync(
      cc[0],
      [...cc.slice(1), '-O2', '-Imain/net', 'tools/qr_preview.c', 'main/net/qrcodegen.c', '-o', qrTool],
      {
        cwd: ROOT,
      },
    );
  }
  return execFileSync(qrTool, [text]).toString().trim().split('\n');
}
function qr(s, text) {
  const rows = qrModules(text),
    n = rows.length,
    scale = Math.max(1, Math.floor(108 / (n + 2))),
    size = (n + 2) * scale,
    x0 = 8 + Math.floor((120 - size) / 2),
    y0 = 30 + Math.floor((112 - size) / 2);
  s.fill(x0, y0, size, size, PURE_WHITE);
  rows.forEach((r, y) =>
    [...r].forEach((c, x) => c === '#' && s.fill(x0 + (x + 1) * scale, y0 + (y + 1) * scale, scale, scale, INK)),
  );
}
// NetUi::status: a QR code on the left, the network and the addresses on the right, what is going on below
function wifi(s, { ssid, ip, host = 'esp32loader', receiving, percent, events = [], pad, ap, ftp = 'on' }) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('N_TITLE'), WHITE);
  foot(s, { keyboard: true });
  // the keys, or the buttons of the pad on this screen (main/board/pad.cpp)
  const b = pad && buttons(pad),
    keys = pad && [b.wifi, b.boot, b.back];
  keysRow(
    s,
    s
      .tr('N_HELP')
      .split(/ {2,}/)
      .map((t, i) => [keys ? keys[i] : t.split(' ')[0], t.replace(/^\S+ /, '')]),
  );
  const right = (y, t, c) => s.text(140, y, t.length > 29 ? t.slice(0, 28) + '~' : t, c, true);
  if (ap) {
    qr(s, `WIFI:T:WPA;S:${ap.ssid};P:${ap.password};;`);
    right(36, s.tr('N_OWN_NETWORK').replace('%s', ap.ssid), WHITE);
    right(48, s.tr('N_PASSWORD').replace('%s', ap.password), YELLOW);
  } else {
    qr(s, `http://${ip}/`);
    right(36, s.tr('N_CONNECTED').replace('%s', ssid), GREEN);
  }
  const address = (y, scheme, name, c) => right(y, `  ${2 + scheme.length + name.length > 29 ? '' : scheme}${name}`, c);
  right(68, 'Web:', GREY);
  address(80, 'http://', `${host}.local`, CYAN);
  address(92, 'http://', ip, WHITE);
  if (ftp) {
    right(112, ftp === 'client' ? s.tr('N_FTP_CLIENT') : 'FTP:', ftp === 'client' ? GREEN : GREY);
    address(124, 'ftp://', ip, CYAN);
  }
  if (receiving) {
    s.centered(160, 150, s.tr('N_RECEIVING').replace('%s', receiving), WHITE, true);
    s.box(40, 163, 240, 8, PANEL, DIM);
    s.fill(42, 165, Math.floor((236 * percent) / 100), 4, CYAN);
  }
  events.slice(-3).forEach(([what, name], i, a) => {
    const c = what === 'N_REJECTED' ? RED : i === a.length - 1 ? GREEN : GREY;
    s.centered(160, 172 + (i + 3 - a.length) * 10, s.tr(what).replace('%s', name), c, true);
  });
}
// Screen::wifiPage: the WiFi mode starting. states: of the card, the WiFi, the web page, FTP and the network
function wifiStart(s, { states, ssid, keys }) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('N_TITLE'), WHITE);
  s.centered(160, 44, s.tr('N_STARTING'), AMBER);
  const names = ['N_START_CARD', 'N_START_RADIO', 'N_START_WEB', 'N_START_FTP', 'N_START_NETWORK'];
  s.box(28, 64, 264, states.length * 22 + 14, PANEL, DIM);
  foot(s, { keyboard: true });
  if (keys) s.centered(160, 203, s.tr('N_HELP'), GREY, true);
  states.forEach((st, i) => {
    const y = 74 + i * 22,
      value = i === 4 ? ssid : st === 'done' ? 'OK' : '';
    stateMark(s, 38, y + 2, st);
    s.text(54, y, s.tr(names[i]), st === 'wait' ? GREY : WHITE);
    s.text(282 - value.length * 6, y + 2, value, st === 'done' ? GREEN : st === 'work' ? YELLOW : GREY, true);
  });
}
function networks(s, list, sel, current) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('N_NETWORKS'), WHITE);
  const rows = [...list, [s.tr('N_HIDDEN')], [s.tr('N_ACCESS_POINT')]];
  rows.forEach(([name, rssi, open], i) => {
    const y = 46 + i * 16,
      on = i === sel;
    if (on) s.box(12, y - 3, 296, 15, DARK, CYAN);
    if (i >= list.length) {
      s.text(24, y, name, CYAN, true);
      return;
    }
    s.text(24, y, name, name === current ? GREEN : on ? WHITE : GREY, true);
    const bars = rssi > -55 ? 4 : rssi > -65 ? 3 : rssi > -75 ? 2 : 1;
    for (let b = 0; b < 4; b++) s.fill(268 + b * 5, y + 8 - b * 2, 3, 2 + b * 2, b < bars ? WHITE : DIM);
    if (!open) {
      s.fill(254, y + 3, 7, 6, AMBER);
      s.box(255, y, 5, 4, on ? DARK : BLACK, AMBER);
    }
  });
  s.centered(160, 204, s.tr('N_LIST_HELP'), GREY, true);
  foot(s, { keyboard: true });
}

// Screen::input: a line of text and the keyboard on the screen under it (osk.h, Screen::drawOsk)
const OSK_PAGES = [
  ['1234567890', 'qwertyuiop', 'asdfghjkl-', 'zxcvbnm._@'],
  ['1234567890', 'QWERTYUIOP', 'ASDFGHJKL-', 'ZXCVBNM._@'],
  ['!"#$%&\'()*', '+,/:;<=>?[', '\\]^`{|}~-_', '1234567890'],
];
function textInput(s, { title, value, secret = false, shown = !secret, page = 0, row = 0, col = 0, pad = true }) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, title, WHITE);
  const v = shown ? value : '*'.repeat(value.length);
  s.box(10, 26, 300, 22, BLACK, CYAN, 2);
  s.text(16, 31, v.slice(-35) + '_', WHITE);
  const X = 20,
    Y = 56,
    W = 28,
    H = 20;
  for (let r = 0; r < 4; r++)
    for (let c = 0; c < 10; c++) {
      const x = X + c * W,
        y = Y + r * H,
        on = row === r && col === c;
      s.box(x, y, W - 2, H - 2, on ? DARK : BLACK, on ? CYAN : DIM);
      s.text(x + (W - 2 - 8) / 2, y + 3, OSK_PAGES[page][r][c], on ? WHITE : GREY);
    }
  const first = [0, 2, 4, 6, 7, 8, 9, 10],
    labels = [
      page === 1 ? 'abc' : 'ABC',
      page === 2 ? 'abc' : '#+=',
      s.tr('N_OSK_SPACE'),
      '<-',
      shown ? '***' : 'abc',
      'ESC',
      'OK',
    ];
  labels.forEach((label, key) => {
    const x = X + first[key] * W,
      w = (first[key + 1] - first[key]) * W - 2,
      on = row === 4 && col === key;
    const own = key === 6 ? GREEN : key === 5 ? RED : CYAN;
    s.box(x, Y + 4 * H, w, H - 2, on ? DARK : BLACK, on ? CYAN : own === CYAN ? DIM : own);
    s.centered(x + Math.floor(w / 2), Y + 4 * H + 5, label, on ? WHITE : own, true);
  });
  s.centered(160, 164, s.tr(pad ? 'N_OSK_HELP' : 'N_INPUT_HELP'), GREY, true);
  if (!pad) s.centered(160, 178, s.tr('N_LAYOUT').replace('%s', 'US'), GREY, true);
  foot(s, { keyboard: !pad, pads: pad ? 1 : 0 });
}

// a step of the swap with its detail line and progress (Ui::step, Ui::progress)
function step(s, title, detail, percent) {
  panel(s);
  s.centered(160, 82, s.tr(title), WHITE, s.tr(title).length > 33);
  s.centered(160, 98, detail, CYAN, true);
  s.box(40, 124, 240, 18, PANEL, DIM);
  s.fill(42, 126, Math.floor((236 * percent) / 100), 14, CYAN);
  s.centered(160, 150, percent + '%', WHITE);
}

// The bottom of the menu: a row of keys and what they do, above a Spectrum stripe, then the foot (marks of
// keyboard and joysticks, board, site, version; video mode under them). keys: 'kbd', 'zx' (membrane), or a pad
// (buttons())
function footer(
  s,
  {
    keys,
    board,
    video,
    keyboard = false,
    membrane = false,
    btKeyboard = false,
    pads = 0,
    mouse = false,
    bt = 0,
    btConnected = 0,
    card,
    countdown,
  },
) {
  s.fill(0, 199, 320, 41, BLACK);
  if (countdown) {
    // the auto boot countdown takes the place of "Select an emulator"
    s.fill(0, 46, 320, 15, BLACK);
    s.centered(160, 48, s.tr('S_AUTOBOOT').replace('%d', countdown), YELLOW);
  }
  const b = keys !== 'kbd' && keys !== 'zx' && buttons(keys);
  keysRow(s, [
    [b ? b.boot : s.lang === 'fr' ? 'ENTRÉE' : 'ENTER', s.tr('S_H_BOOT')],
    [b ? b.options : 'O', s.tr('S_H_OPTIONS')],
    [b ? b.wifi : 'W', 'WiFi'],
    b ? [b.bluetooth, 'Bluetooth'] : [keys === 'zx' ? 'EDIT' : 'F1', s.tr('S_F_HELP')],
  ]);
  foot(s, { board, video, keyboard, membrane, btKeyboard, pads, mouse, bt, btConnected, card });
}

// Ui::message: the logo and one line (no card, no files)
function message(s, str) {
  header(s);
  s.centered(160, 110, s.tr(str), WHITE, true);
  versionLabel(s);
}

// versions on GitHub (U key of the WiFi mode), as NetUi::chooseOffer
// offers: [title, version, fit, older] with fit as Fit of fingerprint.h (0 fine, 1 not in the database,
// 2 needs PSRAM, 3 no ESPectrum+ keyboard, 4 old partitions) and older for a version before the ones of the card;
// [null, n] is the row that gets the n new ones; ask: the question before a download
function versions(s, offers, sel, ask = false) {
  s.fill(0, 0, 320, 240, BLACK);
  header(s, s.tr('N_VERSIONS'), WHITE);
  const WHY = [null, 'N_FIT_WHY_UNKNOWN', 'N_FIT_WHY_PSRAM', 'N_FIT_WHY_KEYBOARD', 'N_FIT_WHY_LAYOUT'];
  const tint = fit => (fit === 1 ? AMBER : RED);
  offers.forEach(([title, version, fit = 0, older = false], i) => {
    const y = 46 + i * 15,
      on = i === sel;
    if (on) s.box(8, y - 3, 304, 14, DARK, CYAN);
    if (title === null) {
      s.text(14, y, s.tr('N_UPDATE_ALL').replace('%d', version), on ? WHITE : GREEN, true);
      return;
    }
    s.text(14, y, title, on ? WHITE : GREY, true);
    s.text(80, y, version, fit ? tint(fit) : on ? WHITE : GREY, true);
    if (fit || older) {
      const label = s.tr(!fit ? 'N_OLDER' : fit === 1 ? 'N_FIT_UNKNOWN' : 'N_FIT_NO');
      s.text(306 - label.length * 6, y, label, fit ? tint(fit) : GREY, true);
    }
  });
  const fit = offers[sel][2] || 0;
  if (fit) {
    s.box(8, 171, 304, 28, BLACK, tint(fit));
    s.centered(160, 175, s.tr(WHY[fit]), tint(fit), true);
    s.centered(160, 186, s.tr(WHY[fit] + '2'), GREY, true);
  }
  s.centered(160, 204, s.tr('N_VERSIONS_HELP'), GREY, true);
  foot(s, { keyboard: true });
  if (fit && ask) {
    s.box(16, 84, 288, 64, BLACK, tint(fit), 2);
    s.centered(160, 92, s.tr(WHY[fit]), tint(fit), true);
    s.centered(160, 108, s.tr('N_FIT_ASK'), WHITE, true);
    s.centered(160, 128, s.tr('N_FIT_KEYS'), CYAN, true);
  }
}

// the version of version.txt runs on the board; the next minor one is "new" on GitHub (as tools/web_preview.js)
const CUR = VERSION.replace(/-.*/, '');
const NEXT = CUR.replace(/^(\d+)\.(\d+)\..*/, (m, a, b) => `${a}.${Number(b) + 1}.0`);
const FIT_OFFERS = [
  [null, 2],
  ['Loader', NEXT],
  ['ESPectrum', '1.6.pr1', 1],
  ['ESPectrum', '1.5'],
  ['ESPectrum', '1.0beta5', 4],
  ['CPCESP', '1.0'],
  ['CPCESP', '0.85', 2],
  ['CPCESP', '0.84.1', 0, true],
];
const ROMS_CHOSEN = [['Gosh Wonderful.rom', '16 KB'], ['Derby menu.rom', '16 KB + BASIC 48'], null];
const ROM_PICK = {
  title: '48K',
  path: '/ROMs/Spectrum',
  list: [
    ['Diagnostics', ''],
    ['Old', ''],
    ['128 Spanish.rom', '32 KB', true],
    ['Gosh Wonderful.rom', '16 KB'],
    ['Looking Glass.rom', '16 KB'],
    ['OpenSE.rom', '16 KB'],
  ],
  sel: 5,
  none: true,
};
const shots = [
  [
    '16-bluetooth-es',
    'es',
    s =>
      bluetooth(s, {
        pads: [
          ['8BitDo SN30 Pro', 0, false, 80],
          ['Xbox Wireless Controller', -1, false, -1],
          ['Pro Controller', 1, false, 30],
          ['Logitech K380', 2, true, 10],
        ],
        sel: 2,
      }),
  ],
  ...LANGS.flatMap(l => [
    [`36-info-${l}`, l, s => info(s, INFO_PLUS)],
    [`36-info-no-psram-${l}`, l, s => info(s, INFO_SMALL)],
  ]),
  ['18-bluetooth-off-es', 'es', s => bluetooth(s, { state: 'S_BT_OFF' })],
  [
    '17-bluetooth-pairing-en',
    'en',
    s => bluetooth(s, { pads: [['8BitDo SN30 Pro', 0, false, 100]], sel: 0, left: 47 }),
  ],
  [
    '20-foot-bluetooth-fr',
    'fr',
    s => {
      menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', keyboard: true, pads: 1 });
      foot(s, { board: 'TTGO VGA32', keyboard: true, pads: 1, bt: 1, btConnected: 2 });
    },
  ],
  [
    '21-foot-pairing-pt',
    'pt',
    s => {
      menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' });
      foot(s, { board: 'ESPectrum (PSRAM)', video: 'CRT 384x288 50Hz', bt: 2 });
    },
  ],
  ['19-options-bluetooth-it', 'it', s => options(s, 22)],
  ...['en', 'es', 'pt', 'it', 'fr'].flatMap(l => [
    [`22-roms-${l}`, l, s => customRoms(s, ROMS_CHOSEN, 0)],
    [`23-roms-explorer-${l}`, l, s => chooseRom(s, ROM_PICK)],
    [`24-options-roms-${l}`, l, s => options(s, 21)],
    [`32-options-integrations-${l}`, l, s => options(s, 14, { inside: false })],
    [`33-options-share-${l}`, l, s => options(s, 23)],
    [`35-options-audio-${l}`, l, s => options(s, 15)],
    [`35-options-audio-on-${l}`, l, s => options(s, 16)],
    [`33-options-bluetooth-${l}`, l, s => options(s, 24)],
    [`33-options-bt-on-${l}`, l, s => options(s, 22)],
    [`35-options-board-${l}`, l, s => options(s, 18)],
    [`34-options-verify-${l}`, l, s => options(s, 33)],
    [`37-numbers-${l}`, l, s => numberKeys(s, NUMBER_ROWS, 1)],
    [`38-number-${l}`, l, s => chooseNumber(s, 2, NUMBER_EMULATORS, NUMBER_VERSIONS, 4)],
    [`25-help-keys-${l}`, l, s => help(s)],
    [`26-slots-${l}`, l, s => slots(s, 5, ['S_SLOT_PUT'])],
    [`28-slots-replace-${l}`, l, askReplace],
    [`27-slots-menu-${l}`, l, s => slots(s, 3, ['S_SLOT_START', 'S_SLOT_PUT', 'S_SLOT_EMPTY'], 1)],
  ]),
  ['7-help-en', 'en', help],
  [
    '15-marks-es',
    'es',
    s =>
      menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', keyboard: true, pads: 2, date: 20250811 }),
  ],
  ['14-help-pad-it', 'it', s => help(s, 1)],
  ['14-help-icons-es', 'es', s => help(s, 2)],
  ['14-help-versions-es', 'es', s => help(s, 3)],
  ['14-help-keys-es', 'es', s => help(s, 0)],
  [
    '12-searching-es',
    'es',
    s =>
      searching(s, [
        ['Base de firmwares', 'done', '0 nuevas de 151'],
        ['Loader', 'done', '1 nuevas de 7'],
        [
          'ESPectrum',
          'work',
          'recibiendo 46 KB',
          [
            ['GitHub', 'work'],
            ['Web', 'wait'],
          ],
        ],
        [
          'CPCESP',
          'wait',
          'en espera',
          [
            ['GitHub', 'wait'],
            ['Web', 'wait'],
          ],
        ],
        ['MSPX', 'wait', 'en espera', [['GitHub', 'wait']]],
        ['ESPeccy', 'wait', 'en espera', [['GitHub', 'wait']]],
        ['CoCo', 'wait', 'en espera', [['GitHub', 'wait']]],
        ['Mac Plus', 'wait', 'en espera', [['GitHub', 'wait']]],
      ]),
  ],
  [
    '12-search-summary-es',
    'es',
    s =>
      searchSummary(s, [
        ['Base de firmwares', 'done', 'nada nuevo'],
        ['Loader', 'done', '1 nueva'],
        ['ESPectrum', 'done', '2 nuevas'],
        ['CPCESP', 'done', 'nada nuevo'],
        ['MSPX', 'done', '1 nueva'],
        ['ESPeccy', 'fail', 'error'],
        ['CoCo', 'done', 'nada nuevo'],
      ]),
  ],
  ['13-download-es', 'es', s => download(s, 'ESPectrum.1.4.15.bin', 38, '620 KB / 1.5 MB   124 KB/s')],
  ['readme-versions', 'en', s => versions(s, FIT_OFFERS, 2)],
  [
    '10-flash-es',
    'es',
    s => {
      menu(s, { sel: 1, ver: index(1, '0.90.pr9'), loaded: 'espectrum-1.4.11' });
      step(s, 'S_FLASHING', 'CPCESP.0.90.pr4, desde all.zip', 47);
    },
  ],
  [
    'readme-osk',
    'en',
    s =>
      textInput(s, {
        title: s.tr('N_PASS_PROMPT').replace('%s', 'Home'),
        value: 'my-wifi',
        secret: true,
        row: 2,
        col: 4,
      }),
  ],
  [
    'osk-es',
    'es',
    s =>
      textInput(s, {
        title: s.tr('N_PASS_PROMPT').replace('%s', 'Home'),
        value: 'Contra#2026',
        shown: true,
        page: 2,
        row: 4,
        col: 6,
      }),
  ],
  [
    'osk-es-keyboard',
    'es',
    s => textInput(s, { title: s.tr('N_NAME_PROMPT'), value: 'MyNetw', pad: false, row: 1, col: 3 }),
  ],
  [
    'readme-wifi',
    'en',
    s =>
      wifi(s, {
        ssid: 'Home',
        ip: '192.168.1.57',
        receiving: 'ESPectrum.1.5.bin',
        percent: 62,
        events: [
          ['N_DELETED', 'ESPectrum.1.4.pr1.bin'],
          ['N_RECEIVED', 'CPCESP-1.0.zip'],
        ],
      }),
  ],
  [
    'readme-networks',
    'en',
    s =>
      networks(
        s,
        [
          ['Home', -48, false],
          ['Home-5G', -61, false],
          ['Neighbours', -79, false],
          ['Cafe guests', -70, true],
        ],
        0,
        'Home',
      ),
  ],
  [
    '9-wifi-es',
    'es',
    s => wifi(s, { ssid: 'Casa', ip: '192.168.1.57', events: [['N_RECEIVED', 'MSPX.0.28.alpha.bin']] }),
  ],
  [
    '22-upg-es',
    'es',
    s => menu(s, { sel: 0, ver: index(0, '1.5.pr3'), loaded: '', check: 'ok', origin: 'private', upg: true }),
  ],
  [
    '23-origins',
    'en',
    s => {
      s.fill(0, 0, 320, 240, BLACK);
      ['github', 'patreon', 'web', 'private'].forEach((o, i) => {
        icon(s, 120, 60 + i * 24, 'origin:' + o);
        s.text(136, 60 + i * 24, o, WHITE, true);
      });
    },
  ],
  [
    'readme-menu',
    'en',
    s =>
      menu(s, {
        tick: 90,
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        countdown: 3,
        check: 'ok',
        origin: 'github',
        keyboard: true,
        pads: 1,
        bt: 1,
        btConnected: 2,
      }),
  ],
  [
    'readme-bluetooth',
    'en',
    s =>
      bluetooth(s, {
        pads: [
          ['8BitDo SN30 Pro', 0, false, 80],
          ['Xbox Wireless Controller', -1, false, -1],
          ['Pro Controller', 1, false, 30],
          ['Logitech K380', 2, true, 60],
        ],
        sel: 1,
      }),
  ],
  ['readme-help', 'en', s => help(s, 1)],
  ['readme-numbers', 'en', s => numberKeys(s, NUMBER_ROWS, 1)],
  ['readme-custom-roms', 'en', s => customRoms(s, ROMS_CHOSEN, 0)],
  ['readme-custom-roms-explorer', 'en', s => chooseRom(s, ROM_PICK)],
  [
    'marks-es',
    'es',
    s =>
      menu(s, {
        tick: 90,
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        membrane: true,
        mouse: true,
        pads: ['atari', 'md'],
        bt: 1,
        btConnected: 1,
      }),
  ],
  [
    'marks-bt-es',
    'es',
    s =>
      menu(s, {
        tick: 90,
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        keyboard: true,
        pads: ['bt', 'md'],
        bt: 1,
        btConnected: 1,
      }),
  ],
  [
    'pads-menu-db9-es',
    'es',
    s => menu(s, { tick: 90, sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', pads: 1, keys: 'pad' }),
  ],
  [
    'pads-menu-bt-es',
    'es',
    s =>
      menu(s, {
        tick: 90,
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        bt: 1,
        btConnected: 1,
        keys: 'bt',
      }),
  ],
  ['wifi-start-es', 'es', s => wifiStart(s, { ssid: 'Casa', states: ['done', 'work', 'wait', 'wait', 'wait'] })],
  [
    'wifi-join-es',
    'es',
    s => wifiStart(s, { ssid: 'Casa', states: ['done', 'done', 'done', 'done', 'work'], keys: true }),
  ],
  ...['atari', 'xbox', 'nintendo', 'ps3', 'ps4', 'ps5'].flatMap(k => [
    [
      `pads-menu-${k}-es`,
      'es',
      s =>
        menu(s, {
          layout: 'cards',
          tick: 90,
          sel: 0,
          ver: index(0, '1.4.11'),
          loaded: 'espectrum-1.4.11',
          filter: 9,
          keys: k,
        }),
    ],
    [`pads-wifi-${k}-es`, 'es', s => wifi(s, { ssid: 'Casa', ip: '192.168.1.57', pad: k })],
    [`pads-help-${k}-es`, 'es', s => help(s, 1, false, k === 'atari' ? 'bt' : k)],
  ]),
  ...LANGS.flatMap(l => [
    [`37-options-versions-${l}`, l, s => options(s, 7)],
    [`37-options-video-${l}`, l, s => options(s, 9)],
    ...[34, 35, 36, 37, 38].map(n => [`37-options-system-${n}-${l}`, l, s => options(s, n)]),
  ]),
  ['pads-wifi-db9-es', 'es', s => wifi(s, { ssid: 'Casa', ip: '192.168.1.57', pad: 'pad' })],
  [
    'readme-menu-one',
    'en',
    s => menu(s, { list: LIST.slice(0, 1), tick: 90, sel: 0, ver: index(0, '1.4.11'), loaded: '' }),
  ],
  ['readme-menu-two', 'en', s => menu(s, { list: LIST.slice(0, 2), tick: 90, sel: 1, ver: 0, loaded: '' })],
  ['readme-menu-empty', 'en', s => menu(s, { list: [], sel: 0, ver: 0, loaded: '' })],
  ['readme-extras-1', 'en', s => menu(s, { list: EXTRA, tick: 60, sel: 3, ver: 0, loaded: '' })],
  ['readme-extras-2', 'en', s => menu(s, { list: EXTRA, tick: 20, sel: 20, ver: 0, loaded: '' })],
  ['readme-sd', 'en', s => message(s, 'S_INSERT_SD')],
  [
    'readme-menu-carousel',
    'en',
    s => menu(s, { layout: 'carousel', tick: 60, sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' }),
  ],
  [
    'readme-menu-cards',
    'en',
    s => menu(s, { layout: 'cards', tick: 90, sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' }),
  ],
  [
    'readme-menu-minimal',
    'en',
    s => menu(s, { layout: 'minimal', tick: 90, sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' }),
  ],
  [
    'menu-minimal-es',
    'es',
    s =>
      menu(s, {
        layout: 'minimal',
        tick: 90,
        sel: 1,
        ver: 0,
        loaded: 'espectrum-1.4.11',
        check: 'ok',
        origin: 'github',
        keyboard: true,
        pads: ['md', 'bt'],
        bt: 1,
        btConnected: 1,
      }),
  ],
  ['readme-options', 'en', s => options(s, 15)],
  ['readme-video', 'en', s => videoModes(s, 6, 1, true)],
  ['readme-video-own', 'en', s => videoModes(s, 6, 6, true, 'CPCESP')],
  ['8-scan-es', 'es', scan],
  ['7-help-es', 'es', help],
  ['help-pad-es', 'es', s => help(s, 1)],
  ['list-emulators-es', 'es', s => menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' })],
  ['list-versions-es', 'es', s => menu(s, { versions: true, sel: 0, ver: index(0, '1.4.11'), loaded: '' })],
  ['list-emulators-fr', 'fr', s => menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11' })],
  ['list-versions-fr', 'fr', s => menu(s, { versions: true, sel: 0, ver: index(0, '1.4.11'), loaded: '' })],
  ['list-help-keys-es', 'es', s => help(s, 0, true)],
  ['list-help-pad-es', 'es', s => help(s, 1, true)],
  ['1-menu-es', 'es', s => menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', countdown: 4 })],
  ['2-prerelease-en', 'en', s => menu(s, { sel: 1, ver: index(1, '0.90.pr9'), loaded: 'espectrum-1.4.11' })],
  ['3-incompatible-fr', 'fr', s => menu(s, { sel: 0, ver: index(0, '1.0rc1.1.villena'), loaded: '' })],
  [
    '4-copy-pt',
    'pt',
    s => {
      menu(s, { sel: 2, ver: 0, loaded: 'mspx-0.1.alpha' });
      ask(s, 'MSPX.0.1.alpha');
    },
  ],
  [
    '5-video-it',
    'it',
    s => {
      menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: '' });
      keepMode(s);
    },
  ],
  ['30-options-top-es', 'es', s => options(s, 4)],
  ['34-versions-fit-unknown-es', 'es', s => versions(s, FIT_OFFERS, 2)],
  ['35-versions-fit-no-fr', 'fr', s => versions(s, FIT_OFFERS, 4)],
  ['36-versions-fit-ask-es', 'es', s => versions(s, FIT_OFFERS, 6, true)],
  ['32-first-language-es', 'es', s => firstLanguage(s, 1, 10)],
  ['readme-first-language', 'en', s => firstLanguage(s, 0, 7)],
  ['33-first-language-fr', 'fr', s => firstLanguage(s, 4, 6)],
  ['31-options-down-es', 'es', s => options(s, 15)],
  ['31-options-ftp-es', 'es', s => options(s, 25)],
  ['31-options-ftp-fr', 'fr', s => options(s, 27)],
  ['31-options-sections-es', 'es', s => options(s, 10, { inside: false })],
  ['31-options-moving-fr', 'fr', s => options(s, 12, { moving: true })],
  [
    '40-menu-carousel-es',
    'es',
    s =>
      menu(s, {
        layout: 'carousel',
        tick: 60,
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        countdown: 4,
      }),
  ],
  [
    '41-menu-cards-es',
    'es',
    s =>
      menu(s, { layout: 'cards', tick: 90, sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', countdown: 4 }),
  ],
  ['42-wifi-ap-es', 'es', s => wifi(s, { ap: { ssid: 'ESP32-Loader', password: 'retro1234' }, ip: '192.168.4.1' })],
  [
    '27-stats-es',
    'es',
    s => {
      menu(s, {
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        keyboard: true,
        bt: 1,
        btConnected: 2,
        video: 'CRT 384x288 50Hz',
      });
      statsPanel(s, [
        ['RAM', '112K/64K min 98K'],
        ['PS', '3.9M/3.9M'],
        ['CPU', '12%/34%  240 MHz'],
        ['Pil', 'main 2K btstac 3K'],
      ]);
    },
  ],
  [
    '28-stats-low-es',
    'es',
    s => {
      menu(s, { sel: 1, ver: index(1, '0.90.pr9'), loaded: '', board: 'Villena (sin PSRAM)' });
      statsPanel(s, [
        ['RAM', '19K/8K min 6K', RED],
        ['PS', '-', GREY],
        ['CPU', '71%/95%  240 MHz', AMBER],
        ['Pil', 'main 0.4K httpd 1K', RED],
      ]);
    },
  ],
  [
    '26-keyboards-es',
    'es',
    s =>
      menu(s, {
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        keyboard: true,
        membrane: true,
        btKeyboard: true,
        pads: 2,
        bt: 1,
        btConnected: 2,
      }),
  ],
  [
    '24-box-es',
    'es',
    s =>
      menu(s, {
        sel: 0,
        ver: index(0, '1.4.11'),
        loaded: 'espectrum-1.4.11',
        check: 'ok',
        origin: 'github',
        date: 20250811,
      }),
  ],
  [
    '25-box-pr-es',
    'es',
    s => menu(s, { sel: 0, ver: index(0, '1.5.pr3'), loaded: '', check: 'known', origin: 'patreon', date: 20260405 }),
  ],
  [
    '26-card-short-es',
    'es',
    s => menu(s, { sel: 0, ver: 0, loaded: '', keyboard: true, card: ['410 MB', 1, 'short'] }),
  ],
  [
    '27-card-full-fr',
    'fr',
    s =>
      menu(s, {
        sel: 0,
        ver: 0,
        loaded: '',
        layout: 'carousel',
        board: 'Olimex SBC',
        keyboard: true,
        membrane: true,
        btKeyboard: true,
        mouse: true,
        pads: ['md', 'bt'],
        bt: 1,
        btConnected: 3,
        card: ['32 MB', 1, 'full'],
      }),
  ],
  [
    '28-list-problem-es',
    'es',
    s => menu(s, { sel: 2, ver: 0, loaded: '', keyboard: true, problem: s.tr('S_NO_ZX_KEYBOARD') }),
  ],
  ['6-crt-es', 'es', s => menu(s, { sel: 2, ver: 0, loaded: 'mspx-0.27.683.1.alpha', video: 'CRT 384x288 50Hz' })],
];
for (const e of LIST) console.log(e.key + ': ' + e.versions.join(' | '));

(async () => {
  const out = path.join(ROOT, 'out', 'preview');
  fs.mkdirSync(out, { recursive: true });
  const browser = await chromium.launch();
  const page = await browser.newPage();
  const all = [];
  // top: only the screen below that line (crops of the foot)
  const png = async (name, images, cols, scale, top = 0) => {
    const url = await page.evaluate(
      ({ images, cols, scale, top }) => {
        const c = document.createElement('canvas'),
          gap = 8,
          W = 320 * scale,
          H = (240 - top) * scale;
        c.width = cols * W + (cols - 1) * gap;
        c.height = Math.ceil(images.length / cols) * (H + gap) - gap;
        const g = c.getContext('2d');
        g.fillStyle = '#777';
        g.fillRect(0, 0, c.width, c.height);
        g.imageSmoothingEnabled = false;
        images.forEach((rgb, n) => {
          const t = document.createElement('canvas');
          t.width = 320;
          t.height = 240;
          const d = new ImageData(320, 240);
          for (let i = 0; i < 76800; i++) d.data.set([rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 255], i * 4);
          t.getContext('2d').putImageData(d, 0, 0);
          g.drawImage(t, 0, top, 320, 240 - top, (n % cols) * (W + gap), Math.floor(n / cols) * (H + gap), W, H);
        });
        return c.toDataURL();
      },
      { images, cols, scale, top },
    );
    fs.writeFileSync(path.join(out, `${name}.png`), Buffer.from(url.split(',')[1], 'base64'));
  };
  if (process.env.FOOTER) {
    const sheet = [];
    for (const lang of LANGS) {
      const configs = [
        { keys: 'kbd', board: 'TTGO VGA32', video: 'VGA 384x288 60Hz', keyboard: true, pads: 2, countdown: 3 },
        { keys: 'zx', board: 'ESPectrum+', video: 'CRT 384x288 50Hz', membrane: true },
        { keys: 'pad', board: 'Olimex SBC', video: 'VGA 720x576 50Hz', keyboard: true, pads: 1 },
      ];
      for (const c of configs) {
        const s = screen(lang);
        menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', ...c });
        sheet.push([...s.px]);
      }
    }
    await png('footer', sheet, 3, 2, 140);
    await browser.close();
    return;
  }
  // only some: PREVIEW_ONLY, a regular expression of their names
  const only = process.env.PREVIEW_ONLY ? new RegExp(process.env.PREVIEW_ONLY) : null;
  // the menu in each theme (Options, Appearance), side by side
  if (!only || only.test('themes')) {
    const sheet = [];
    for (const name of Object.keys(THEMES)) {
      setTheme(name);
      const s = screen('en');
      menu(s, { sel: 0, ver: index(0, '1.4.11'), loaded: 'espectrum-1.4.11', countdown: 4, keyboard: true });
      sheet.push([...s.px]);
    }
    setTheme(process.env.PREVIEW_THEME || 'grafito');
    await png('themes', sheet, 2, 2);
    // the name of the loader as Screen::bigLogo draws it (screen saver, thanks), for the README
    const logo = screen('en');
    logo.fill(0, 0, 320, 240, INK);
    const big = (x, y, str, f, scale, c) =>
      [...str].forEach((ch, n) => {
        for (let j = 0; j < f.h; j++)
          for (let i = 0; i < f.w; i++)
            if (f.data[ch.charCodeAt(0) * f.h + j] & (0x80 >> i))
              logo.fill(x + (n * f.w + i) * scale, y + j * scale, scale, scale, c);
      });
    const X0 = 49,
      Y0 = 8;
    logo.fill(X0, Y0, 26, 20, CYAN);
    logo.fill(X0 + 4, Y0 + 4, 18, 9, INK);
    logo.fill(X0 + 4, Y0 + 20, 18, 7, CYAN);
    for (let i = 0; i < 4; i++) logo.fill(X0 + 6 + i * 4, Y0 + 23, 2, 4, INK);
    big(X0 + 32, Y0 + 1, 'EMU', BIG, 2, CYAN);
    big(X0 + 90, Y0 + 1, 'LOADER', BIG, 2, WHITE);
    big(X0 + 192, Y0 + 15, 'ESP32', SMALL, 1, GREY);
    const url = await page.evaluate(
      rgb => {
        const W = 320,
          H = 44,
          scale = 3,
          t = document.createElement('canvas');
        t.width = W;
        t.height = H;
        const d = new ImageData(W, H);
        for (let i = 0; i < W * H; i++) d.data.set([rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 255], i * 4);
        t.getContext('2d').putImageData(d, 0, 0);
        const c = document.createElement('canvas');
        c.width = W * scale;
        c.height = H * scale;
        const g = c.getContext('2d');
        g.imageSmoothingEnabled = false;
        g.drawImage(t, 0, 0, c.width, c.height);
        return c.toDataURL();
      },
      [...logo.px.subarray(0, 320 * 44 * 3)],
    );
    fs.writeFileSync(path.join(out, 'logo.png'), Buffer.from(url.split(',')[1], 'base64'));
  }
  for (const [name, lang, draw] of shots) {
    if (only && !only.test(name)) continue;
    const s = screen(lang);
    draw(s);
    all.push([...s.px]);
    await png(name, [all.at(-1)], 1, 3);
  }
  if (!only) await png('all', all, 2, 2);
  await browser.close();
})().catch(e => {
  console.error(e.stack);
  process.exit(1);
});
