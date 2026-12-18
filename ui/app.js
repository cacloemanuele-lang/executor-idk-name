const code = document.getElementById('code');
const gutter = document.getElementById('gutter');
const consoleEl = document.getElementById('console');
const pill = document.getElementById('pill');
const statusLeft = document.getElementById('status-left');
const btnAttach = document.getElementById('btn-attach');
const btnExec = document.getElementById('btn-exec');

function post(action, data) {
  const payload = Object.assign({ action: action }, data || {});
  if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
    window.chrome.webview.postMessage(payload);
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

document.querySelectorAll('.nav-btn').forEach((btn) => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.nav-btn').forEach((b) => b.classList.remove('active'));
    btn.classList.add('active');
    const v = btn.dataset.view;
    document.querySelectorAll('.view').forEach((el) => el.classList.add('hidden'));
    document.getElementById('view-' + v).classList.remove('hidden');
  });
});

document.querySelectorAll('[data-action]').forEach((btn) => {
  btn.addEventListener('click', () => post(btn.dataset.action));
});

document.querySelectorAll('.swatch').forEach((s) => {
  s.addEventListener('click', () => {
    document.querySelectorAll('.swatch').forEach((x) => x.classList.remove('active'));
    s.classList.add('active');
    document.body.classList.remove('theme-violet', 'theme-ocean');
    if (s.dataset.theme === 'violet') document.body.classList.add('theme-violet');
    if (s.dataset.theme === 'ocean') document.body.classList.add('theme-ocean');
  });
});

btnAttach.addEventListener('click', () => {
  btnAttach.disabled = true;
  btnAttach.textContent = 'Attaching…';
  statusLeft.textContent = 'Injecting…';
  post('inject');
});

btnExec.addEventListener('click', () => {
  post('execute', { script: code.value });
  statusLeft.textContent = 'Executing…';
});

function log(line) {
  consoleEl.textContent += line + '\n';
  consoleEl.scrollTop = consoleEl.scrollHeight;
}

window.__tracker = {
  onAttached() {
    pill.textContent = 'Attached';
    pill.className = 'pill ok';
    btnAttach.disabled = false;
    btnAttach.textContent = 'Attach';
    btnExec.disabled = false;
    statusLeft.textContent = 'Attached';
    log('[ok] attached');
  },
  onAttachFailed(msg) {
    pill.textContent = 'Not attached';
    pill.className = 'pill';
    btnAttach.disabled = false;
    btnAttach.textContent = 'Attach';
    statusLeft.textContent = msg || 'Attach failed';
    log('[err] ' + (msg || 'attach failed'));
  },
  onLog(msg) { log(msg); },
  onExecResult(msg) {
    statusLeft.textContent = 'Ready';
    log(msg || '[exec done]');
  }
};
