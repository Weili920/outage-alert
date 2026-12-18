// Checks the pure functions of src/ui.html: the code between its "core" and "page" marker lines.
// Run: node tests/core.test.js
'use strict';
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const assert = require('assert/strict');

const root = path.join(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'src', 'ui.html'), 'utf8').replace(/\r\n/g, '\n');  // CRLF on a Windows checkout
const from = html.indexOf('// ---------- core (pure: no DOM) ----------');
const to = html.indexOf('// ---------- page ----------');
assert.ok(from > 0 && to > from, 'marker lines not found in src/ui.html');
const ctx = vm.createContext({});
vm.runInContext(html.slice(from, to), ctx);
const get = name => vm.runInContext(name, ctx);

let failed = 0, passed = 0;
function test(name, fn) {
  try {
    fn();
    passed++;
  } catch (e) {
    failed++;
    console.log(`FAIL ${name}\n  ${e.message.split('\n').join('\n  ')}`);
  }
}
const plain = v => JSON.parse(JSON.stringify(v));

const WORDS = get('WORDS'), setLanguage = get('setLanguage'), tr = get('tr'), COUNTIES = get('COUNTIES'), TOWNS = get('TOWNS');
const countyName = get('countyName'), townsOf = get('townsOf'), townCode = get('townCode'), countyCode = get('countyCode');
const waterNoteKey = get('waterNoteKey'), placeText = get('placeText'), taiwanDay = get('taiwanDay'), dayLabel = get('dayLabel');
const spanText = get('spanText'), kindKey = get('kindKey'), tagsOf = get('tagsOf'), inCounty = get('inCounty'), visible = get('visible');
const errorText = get('errorText'), sourceStatus = get('sourceStatus');

// ms since 1970 of a time in Taiwan.
const tw = (y, m, d, hh, mm, ss = 0) => Date.UTC(y, m - 1, d, hh, mm, ss) - 8 * 3600000;

test('both languages have the same words', () => {
  const en = Object.keys(WORDS.en).sort(), zh = Object.keys(WORDS['zh-TW']).sort();
  assert.deepEqual(zh, en);
  for (const l of ['en', 'zh-TW']) for (const k of en) assert.ok(WORDS[l][k].length > 0, `${l}.${k}`);
});

test('every word the page and main.cpp ask for exists', () => {
  const page = html.slice(to);
  const used = new Set();
  for (const m of page.matchAll(/tr\('([A-Za-z_0-9]+)'/g)) used.add(m[1]);
  for (const m of html.matchAll(/data-(?:t|ph)="([A-Za-z_0-9]+)"/g)) used.add(m[1]);
  assert.ok(used.size > 25, 'found too few words: ' + used.size);
  for (const k of used) assert.ok(WORDS.en[k] !== undefined, 'missing word ' + k);
  for (const k of ['k_w', 'k_low', 'k_p', 't_planned', 't_repair', 't_now', 't_ended', 't_cancelled', 'taipeiWater', 'islandWater']) assert.ok(WORDS.en[k], k);
  for (let i = 0; i < 7; i++) assert.ok(WORDS.en['wd' + i], 'wd' + i);
  const cpp = fs.readFileSync(path.join(root, 'src', 'main.cpp'), 'utf8');
  for (const m of cpp.matchAll(/Toast\("([A-Za-z]+)"/g)) assert.ok(WORDS.en[m[1]] !== undefined, 'missing toast word ' + m[1]);
  for (const code of ['timeout', 'dns', 'connect', 'tls', 'http', 'net', 'parse', 'badurl']) assert.ok(WORDS.en['e_' + code], code);
});

test('the counties match core.h and main.cpp; every county has its towns', () => {
  const core = fs.readFileSync(path.join(root, 'src', 'core.h'), 'utf8');
  const list = /kCounties\[\] = \{([^}]*)\}/.exec(core)[1].match(/"([^"]+)"/g).map(s => s.slice(1, -1));
  assert.deepEqual(plain(COUNTIES.map(c => c[0])), list);
  const cpp = fs.readFileSync(path.join(root, 'src', 'main.cpp'), 'utf8');
  const en = /\{"Keelung City"[^}]*\}/.exec(cpp)[0].match(/"([^"]+)"/g).map(s => s.slice(1, -1));
  assert.deepEqual(plain(COUNTIES.map(c => c[1])), en);
  assert.deepEqual(plain(Object.keys(TOWNS)), list);
  let n = 0;
  for (const c of list) {
    const t = townsOf(c);
    assert.ok(t.length > 0, c);
    n += t.length;
    for (const [name, code] of t) {
      assert.ok(/^.{1,5}[區鄉鎮市]$/.test(name), name);
      assert.ok(code === '' || (/^\d{8}$/.test(code) && code.startsWith(countyCode(c))), c + name + code);
    }
    assert.equal(new Set(t.map(x => x[0])).size, t.length, 'a town twice in ' + c);
  }
  assert.equal(n, 368);
});

