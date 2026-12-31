// Comprueba en el nucleo lo que afirman los textos de cada escenario de la pagina.
//   node web/test/scenarios.mjs
import assert from 'node:assert/strict';
import { ESC, I, make } from './page.mjs';

const start = (name, ...faults) => { const s = ESC.find(e => e.b === name).i(); faults.forEach(f => s.fault(f, 1)); return s; };
const has = (s, t) => s.text().al.some(a => a.t === t);
// Vuela y devuelve el segundo en que aparece cada aviso o callout, y los extremos del estado
function fly(s, secs, each = () => {}) {
  const at = {}, max = {}, min = {};
  for (let i = 1; i <= secs * 60; i++) {
    if (s.tick) s.tick(i / 60);
    each(s, i / 60); s.x.step(1 / 60); const o = s.read(), x = s.text();
    for (const k of [...x.al.map(a => a.t), x.call]) at[k] ??= i / 60;
    for (const k in o) { max[k] = Math.max(max[k] ?? -1e9, o[k]); min[k] = Math.min(min[k] ?? 1e9, o[k]); }
  }
  return { at, max, min, o: { ...s.o } };
}
let n = 0; const test = (name, f) => { f(); n++; console.log('ok  ' + name); };
const near = (a, b, tol, m) => assert.ok(Math.abs(a - b) <= tol, `${m}: ${a}, se esperaba ${b} +/- ${tol}`);

test('Vuelo libre: la palanca suelta el AP solo pasada la mitad', () => {
  const s = start('Vuelo libre'); s.in[I.pitch] = .5; s.run(1); assert.equal(s.in[I.alt], 1);
  s.in[I.pitch] = .6; s.run(1); assert.equal(s.in[I.alt], 0); assert.equal(s.in[I.ath], 1);
});
test('Proteccion: pico de mas de 14 grados, luego 12, sin STALL y sin energia', () => {
  const r = fly(start('Protección'), 45);
  assert.ok(r.max.aoa > 14 && r.max.aoa < 15); near(r.o.aoa, 11.8, .3, 'AoA'); near(r.o.ias, 70.7, 1, 'IAS'); near(r.o.vs, -2458, 40, 'V/S'); assert.equal(r.at.STALL, undefined);
});
test('Sin proteccion: nariz a 30, A.FLOOR bajo 160 kt, STALL al segundo 26, y empujar saca', () => {
  const s = start('Sin protección'), r = fly(s, 45);
  assert.equal(r.max.pitch, 30); near(r.at.STALL, 26, .5, 'STALL'); assert.ok(r.max.n1 > 99); near(r.o.ias, 95.7, 1, 'IAS'); near(r.o.vs, -401, 40, 'V/S');
  fly(s, 10, s => { s.in[I.pitch] = s.o.pitch > 0 ? -.5 : 0; }); assert.equal(has(s, 'STALL'), false);
});
test('QF72: elevador 25 grados abajo despues del segundo 4', () => {
  const r = fly(start('QF72'), 6); assert.ok(r.at['ALPHA PROT'] > 4); near(r.o.elev, -25, .1, 'elevador');
});
test('Compensador: 4 grados de trim, nariz a 30 y la proteccion la baja; en ley alterna hay STALL', () => {
  const s = start('Compensador loco'), a = fly(s, 17), b = fly(s, 60);
  near(a.max.trim, 4, .01, 'trim'); assert.equal(a.max.pitch, 30); near(b.o.pitch, 15, 2, 'cabeceo un minuto despues'); assert.equal(b.at.STALL, undefined);
  assert.ok(fly(start('Compensador loco', 'elac1_fail'), 45).at.STALL);
});
test('Aproximacion: todos los callouts, RETARD, sin PULL UP, minuto y medio', () => {
  const s = start('Aproximación'), t = {}; let i = 0, vmax = 0;
  for (; s.o.alt > 0 && i < 7200; i++) { s.x.step(1 / 60); s.read(); t[s.text().call] ??= i / 60; vmax = Math.max(vmax, Math.abs(s.o.ias - 140)); }
  for (const c of '1000 500 400 300 200 100 50 40 30 20 10 RETARD'.split(' ')) assert.ok(c in t, 'falta ' + c);
  assert.ok(!('PULL UP' in t)); near(i / 60, 92, 3, 'duracion'); assert.ok(vmax < 3); near(s.o.vs, -700, 30, 'V/S');
});
test('Un motor: sin tocar nada llega a 67 de alabeo; HDG sostiene el rumbo hacia el motor vivo', () => {
  near(fly(start('Un motor'), 60).o.roll, 67, 1, 'alabeo');
  const s = start('Un motor'); s.in[I.hdg] = 1; const o = s.run(90);
  assert.ok(Math.min(o.hdg, 360 - o.hdg) < 3, 'rumbo ' + o.hdg); assert.ok(o.roll < -5, 'alabeo ' + o.roll);
});
test('Sin los tres hidraulicos: ley directa, superficies congeladas y AP fuera', () => {
  const s = make(1); s.in[I.pitch] = .2; s.run(1); const before = s.read().elev;
  ['green_hyd_fail', 'blue_hyd_fail', 'yellow_hyd_fail'].forEach(f => s.fault(f, 1)); s.in[I.alt] = 1; s.in[I.pitch] = -.4;
  const o = s.run(2); assert.equal(o.law, 2); near(o.elev, before, .001, 'elevador'); assert.equal(s.in[I.alt], 0);
});
test('Alta velocidad: en ley normal levanta la nariz, en alterna no', () => {
  const dive = (...f) => { const s = make(1); s.in[I.thr] = 1; f.forEach(x => s.fault(x, 1)); return fly(s, 55, s => { s.in[I.pitch] = s.o.pitch > -10 ? -1 : 0; }); };
  const a = dive(), b = dive('elac1_fail'); assert.ok(a.max.ias < 345, 'normal ' + a.max.ias); assert.ok(b.max.ias > 350, 'alterna ' + b.max.ias);
});
test('Clima: el viento no afecta, la turbulencia si y la cizalladura solo bajo 1,500 pies', () => {
  const w = (k, v, alt) => { const s = make(1); s.sen('alt', alt); s.in[I[k]] = v; return JSON.stringify(fly(s, 20).max); };
  assert.equal(w('wind', 60, 10000), w('wind', 0, 10000)); assert.notEqual(w('turb', .8, 10000), w('turb', 0, 10000));
  assert.equal(w('shear', .8, 10000), w('shear', 0, 10000)); assert.notEqual(w('shear', .8, 1400), w('shear', 0, 1400));
});
console.log(`${n} escenarios comprobados`);
