// Serves the site of GitHub Pages (web/) with a simulated versions.json and checks it in a browser.
// The home page: its texts, links, screenshots and width in each language. The installer: no
// script errors, the versions listed (test versions behind their checkbox), the MD5 the page gives
// esptool-js, in each language. Saves out/preview/installer-<lang>.png and home-<lang>-<width>.png. The board itself (Web Serial)
// is not simulated: that is checked on a real board.
//   node tools/installer_preview.js
const fs = require('fs');
const http = require('http');
const path = require('path');
const crypto = require('crypto');
const { chromium } = require('playwright');

const WEB = path.join(__dirname, '..', 'web');
const OUT = path.join(__dirname, '..', 'out', 'preview');
const image = crypto.randomBytes(200000);
// as tools/pages_site.py leaves it: the latest three releases, and a test version newer than them
const VERSIONS = [
  ['1.2.0-beta1', '2027-01-15'],
  ['1.1.0', '2026-12-28'],
  ['1.0.9', '2026-12-23'],
  ['1.0.8', '2026-12-22'],
].map(([version, date]) => ({
  version,
  tag: `v${version}`,
  prerelease: version.includes('-'),
  date,
  file: `firmware/v${version}/loader-full-${version}.bin`,
  size: image.length,
  sha256: crypto.createHash('sha256').update(image).digest('hex'),
}));
let tests = true; // whether a test version is published
const TYPES = {
  '.svg': 'image/svg+xml',
  '.png': 'image/png',
  '.html': 'text/html',
  '.js': 'text/javascript',
  '.json': 'application/json',
};

const server = http.createServer((req, res) => {
  const url = decodeURIComponent(req.url.split('?')[0]);
  if (url === '/versions.json') {
    res.setHeader('Content-Type', 'application/json');
    return res.end(JSON.stringify(VERSIONS.filter(v => tests || !v.prerelease)));
  }
  if (url.startsWith('/firmware/')) return res.end(image);
  const root = url.startsWith('/images/') ? path.join(__dirname, '..', 'docs') : WEB;
  const file = path.join(root, url.endsWith('/') ? url + 'index.html' : url);
  if (!file.startsWith(root) || !fs.existsSync(file)) {
    res.statusCode = 404;
    return res.end();
  }
  res.setHeader('Content-Type', TYPES[path.extname(file)] || 'application/octet-stream');
  fs.createReadStream(file).pipe(res);
});

