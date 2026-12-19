/* Astrix UI — all buttons wired */

const host = {
  post(action, data) {
    const payload = Object.assign({ action }, data || {});
    if (window.chrome && window.chrome.webview && window.chrome.webview.postMessage) {
      window.chrome.webview.postMessage(payload);
      return true;
    }
    console.log('[host]', payload);
    return false;
  }
};

const state = {
  scripts: [],
  activeId: null,
  tabSize: 4,
  view: 'home' // home | editor | settings
};

const els = {
  status: document.getElementById('status'),
  spaces: document.getElementById('spaces'),
  tabs: document.getElementById('tabs'),
  code: document.getElementById('code'),
  gutter: document.getElementById('gutter'),
  panelHome: document.getElementById('panel-home'),
  panelEditor: document.getElementById('panel-editor'),
  panelSettings: document.getElementById('panel-settings'),
  fileList: document.getElementById('file-list'),
  toolbar: document.getElementById('toolbar')
};

function setStatus(msg) {
  els.status.textContent = msg;
}

function updateGutter() {
  const n = Math.max(els.code.value.split('\n').length, 1);
  let s = '';
  for (let i = 1; i <= n; i++) s += i + '\n';
  els.gutter.textContent = s;
}

function showView(name) {
  state.view = name;
  els.panelHome.classList.toggle('hidden', name !== 'home');
  els.panelEditor.classList.toggle('hidden', name !== 'editor');
  els.panelSettings.classList.toggle('hidden', name !== 'settings');
  els.toolbar.style.display = name === 'settings' ? 'none' : 'flex';
}

function activeScript() {
  return state.scripts.find((s) => s.id === state.activeId) || null;
}

function persistActive() {
  const s = activeScript();
  if (s) s.content = els.code.value;
}

function loadActive() {
  const s = activeScript();
  els.code.value = s ? s.content : '';
  updateGutter();
}

function renderTabs() {
  els.tabs.innerHTML = '';
  const home = document.createElement('button');
  home.type = 'button';
  home.className = 'tab' + (state.view === 'home' && !state.activeId ? ' active' : '');
  home.textContent = 'Home';
  home.addEventListener('click', () => {
    persistActive();
    state.activeId = null;
    showView('home');
    renderTabs();
    setStatus('Home');
  });
  els.tabs.appendChild(home);

  state.scripts.forEach((s, i) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'tab' + (s.id === state.activeId ? ' active' : '');
    b.appendChild(document.createTextNode(s.name || ('Script #' + (i + 1))));
    const x = document.createElement('button');
    x.type = 'button';
    x.className = 'x';
    x.textContent = '×';
    x.title = 'Chiudi';
    x.addEventListener('click', (e) => {
      e.stopPropagation();
      closeScript(s.id);
    });
    b.appendChild(x);
    b.addEventListener('click', () => openScript(s.id));
    els.tabs.appendChild(b);
  });

  renderFileList();
}

function renderFileList() {
  els.fileList.innerHTML = '';
  state.scripts.forEach((s) => {
    const li = document.createElement('li');
    li.textContent = s.name;
    if (s.id === state.activeId) li.classList.add('active');
    li.addEventListener('click', () => openScript(s.id));
    els.fileList.appendChild(li);
  });
}

function newScript(content) {
  persistActive();
  const id = 's' + Date.now();
  const n = state.scripts.length + 1;
  state.scripts.push({
    id,
    name: 'Script #' + n,
    content: content != null ? content : '-- Astrix\nprint("Hello")\n'
  });
  state.activeId = id;
  showView('editor');
  loadActive();
  renderTabs();
  setStatus('Nuovo script');
  host.post('new_script', { id });
}

function openScript(id) {
  persistActive();
  state.activeId = id;
  showView('editor');
  loadActive();
  renderTabs();
  setStatus('Editor');
}

function closeScript(id) {
  const idx = state.scripts.findIndex((s) => s.id === id);
  if (idx < 0) return;
  if (state.activeId === id) persistActive();
  state.scripts.splice(idx, 1);
  if (state.activeId === id) {
    state.activeId = state.scripts[idx] ? state.scripts[idx].id
      : (state.scripts[idx - 1] ? state.scripts[idx - 1].id : null);
    if (state.activeId) {
      showView('editor');
      loadActive();
    } else {
      showView('home');
    }
  }
  renderTabs();
  setStatus('Chiuso');
}

function runScript() {
  persistActive();
  const s = activeScript();
  const source = s ? s.content : els.code.value;
  if (!source || !source.trim()) {
    setStatus('Niente da eseguire');
    return;
  }
  setStatus('Esecuzione…');
  const ok = host.post('execute', { script: source });
  if (!ok) {
    // demo fallback
    setTimeout(() => setStatus('Eseguito (demo — nessun host)'), 200);
  }
}

function clearEditor() {
  if (state.view !== 'editor') return;
  els.code.value = '';
  updateGutter();
  persistActive();
  setStatus('Svuotato');
}

function copyEditor() {
  const t = state.view === 'editor' ? els.code.value : '';
  if (!t) { setStatus('Nulla da copiare'); return; }
  if (navigator.clipboard && navigator.clipboard.writeText) {
    navigator.clipboard.writeText(t).then(() => setStatus('Copiato')).catch(() => setStatus('Copia fallita'));
  } else {
    host.post('copy', { text: t });
    setStatus('Copia inviata all\'host');
  }
}

function openFile() {
  host.post('open_file');
  // local fallback: prompt
  if (!(window.chrome && window.chrome.webview)) {
    const name = prompt('Nome file (demo)', 'script.lua');
    if (name) newScript('-- ' + name + '\n');
  }
}

