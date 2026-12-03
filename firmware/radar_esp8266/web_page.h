// ===========================================================================
//  web_page.h - the dashboard (HTML + CSS + JS), stored in flash.
//  Talks to the ESP8266 over a WebSocket on port 81, with an HTTP fallback.
// ===========================================================================
#pragma once
#include <Arduino.h>

const char DASHBOARD_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
<title>VEKTOR</title>
<style>
:root{--bg:#070b09;--card:#0e1512;--line:#1d3a28;--g:#3f3;--g2:#9fe8a8;--c:#00dcff;--r:#ff4d4d;--y:#ffc400}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--g2);font-family:"Segoe UI",Roboto,monospace;-webkit-user-select:none;user-select:none}
header{display:flex;flex-wrap:wrap;align-items:center;gap:8px;padding:10px 14px;border-bottom:1px solid var(--line);position:sticky;top:0;background:#070b09ee;z-index:5}
header h1{font-size:1.05em;margin:0 auto 0 0;color:var(--g);letter-spacing:2px}
.pill{border:1px solid var(--line);border-radius:20px;padding:3px 10px;font-size:.85em;background:var(--card)}
.pill b{color:#fff}.bad{border-color:var(--r)!important;color:var(--r)}
main{display:grid;gap:12px;padding:12px;grid-template-columns:repeat(auto-fit,minmax(320px,1fr));max-width:1200px;margin:auto}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px}
.card h2{font-size:.8em;letter-spacing:2px;margin:0 0 8px;color:var(--g)}
canvas{width:100%;display:block;border-radius:10px;background:#000}
button{background:#12201a;color:var(--g2);border:1px solid var(--line);border-radius:10px;font:inherit;padding:10px 6px;touch-action:none;cursor:pointer}
button:active,button.on{background:var(--g);color:#000;border-color:var(--g)}
.row{display:flex;gap:8px;margin-top:8px}.row>*{flex:1}
#modes{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;grid-column:1/-1}
#modes button{padding:12px 2px;font-size:.85em}
#pad{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;max-width:270px;margin:auto}
#pad button{height:62px;font-size:1.4em}
.stop{background:#2a1010!important;color:var(--r)!important;border-color:#702020!important}
#joy{max-width:270px;margin:auto;touch-action:none;background:radial-gradient(circle,#10261a,#000)}
.bars{display:grid;grid-template-columns:40px 1fr 44px;gap:6px;align-items:center;font-size:.8em;margin:4px 0}
.bar{height:10px;background:#000;border-radius:5px;position:relative;overflow:hidden}
.bar i{position:absolute;top:0;bottom:0;background:var(--g)}
.dots{display:flex;gap:10px;justify-content:center;margin-top:6px}
.dots span{width:22px;height:22px;border-radius:50%;border:2px solid var(--line);background:#000}
.dots span.on{background:var(--y);border-color:var(--y);box-shadow:0 0 10px var(--y)}
#log{list-style:none;padding:0;margin:0;max-height:150px;overflow:auto;font-size:.85em}
#log li{border-bottom:1px dashed var(--line);padding:3px 0}
label{display:flex;justify-content:space-between;align-items:center;margin:5px 0;font-size:.9em}
input{background:#000;color:#fff;border:1px solid var(--line);border-radius:6px;padding:5px;width:120px;font:inherit}
input[type=checkbox]{width:auto}input[type=range]{width:100%}
small{color:#6a8}
.hide{display:none!important}
</style>
</head>
<body>
<header>
  <h1>&#9673; VEKTOR</h1>
  <span class="pill" id="pLink" title="Wi-Fi to robot link: round-trip time / commands lost">LINK <b id="link">--</b></span>
  <span class="pill">MODE <b id="mode">--</b></span>
  <span class="pill" id="pBat">BATT <b id="bat">n/a</b></span>
  <span class="pill">GYRO <b id="imu">--</b></span>
  <span class="pill hide" id="pSta">LAN <b id="sta"></b></span>
</header>
<main>
  <div id="modes">
    <button data-m="M" data-c="M">MANUAL</button><button data-m="A" data-c="A">AUTO</button>
    <button data-m="W" data-c="W">FOLLOW</button><button data-m="P" data-c="P">PATROL</button>
    <button data-m="N" data-c="N">LINE</button><button data-m="R" data-c="Z">RADAR</button>
  </div>

  <section class="card">
    <h2>RADAR <small id="rinfo"></small></h2>
    <canvas id="radar" width="480" height="260"></canvas>
    <div class="row"><button data-c="Z">SCAN</button><button data-c="z">STOP SCAN</button></div>
  </section>

  <section class="card">
    <h2>DRIVE <small id="dinfo"></small></h2>
    <canvas id="joy" width="270" height="270"></canvas>
    <div id="pad" class="hide">
      <button data-p="G">&#8662;</button><button data-p="F">&#9650;</button><button data-p="H">&#8663;</button>
      <button data-p="L">&#9664;</button><button class="stop" data-c="S">&#9632;</button><button data-p="R">&#9654;</button>
      <button data-p="I">&#8665;</button><button data-p="B">&#9660;</button><button data-p="J">&#8664;</button>
    </div>
    <label>SPEED <b id="spdv">9</b></label>
    <input id="spd" type="range" min="0" max="9" value="9">
    <div class="row">
      <button id="toggle">D-PAD</button><button data-c="Y">HORN</button><button id="lights">LIGHTS</button>
    </div>
    <div class="row">
      <button data-c="TURN:90">&#8634; 90&deg;</button><button data-c="TURN:180">180&deg;</button>
      <button data-c="TURN:-90">90&deg; &#8635;</button><button class="stop" data-c="S">STOP</button>
    </div>
  </section>

  <section class="card">
    <h2>TELEMETRY</h2>
    <canvas id="chart" width="480" height="130"></canvas>
    <div class="row" style="align-items:center">
      <canvas id="compass" width="130" height="130" style="max-width:130px;background:none"></canvas>
      <div>
        <div class="bars"><span>LEFT</span><div class="bar"><i id="bl"></i></div><b id="plv">0</b></div>
        <div class="bars"><span>RIGHT</span><div class="bar"><i id="br"></i></div><b id="prv">0</b></div>
        <div class="bars"><span>DIST</span><div class="bar"><i id="bd"></i></div><b id="dv">--</b></div>
        <div style="text-align:center;font-size:.8em;margin-top:6px">LINE SENSORS</div>
        <div class="dots"><span id="l2"></span><span id="l1"></span><span id="l0"></span></div>
      </div>
    </div>
  </section>

  <section class="card">
    <h2>TEACH &amp; REPLAY <small id="tinfo">idle</small></h2>
    <small>Record a route with the joystick or D-pad, then let the robot replay it.</small>
    <div class="row"><button data-c="TEACH:REC">&#9679; REC</button><button data-c="TEACH:STOP">&#9632; STOP</button><button data-c="TEACH:PLAY">&#9654; PLAY</button></div>
    <h2 style="margin-top:14px">OBSTACLE LOG <small>(&lt; 30 cm)</small></h2>
    <ul id="log"><li><small>nothing yet</small></li></ul>
  </section>

  <section class="card">
    <h2>ROBOT SETTINGS <small>(saved in the Uno EEPROM)</small></h2>
    <label>Obstacle distance (cm)<input id="s_obstacle" type="number" min="5" max="100"></label>
    <label>Auto / patrol speed (PWM)<input id="s_auto" type="number" min="60" max="255"></label>
    <label>Follow distance (cm)<input id="s_follow" type="number" min="10" max="50"></label>
    <label>Line speed (PWM)<input id="s_line" type="number" min="60" max="255"></label>
    <label>Ramp (PWM / 10 ms, 255 = off)<input id="s_ramp" type="number" min="1" max="255"></label>
    <label>Gyro heading hold<input id="s_hold" type="checkbox"></label>
    <label>Servo mounted reversed<input id="s_swap" type="checkbox"></label>
    <label>Gyro mounted upside down<input id="s_gyroflip" type="checkbox"></label>
    <div class="row"><button id="saveRobot">SAVE</button><button data-c="DEFAULTS">DEFAULTS</button></div>
    <h2 style="margin-top:14px">LINK DIAGNOSTICS</h2>
    <small>Sends 15 acknowledged pings from the ESP8266 to the Uno.</small>
    <div class="row"><button id="linkTest">TEST LINK</button></div>
    <div id="linkInfo" style="font-size:.85em;margin-top:6px"><small>no test yet</small></div>
  </section>

  <section class="card">
    <h2>WI-FI SETTINGS <small>(ESP8266 reboots)</small></h2>
    <label>Robot network name<input id="w_ap_ssid"></label>
    <label>Robot password (8+)<input id="w_ap_pass" type="password" placeholder="unchanged"></label>
    <label>Home Wi-Fi (optional)<input id="w_sta_ssid"></label>
    <label>Home Wi-Fi password<input id="w_sta_pass" type="password" placeholder="unchanged"></label>
    <label>Name (name.local)<input id="w_hostname"></label>
    <label>Invert line sensors<input id="w_line_invert" type="checkbox"></label>
    <div class="row"><button id="saveWifi">SAVE &amp; REBOOT</button></div>
  </section>
</main>

<script>
const $ = id => document.getElementById(id);
const MODES = {M:'MANUAL',A:'AUTO',W:'FOLLOW',P:'PATROL',N:'LINE',R:'RADAR','?':'--'};
const PWM = [0,125,140,155,170,185,200,215,230,255];
let testing = false, ws, wsOk = false, st = {}, sweep = new Array(91).fill(0), hist = [], log = [], obstacleCm = 15;

// ---------- connection ----------
function connect(){
  ws = new WebSocket('ws://' + location.hostname + ':81/');
  ws.onopen = () => wsOk = true;
  ws.onclose = () => { wsOk = false; setTimeout(connect, 1500); };
  ws.onmessage = e => {
    const d = JSON.parse(e.data);
    if (d.settings !== undefined) fillRobotSettings(d.settings); else onData(d);
  };
}
function send(c){
  if (wsOk) ws.send(c); else fetch('/cmd?c=' + encodeURIComponent(c)).catch(()=>{});
}
setInterval(() => { if (!wsOk) fetch('/data').then(r => r.json()).then(onData).catch(()=>{}); }, 400);
connect();

// ---------- buttons ----------
document.querySelectorAll('[data-c]').forEach(b => b.addEventListener('click', () => send(b.dataset.c)));
$('lights').onclick = () => send(st.li ? 'x' : 'X');
$('linkTest').onclick = () => { testing = true; $('linkInfo').textContent = 'testing…'; send('LINKTEST'); };
$('spd').oninput = e => { $('spdv').textContent = e.target.value; send(e.target.value); };
$('toggle').onclick = () => {
  const pad = $('pad').classList.toggle('hide');
  $('joy').classList.toggle('hide', !pad);
  $('toggle').textContent = pad ? 'D-PAD' : 'JOYSTICK';
};

// D-pad: hold to drive (repeats), release = stop
let padTimer = null;
document.querySelectorAll('[data-p]').forEach(b => {
  const c = b.dataset.p;
  const go = e => { e.preventDefault(); send(c); b.classList.add('on'); clearInterval(padTimer); padTimer = setInterval(() => send(c), 250); };
  const end = () => { if (!b.classList.contains('on')) return; b.classList.remove('on'); clearInterval(padTimer); send('S'); };
  b.addEventListener('pointerdown', go);
  ['pointerup','pointerleave','pointercancel'].forEach(ev => b.addEventListener(ev, end));
});

// ---------- virtual joystick -> tank drive D:<left>,<right> ----------
const joy = $('joy'), jc = joy.getContext('2d');
let jx = 0, jy = 0, jActive = false, jTimer = null;
function drawJoy(){
  const w = joy.width, c = w/2, R = w/2 - 20;
  jc.clearRect(0,0,w,w);
  jc.strokeStyle = '#1d3a28'; jc.lineWidth = 2;
  jc.beginPath(); jc.arc(c,c,R,0,7); jc.stroke();
  jc.beginPath(); jc.moveTo(c-R,c); jc.lineTo(c+R,c); jc.moveTo(c,c-R); jc.lineTo(c,c+R); jc.stroke();
  jc.fillStyle = jActive ? '#3f3' : '#2a6';
  jc.shadowColor = '#3f3'; jc.shadowBlur = jActive ? 20 : 0;
  jc.beginPath(); jc.arc(c + jx*R, c - jy*R, 30, 0, 7); jc.fill(); jc.shadowBlur = 0;
}
function joyMove(e){
  const r = joy.getBoundingClientRect();
  let x = ((e.clientX - r.left) / r.width) * 2 - 1, y = -(((e.clientY - r.top) / r.height) * 2 - 1);
  const m = Math.hypot(x, y); if (m > 1) { x /= m; y /= m; }
  jx = Math.abs(x) < .12 ? 0 : x; jy = Math.abs(y) < .12 ? 0 : y; drawJoy();
}
function joySend(){
  const max = PWM[+$('spd').value] || 255;
  const cl = v => Math.max(-1, Math.min(1, v));
  const l = Math.round(cl(jy + jx) * max), r = Math.round(cl(jy - jx) * max);
  send('D:' + l + ',' + r);
}
joy.addEventListener('pointerdown', e => { joy.setPointerCapture(e.pointerId); jActive = true; joyMove(e); joySend(); jTimer = setInterval(joySend, 100); });
joy.addEventListener('pointermove', e => { if (jActive) joyMove(e); });
const joyEnd = () => { if (!jActive) return; jActive = false; clearInterval(jTimer); jx = jy = 0; drawJoy(); send('D:0,0'); };
['pointerup','pointercancel'].forEach(ev => joy.addEventListener(ev, joyEnd));
drawJoy();

// ---------- telemetry ----------
function onData(d){
  if (d.sweep) sweep = d.sweep.slice();
  (d.pts || []).forEach(p => { sweep[p[0] >> 1] = p[1]; if (p[1] > 0 && p[1] < 30) addLog(p[0], p[1]); });
  st = d;
  hist.push(d.d); if (hist.length > 300) hist.shift();
  render();
}
function addLog(a, d){
  const now = Date.now(), last = log[0];
  if (last && Math.abs(last.a - a) < 10 && now - last.t < 1500) return;
  log.unshift({a, d, t: now}); log.length = Math.min(log.length, 12);
  $('log').innerHTML = log.map(e => '<li>' + e.a + '&deg; &rarr; <b>' + e.d + ' cm</b> <small>' + new Date(e.t).toLocaleTimeString() + '</small></li>').join('');
}
function render(){
  $('link').textContent = st.link ? ('OK · ' + st.rtt + ' ms' + (st.lost ? ' · ' + st.lost + ' lost' : '')) : 'NO ROBOT';
  $('pLink').classList.toggle('bad', !st.link || st.lost > 0);
  if (testing) $('linkInfo').innerHTML = 'Delivered <b>' + st.ack + '</b>/15 · lost <b>' + st.lost + '</b> · last RTT ' + st.rtt + ' ms · Uno rejected frames: ' + st.ferr +
      (st.ack + st.lost >= 15 ? (st.lost ? ' <b style="color:#ff4d4d">✖ check D2/D13 wiring, divider, GND</b>' : ' <b style="color:#3f3">✔ link OK</b>') : ' …');
  if (testing && st.ack + st.lost >= 15) testing = false;   // freeze the result (keep-alive pings continue)
  $('mode').textContent = MODES[st.mode] || st.mode;
  $('imu').textContent = st.imu ? (st.yaw + '°') : 'off';
  if (st.bat > 0){
    const v = st.bat/1000, pct = Math.max(0, Math.min(100, Math.round((v - 6.4) / 2 * 100)));
    $('bat').textContent = v.toFixed(2) + ' V ' + pct + '%'; $('pBat').classList.toggle('bad', pct < 15);
  } else $('bat').textContent = 'n/a';
  $('pSta').classList.toggle('hide', !st.sta); $('sta').textContent = st.sta || '';
  document.querySelectorAll('[data-m]').forEach(b => b.classList.toggle('on', b.dataset.m === st.mode));
  $('lights').classList.toggle('on', !!st.li);
  if (document.activeElement !== $('spd')) { $('spd').value = st.spd; $('spdv').textContent = st.spd; }
  const bar = (id, v) => { const el = $(id), p = Math.abs(v) / 255 * 50; el.style.left = (v >= 0 ? 50 : 50 - p) + '%'; el.style.width = p + '%'; el.style.background = v < 0 ? '#ff4d4d' : '#3f3'; };
  bar('bl', st.pl); bar('br', st.pr); $('plv').textContent = st.pl; $('prv').textContent = st.pr;
  $('bd').style.left = 0; $('bd').style.width = Math.min(100, st.d / 2) + '%'; $('bd').style.background = st.obs ? '#ff4d4d' : '#00dcff';
  $('dv').textContent = st.d;
  [2,1,0].forEach(i => $('l' + i).classList.toggle('on', !!(st.line & (1 << i))));
  $('tinfo').textContent = st.teach + ' · ' + st.steps + ' steps';
  $('rinfo').textContent = st.radar ? (st.ra + '° → ' + st.rd + ' cm') : '(press SCAN)';
  $('dinfo').textContent = st.obs ? 'OBSTACLE AHEAD' : '';
  drawRadar(); drawChart(); drawCompass();
}

// ---------- canvases ----------
const rc = $('radar').getContext('2d');
function drawRadar(){
  const c = $('radar'), w = c.width, h = c.height, cx = w/2, cy = h - 12, R = Math.min(cx, cy) - 8, MAX = 200;
  rc.clearRect(0,0,w,h); rc.strokeStyle = '#174d24'; rc.fillStyle = '#3a6'; rc.font = '10px monospace'; rc.lineWidth = 1;
  for (let i = 1; i <= 4; i++){ rc.beginPath(); rc.arc(cx, cy, R*i/4, Math.PI, 0); rc.stroke(); rc.fillText(MAX*i/4 + 'cm', cx + 3, cy - R*i/4 + 11); }
  for (let a = 0; a <= 180; a += 30){ const t = a*Math.PI/180; rc.beginPath(); rc.moveTo(cx, cy); rc.lineTo(cx + Math.cos(t)*R, cy - Math.sin(t)*R); rc.stroke(); }
  sweep.forEach((d, i) => {
    if (d <= 0 || d >= MAX) return;
    const t = i*2*Math.PI/180, r = d*R/MAX;
    rc.fillStyle = d < 30 ? '#ff4d4d' : '#ffb000';
    rc.beginPath(); rc.arc(cx + Math.cos(t)*r, cy - Math.sin(t)*r, 3.5, 0, 7); rc.fill();
  });
  if (st.radar){
    const t = st.ra*Math.PI/180, g = rc.createLinearGradient(cx, cy, cx + Math.cos(t)*R, cy - Math.sin(t)*R);
    g.addColorStop(0, '#3f3'); g.addColorStop(1, '#3f30');
    rc.strokeStyle = g; rc.lineWidth = 3; rc.beginPath(); rc.moveTo(cx, cy); rc.lineTo(cx + Math.cos(t)*R, cy - Math.sin(t)*R); rc.stroke();
  }
}
const cc = $('chart').getContext('2d');
function drawChart(){
  const c = $('chart'), w = c.width, h = c.height, MAX = 200, y = v => h - 6 - Math.min(v, MAX) / MAX * (h - 12);
  cc.clearRect(0,0,w,h); cc.strokeStyle = '#123'; cc.lineWidth = 1;
  for (let v = 50; v < MAX; v += 50){ cc.beginPath(); cc.moveTo(0, y(v)); cc.lineTo(w, y(v)); cc.stroke(); }
  cc.strokeStyle = '#ff4d4d88'; cc.setLineDash([4,4]); cc.beginPath(); cc.moveTo(0, y(obstacleCm)); cc.lineTo(w, y(obstacleCm)); cc.stroke(); cc.setLineDash([]);
  cc.strokeStyle = '#00dcff'; cc.lineWidth = 2; cc.beginPath();
  hist.forEach((v, i) => { const x = w - (hist.length - 1 - i) * w / 300; i ? cc.lineTo(x, y(v)) : cc.moveTo(x, y(v)); });
  cc.stroke(); cc.fillStyle = '#6a8'; cc.font = '11px monospace'; cc.fillText('distance (cm), last 30 s', 6, 14);
}
const kc = $('compass').getContext('2d');
function drawCompass(){
  const w = 130, c = w/2, R = 52;
  kc.clearRect(0,0,w,w); kc.strokeStyle = '#1d3a28'; kc.lineWidth = 3; kc.beginPath(); kc.arc(c, c, R, 0, 7); kc.stroke();
  kc.fillStyle = '#6a8'; kc.font = '10px monospace'; kc.textAlign = 'center'; kc.fillText('YAW', c, c + 30);
  if (!st.imu){ kc.fillText('no gyro', c, c + 4); return; }
  const t = -(st.yaw || 0) * Math.PI/180 - Math.PI/2;
  kc.strokeStyle = '#3f3'; kc.lineWidth = 4; kc.beginPath(); kc.moveTo(c, c); kc.lineTo(c + Math.cos(t)*R*.85, c + Math.sin(t)*R*.85); kc.stroke();
  kc.fillStyle = '#fff'; kc.font = '13px monospace'; kc.fillText(st.yaw + '°', c, c - 14);
}

// ---------- settings ----------
function fillRobotSettings(s){
  const kv = {}; s.split(',').forEach(p => { const [k, v] = p.split('='); kv[k] = +v; });
  ['obstacle','auto','follow','line','ramp'].forEach(k => { if (kv[k] !== undefined && document.activeElement !== $('s_' + k)) $('s_' + k).value = kv[k]; });
  ['hold','swap','gyroflip'].forEach(k => { if (kv[k] !== undefined) $('s_' + k).checked = !!kv[k]; });
  if (kv.obstacle) obstacleCm = kv.obstacle;
}
$('saveRobot').onclick = () => {
  let delay = 0;
  ['obstacle','auto','follow','line','ramp'].forEach(k => setTimeout(() => send('SET:' + k + '=' + $('s_' + k).value), delay += 80));
  ['hold','swap','gyroflip'].forEach(k => setTimeout(() => send('SET:' + k + '=' + ($('s_' + k).checked ? 1 : 0)), delay += 80));
};
fetch('/config').then(r => r.json()).then(c => {
  ['ap_ssid','sta_ssid','hostname'].forEach(k => $('w_' + k).value = c[k] || '');
  $('w_line_invert').checked = !!c.line_invert;
  if (c.robot) fillRobotSettings(c.robot);
}).catch(()=>{});
$('saveWifi').onclick = () => {
  const p = new URLSearchParams();
  ['ap_ssid','ap_pass','sta_ssid','sta_pass','hostname'].forEach(k => p.append(k, $('w_' + k).value));
  p.append('line_invert', $('w_line_invert').checked ? '1' : '0');
  if (!confirm('Save Wi-Fi settings and reboot the ESP8266?')) return;
  fetch('/config', {method: 'POST', body: p}).then(() => alert('Saved. Reconnect to the robot network if you renamed it.'));
};
</script>
</body>
</html>
)HTML";
