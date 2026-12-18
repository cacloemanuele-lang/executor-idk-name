const code = document.getElementById('code');
const gutter = document.getElementById('gutter');
const consoleEl = document.getElementById('console');
const pill = document.getElementById('pill');
const statusText = document.getElementById('status-text');
const statusDot = document.getElementById('status-dot');
const statusMode = document.getElementById('status-mode');
const btnAttach = document.getElementById('btn-attach');
const btnExec = document.getElementById('btn-exec');
const btnClear = document.getElementById('btn-clear');

function post(action, data) {
  const payload = Object.assign({ action }, data || {});
  if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
    window.chrome.webview.postMessage(payload);
  }
}

function setStatus(text, state) {
  if (statusText) statusText.textContent = text;
  if (statusDot) {
    statusDot.className = 'status-dot';
    if (state === 'ok') statusDot.classList.add('ok');
    if (state === 'busy') statusDot.classList.add('busy');
  }
}

function updateGutter() {
  const n = Math.max(code.value.split('\n').length, 1);
  let s = '';
  for (let i = 1; i <= n; i++) s += i + '\n';
  gutter.textContent = s;
}
code.addEventListener('input', updateGutter);
code.addEventListener('scroll', () => { gutter.scrollTop = code.scrollTop; });
updateGutter();

/* Nav */
document.querySelectorAll('.nav-item').forEach((btn) => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.nav-item').forEach((b) => b.classList.remove('active'));
    btn.classList.add('active');
    const v = btn.dataset.view;
    document.querySelectorAll('.view').forEach((el) => el.classList.remove('active'));
    const target = document.getElementById('view-' + v);
    if (target) target.classList.add('active');
  });
});

/* Traffic / window actions */
document.querySelectorAll('[data-action]').forEach((btn) => {
  btn.addEventListener('click', () => post(btn.dataset.action));
});

/* Themes */
document.querySelectorAll('.theme-card').forEach((card) => {
  card.addEventListener('click', () => {
    document.querySelectorAll('.theme-card').forEach((c) => c.classList.remove('active'));
    card.classList.add('active');
    document.body.classList.remove('theme-violet', 'theme-ocean');
    const t = card.dataset.theme;
    if (t === 'violet') document.body.classList.add('theme-violet');
    if (t === 'ocean') document.body.classList.add('theme-ocean');
    log('theme → ' + (t || 'night'), 'info');
  });
});

btnAttach.addEventListener('click', () => {
  btnAttach.disabled = true;
  btnAttach.textContent = 'Attaching…';
  setStatus('Injecting…', 'busy');
  post('inject');
});

btnExec.addEventListener('click', () => {
  post('execute', { script: code.value });
  setStatus('Executing…', 'busy');
});

if (btnClear) {
  btnClear.addEventListener('click', () => {
    consoleEl.innerHTML = '';
    log('console cleared', 'info');
  });
}

function ts() {
  const d = new Date();
  return String(d.getHours()).padStart(2, '0') + ':' +
         String(d.getMinutes()).padStart(2, '0') + ':' +
         String(d.getSeconds()).padStart(2, '0');
}

function log(line, kind) {
  const row = document.createElement('div');
  row.className = 'line' + (kind ? ' line-' + kind : '');
  const time = document.createElement('span');
  time.className = 'line-ts';
  time.textContent = ts();
  row.appendChild(time);
  row.appendChild(document.createTextNode(line));
  consoleEl.appendChild(row);
  consoleEl.scrollTop = consoleEl.scrollHeight;
}

/* Seed */
log('Tracker Workspace ready', 'ok');
log('Editor · Console · Theme — switch in the sidebar', 'info');
log('Attach Roblox, then Execute', 'info');

window.__tracker = {
  onAttached() {
    pill.textContent = 'Attached';
    pill.className = 'pill ok';
    btnAttach.disabled = false;
    btnAttach.textContent = 'Attach';
    btnExec.disabled = false;
    if (statusMode) statusMode.textContent = 'Live';
    setStatus('Attached', 'ok');
    log('attached', 'ok');
  },
  onAttachFailed(msg) {
    pill.textContent = 'Not attached';
    pill.className = 'pill';
    btnAttach.disabled = false;
    btnAttach.textContent = 'Attach';
    setStatus(msg || 'Attach failed', null);
    log(msg || 'attach failed', 'err');
  },
  onLog(msg) { log(msg); },
  onExecResult(msg) {
    setStatus('Ready', 'ok');
    log(msg || 'exec done', 'ok');
  }
};