function saveFile() {
  persistActive();
  const s = activeScript();
  host.post('save_file', { name: s ? s.name : 'script.lua', content: s ? s.content : els.code.value });
  setStatus('Salvato');
}

function insertSnippet() {
  if (state.view !== 'editor') newScript('');
  const snip = 'print("Astrix snippet")\n';
  const ta = els.code;
  const start = ta.selectionStart || 0;
  const end = ta.selectionEnd || 0;
  const v = ta.value;
  ta.value = v.slice(0, start) + snip + v.slice(end);
  updateGutter();
  persistActive();
  setStatus('Snippet inserito');
}

function attachClient() {
  setStatus('Attach client…');
  host.post('attach');
}

function launchClient() {
  setStatus('Avvio client…');
  host.post('launch_client');
}

// Wire toolbar
document.getElementById('btn-exec').addEventListener('click', runScript);
document.getElementById('btn-run').addEventListener('click', () => {
  // Avvia = attach + execute current if any
  attachClient();
  if (activeScript()) setTimeout(runScript, 300);
});
document.getElementById('btn-clear').addEventListener('click', clearEditor);
document.getElementById('btn-open').addEventListener('click', openFile);
document.getElementById('btn-save').addEventListener('click', saveFile);
document.getElementById('btn-copy').addEventListener('click', copyEditor);
document.getElementById('btn-snip').addEventListener('click', insertSnippet);
document.getElementById('btn-client').addEventListener('click', attachClient);

// Home cards
document.getElementById('card-new').addEventListener('click', () => newScript());
document.getElementById('card-hub').addEventListener('click', () => {
  setStatus('Hub (placeholder)');
  host.post('open_hub');
});
document.getElementById('card-launch').addEventListener('click', launchClient);
document.getElementById('card-settings').addEventListener('click', () => {
  showView('settings');
  state.activeId = null;
  renderTabs();
  setStatus('Impostazioni');
});

// Tree
document.querySelectorAll('.tree-item').forEach((btn) => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.tree-item').forEach((b) => b.classList.remove('active'));
    btn.classList.add('active');
    const t = btn.dataset.tree;
    if (t === 'scripts') {
      if (!state.scripts.length) newScript();
      else openScript(state.scripts[0].id);
    } else if (t === 'auto') {
      setStatus('Esecuzione automatica (placeholder)');
    } else {
      setStatus(btn.textContent.replace('▸', '').trim());
    }
  });
});

// Rail
document.querySelectorAll('.rail-btn').forEach((btn) => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.rail-btn').forEach((b) => b.classList.remove('active'));
    btn.classList.add('active');
    if (btn.dataset.rail === 'settings') {
      showView('settings');
      state.activeId = null;
      renderTabs();
    } else if (btn.dataset.rail === 'explore') {
      showView(state.activeId ? 'editor' : 'home');
      renderTabs();
    }
    setStatus(btn.title || 'Ok');
  });
});

// Menu (status only for now)
document.querySelectorAll('[data-menu]').forEach((btn) => {
  btn.addEventListener('click', () => {
    const m = btn.dataset.menu;
    if (m === 'run') runScript();
    else if (m === 'file') setStatus('Menu File');
    else setStatus('Menu ' + btn.textContent);
    host.post('menu', { id: m });
  });
});

// Window controls
document.querySelectorAll('[data-win]').forEach((btn) => {
  btn.addEventListener('click', () => host.post(btn.dataset.win));
});

// Editor events
els.code.addEventListener('input', () => {
  updateGutter();
  persistActive();
});
els.code.addEventListener('scroll', () => {
  els.gutter.scrollTop = els.code.scrollTop;
});
els.code.addEventListener('keydown', (e) => {
  if (e.key === 'Tab') {
    e.preventDefault();
    const ta = els.code;
    const sp = ' '.repeat(state.tabSize);
    const start = ta.selectionStart;
    ta.value = ta.value.slice(0, start) + sp + ta.value.slice(ta.selectionEnd);
    ta.selectionStart = ta.selectionEnd = start + sp.length;
    updateGutter();
    persistActive();
  }
  if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') {
    e.preventDefault();
    runScript();
  }
  if ((e.ctrlKey || e.metaKey) && e.key === 's') {
    e.preventDefault();
    saveFile();
  }
});

// Settings
document.getElementById('opt-theme').addEventListener('change', (e) => {
  document.body.classList.remove('theme-violet', 'theme-ocean');
  if (e.target.value === 'violet') document.body.classList.add('theme-violet');
  if (e.target.value === 'ocean') document.body.classList.add('theme-ocean');
  setStatus('Tema: ' + e.target.value);
});
document.getElementById('opt-tab').addEventListener('change', (e) => {
  state.tabSize = Math.max(2, Math.min(8, parseInt(e.target.value, 10) || 4));
  els.spaces.textContent = String(state.tabSize);
  els.code.style.tabSize = state.tabSize;
  setStatus('Spazi: ' + state.tabSize);
});

// Host → UI
window.__astrix = {
  onAttached() { setStatus('Client collegato'); },
  onAttachFailed(msg) { setStatus(msg || 'Attach fallito'); },
  onExecResult(msg) { setStatus(msg || 'Esecuzione completata'); },
  onLog(msg) { setStatus(String(msg)); },
  openContent(name, content) {
    newScript(content || '');
    const s = activeScript();
    if (s && name) s.name = name;
    renderTabs();
  }
};

// init
showView('home');
renderTabs();
updateGutter();
setStatus('Pronto');
