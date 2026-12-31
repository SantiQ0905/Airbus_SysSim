// Clasifica las 46 fallas volandolas contra el mismo vuelo sin ella, y exige que la pagina diga lo mismo.
//   node web/test/faults.mjs
import assert from 'node:assert/strict';
import { FN, GP, I, make, read } from './page.mjs';

const manual = s => { s.in[I.pitch] = .2; s.in[I.roll] = .1; s.in[I.thr] = .8; };
const PROFILES = [
  ['crucero con AP', [], s => { const n = s.in; n[I.spd] = n[I.hdg] = n[I.alt] = n[I.ath] = 1; n[I.tspd] = 260; n[I.thdg] = 30; n[I.talt] = 10500; }],
  ['vuelo manual', [], manual],
  ['ley directa, baja velocidad', ['elac1_fail', 'elac2_fail'], s => { s.in[I.thr] = 0; s.in[I.pitch] = .12; }],
  ['solo hidraulico verde', ['blue_hyd_fail', 'yellow_hyd_fail'], manual],
  ['solo hidraulico azul', ['green_hyd_fail', 'yellow_hyd_fail'], manual],
  ['solo hidraulico amarillo', ['green_hyd_fail', 'blue_hyd_fail'], manual],
];
const FLIGHT = 'ias aoa nz alt vs mach pitch roll hdg elev ail law elac1 elac2 sec1 aprot afloor hsp n1 n2 egt ff trim'.split(' ');
const VIEW = 'buss bpmin bpmax btmin btmax'.split(' ');
// El nucleo no publica "PFD no confiable": la condicion vive en las pantallas
const pfd = [...read('src/ui_panels.cpp').match(/bool pfd_unreliable = (.*);/)[1].matchAll(/faults\.(\w+)/g)].map(m => m[1]);

function fly([, base, setup], fault) {
  const s = make(1), rec = { flight: '', view: '', alerts: '' };
  [...base, fault].filter(Boolean).forEach(f => s.fault(f, 1)); setup(s);
  for (let t = 0; t < 40; t++) {
    const o = s.run(1);
    rec.flight += FLIGHT.map(k => o[k]) + ';'; rec.view += VIEW.map(k => o[k]) + ';'; rec.alerts += s.text().al.map(a => a.t) + ';';
  }
  return rec;
}
const healthy = PROFILES.map(p => fly(p));
const groups = [[], [], [], []];
for (const f of FN) {
  const seen = { flight: false, view: pfd.includes(f), alerts: false };
  PROFILES.forEach((p, i) => { const r = fly(p, f); for (const k in r) seen[k] ||= r[k] !== healthy[i][k]; });
  groups[seen.flight ? 0 : seen.view ? 1 : seen.alerts ? 2 : 3].push(f);
}

const page = GP.map(g => g[2].split(' ')), all = page.flat(), sorted = a => [...a].sort();
groups.forEach((g, i) => console.log(`${GP[i][0]}: ${g.length}\n  ${g.join(' ')}`));
assert.equal(all.length, 46, 'los grupos suman 46'); assert.equal(new Set(all).size, 46, 'ninguna falla se repite');
groups.forEach((g, i) => assert.deepEqual(sorted(page[i]), sorted(g), `grupo "${GP[i][0]}" de la pagina`));
const pending = [...read('tests/prim_tests.cpp').match(/pending = \{([\s\S]*?)\};/)[1].matchAll(/"(\w+)"/g)].map(m => m[1]);
assert.deepEqual(sorted(groups[3]), sorted(pending), 'las que no hacen nada coinciden con pending de prim_tests.cpp');
console.log('46 fallas clasificadas: la pagina y prim_tests.cpp coinciden');
