const code = document.getElementById('code');
const gutter = document.getElementById('gutter');
const consoleEl = document.getElementById('console');
const pill = document.getElementById('pill');
const statusLeft = document.getElementById('status-left');
const btnAttach = document.getElementById('btn-attach');
const btnExec = document.getElementById('btn-exec');

function post(action, data) {
  const payload = Object.assign({ action }, data || {});
  if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
    window.chrome.webview.postMessage(payload);
  }
}

function updateGutter() {
  const lines = code.value.split('\n').length;
  let s = '';
  for (let i = 1; i <= Math.max(lines, 1); i++) s += i + '\n';
  gutter.textContent = s;
}
code.addEventListener('input', updateGutter);
code.addEventListener('scroll', () => { gutter.scrollTop = code.scrollTop; });
updateGutter();

document.querySelectorAll('.nav').forEach(btn => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.nav').forEach(b => b.classList.remove('active'));
    btn.classList.add('active');
    const v = btn.dataset.view;
    document.querySelectorAll('.view').forEach(el => el.classList.add('hidden'));
    document.getElementById('view-' + v).classList.remove('hidden');
  });
});

document.querySelectorAll('[data-action]').forEach(btn => {
  btn.addEventListener('click', () => post(btn.dataset.action));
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

// host -> page
window.__tracker = {
  onAttached() {
    pill.textContent = 'Attached';
    pill.className = 'pill ok';
    btnAttach.disabled = false;
    btnAttach.textContent = 'Attach';
    btnExec.disabled = false;
    statusLeft.textContent = 'Attached · bridge live';
    log('[ok] attached');
  },
  onAttachFailed(msg) {
    pill.textContent = 'Not attached';
    pill.className = 'pill dim';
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