test('towns and their codes', () => {
  assert.equal(townCode('雲林縣', '土庫鎮'), '10009050');
  assert.equal(townCode('臺北市', '大同區'), '');
  assert.equal(townCode('雲林縣', '大同區'), '');
  assert.equal(countyCode('雲林縣'), '10009');
  assert.equal(countyCode('臺北市'), '');
  assert.equal(waterNoteKey('臺北市'), 'taipeiWater');
  assert.equal(waterNoteKey('新北市'), 'taipeiWater');
  assert.equal(waterNoteKey('金門縣'), 'islandWater');
  assert.equal(waterNoteKey('雲林縣'), '');
  setLanguage('en');
  assert.equal(countyName('臺北市'), 'Taipei City');
  assert.equal(placeText('臺北市', '大同區'), '大同區, Taipei City');
  setLanguage('zh-TW');
  assert.equal(placeText('臺北市', '大同區'), '臺北市大同區');
});

test('days and times', () => {
  const now = tw(2026, 12, 18, 12, 0);
  setLanguage('zh-TW');
  assert.equal(dayLabel(tw(2026, 12, 18, 23, 0), now), '今天 12/18（五）');
  assert.equal(dayLabel(tw(2026, 12, 19, 0, 0), now), '明天 12/19（六）');
  assert.equal(dayLabel(tw(2026, 12, 21, 8, 0), now), '12/21（一）');
  setLanguage('en');
  assert.equal(dayLabel(tw(2026, 12, 21, 8, 0), now), '12/21 (Mon)');
  assert.equal(spanText({ start: tw(2026, 12, 21, 8, 0), end: tw(2026, 12, 21, 18, 0) }), '08:00–18:00');
  assert.equal(spanText({ start: tw(2026, 12, 21, 22, 0), end: tw(2026, 12, 22, 5, 0) }), '22:00–05:00');
  assert.equal(spanText({ start: tw(2026, 12, 21, 8, 0), end: tw(2026, 12, 23, 18, 0) }), '08:00–12/23 18:00');
  assert.equal(taiwanDay(tw(2026, 12, 19, 0, 0)) - taiwanDay(tw(2026, 12, 18, 23, 59)), 1);
});

const W = (o) => Object.assign({ kind: 'w', id: 'w:1', start: tw(2026, 12, 21, 8, 0), end: tw(2026, 12, 21, 18, 0), planned: true, low: false,
                                 ended: false, cancelled: false, towns: ['10009050'], match: false }, o);

test('kinds and tags', () => {
  const now = tw(2026, 12, 21, 9, 0);
  assert.equal(kindKey(W({})), 'k_w');
  assert.equal(kindKey(W({ low: true })), 'k_low');
  assert.equal(kindKey({ kind: 'p' }), 'k_p');
  assert.deepEqual(plain(tagsOf(W({}), now)), [['t_now', 'now'], ['t_planned', '']]);
  assert.deepEqual(plain(tagsOf(W({ planned: false, ended: true }), now)), [['t_ended', ''], ['t_repair', '']]);
  assert.deepEqual(plain(tagsOf({ kind: 'p', cancelled: true, start: now + 1, end: now + 2 }, now)), [['t_cancelled', '']]);
  assert.deepEqual(plain(tagsOf({ kind: 'p', start: now + 1, end: now + 2 }, now)), []);
});

test('what the list shows', () => {
  const now = tw(2026, 12, 18, 12, 0);
  const list = [
    W({ id: 'a', match: true }),
    W({ id: 'b', towns: ['10009030'], start: tw(2026, 12, 19, 8, 0) }),       // the county, another town
    W({ id: 'c', towns: ['68000010'] }),                                       // another county
    W({ id: 'd', match: true, end: tw(2026, 12, 18, 11, 0), start: tw(2026, 12, 18, 9, 0) }),  // over
    { kind: 'p', id: 'e', start: tw(2026, 12, 20, 9, 0), end: tw(2026, 12, 20, 16, 0), match: false },
    { kind: 'p', id: 'f', start: tw(2026, 12, 22, 9, 0), end: tw(2026, 12, 22, 16, 0), match: true },
  ];
  const s = { county: '雲林縣', water: true, power: true, showAll: false };
  assert.deepEqual(plain(visible(list, s, now).map(o => o.id)), ['a', 'f']);
  assert.deepEqual(plain(visible(list, Object.assign({}, s, { showAll: true }), now).map(o => o.id)), ['b', 'e', 'a', 'f']);
  assert.deepEqual(plain(visible(list, Object.assign({}, s, { power: false }), now).map(o => o.id)), ['a']);
  assert.deepEqual(plain(visible(list, Object.assign({}, s, { water: false, showAll: true }), now).map(o => o.id)), ['e', 'f']);
  assert.ok(inCounty(list[1], '雲林縣') && !inCounty(list[2], '雲林縣') && inCounty(list[4], '臺北市') && !inCounty(W({}), '臺北市'));
  assert.deepEqual(plain(visible(null, s, now)), []);
});

test('errors and the sources’ states', () => {
  setLanguage('en');
  assert.equal(errorText('http:500'), 'server answered 500');
  assert.equal(errorText('parse'), 'couldn’t read the page');
  assert.equal(errorText('weird'), 'network error weird');
  const clock = () => '10:05';
  assert.equal(sourceStatus(null, true, clock), 'not yet');
  assert.equal(sourceStatus({ busy: true }, true, clock), 'updating…');
  assert.equal(sourceStatus({ error: 'timeout', lastEnd: 1 }, true, clock), 'failed: timed out');
  assert.equal(sourceStatus({ error: '', lastEnd: 1 }, true, clock), 'updated 10:05');
  assert.equal(sourceStatus({ error: '', lastEnd: 1 }, false, clock), 'not watched');
});

console.log(`${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
