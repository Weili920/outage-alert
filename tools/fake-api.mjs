// A stand-in for Taiwan Water's outage list and Taipower's offices' pages, for testing the real exe
// without the network:   node tools/fake-api.mjs <port> <state.json> [log.txt]
// Then start the exe with --data <folder> --api http://127.0.0.1:<port>/
//
// The answers are the real ones in tests/ (water.json; power-d101.html and power-d102.html for
// those two offices, an empty page for the others), plus what state.json adds. It is read again on
// every request, so a test can add notices while it runs:
//   { "water": [{ "no": "T1", "towns": ["10009050"], "region": "雲林縣/土庫鎮/中正路", "days": 1,
//                 "from": "08:00", "to": "18:00", "type": 2 }],        days: from today (Taiwan)
//     "power": [{ "branch": "d102", "days": 1, "from": [9, 0], "to": [16, 0],
//                 "note": "H1(test)<br>台北市大同區民生西路１號" }],
//     "fail": ["d115"] }                                                 offices answering 500
// Every request is appended to the log, if given.
import { createServer } from 'node:http';
import { readFileSync, appendFileSync, existsSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const [port, stateFile, logFile] = process.argv.slice(2);
if (!port || !stateFile) {
  console.error('usage: node tools/fake-api.mjs <port> <state.json> [log.txt]');
  process.exit(1);
}
const tests = join(dirname(dirname(fileURLToPath(import.meta.url))), 'tests');
const DAY = 86400000, TW = 8 * 3600000;
const two = n => String(n).padStart(2, '0');
// Today + `days` in Taiwan: { iso: "2026-12-18T16:00:00.000+0000" (as Taiwan Water writes the day), ymd: "20261219", y, m, d }.
function dayOf(days) {
  const t = new Date(Math.floor((Date.now() + TW) / DAY) * DAY + days * DAY);
  const ymd = t.getUTCFullYear() + two(t.getUTCMonth() + 1) + two(t.getUTCDate());
  return { iso: new Date(t.getTime() - TW).toISOString().replace('Z', '+0000'), ymd, y: t.getUTCFullYear(), m: t.getUTCMonth() + 1, d: t.getUTCDate() };
}

function water(state) {
  const list = JSON.parse(readFileSync(join(tests, 'water.json'), 'utf8'));
  for (const w of state.water || []) {
    const day = dayOf(w.days || 0);
    list.push({ no: w.no, type: w.type || 2, status: 0, startDate: day.iso, startTime: w.from || '08:00', endDate: day.iso, endTime: w.to || '18:00',
                waterOffRegion: w.region || '', waterOffReason: w.reason || '測試', pressureDownRegion: null, affectedTowns: w.towns || [] });
  }
  return list;
}

function power(branch, state) {
  const file = join(tests, `power-${branch}.html`);
  let html = existsSync(file) ? readFileSync(file, 'utf8')
    : '<!DOCTYPE html><html><body><a href="https://service.taipower.com.tw/branch/' + branch + '/xcnotice">x</a></body></html>';
  let added = '';
  for (const p of (state.power || []).filter(p => p.branch === branch)) {
    const day = dayOf(p.days || 0), from = p.from || [9, 0], to = p.to || [16, 0];
    added += `<a name="${day.ymd}"></a>\n<div class="ListTable"><table class="rwdTable bulletin"><caption><span></span>工作停電日期 ( 非限電 )：${day.y - 1911} 年 ${day.m} 月 ${day.d} 日</caption>` +
             `<tbody><tr><th class="time">停電時段</th><th class="note">停電地區</th></tr>` +
             `<tr><td class="time">自 ${from[0]} 時 ${from[1]} 分至 ${to[0]} 時 ${to[1]} 分</td><td class="note">${p.note}</td></tr></tbody></table></div>\n`;
  }
  const at = html.indexOf('<a name="');
  return at >= 0 ? html.slice(0, at) + added + html.slice(at) : html.replace('</body>', added + '</body>');
}

createServer((req, res) => {
  const url = new URL(req.url, 'http://localhost');
  if (logFile) appendFileSync(logFile, new Date().toISOString() + ' ' + req.url + '\n');
  const state = JSON.parse(readFileSync(stateFile, 'utf8').replace(/^\uFEFF/, ''));
  const send = (code, type, body) => { res.writeHead(code, { 'Content-Type': type }); res.end(body); };
  if (url.pathname === '/wateroffapi/disaster/listWater_Off_Active_All') return send(200, 'application/json;charset=UTF-8', JSON.stringify(water(state)));
  const m = /^\/branch\/(d\d{3})\/xcnotice$/.exec(url.pathname);
  if (m) {
    if ((state.fail || []).includes(m[1])) return send(500, 'text/plain', 'error');
    return send(200, 'text/html; charset=utf-8', power(m[1], state));
  }
  send(404, 'text/plain', 'not found');
}).listen(+port, '127.0.0.1', () => console.log('fake API on http://127.0.0.1:' + port + '/'));
