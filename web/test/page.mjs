// Usa el codigo de la propia pagina (web/dist/index.html) para volar en Node lo mismo que ve el visitante.
import { readFileSync } from 'node:fs';
export const root = new URL('../../', import.meta.url);
export const read = p => readFileSync(new URL(p, root), 'utf8');
const html = read('web/dist/index.html');
const cut = (a, b) => { const i = html.indexOf(a), j = html.indexOf(b, i); if (i < 0 || j < 0) throw new Error(`No encuentro ${a}`); return html.slice(i, j); };
const mod = new WebAssembly.Module(readFileSync(new URL('web/dist/sim.wasm', root)));
export const { FN, I, make, ESC, GP } = new Function('mod',
  cut('const FN=', 'let S,cur=0') + cut('const GP=', "$('fs')") + ';MOD=mod;return{FN,I,make,ESC,GP}')(mod);
