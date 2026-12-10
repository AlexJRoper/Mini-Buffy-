// Mini Buffy first-run setup page.
//
// The board serves this page from its own hotspot before it has WiFi. The page
// scans for 2.4 GHz networks, saves the WiFi name and password, and shows a
// step-by-step guide for the USB bridge and the Freebuff hooks. It is also at
// /setup when the board is already on the network, so the WiFi can be changed
// later.
//
// The look follows freebuff.com: black page, green accent, large friendly
// headings, rounded cards, and a small Mini Buffy face. Everything is inline so the
// page works on the hotspot with no internet.

#pragma once

#include <Arduino.h>

static const char SETUP_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mini Buffy setup</title>
<style>
:root{--green:#6da34d;--green-hi:#7fb95e;--green-text:#a7cf8b;--cream:#eaf6e5;--ink:#ebecea;--dim:#a0a59e;--faint:#7a7f79;--bg:#000;--panel:#0a0c0a;--sunken:#070807;--line:#1f221f;--line-hi:#3a403a;--ok:#8fd06a;--bad:#e08a7a;--font:"Google Sans Flex","Google Sans","Desktop Google Sans",-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif;--mono:"DM Mono",ui-monospace,SFMono-Regular,Menlo,monospace}
*{box-sizing:border-box}
html{-webkit-text-size-adjust:100%;scroll-behavior:smooth}
@media(prefers-reduced-motion:reduce){html{scroll-behavior:auto}}
body{margin:0;background:radial-gradient(105% 42% at 50% -6%,rgba(109,163,77,.13),transparent 62%),var(--bg);color:var(--ink);font:16px/1.55 var(--font);min-height:100vh}
.wrap{max-width:760px;margin:0 auto;padding:20px 16px 48px}
.top{display:flex;align-items:center;justify-content:space-between;gap:14px;margin:2px 0 34px}
.brand{display:flex;align-items:center;gap:10px;min-width:0}
.mark{width:32px;height:32px;flex:none;display:block}
.mark svg{display:block;width:100%;height:100%}
.word{font-size:19px;font-weight:600;letter-spacing:-.01em}
.sub{font-size:12px;color:var(--dim)}
.cta{flex:none;background:var(--green);color:#08130a;border:1px solid #56823c;border-radius:12px;padding:9px 14px;font:600 14px var(--font);text-decoration:none;white-space:nowrap}
.cta:hover{background:var(--green-hi);text-decoration:none}
h1{font-size:clamp(40px,10.5vw,60px);line-height:1.02;letter-spacing:-.035em;font-weight:500;margin:0 0 16px}
h1 em{font-style:normal;color:var(--green-hi)}
.lead{margin:0 0 24px;color:var(--dim);font-size:18px;line-height:1.45;max-width:26em}
.roadmap{display:flex;align-items:center;gap:8px;flex-wrap:wrap;margin:0 0 26px}
.roadmap a{display:inline-flex;align-items:center;gap:7px;background:var(--panel);border:1px solid var(--line);border-radius:999px;padding:7px 12px;color:#c7ccc4;font-size:13px;text-decoration:none}
.roadmap a:hover{border-color:var(--green);color:var(--ink);text-decoration:none}
.roadmap b{display:inline-flex;align-items:center;justify-content:center;width:19px;height:19px;border-radius:50%;background:rgba(109,163,77,.18);color:var(--green-text);font-size:11px;font-weight:600}
.mascot{position:relative;width:190px;height:152px;margin:6px auto 18px;z-index:0}
.mascot svg{display:block;width:100%;height:100%;overflow:visible;animation:bob 5s ease-in-out infinite;transform-origin:50% 100%}
.pupil{transform-box:fill-box;transform-origin:center;animation:look 5.5s ease-in-out infinite}
@keyframes bob{0%,100%{transform:translateY(0) rotate(-1.4deg)}50%{transform:translateY(-6px) rotate(1.4deg)}}
@keyframes look{0%,100%{transform:translate(0,0)}16%{transform:translate(-8px,0)}32%{transform:translate(8px,-2px)}48%{transform:translate(5px,2px)}64%{transform:translate(-5px,-2px)}80%{transform:translate(0,2px)}}
@media(prefers-reduced-motion:reduce){.mascot svg,.pupil{animation:none}}
.card{position:relative;z-index:1;background:var(--panel);border:1px solid var(--line);border-radius:22px;padding:22px 20px;margin-bottom:16px}
.card-top{display:flex;align-items:flex-start;justify-content:space-between;gap:12px}
.card-top h2{margin:0}
.eyebrow{display:inline-block;background:rgba(109,163,77,.12);border:1px solid rgba(109,163,77,.3);color:var(--green-text);border-radius:999px;padding:4px 10px;font:600 11px var(--font);letter-spacing:.1em;text-transform:uppercase;margin:0 0 10px}
h2{font-size:24px;line-height:1.2;letter-spacing:-.015em;margin:0 0 8px;font-weight:500}
h3{font-size:17px;margin:26px 0 8px;font-weight:600}
.pill{font:11px var(--mono);color:var(--faint);border:1px solid var(--line);border-radius:999px;padding:5px 11px;white-space:nowrap;background:var(--sunken);margin-top:2px}
.pill.ok{color:var(--ok);border-color:#33472a}
.pill.bad{color:var(--bad);border-color:#4a2e2e}
.note{margin:0 0 18px;color:var(--dim);font-size:16px}
.nets-head{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:0 0 9px;font:600 13px var(--font);color:var(--dim)}
.nets{display:flex;flex-direction:column;gap:6px;margin-bottom:18px}
.net{display:flex;align-items:center;justify-content:space-between;gap:12px;width:100%;background:var(--sunken);color:var(--ink);border:1px solid var(--line);border-radius:12px;padding:13px 14px;font:16px var(--font);text-align:left;cursor:pointer;transition:border-color .15s,background .15s}
.net:hover{border-color:#4d5a47;background:#0f120f}
.net.sel{border-color:var(--green);background:rgba(109,163,77,.10)}
.net small{color:var(--faint);font:11px var(--mono);white-space:nowrap}
.net.sel small{color:var(--green-text)}
.muted{color:var(--dim);font-size:14px}
label{display:block;font-size:13px;font-weight:500;color:#c7ccc4;margin:15px 0 0}
input[type=text],input[type=password]{display:block;width:100%;margin-top:7px;background:var(--sunken);border:1px solid #2c302c;border-radius:12px;padding:14px 14px;color:var(--ink);font:16px var(--font);outline:none}
input:focus{border-color:var(--green);box-shadow:0 0 0 3px rgba(109,163,77,.18)}
.check{display:flex;align-items:center;gap:8px;font-size:14px;font-weight:400;color:var(--dim);margin-top:12px}
.check input{width:auto;margin:0;accent-color:var(--green)}
.hint{color:var(--faint);font-size:13px;line-height:1.5;margin:12px 0 0}
button.primary{width:100%;margin-top:18px;background:var(--green);color:#08130a;border:1px solid #56823c;border-radius:14px;padding:15px 18px;font:600 16px var(--font);cursor:pointer;transition:background .15s}
button.primary:hover{background:var(--green-hi)}
button.primary:disabled{opacity:.55;cursor:wait}
button.link{background:none;border:0;color:var(--green-text);font:600 13px var(--font);cursor:pointer;padding:4px}
button.link:hover{color:var(--green-hi)}
.need{background:rgba(109,163,77,.07);border:1px solid rgba(109,163,77,.22);border-radius:14px;padding:14px 16px;margin:18px 0 8px}
.need-title{display:block;font-size:12px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:var(--green-text);margin-bottom:6px}
.need ul{margin:0;padding-left:18px;font-size:14px;color:#c7ccc4}
.need li{margin:2px 0}
.steps{margin:10px 0 0;padding-left:20px;font-size:15px}
.steps li{margin:0 0 18px;padding-left:2px}
.steps li::marker{color:var(--green-text);font-weight:600}
.steps b{font-weight:600}
.note code,.hint code,li>code{font:12px var(--mono);color:#d7dcd4;background:#101310;border:1px solid var(--line);border-radius:6px;padding:1px 5px}
.cmd{position:relative;margin:10px 0;background:var(--sunken);border:1px solid var(--line);border-radius:12px;padding:13px;overflow:hidden}
.cmd code{display:block;white-space:pre-wrap;overflow-wrap:break-word;color:#d7dcd4;font:11px/1.6 var(--mono);padding-right:52px}
.copy{position:absolute;top:8px;right:8px;background:#191d19;border:1px solid var(--line-hi);border-radius:8px;color:var(--dim);font:10px var(--mono);padding:5px 8px;cursor:pointer}
.copy:hover{color:var(--ink)}
.trouble{margin:22px 0 0;border-top:1px solid var(--line);padding-top:16px}
.trouble summary{cursor:pointer;font-size:14px;font-weight:600;color:var(--dim);list-style:none;display:flex;align-items:center;gap:8px}
.trouble summary::-webkit-details-marker{display:none}
.trouble summary::before{content:"+";display:inline-flex;align-items:center;justify-content:center;width:18px;height:18px;border-radius:50%;border:1px solid var(--line-hi);color:var(--green-text);font-weight:400}
.trouble[open] summary::before{content:"\2212"}
.trouble ul{margin:12px 0 0;padding-left:18px;color:var(--dim);font-size:14px}
.trouble li{margin:0 0 8px}
.trouble b{color:#c7ccc4;font-weight:600}
a{color:var(--green-text);text-decoration:none}
a:hover{text-decoration:underline}
footer{color:var(--faint);font-size:12px;text-align:center;margin-top:26px;line-height:1.6}
@media(min-width:640px){.wrap{padding:34px 22px 60px}.card{padding:26px}h1{font-size:60px}.cmd code{font-size:12px}.mascot{width:150px;height:120px;margin:8px auto 16px}}
@media(max-width:400px){.cta{padding:8px 11px;font-size:13px}.word{font-size:17px;white-space:nowrap}.sub{display:none}.roadmap a{padding:6px 10px;font-size:12px}}
</style>
</head>
<body>
<div class="wrap">
<header class="top">
  <div class="brand">
    <span class="mark" aria-hidden="true"><svg viewBox="0 0 32 32"><rect x="1" y="1" width="30" height="30" rx="8" fill="#7cb35c"/><rect x="1" y="10" width="30" height="4" fill="#204f00"/><ellipse cx="11" cy="19" rx="4" ry="4.6" fill="#fff"/><ellipse cx="21" cy="19" rx="4" ry="4.6" fill="#fff"/><circle cx="11" cy="19.5" r="2.1" fill="#232b26"/><circle cx="21" cy="19.5" r="2.1" fill="#232b26"/></svg></span>
    <span class="word">Mini Buffy</span><span class="sub">setup</span>
  </div>
  <a class="cta" href="#bridge">Bridge setup</a>
</header>
<h1>One <em>quick</em> setup<br>for <em>Mini Buffy.</em></h1>
<p class="lead">Connect his WiFi. Then set up the bridge on your Mac so his face follows Freebuff.</p>
<nav class="roadmap" aria-label="Setup steps">
  <a href="#wifi"><b>1</b>WiFi</a>
  <a href="#bridge"><b>2</b>Bridge</a>
  <a href="#hooks"><b>3</b>Hooks</a>
</nav>
<div class="mascot" role="img" aria-label="Mini Buffy">
<svg viewBox="0 0 300 240">
  <defs><clipPath id="headClip"><rect x="20" y="0" width="260" height="230" rx="44"/></clipPath><clipPath id="eyeL"><ellipse cx="95" cy="128" rx="29" ry="33"/></clipPath><clipPath id="eyeR"><ellipse cx="195" cy="128" rx="29" ry="33"/></clipPath></defs>
  <rect x="20" y="0" width="260" height="230" rx="44" fill="#7cb35c"/>
  <g clip-path="url(#headClip)"><path d="M20 38 Q150 24 280 38 L280 78 Q150 64 20 78 Z" fill="#204f00"/></g>
  <g>
    <ellipse cx="95" cy="128" rx="29" ry="33" fill="#fff"/>
    <g clip-path="url(#eyeL)"><g class="pupil"><ellipse cx="95" cy="130" rx="19" ry="22" fill="#232b26"/><circle cx="88" cy="121" r="7" fill="#fff"/></g></g>
  </g>
  <g>
    <ellipse cx="195" cy="128" rx="29" ry="33" fill="#fff"/>
    <g clip-path="url(#eyeR)"><g class="pupil"><ellipse cx="195" cy="130" rx="19" ry="22" fill="#232b26"/><circle cx="188" cy="121" r="7" fill="#fff"/></g></g>
  </g>
  <path d="M124 185 q13 12 26 0 q13 12 26 0" fill="none" stroke="#204f00" stroke-width="5" stroke-linecap="round"/>
  <circle cx="8" cy="190" r="30" fill="#204f00"/>
  <circle cx="292" cy="190" r="30" fill="#204f00"/>
</svg>
</div>
<section class="card" id="wifi">
  <div class="card-top">
    <div>
      <div class="eyebrow">Step 1</div>
      <h2>WiFi</h2>
    </div>
    <div class="pill" id="mode">checking</div>
  </div>
  <p class="note" id="wifiNote">Mini Buffy is not on WiFi yet. Pick the network below.</p>
  <div class="nets-head"><span>Nearby networks</span><button class="link" id="scanBtn" type="button">Scan again</button></div>
  <div id="nets" class="nets"><span class="muted">Scanning for networks...</span></div>
  <form id="wifiForm" method="post" action="/save">
    <label>Network name
      <input id="ssid" name="ssid" type="text" maxlength="32" required autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" placeholder="Your WiFi name">
    </label>
    <label>Password
      <input id="pass" name="pass" type="password" maxlength="63" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" placeholder="WiFi password">
    </label>
    <label class="check"><input type="checkbox" id="show"> Show password</label>
    <p class="hint">2.4 GHz networks only: the ESP32 cannot use 5 GHz. Leave the password empty for an open network.</p>
    <button class="primary" id="saveBtn" type="submit">Save and restart Mini Buffy</button>
  </form>
  <p class="hint">No WiFi? Mini Buffy still works on USB alone. You can close this page.</p>
</section>
<section class="card" id="bridge">
  <div class="eyebrow">Step 2</div>
  <h2>Set up the bridge</h2>
  <p class="note">The bridge is a small program on your Mac. It reads the Freebuff state over USB and moves Mini Buffy's face. It also serves a live dashboard.</p>
  <div class="need">
    <span class="need-title">What you need</span>
    <ul>
      <li>A Mac with Freebuff open</li>
      <li>A USB data cable, not a charge-only cable</li>
      <li>Internet, to download the bridge from GitHub</li>
      <li>Python 3.9 or newer. macOS has it; the installer says if it is missing.</li>
    </ul>
  </div>
  <ol class="steps">
    <li><b>Open Terminal.</b> Press <b>Cmd + Space</b>, type <b>Terminal</b>, and press Enter.</li>
    <li><b>Run the installer.</b> Paste this line and press Enter. It downloads the bridge from GitHub, starts it at login, and prints the hook command:
      <div class="cmd"><code id="cmdInstall">curl -fsSL https://raw.githubusercontent.com/AlexJRoper/Mini-Buffy-/main/firmware/bridge/install.sh | bash</code><button type="button" class="copy" data-copy="cmdInstall">Copy</button></div>
    </li>
    <li><b>Open the dashboard.</b> Go to <code>http://127.0.0.1:8791</code> on the Mac. You should see the bridge running. If the page does not open, read the log at <code>~/Library/Logs/buffy-bridge.log</code>.</li>
    <li><b>Plug Mini Buffy in.</b> Use a USB data cable. The dashboard shows the board and its IP. The OLED face starts moving.</li>
  </ol>
</section>
<section class="card" id="hooks">
  <div class="eyebrow">Step 3</div>
  <h2>Add the Freebuff hooks</h2>
  <p class="note">The hooks tell the bridge when a tool starts and stops. Mini Buffy reads them over USB.</p>
  <ol class="steps">
    <li><b>Open the hook settings.</b> In Freebuff, open <b>Settings &rarr; Hooks</b>.</li>
    <li><b>Add the command to PreToolUse.</b> Paste this into the PreToolUse hook:
      <div class="cmd"><code id="cmdHook">curl -s -m 2 -o /dev/null -X POST http://127.0.0.1:8791/hook -H 'Content-Type: application/json' --data-binary @-</code><button type="button" class="copy" data-copy="cmdHook">Copy</button></div>
    </li>
    <li><b>Add it to PostToolUse too.</b> Use the same command. Save both.</li>
    <li><b>Test it.</b> Ask Freebuff to run a small command. Mini Buffy's face turns to thinking, then done after 10 seconds of quiet.</li>
  </ol>
  <h3>You are done when</h3>
  <p class="note">Mini Buffy's face follows the agent, and the dashboard shows the board. The bridge starts at login. Mini Buffy's own page is at <code>http://buffy.local</code> when he is on your WiFi.</p>
  <details class="trouble">
    <summary>If it does not work</summary>
    <ul>
      <li><b>The dashboard does not open.</b> Run the installer again. Then read <code>~/Library/Logs/buffy-bridge.log</code>.</li>
      <li><b>The dashboard opens but shows no board.</b> Use a data USB cable and try another USB port.</li>
      <li><b>The face does not move.</b> Add the hook to both PreToolUse and PostToolUse. Then restart Freebuff.</li>
      <li><b>Mini Buffy's page does not open.</b> Use the IP shown on the dashboard instead of <code>buffy.local</code>.</li>
    </ul>
  </details>
</section>
<footer>Mini Buffy setup. The screen shows the hotspot name, password and address.</footer>
</div>
<script>
const $ = (id) => document.getElementById(id);
const nets = $('nets'), ssid = $('ssid'), pass = $('pass'), save = $('saveBtn'), mode = $('mode'), note = $('wifiNote');

function setMode(text, cls) {
  mode.textContent = text;
  mode.className = 'pill' + (cls ? ' ' + cls : '');
}

async function status() {
  try {
    const response = await fetch('/status', {cache: 'no-store'});
    const s = await response.json();
    const canSave = s.wifi === 'ap' || s.setup === true;
    save.disabled = !canSave;
    save.textContent = canSave ? 'Save and restart Mini Buffy' : 'Join Buffy-Setup to change WiFi';
    if (s.ssid) {
      setMode('connected', 'ok');
      note.textContent = canSave
        ? 'Mini Buffy is connected to ' + s.ssid + '. Save a new network to move him.'
        : 'Mini Buffy is connected to ' + s.ssid + '. To change WiFi, join Buffy-Setup; on the board serial, type setup.';
    } else if (canSave) {
      setMode('not connected', '');
      note.textContent = 'Mini Buffy is not on WiFi yet. Pick the network below.';
    } else {
      setMode('not connected', '');
      note.textContent = 'Mini Buffy is not on WiFi. To set it up, join Buffy-Setup; on the board serial, type setup.';
    }
  } catch (error) {
    setMode('restarting', '');
    save.disabled = true;
  }
}

function bars(rssi) {
  if (rssi >= -55) return '\u2582\u2584\u2586\u2588';
  if (rssi >= -67) return '\u2582\u2584\u2586\u00b7';
  if (rssi >= -78) return '\u2582\u2584\u00b7\u00b7';
  return '\u2582\u00b7\u00b7\u00b7';
}

function render(list) {
  const seen = new Set();
  const frag = document.createDocumentFragment();
  let count = 0;
  for (const n of list) {
    const name = String(n.ssid || '');
    if (!name || seen.has(name)) continue;
    seen.add(name);
    count++;
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'net';
    const label = document.createElement('span');
    label.textContent = name;
    const meta = document.createElement('small');
    meta.textContent = (n.secure ? 'locked ' : 'open ') + bars(Number(n.rssi) || -100);
    b.append(label, meta);
    b.addEventListener('click', () => {
      ssid.value = name;
      for (const other of nets.querySelectorAll('.net')) other.classList.remove('sel');
      b.classList.add('sel');
      if (n.secure) pass.focus(); else pass.value = '';
    });
    frag.append(b);
  }
  if (!count) {
    const p = document.createElement('p');
    p.className = 'muted';
    p.textContent = 'No networks found. You can type the name below.';
    nets.replaceChildren(p);
    return;
  }
  nets.replaceChildren(frag);
}

async function scan() {
  nets.innerHTML = '<span class="muted">Scanning for networks...</span>';
  try {
    const response = await fetch('/scan', {cache: 'no-store'});
    const data = await response.json();
    render(Array.isArray(data.networks) ? data.networks : []);
  } catch (error) {
    nets.innerHTML = '<span class="muted">Could not scan. Type the network name below.</span>';
  }
}

$('scanBtn').addEventListener('click', scan);
$('show').addEventListener('change', (event) => {
  pass.type = event.target.checked ? 'text' : 'password';
});
$('wifiForm').addEventListener('submit', () => {
  save.disabled = true;
  save.textContent = 'Saving \u2014 Mini Buffy will restart...';
});
function legacyCopy(text) {
  const area = document.createElement('textarea');
  area.value = text;
  area.contentEditable = 'true';
  area.readOnly = false;
  area.style.position = 'fixed';
  area.style.top = '0';
  area.style.left = '0';
  area.style.opacity = '0';
  document.body.appendChild(area);
  const range = document.createRange();
  range.selectNodeContents(area);
  const selection = window.getSelection();
  selection.removeAllRanges();
  selection.addRange(range);
  area.setSelectionRange(0, 999999);
  let ok = false;
  try { ok = document.execCommand('copy'); } catch (error) { ok = false; }
  document.body.removeChild(area);
  return ok;
}
for (const button of document.querySelectorAll('.copy')) {
  button.addEventListener('click', async () => {
    const code = document.getElementById(button.dataset.copy);
    try {
      if (navigator.clipboard && window.isSecureContext) {
        await navigator.clipboard.writeText(code.textContent);
      } else if (!legacyCopy(code.textContent)) {
        throw new Error('copy is not allowed');
      }
      button.textContent = 'Copied';
    } catch (error) {
      const range = document.createRange();
      range.selectNode(code);
      const selection = window.getSelection();
      selection.removeAllRanges();
      selection.addRange(range);
      button.textContent = 'Select';
    }
    setTimeout(() => { button.textContent = 'Copy'; }, 1600);
  });
}
status();
scan();
setInterval(status, 5000);
</script>
</body>
</html>
)HTML";

static const char SAVE_OK_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Mini Buffy saved</title>
<style>body{margin:0;background:radial-gradient(105% 42% at 50% -6%,rgba(109,163,77,.13),transparent 62%),#000;color:#ebecea;font:16px/1.55 "Google Sans Flex","Google Sans",-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif}main{max-width:560px;margin:0 auto;padding:52px 20px}.mark{width:36px;height:36px;display:block;margin-bottom:24px}.mark svg{display:block;width:100%;height:100%}h1{font-size:34px;font-weight:500;letter-spacing:-.025em;margin:0 0 12px}p{color:#a0a59e;margin:0 0 12px}a{color:#a7cf8b;font-weight:600}</style></head>
<body><main><div class="mark" aria-hidden="true"><svg viewBox="0 0 32 32"><rect x="1" y="1" width="30" height="30" rx="8" fill="#7cb35c"/><rect x="1" y="10" width="30" height="4" fill="#204f00"/><ellipse cx="11" cy="19" rx="4" ry="4.6" fill="#fff"/><ellipse cx="21" cy="19" rx="4" ry="4.6" fill="#fff"/><circle cx="11" cy="19.5" r="2.1" fill="#232b26"/><circle cx="21" cy="19.5" r="2.1" fill="#232b26"/></svg></div><h1>Saved.</h1>
<p>Mini Buffy is restarting and will join your WiFi. The setup hotspot will turn off.</p>
<p>If the hotspot comes back, the WiFi password was wrong. Join it again and retry.</p>
</main></body></html>
)HTML";

static const char SAVE_ERROR_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Mini Buffy could not save</title>
<style>body{margin:0;background:radial-gradient(105% 42% at 50% -6%,rgba(109,163,77,.13),transparent 62%),#000;color:#ebecea;font:16px/1.55 "Google Sans Flex","Google Sans",-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif}main{max-width:560px;margin:0 auto;padding:52px 20px}.mark{width:36px;height:36px;display:block;margin-bottom:24px}.mark svg{display:block;width:100%;height:100%}h1{font-size:34px;font-weight:500;letter-spacing:-.025em;margin:0 0 12px}p{color:#a0a59e;margin:0 0 12px}a{color:#a7cf8b;font-weight:600}</style></head>
<body><main><div class="mark" aria-hidden="true"><svg viewBox="0 0 32 32"><rect x="1" y="1" width="30" height="30" rx="8" fill="#7cb35c"/><rect x="1" y="10" width="30" height="4" fill="#204f00"/><ellipse cx="11" cy="19" rx="4" ry="4.6" fill="#fff"/><ellipse cx="21" cy="19" rx="4" ry="4.6" fill="#fff"/><circle cx="11" cy="19.5" r="2.1" fill="#232b26"/><circle cx="21" cy="19.5" r="2.1" fill="#232b26"/></svg></div><h1>Could not save.</h1>
<p>Check the network name and password. A normal WiFi password has 8 or more characters. An open network has no password.</p>
<p><a href="/setup">Try again</a></p>
</main></body></html>
)HTML";

static const char SAVE_NOT_SETUP_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Join the setup hotspot</title>
<style>body{margin:0;background:radial-gradient(105% 42% at 50% -6%,rgba(109,163,77,.13),transparent 62%),#000;color:#ebecea;font:16px/1.55 "Google Sans Flex","Google Sans",-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif}main{max-width:560px;margin:0 auto;padding:52px 20px}.mark{width:36px;height:36px;display:block;margin-bottom:24px}.mark svg{display:block;width:100%;height:100%}h1{font-size:34px;font-weight:500;letter-spacing:-.025em;margin:0 0 12px}p{color:#a0a59e;margin:0 0 12px}a{color:#a7cf8b;font-weight:600}code{color:#d7dcd4;font-family:ui-monospace,Menlo,monospace}</style></head>
<body><main><div class="mark" aria-hidden="true"><svg viewBox="0 0 32 32"><rect x="1" y="1" width="30" height="30" rx="8" fill="#7cb35c"/><rect x="1" y="10" width="30" height="4" fill="#204f00"/><ellipse cx="11" cy="19" rx="4" ry="4.6" fill="#fff"/><ellipse cx="21" cy="19" rx="4" ry="4.6" fill="#fff"/><circle cx="11" cy="19.5" r="2.1" fill="#232b26"/><circle cx="21" cy="19.5" r="2.1" fill="#232b26"/></svg></div><h1>Join the setup hotspot.</h1>
<p>To change WiFi, join <b>Buffy-Setup</b> and open this page there. The password is on the screen.</p>
<p>On the board's serial console, type <code>setup</code> to start the hotspot.</p>
<p><a href="/setup">Back</a></p>
</main></body></html>
)HTML";
