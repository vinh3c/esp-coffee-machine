// Builds dist/index.html, the one file that the firmware embeds.
//
// Style, script and the first view are all inside it. A browser that has stored
// the page can then open it while the board is off, and can never combine a page
// with the script of another firmware.
import { readFile, writeFile } from 'node:fs/promises';
import { build, createServer, type Rollup } from 'vite';

const { output } = (await build({ logLevel: 'warn', build: { modulePreload: false } })) as Rollup.RollupOutput;

const scripts = output.filter(file => file.type === 'chunk');
const styles = output.filter(file => file.type === 'asset' && file.fileName.endsWith('.css')) as Rollup.OutputAsset[];
if (scripts.length !== 1 || styles.length !== 1) throw new Error('Expected one script and one style');
const script = scripts[0].code.trim();
if (/<\/script|<!--/i.test(script)) throw new Error('The script cannot be placed inside the page');

// What the app shows before its first answer from the board, as plain HTML: it is
// on screen before the script runs.
const server = await createServer({ server: { middlewareMode: true }, appType: 'custom', logLevel: 'warn' });
const { firstView } = await server.ssrLoadModule('/src/firstView.tsx');
const view: string = firstView();
await server.close();

function replace(text: string, from: string, to: string) {
  if (text.split(from).length !== 2) throw new Error(`Expected one ${from}`);
  return text.split(from).join(to);
}
let page = (await readFile('index.html', 'utf8')).replaceAll('\r\n', '\n');
page = replace(page, '</head>', `<style>${String(styles[0].source).trim()}</style>\n</head>`);
page = replace(page, '<main id="app"></main>', `<main id="app">${view}</main>`);
page = replace(page, '<script type="module" src="/src/main.tsx"></script>', `<script type="module">${script}</script>`);
// main/web_server.cpp fills in the markers only before the style.
if (page.slice(page.indexOf('<style>')).match(/__(NAME|VERSION|BUILD)__/)) throw new Error('Marker outside the head');
await writeFile('dist/index.html', page);
console.log(`dist/index.html: ${Math.round(Buffer.byteLength(page) / 1024)} KB`);