const LANGS = ['en', 'es', 'pt', 'it', 'fr'];
let failed = 0;
const check = (ok, what) => {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}`);
  if (!ok) failed++;
};

async function home(browser, base) {
  const english = {};
  for (const lang of LANGS) {
    for (const width of [360, 1280]) {
      const page = await browser.newPage({ viewport: { width, height: 800 }, locale: lang });
      const errors = [];
      page.on('pageerror', e => errors.push(e.message));
      page.on('console', m => {
        if (m.type() === 'error') errors.push(m.text());
      });
      await page.goto(base);
      const name = `home, ${lang}, ${width}`;
      check((await page.inputValue('#lang')) === lang, `${name}: the language of the browser`);
      const texts = await page.$$eval('[data-t]', all => all.map(e => [e.dataset.t, e.textContent]));
      if (lang === 'en') Object.assign(english, Object.fromEntries(texts));
      const missing = texts.filter(([, text]) => !text || text === 'undefined').map(([key]) => key);
      const same = texts.filter(([key, text]) => key.endsWith('-text') && text === english[key]);
      check(!missing.length && (lang === 'en' || !same.length), `${name}: every text ${missing.join(' ')}`);
      const broken = await page.$$eval('img', async all => {
        for (const i of all) i.loading = 'eager';
        await Promise.all(all.map(i => i.decode().catch(() => {})));
        return all.filter(i => !i.naturalWidth).map(i => i.src);
      });
      check(!broken.length, `${name}: the images ${broken.join(' ')}`);
      const wide = await page.evaluate(() => document.documentElement.scrollWidth - innerWidth);
      check(wide <= 0, `${name}: nothing wider than the screen`);
      await page.screenshot({ path: path.join(OUT, `home-${lang}-${width}.png`), fullPage: true });
      if (width === 1280) {
        const other = lang === 'fr' ? 'it' : 'fr';
        await page.selectOption('#lang', other);
        await page.click('#install');
        await page.waitForURL(base + 'install/');
        check((await page.inputValue('#lang')) === other, `${name}: the installer opens in the language chosen`);
        await page.goto(`${base}?lang=es`);
        check((await page.inputValue('#lang')) === 'es', `${name}: the language of the address`);
      }
      check(errors.length === 0, `${name}: no script errors ${errors.join(' | ')}`);
      await page.close();
    }
  }
}

server.listen(0, async () => {
  const base = `http://127.0.0.1:${server.address().port}/`;
  const browser = await chromium.launch();
  fs.mkdirSync(OUT, { recursive: true });
  await home(browser, base);
  for (const lang of LANGS) {
    const page = await browser.newPage({ viewport: { width: 900, height: 1000 }, locale: lang });
    const errors = [];
    page.on('pageerror', e => errors.push(e.message));
    page.on('console', m => {
      if (m.type() === 'error') errors.push(m.text());
    });
    await page.goto(base + 'install/');
    await page.waitForFunction(() =>
      [...document.querySelectorAll('#version option')].some(o => o.value.startsWith('v')),
    );
    const stable = await page.$$eval('#version option', o => o.map(x => x.value));
    check(stable.join() === 'v1.1.0,v1.0.9,v1.0.8', `${lang}: only the releases by default, newest first`);
    await page.check('#tests');
    const all = await page.$$eval('#version option', o => o.map(x => x.value));
    check(all.length === 4 && all[0] === 'v1.2.0-beta1', `${lang}: test versions with the checkbox, newest first`);
    await page.uncheck('#tests');
    const title = await page.textContent('[data-t=s2]');
    const second = { en: /^Connection/, es: /^Conexión/, pt: /^Ligação/, it: /^Collegamento/, fr: /^Connexion/ };
    check(second[lang].test(title), `${lang}: texts in the language`);
    const bauds = await page.$$eval('#baud option', o => o.map(x => x.value));
    check(bauds.join() === '115200,230400,460800,921600', `${lang}: the port speeds`);
    check((await page.inputValue('#baud')) === '460800', `${lang}: 460800 by default`);
    check((await page.inputValue('#lang')) === lang, `${lang}: the language menu shows it`);
    check(
      (await page.$$eval('[data-t=driver] a', a => a.map(x => x.href))).join() ===
        'https://www.wch-ic.com/downloads/CH341SER_ZIP.html,https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers',
      `${lang}: the drivers of CH340 and CP210x are links`,
    );
    check(
      (await page.getAttribute('header a.repo', 'href')) === 'https://github.com/bmo00/emu-loader-esp32',
      `${lang}: the repository in the header`,
    );
    check(
      (await page.isDisabled('#install')) && (await page.isDisabled('#backup')),
      `${lang}: board actions wait for a connection`,
    );
    // the microSD card must be out before anything touches the board
    check(await page.isDisabled('#connect'), `${lang}: Connect waits for the card to be out`);
    await page.check('#sdout');
    const serial = await page.evaluate(() => 'serial' in navigator);
    check((await page.isDisabled('#connect')) === !serial, `${lang}: Connect once the card is out`);
    const notes = await page.getAttribute('#notes a', 'href');
    check(notes && notes.endsWith('/releases/tag/v1.1.0'), `${lang}: link to the notes`);
    for (const n of [0, 63, 64, 1000, 65537]) {
      const data = crypto.randomBytes(n);
      const got = await page.evaluate(d => window.md5hex(new Uint8Array(d)), [...data]);
      check(got === crypto.createHash('md5').update(data).digest('hex'), `${lang}: MD5 of ${n} bytes`);
    }
    // with no test version published, as the picture of the documentation shows it
    tests = false;
    await page.reload();
    await page.waitForFunction(() => document.querySelectorAll('#version option').length === 3);
    tests = true;
    check(await page.isHidden('#tests'), `${lang}: no checkbox without test versions`);
    await page.check('#sdout');
    await page.screenshot({ path: path.join(OUT, `installer-${lang}.png`), fullPage: true });
    check(errors.length === 0, `${lang}: no script errors${errors.length ? ': ' + errors.join(' | ') : ''}`);
    await page.close();
  }
  await browser.close();
  server.close();
  console.log(failed ? `${failed} checks failed` : 'all checks passed');
  process.exit(failed ? 1 : 0);
});
