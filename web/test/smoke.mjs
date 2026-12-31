// Prueba el .wasm sin navegador:  node web/test/smoke.mjs
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
const root = new URL('../../', import.meta.url), read = p => readFileSync(new URL(p, root));
const mod = new WebAssembly.Module(read('web/dist/sim.wasm'));
const html = read('web/dist/index.html').toString(), header = read('src/sim_types.h').toString();
const list = n => html.match(new RegExp(`const ${n}='([^']+)'`))[1].split(' ');
const FN = list('FN'), OK = list('OK');
const inHeader = [...header.split('struct Faults {')[1].split('};')[0].matchAll(/bool (\w+)/g)].map(m => m[1]);
const I = { pitch: 0, thr: 2, fl: 3, spd: 7, hdg: 8, alt: 9, vs: 10, ath: 11, tspd: 12, talt: 14, tvs: 15, ovr: 20, e2: 22 };
const imports = { wasi_snapshot_preview1: new Proxy({}, { get: () => () => 0 }) };

function make(scenario) {
  const x = new WebAssembly.Instance(mod, imports).exports;
  x._initialize(); x.reset(scenario);
  const inn = () => new Float32Array(x.memory.buffer, x.in_ptr(), x.in_count());
  return {
    x, set: o => { for (const k in o) inn()[I[k]] = o[k]; }, get: k => inn()[I[k]],
    out: () => Object.fromEntries(OK.map((k, i) => [k, new Float32Array(x.memory.buffer, x.out_ptr(), OK.length)[i]])),
    fault: (n, v = 1) => { new Uint8Array(x.memory.buffer, x.faults_ptr(), 46)[FN.indexOf(n)] = v; },
    text: () => new TextDecoder().decode(new Uint8Array(x.memory.buffer, x.txt_ptr(), x.txt_len())),
    run: t => { for (let i = 0; i < t * 60; i++) x.step(1 / 60); },
  };
}
let n = 0; const test = (name, f) => { f(); n++; console.log('ok  ' + name); };
const near = (a, b, tol, m) => assert.ok(Math.abs(a - b) <= tol, `${m}: ${a}, se esperaba ${b} +/- ${tol}`);

test('contrato: version, tamanos y orden de fallas', () => {
  const { x } = make(1);
  assert.equal(x.abi_version(), 1); assert.equal(x.out_count(), OK.length); assert.deepEqual(FN, inHeader);
});
test('crucero con AP estable', () => {
  const s = make(1); s.set({ spd: 1, hdg: 1, alt: 1, ath: 1, tspd: 250, talt: 10000 }); s.run(60);
  near(s.out().ias, 250, 3, 'IAS'); near(s.out().alt, 10000, 50, 'altitud');
});
test('ley normal: jalar no llega a STALL', () => {
  const s = make(1); s.set({ thr: 0, pitch: .12 }); let seen = false;
  for (let i = 0; i < 45; i++) { s.run(1); seen ||= /\tSTALL/.test(s.text()); }
  assert.equal(seen, false); assert.ok(s.out().aoa < 15, 'AoA ' + s.out().aoa);
});
test('ley directa: la misma maniobra da STALL', () => {
  const s = make(1); s.fault('elac1_fail'); s.fault('elac2_fail'); s.set({ thr: 0, pitch: .12 }); let seen = false;
  for (let i = 0; i < 60; i++) { s.run(1); seen ||= /\tSTALL/.test(s.text()); }
  assert.equal(seen, true); assert.equal(s.out().law, 2);
});
test('el nucleo apaga el AP y JS lo ve', () => {
  const s = make(1); s.set({ alt: 1 }); s.run(1); assert.equal(s.get('alt'), 1);
  s.fault('elevator_jam'); s.run(.1); assert.equal(s.get('alt'), 0); assert.match(s.text(), /AP OFF/);
});
test('CLR oculta y RCL recupera', () => {
  const s = make(1); s.fault('gen1_fail'); s.run(.1); assert.match(s.text(), /GEN 1 FAULT/);
  s.x.clr(); s.x.step(1 / 60); assert.doesNotMatch(s.text(), /GEN 1 FAULT/);
  s.x.rcl(); assert.match(s.text(), /GEN 1 FAULT/);
});
test('QF72: AoA falso manda el elevador abajo', () => {
  const s = make(1); s.set({ ovr: 1 }); s.x.set_sensor(0, 180); s.x.set_sensor(1, 20); s.run(2);
  assert.ok(s.out().elev < -20, 'elevador ' + s.out().elev);
});
test('dos instancias no comparten estado', () => {
  const a = make(1), b = make(1); a.fault('elac1_fail'); a.run(1); b.run(1);
  assert.equal(a.out().law, 1); assert.equal(b.out().law, 0);
});
console.log(`${n} pruebas pasaron`);
