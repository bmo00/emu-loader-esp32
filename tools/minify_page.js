// Minifies the page of the WiFi mode (called by make_page.py): its HTML, its CSS and its script, with
// every name of the script shortened but the ones that tools/web_preview.js uses. The table of texts,
// which has the five languages of each text together, goes with each language apart: the words of a
// language compress better next to each other. The page puts the table back when it opens.
//
// Usage: node tools/minify_page.js < page.html > page.min.html   (packages: npm install --prefix tools)
const fs = require('fs');
const terser = require('terser');
const lightningcss = require('lightningcss');

const LANGUAGES = 5;
// the order that compresses best: the most alike, together
const ORDER = [0, 4, 3, 1, 2];
const SEPARATOR = '~';
// what web_preview.js reads or changes from outside
const KEPT = ['T', 'files', 'last', 'lang', 'fitDraw'];

function fail(text) {
  console.error(`minify_page.js: ${text}`);
  process.exit(1);
}

// The contents of the only <tag> of the page, and the page with `mark` in their place
function cut(page, tag, mark) {
  const parts = page.split(new RegExp(`<${tag}>|</${tag}>`));
  if (parts.length !== 3) fail(`one <${tag}> without attributes expected`);
  return [parts[1], `${parts[0]}<${tag}>${mark}</${tag}>${parts[2]}`];
}

// The script with its table of texts, T, written with each language apart
function byLanguage(script) {
  const found = script.match(/^( *)const T = (\{\n[\s\S]*?\n\1\});\n/m);
  if (!found) fail('the table of texts, const T, was not found');
  const table = new Function(`return ${found[2]}`)();
  const keys = Object.keys(table);
  for (const key of keys) {
    const texts = table[key];
    if (!Array.isArray(texts) || texts.length !== LANGUAGES || texts.some(t => typeof t !== 'string'))
      fail(`the text ${key} is not in ${LANGUAGES} languages`);
    if (/\s/.test(key) || texts.some(t => t.includes(SEPARATOR)))
      fail(`the text ${key} has a separator (${SEPARATOR})`);
  }
  const packed = ORDER.map(l => JSON.stringify(keys.map(key => table[key][l]).join(SEPARATOR)));
  const row = Array.from({ length: LANGUAGES }, (_, l) => `c[${ORDER.indexOf(l)}][i]`);
  const code = `const T = {};
{
  const c = [${packed}].map(s => s.split('${SEPARATOR}'));
  ${JSON.stringify(keys.join(' '))}.split(' ').forEach((k, i) => (T[k] = [${row}]));
}
`;
  const unpacked = new Function(`${code}return T`)();
  if (JSON.stringify(unpacked) !== JSON.stringify(table)) fail('the table of texts does not come back the same');
  return script.replace(found[0], () => code);
}

async function main() {
  // it has no CommonJS version
  const { minify } = await import('html-minifier');
  let [css, page] = cut(fs.readFileSync(0, 'utf8'), 'style', '@@CSS@@');
  let script;
  [script, page] = cut(page, 'script', '@@SCRIPT@@');

  css = lightningcss.transform({ filename: 'page.css', code: Buffer.from(css), minify: true }).code.toString();
  script = (
    await terser.minify(byLanguage(script), {
      ecma: 2020,
      compress: { ecma: 2020, passes: 5, toplevel: true, top_retain: KEPT },
      mangle: { toplevel: true, reserved: KEPT },
      format: { ecma: 2020 },
    })
  ).code;
  page = await minify(page, {
    collapseWhitespace: true,
    collapseBooleanAttributes: true,
    decodeEntities: true,
    removeAttributeQuotes: true,
    removeComments: true,
    removeOptionalTags: true,
    removeRedundantAttributes: true,
    sortAttributes: true,
  });
  for (const [mark, text] of [
    ['@@CSS@@', css],
    ['@@SCRIPT@@', script],
  ]) {
    if (page.split(mark).length !== 2) fail(`${mark} was lost`);
    page = page.replace(mark, () => text);
  }
  process.stdout.write(page);
}

main().catch(error => fail(error.stack));
