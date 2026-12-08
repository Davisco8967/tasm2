/* TASM2 Web: editor, step-by-step executor and guide for phones, tablets and computers. */
(function () {
  'use strict';

  var STORAGE_KEY = 'tasm2.web.v1';
  var SHARE_PREFIX = '#p=';
  var MAX_QR_LENGTH = 2300;

  function $(id) { return document.getElementById(id); }
  var H = window.Tasm2Highlight;
  var I18N = window.Tasm2I18n || { lang: 'it', T: function (s) { return s; } };
  var T = I18N.T;
  if (I18N.translatePage) { I18N.translatePage(document.body); }
  var G = window.Tasm2Guide;

  var app = $('app');
  var source = $('source');
  var highlight = $('highlight');
  var codeArea = $('codeArea');
  var editorScroll = $('editorScroll');

  var engine = null;
  var examples = [];
  var opcodeDocs = [];
  var docCache = Object.create(null);
  var coarse = window.matchMedia('(pointer: coarse)').matches;

  var store = {
    programs: [],
    currentId: null,
    settings: { format: 'hex', theme: 'auto', fontSize: 0, speed: 4, wrap: 'auto', flowMode: 'pseudo' }
  };

  var errors = [];
  var errorsByLine = Object.create(null);
  var run = {
    active: false, stale: false, ops: Object.create(null), lines: [], execLines: Object.create(null),
    state: null, prev: null, playing: false, timer: null, target: -1, traceBuilt: false,
    flowing: false, flowTimer: null, flowSteps: 0, flowChunk: 5000
  };

  /* ---------------- Storage ---------------- */

  function loadStore() {
    try {
      var raw = localStorage.getItem(STORAGE_KEY);
      if (raw) {
        var data = JSON.parse(raw);
        if (Array.isArray(data.programs)) { store.programs = data.programs.filter(function (p) { return p && typeof p.source === 'string'; }); }
        if (data.currentId) { store.currentId = data.currentId; }
        if (data.settings) { Object.assign(store.settings, data.settings); }
      }
    } catch (error) { /* private mode or blocked storage: start empty */ }
  }

  var saveTimer = null;
  function saveSoon() {
    clearTimeout(saveTimer);
    saveTimer = setTimeout(saveNow, 400);
  }
  function saveNow() {
    clearTimeout(saveTimer);
    try { localStorage.setItem(STORAGE_KEY, JSON.stringify(store)); } catch (error) { /* ignore */ }
  }
  window.addEventListener('pagehide', saveNow);
  document.addEventListener('visibilitychange', function () { if (document.hidden) { saveNow(); } });

  /* ---------------- Programs ---------------- */

  function currentProgram() {
    for (var index = 0; index < store.programs.length; index++) {
      if (store.programs[index].id === store.currentId) { return store.programs[index]; }
    }
    return null;
  }

  function withAsm(name) {
    name = (name || '').trim().replace(/[\\/:*?"<>|]+/g, '-');
    if (!name) { name = 'programma'; }
    if (!/\.asm$/i.test(name)) { name += '.asm'; }
    return name;
  }

  function uniqueName(base) {
    base = withAsm(base);
    var taken = Object.create(null);
    store.programs.forEach(function (p) { taken[p.name.toLowerCase()] = true; });
    if (!taken[base.toLowerCase()]) { return base; }
    var stem = base.replace(/\.asm$/i, '');
    for (var n = 2; ; n++) {
      var candidate = stem + '-' + n + '.asm';
      if (!taken[candidate.toLowerCase()]) { return candidate; }
    }
  }

  function createProgram(name, text) {
    var program = {
      id: 'p' + Date.now().toString(36) + Math.random().toString(36).slice(2, 6),
      name: uniqueName(name),
      source: text,
      updated: Date.now()
    };
    store.programs.push(program);
    openProgram(program);
    return program;
  }

  function openProgram(program) {
    store.currentId = program.id;
    $('fileName').textContent = program.name;
    document.title = program.name + ' · TASM2 Web';
    setSource(program.source);
    stopRun();
    saveSoon();
  }

  /* ---------------- Editor ---------------- */

  var lastLineCount = -1;

  function setSource(text) {
    flow.dirty = true;
    source.value = text;
    source.setSelectionRange(0, 0);
    editorScroll.scrollTop = 0;
    editorScroll.scrollLeft = 0;
    renderEditor();
    runCheck();
    updateHint();
  }

  function editorLineClass(index) {
    var lineNumber = index + 1;
    var cls = 'l';
    if (errorsByLine[lineNumber]) { cls += ' err'; }
    if (run.active && !run.stale && run.state) {
      if (run.state.line === lineNumber && !run.state.halted) { cls += ' cur'; }
      else if (run.state.previousLine === lineNumber) { cls += ' prev'; }
    }
    return cls;
  }

  function renderEditor() {
    var lines = source.value.split('\n');
    var html = '';
    for (var index = 0; index < lines.length; index++) {
      html += '<span class="' + editorLineClass(index) + '"><span class="n" data-line="' + (index + 1) + '">' + (index + 1) + '</span>' + H.lineToHtml(lines[index]) + '</span>';
    }
    highlight.innerHTML = html;
    if (lines.length !== lastLineCount) {
      codeArea.style.setProperty('--digits', String(Math.max(2, String(lines.length).length)));
      lastLineCount = lines.length;
    }
  }

  // Updates only the line classes (errors, current line) without rebuilding the text.
  function markEditorLines() {
    var spans = highlight.children;
    for (var index = 0; index < spans.length; index++) {
      var cls = editorLineClass(index);
      if (spans[index].className !== cls) { spans[index].className = cls; }
    }
  }

  function wrapEnabled() {
    var mode = store.settings.wrap;
    if (mode === 'on') { return true; }
    if (mode === 'off') { return false; }
    return window.matchMedia('(max-width: 699px)').matches;
  }
  function applyWrap() {
    $('editor').classList.toggle('wrap', wrapEnabled());
  }

  var metrics = { charWidth: 9, lineHeight: 24, padTop: 10, padLeft: 12 };
  function measure() {
    var probe = document.createElement('span');
    probe.style.cssText = 'position:absolute;visibility:hidden;white-space:pre;font:inherit';
    probe.textContent = '0000000000';
    highlight.appendChild(probe);
    metrics.charWidth = probe.getBoundingClientRect().width / 10 || 9;
    highlight.removeChild(probe);
    var style = getComputedStyle(highlight);
    metrics.lineHeight = parseFloat(style.lineHeight) || 24;
    metrics.padTop = parseFloat(style.paddingTop) || 10;
    metrics.padLeft = parseFloat(style.paddingLeft) || 12;
  }

  function caretPosition() {
    var before = source.value.slice(0, source.selectionStart);
    var line = before.split('\n').length - 1;
    var column = before.length - before.lastIndexOf('\n') - 1;
    return { line: line, column: column };
  }

  function lineTop(lineIndex) {
    var row = highlight.children[lineIndex];
    return row ? row.offsetTop : metrics.padTop + lineIndex * metrics.lineHeight;
  }

  function ensureCaretVisible() {
    var pos = caretPosition();
    var view = editorScroll;
    var textLeft = source.offsetLeft;
    var wrapped = $('editor').classList.contains('wrap');
    var rowOffset = 0;
    var column = pos.column;
    if (wrapped) {
      var perRow = Math.max(8, Math.floor((source.clientWidth - 16) / metrics.charWidth));
      rowOffset = Math.floor(column / perRow);
      column = column % perRow;
    }
    var top = lineTop(pos.line) + rowOffset * metrics.lineHeight;
    var bottom = top + metrics.lineHeight;
    if (top < view.scrollTop + 4) {
      view.scrollTop = Math.max(0, top - metrics.lineHeight);
    } else if (bottom > view.scrollTop + view.clientHeight - metrics.lineHeight) {
      view.scrollTop = bottom - view.clientHeight + metrics.lineHeight * 2;
    }
    if (wrapped) { return; }
    var left = textLeft + column * metrics.charWidth;
    if (left < view.scrollLeft + textLeft + 8) {
      view.scrollLeft = Math.max(0, left - textLeft - 40);
    } else if (left > view.scrollLeft + view.clientWidth - 24) {
      view.scrollLeft = left - view.clientWidth + 60;
    }
  }

  function scrollEditorToLine(lineNumber, center) {
    var top = lineTop(lineNumber - 1);
    var view = editorScroll;
    if (center || top < view.scrollTop || top > view.scrollTop + view.clientHeight - metrics.lineHeight * 2) {
      view.scrollTop = Math.max(0, top - view.clientHeight / 3);
    }
  }

  function goToLine(lineNumber) {
    var lines = source.value.split('\n');
    var offset = 0;
    for (var index = 0; index < lineNumber - 1 && index < lines.length; index++) { offset += lines[index].length + 1; }
    var indent = (lines[lineNumber - 1] || '').match(/^\s*/)[0].length;
    setTab('code');
    source.focus({ preventScroll: true });
    source.setSelectionRange(offset + indent, offset + indent);
    scrollEditorToLine(lineNumber, true);
    updateHint();
  }

  function insertText(text) {
    source.focus({ preventScroll: true });
    var ok = false;
    try { ok = document.execCommand('insertText', false, text); } catch (error) { ok = false; }
    if (!ok) {
      source.setRangeText(text, source.selectionStart, source.selectionEnd, 'end');
      source.dispatchEvent(new Event('input', { bubbles: true }));
    }
  }

  function replaceRange(start, end, text) {
    source.focus({ preventScroll: true });
    source.setSelectionRange(start, end);
    insertText(text);
  }

  function onSourceInput() {
    renderEditor();
    var program = currentProgram();
    if (program) {
      program.source = source.value;
      program.updated = Date.now();
      saveSoon();
    }
    if (run.active && !run.stale) {
      run.stale = true;
      stopPlaying();
      $('staleNote').hidden = false;
      markEditorLines();
    }
    scheduleCheck();
    scheduleFlow();
    updateKeybar();
    requestAnimationFrame(ensureCaretVisible);
  }

  source.addEventListener('input', onSourceInput);
  source.addEventListener('keydown', function (event) {
    if (event.key === 'Tab' && !event.shiftKey && !event.ctrlKey && !event.metaKey && !event.altKey) {
      event.preventDefault();
      insertText('    ');
    } else if (event.key === 'Enter' && !event.shiftKey && !event.ctrlKey && !event.metaKey && !event.altKey && !event.isComposing) {
      var before = source.value.slice(0, source.selectionStart);
      var lineStart = before.lastIndexOf('\n') + 1;
      var indent = before.slice(lineStart).match(/^[ \t]*/)[0];
      if (indent) {
        event.preventDefault();
        insertText('\n' + indent);
      }
    }
  });
  ['keyup', 'click', 'select'].forEach(function (name) {
    source.addEventListener(name, function () { updateHint(); updateKeybar(); });
  });
  document.addEventListener('selectionchange', function () {
    if (document.activeElement === source) { updateHintSoon(); }
  });
  source.addEventListener('focus', function () {
    if (coarse) { app.classList.add('typing'); }
    updateKeybar();
    setTimeout(ensureCaretVisible, 300);
  });
  source.addEventListener('blur', function () {
    setTimeout(function () { if (document.activeElement !== source) { app.classList.remove('typing'); } }, 120);
  });

  highlight.addEventListener('click', function (event) {
    var item = event.target.closest('.n');
    if (!item) { return; }
    var lineNumber = Number(item.getAttribute('data-line'));
    if (run.active && !run.stale) {
      runToLine(lineNumber);
    } else if (errorsByLine[lineNumber]) {
      toast(T('Riga {0}', lineNumber) + ': ' + errorsByLine[lineNumber][0]);
    } else {
      goToLine(lineNumber);
    }
  });

  /* ---------------- Live check ---------------- */

  var checkTimer = null;
  function scheduleCheck() {
    clearTimeout(checkTimer);
    checkTimer = setTimeout(runCheck, 220);
  }

  function setErrors(list) {
    errors = list.slice().sort(function (a, b) { return a.line - b.line; });
    errorsByLine = Object.create(null);
    errors.forEach(function (error) {
      (errorsByLine[error.line] = errorsByLine[error.line] || []).push(error.message);
    });
    var button = $('problemsBtn');
    if (errors.length === 0) {
      button.className = 'problems ok';
      button.innerHTML = '<svg class="ic"><use href="#i-check"/></svg><span>' + T('Nessun errore') + '</span>';
    } else {
      button.className = 'problems bad';
      button.innerHTML = '<svg class="ic"><use href="#i-alert"/></svg><span>' + (errors.length === 1 ? T('1 errore') : T('{0} errori', errors.length)) + '</span>';
    }
    markEditorLines();
  }

  function runCheck() {
    if (!engine) { return; }
    setErrors(engine.check(source.value));
    updateHint();
  }

  /* ---------------- Contextual help ---------------- */

  var hintTimer = null;
  var hintKey = '';
  var hintDoc = null;
  function updateHintSoon() {
    clearTimeout(hintTimer);
    hintTimer = setTimeout(function () { updateHint(); updateKeybar(); }, 60);
  }

  function lookup(word) {
    var key = word.toUpperCase();
    if (!docCache[key]) { docCache[key] = engine.doc(word); }
    return docCache[key];
  }

  function updateHint() {
    if (!engine) { return; }
    var pos = caretPosition();
    var lines = source.value.split('\n');
    var lineText = lines[pos.line] || '';
    var lineNumber = pos.line + 1;
    var lineErrors = errorsByLine[lineNumber];
    var word = H.wordAt(lineText, pos.column).word;
    var key = lineNumber + '|' + word + '|' + (lineErrors ? lineErrors.join('|') : '');
    if (key === hintKey) { return; }
    hintKey = key;
    var hintWord = $('hintWord');
    var hintText = $('hintText');
    hintDoc = null;
    if (lineErrors) {
      hintWord.textContent = T('Riga {0}', lineNumber);
      hintText.textContent = lineErrors[0];
      hintDoc = { kind: 'error', line: lineNumber, messages: lineErrors };
      return;
    }
    var doc = word ? lookup(word) : { kind: 'none' };
    hintDoc = doc;
    if (doc.kind === 'opcode') {
      hintWord.textContent = doc.doc.signature;
      hintText.textContent = doc.doc.description;
    } else if (doc.kind === 'register') {
      hintWord.textContent = T('Registro {0}', word.toUpperCase());
      hintText.textContent = doc.note;
    } else if (doc.kind === 'directive') {
      hintWord.textContent = T('Direttiva {0}', word.toUpperCase());
      hintText.textContent = doc.note;
    } else if (doc.kind === 'list') {
      hintWord.textContent = word.toUpperCase() + '…';
      hintText.textContent = doc.matches.join(', ');
    } else {
      hintWord.textContent = '';
      hintText.textContent = coarse ? T('Tocca un\'istruzione o un registro per leggerne la spiegazione.') : T('Metti il cursore su un\'istruzione o un registro per leggerne la spiegazione.');
    }
  }

  $('hintBtn').addEventListener('click', function () {
    if (!hintDoc || hintDoc.kind === 'none') { setTab('guide'); return; }
    if (hintDoc.kind === 'error') { showErrors(false); return; }
    if (hintDoc.kind === 'list') {
      openSheet(T('Istruzioni che iniziano con {0}', hintDoc.word.toUpperCase()), function (body) {
        var list = el('div', 'list');
        hintDoc.matches.forEach(function (name) {
          var doc = lookup(name);
          var item = el('button', 'list-item');
          item.type = 'button';
          item.innerHTML = '<span class="li-main"><span class="li-title">' + esc(doc.doc ? doc.doc.signature : name) + '</span><span class="li-sub">' + esc(doc.doc ? doc.doc.description : '') + '</span></span>';
          item.addEventListener('click', function () { showDoc(name); });
          list.appendChild(item);
        });
        body.appendChild(list);
      });
      return;
    }
    showDoc(hintDoc.word);
  });
  $('problemsBtn').addEventListener('click', function () { showErrors(false); });

  function docHtml(result) {
    if (result.kind === 'opcode') {
      var d = result.doc;
      return '<div class="doc"><span class="doc-cat">' + esc(d.category) + '</span><span class="doc-sig">' + esc(d.signature) + '</span>' +
        '<p>' + esc(d.description) + '</p><dl>' +
        '<div><dt>' + T('Risultato') + '</dt><dd>' + esc(d.result) + '</dd></div>' +
        '<div><dt>' + T('Flag modificati') + '</dt><dd>' + esc(d.flags) + '</dd></div>' +
        '<div><dt>' + T('Esempio') + '</dt><dd><pre class="code">' + colorize(d.example) + '</pre></dd></div></dl></div>';
    }
    if (result.kind === 'register' || result.kind === 'directive') {
      return '<div class="doc"><span class="doc-cat">' + (result.kind === 'register' ? T('Registro') : T('Direttiva')) + '</span><span class="doc-sig">' + esc(result.word.toUpperCase()) + '</span><p>' + esc(result.note) + '</p></div>';
    }
    return '<p class="muted">' + T('Nessuna spiegazione per "{0}".', esc(result.word)) + '</p>';
  }

  function showDoc(word) {
    var result = lookup(word);
    var title = result.kind === 'opcode' ? result.doc.mnemonic : word.toUpperCase();
    openSheet(title, function (body) { body.innerHTML = docHtml(result); });
  }

  function colorize(text) {
    return text.split('\n').map(H.lineToHtml).join('\n');
  }

  /* ---------------- Keyboard accessory bar ---------------- */

  var BASE_KEYS = [',', '[', ']', ':', ';', "'", '+', 'h'];
  var REG_KEYS = ['ax', 'bx', 'cx', 'dx', 'al', 'ah', 'dl', 'si', 'di'];
  var lastKeybarKey = null;

  function currentPrefix() {
    var caret = source.selectionStart;
    var before = source.value.slice(0, caret);
    var match = before.match(/[A-Za-z_.@][A-Za-z0-9_.@]*$/);
    if (!match) { return null; }
    return { text: match[0], start: caret - match[0].length, end: caret };
  }

  function suggestionsFor(prefix) {
    if (!prefix || prefix.text.length < 1) { return []; }
    var upper = prefix.text.toUpperCase();
    var pool = H.mnemonicList().concat(H.registers, H.directives);
    var seen = Object.create(null);
    var result = [];
    pool.forEach(function (word) {
      if (word.indexOf(upper) === 0 && word !== upper && !seen[word]) {
        seen[word] = true;
        result.push(word);
      }
    });
    result.sort(function (a, b) { return a.length - b.length || (a < b ? -1 : 1); });
    return result.slice(0, 8);
  }

  function updateKeybar() {
    if (!app.classList.contains('typing')) { return; }
    var prefix = currentPrefix();
    var suggestions = suggestionsFor(prefix);
    var key = suggestions.join(',');
    if (key === lastKeybarKey) { return; }
    lastKeybarKey = key;
    var html = '';
    var lowercase = !prefix || prefix.text === prefix.text.toLowerCase();
    suggestions.forEach(function (word) {
      var shown = lowercase ? word.toLowerCase() : word;
      html += '<button type="button" class="key sug" data-sug="' + esc(shown) + '">' + esc(shown) + '</button>';
    });
    if (suggestions.length) { html += '<span class="key-sep"></span>'; }
    html += '<button type="button" class="key" data-move="-1" aria-label="' + T('Cursore a sinistra') + '"><svg class="ic"><use href="#i-left"/></svg></button>';
    html += '<button type="button" class="key" data-move="1" aria-label="' + T('Cursore a destra') + '"><svg class="ic"><use href="#i-right"/></svg></button>';
    html += '<button type="button" class="key" data-ins="    " aria-label="' + T('Rientro') + '">⇥</button>';
    html += '<span class="key-sep"></span>';
    BASE_KEYS.forEach(function (k) { html += '<button type="button" class="key" data-ins="' + esc(k) + '">' + esc(k) + '</button>'; });
    html += '<span class="key-sep"></span>';
    REG_KEYS.forEach(function (k) { html += '<button type="button" class="key reg" data-ins="' + k + '">' + k + '</button>'; });
    $('keybarScroll').innerHTML = html;
    $('keybarScroll').scrollLeft = 0;
  }

  // pointerdown keeps the focus (and the virtual keyboard) in the editor.
  $('keybar').addEventListener('pointerdown', function (event) { if (event.target.closest('.key')) { event.preventDefault(); } });
  $('keybar').addEventListener('click', function (event) {
    var button = event.target.closest('.key');
    if (!button) { return; }
    if (button.hasAttribute('data-sug')) {
      var prefix = currentPrefix();
      var word = button.getAttribute('data-sug');
      var next = source.value.charAt(source.selectionStart);
      var needsSpace = (H.isMnemonic(word) || /^(\.|db|dw|dd|equ|proc|endp|macro)/i.test(word)) && next !== ' ' && next !== '\t';
      if (prefix) { replaceRange(prefix.start, prefix.end, word + (needsSpace ? ' ' : '')); }
      else { insertText(word); }
    } else if (button.hasAttribute('data-move')) {
      var position = Math.max(0, Math.min(source.value.length, source.selectionStart + Number(button.getAttribute('data-move'))));
      source.setSelectionRange(position, position);
      updateHint();
      ensureCaretVisible();
    } else if (button.hasAttribute('data-ins')) {
      insertText(button.getAttribute('data-ins'));
    }
    lastKeybarKey = null;
    updateKeybar();
  });

  /* ---------------- Execution ---------------- */

  function startRun() {
    if (!engine) { return; }
    stopPlaying();
    var text = source.value;
    var result = engine.load(text);
    setErrors(result.errors);
    if (!result.ok) {
      run.active = false;
      setMode('edit');
      showErrors(true);
      return;
    }
    run.active = true;
    run.stale = false;
    run.ops = Object.create(null);
    run.execLines = Object.create(null);
    result.code.forEach(function (item) {
      run.ops[item.index] = item;
      run.execLines[item.line] = true;
    });
    run.lines = text.split('\n');
    run.prev = null;
    run.state = null;
    run.target = -1;
    run.traceBuilt = false;
    $('staleNote').hidden = true;
    setMode('run');
    if (!isWide()) { source.blur(); }
    setTab('run');
    apply(result.state, true);
  }

  function stopRun() {
    stopPlaying();
    run.active = false;
    run.stale = false;
    run.state = null;
    $('staleNote').hidden = true;
    setMode('edit');
    markEditorLines();
    renderControls();
    highlightFlow(false);
  }

  function setMode(mode) {
    app.setAttribute('data-mode', mode);
    $('runIdle').hidden = mode === 'run';
    $('runLive').hidden = mode !== 'run';
  }

  function apply(state, first) {
    run.prev = first ? null : run.state;
    run.state = state;
    renderRun();
  }

  function runtimeError(state) {
    var index = state.output.lastIndexOf('Errore di esecuzione:');
    return index === -1 ? '' : state.output.slice(index + 'Errore di esecuzione:'.length).trim();
  }

  function step() {
    stopFlow();
    if (!canStep()) { return; }
    apply(engine.step());
  }
  function back() {
    if (!run.active || run.stale || !run.state.canBack) { return; }
    stopPlaying();
    apply(engine.back());
  }
  function reset() {
    if (!run.active || run.stale) { return; }
    stopPlaying();
    apply(engine.reset());
  }
  /* "Fine" runs the program in slices: the page stays responsive, the console
     fills up while the program works and the button becomes "Ferma". When the
     program asks for input it goes on by itself after the answer, also when
     "Fine" is pressed while the program is already waiting for input. */
  var FLOW_LIMIT = 5000000;
  var NO_LINE = -2;
  function runToEnd() {
    if (run.flowing) { stopFlow(); return; }
    if (!run.active || run.stale || !run.state || run.state.halted) { return; }
    stopPlaying();
    run.flowing = true;
    run.flowSteps = 0;
    if (run.state.waiting) {
      renderControls();
      $('inputField').focus({ preventScroll: true });
      toast(T('Scrivi la risposta nella console: poi il programma va avanti fino alla fine.'));
      return;
    }
    runSlice();
  }
  function runSlice() {
    run.flowTimer = null;
    if (!run.flowing) { return; }
    if (!canStep()) {
      if (!run.state || !run.state.waiting) { stopFlow(); }
      return;
    }
    var before = run.state.steps;
    var started = Date.now();
    var state = engine.runToLine(NO_LINE, run.flowChunk);
    // About 100 ms of work per slice, whatever the speed of the device:
    // drawing the panels afterwards takes far less.
    var took = Math.max(1, Date.now() - started);
    run.flowChunk = Math.max(1000, Math.min(500000, Math.round(run.flowChunk * Math.min(4, 100 / took))));
    apply(state);
    run.flowSteps += run.state.steps - before;
    if (run.state.halted) { stopFlow(); return; }
    if (run.state.waiting) { renderControls(); return; }
    if (run.flowSteps >= FLOW_LIMIT) {
      stopFlow();
      toast(T('Fermato dopo {0} milioni di istruzioni: forse è un ciclo infinito. Premi Fine per continuare.', FLOW_LIMIT / 1000000));
      return;
    }
    run.flowTimer = setTimeout(runSlice, 0);
    renderControls();
  }
  function stopFlow() {
    if (run.flowTimer) { clearTimeout(run.flowTimer); }
    run.flowTimer = null;
    if (run.flowing) {
      run.flowing = false;
      renderControls();
    }
  }
  function runToLine(lineNumber) {
    if (!canStep()) { return; }
    stopPlaying();
    var state = engine.runToLine(lineNumber, 0);
    apply(state);
    run.target = -1;
    if (state.line !== lineNumber && !state.halted && !state.waiting) {
      toast(T('La riga {0} non è stata raggiunta.', lineNumber));
    }
  }
  function canStep() {
    return run.active && !run.stale && run.state && !run.state.halted && !run.state.waiting;
  }

  function togglePlay() {
    if (run.playing) { stopPlaying(); return; }
    if (!canStep()) { return; }
    run.playing = true;
    var speed = Math.max(1, Math.min(30, Number(store.settings.speed) || 4));
    run.timer = setInterval(function () {
      if (!canStep()) { stopPlaying(); return; }
      apply(engine.step());
      if (!canStep()) { stopPlaying(); }
    }, 1000 / speed);
    renderControls();
  }
  function stopPlaying() {
    stopFlow();
    if (run.timer) { clearInterval(run.timer); }
    run.timer = null;
    if (run.playing) {
      run.playing = false;
      renderControls();
    }
  }

  $('ctlStep').addEventListener('click', step);
  $('ctlBack').addEventListener('click', back);
  $('ctlReset').addEventListener('click', reset);
  $('ctlEnd').addEventListener('click', runToEnd);
  $('ctlPlay').addEventListener('click', togglePlay);
  $('runTopBtn').addEventListener('click', startRun);
  $('runIdleBtn').addEventListener('click', startRun);
  $('staleRunBtn').addEventListener('click', startRun);

  /* ----- value formatting ----- */

  function hex(value, digits) { return value.toString(16).toUpperCase().padStart(digits, '0') + 'h'; }
  function bin(value, bits) {
    var text = value.toString(2).padStart(bits, '0');
    if (bits === 16) { return text.slice(0, 8) + ' ' + text.slice(8); }
    return text;
  }
  function fmtWord(value, format) {
    if (format === 'dec') { return String(value); }
    if (format === 'bin') { return bin(value, 16) + 'b'; }
    return hex(value, 4);
  }
  function fmtByte(value, format) {
    if (format === 'dec') { return String(value); }
    if (format === 'bin') { return bin(value, 8) + 'b'; }
    return hex(value, 2);
  }
  function charOf(value) {
    if (value >= 32 && value < 127) { return value === 32 ? '␣' : String.fromCharCode(value); }
    if (value === 13) { return 'CR'; }
    if (value === 10) { return 'LF'; }
    return '·';
  }

  /* ----- rendering ----- */

  function renderRun() {
    var state = run.state;
    if (!state || !state.loaded) { return; }
    renderStatus(state);
    renderTrace(state);
    markEditorLines();
    if (state.line > 0 && isWide()) { scrollEditorToLine(state.line, false); }
    renderNow(state);
    renderRegisters(state);
    renderFlags(state);
    renderConsole(state);
    renderStack(state);
    renderVars(state);
    renderControls();
    if (flowVisible()) { highlightFlow(true); }
  }

  function renderStatus(state) {
    var pill = $('statusPill');
    var text = $('statusText');
    var error = runtimeError(state);
    if (state.halted && error) {
      pill.className = 'pill error'; pill.textContent = T('Errore');
      text.textContent = T('Il programma si è fermato per un errore.');
    } else if (state.halted) {
      pill.className = 'pill done'; pill.textContent = T('Terminato');
      text.innerHTML = T('Eseguite <b>{0}</b> istruzioni.', state.steps);
    } else if (state.waiting) {
      pill.className = 'pill wait'; pill.textContent = 'Input';
      text.textContent = T('Il programma aspetta che tu scriva qualcosa nella console.');
    } else {
      pill.className = 'pill'; pill.textContent = run.playing ? T('In esecuzione') : (state.steps === 0 ? T('Pronto') : T('In pausa'));
      var changes = changedNames(state);
      text.innerHTML = T('Riga <b>{0}</b> · passo {1}', state.line, state.steps) + (changes ? T(' · cambiati: <b>{0}</b>', changes) : '');
    }
  }

  function changedNames(state) {
    var prev = run.prev;
    if (!prev || !prev.regs) { return ''; }
    var names = [];
    ['ax', 'bx', 'cx', 'dx', 'si', 'di', 'bp', 'sp', 'ds', 'es'].forEach(function (name) {
      if (prev.regs[name] !== state.regs[name]) { names.push(name.toUpperCase()); }
    });
    G.flags.forEach(function (flag) {
      if (prev.flags[flag[0]] !== state.flags[flag[0]]) { names.push(flag[1]); }
    });
    return names.join(', ');
  }

  function buildTrace() {
    var html = '';
    for (var index = 0; index < run.lines.length; index++) {
      var lineNumber = index + 1;
      var dim = run.execLines[lineNumber] ? '' : ' dim';
      html += '<div class="tl' + dim + '" data-line="' + lineNumber + '"><span class="tn">' + lineNumber + '</span><span class="tc">' + (H.lineToHtml(run.lines[index]) || ' ') + '</span></div>';
    }
    $('trace').innerHTML = html;
    run.traceBuilt = true;
  }

  function renderTrace(state) {
    if (!run.traceBuilt) { buildTrace(); }
    var trace = $('trace');
    var rows = trace.children;
    var current = state.halted ? -1 : state.line;
    for (var index = 0; index < rows.length; index++) {
      var lineNumber = index + 1;
      var cls = 'tl' + (run.execLines[lineNumber] ? '' : ' dim') + (lineNumber === current ? ' cur' : '') +
        (lineNumber === state.previousLine && lineNumber !== current ? ' prev' : '') + (lineNumber === run.target ? ' target' : '');
      if (rows[index].className !== cls) { rows[index].className = cls; }
      var button = rows[index].querySelector('.run-to');
      if (button && lineNumber !== run.target) { button.remove(); }
    }
    var focusLine = current > 0 ? current : state.previousLine;
    var row = rows[focusLine - 1];
    if (row && trace.offsetParent !== null) {
      var top = row.offsetTop;
      if (top < trace.scrollTop + 8 || top > trace.scrollTop + trace.clientHeight - row.offsetHeight * 2) {
        trace.scrollTop = top - trace.clientHeight / 2 + row.offsetHeight / 2;
      }
    }
  }

  $('trace').addEventListener('click', function (event) {
    if (event.target.closest('.run-to')) {
      runToLine(Number(event.target.closest('.tl').getAttribute('data-line')));
      return;
    }
    var row = event.target.closest('.tl');
    if (!row || !canStep()) { return; }
    var lineNumber = Number(row.getAttribute('data-line'));
    if (!run.execLines[lineNumber]) { return; }
    run.target = lineNumber;
    renderTrace(run.state);
    var button = el('button', 'run-to');
    button.type = 'button';
    button.textContent = T('Esegui fino a qui');
    row.appendChild(button);
  });

  function sourceLineText(lineNumber) {
    var text = run.lines[lineNumber - 1] || '';
    var semicolon = -1;
    var quote = '';
    for (var index = 0; index < text.length; index++) {
      var ch = text[index];
      if (quote) { if (ch === quote) { quote = ''; } }
      else if (ch === "'" || ch === '"') { quote = ch; }
      else if (ch === ';') { semicolon = index; break; }
    }
    if (semicolon !== -1) { text = text.slice(0, semicolon); }
    return text.trim();
  }

  function renderNow(state) {
    var card = $('nowCard');
    var error = runtimeError(state);
    if (state.halted) {
      card.className = 'now ' + (error ? 'error' : 'done');
      card.innerHTML = '<span class="now-label">' + (error ? T('Errore di esecuzione') : T('Fine')) + '</span>' +
        '<span class="now-op">' + (error ? '!' : '✓') + '</span>' +
        '<span class="now-code">' + (error ? esc(error) : T('Il programma è terminato.')) + '</span>' +
        '<span class="now-desc">' + (error ? T('Torna indietro con ◀ per vedere cosa è successo prima dell\'errore.') : T('Usa ◀ Indietro per rivedere i passi, oppure Inizio per ripartire.')) + '</span>';
      return;
    }
    var op = run.ops[state.instruction];
    var name = op ? op.op : '';
    var doc = name ? lookup(name) : null;
    card.className = 'now';
    card.innerHTML = '<span class="now-label">' + (state.waiting ? T('In attesa di input') : T('Prossima istruzione')) + T(' · riga {0}', state.line) + '</span>' +
      '<span class="now-op">' + esc(name || '—') + '</span>' +
      '<span class="now-code">' + H.lineToHtml(sourceLineText(state.line)) + '</span>' +
      '<span class="now-desc">' + esc(doc && doc.kind === 'opcode' ? doc.doc.description : '') + '</span>';
  }
  $('nowCard').addEventListener('click', function () {
    var op = run.state && run.ops[run.state.instruction];
    if (op && !run.state.halted) { showDoc(op.op); }
  });

  function changedClass(name) {
    return run.prev && run.prev.regs && run.prev.regs[name] !== run.state.regs[name] ? ' changed' : '';
  }

  function renderRegisters(state) {
    var format = store.settings.format;
    var regFormat = format === 'txt' ? 'hex' : format;
    var main = $('regsMain');
    main.classList.toggle('bin', regFormat === 'bin');
    var html = '';
    ['ax', 'bx', 'cx', 'dx'].forEach(function (name) {
      var value = state.regs[name];
      var high = value >> 8;
      var low = value & 255;
      var prev = run.prev && run.prev.regs ? run.prev.regs[name] : value;
      var highChanged = (prev >> 8) !== high ? ' changed' : '';
      var lowChanged = (prev & 255) !== low ? ' changed' : '';
      var letter = name.charAt(0).toUpperCase();
      html += '<div class="reg-row">' +
        '<button type="button" class="reg-name" data-doc="' + name + '">' + name.toUpperCase() + '</button>' +
        '<div class="reg-val' + changedClass(name) + '"><span class="bits">' + fmtWord(value, regFormat) + '</span>' +
        (regFormat === 'bin' ? '<i>' + letter + 'H · ' + letter + 'L</i>' : '') + '</div>' +
        '<div class="reg-byte' + highChanged + '"><i>' + letter + 'H</i>' + fmtByte(high, regFormat) + '</div>' +
        '<div class="reg-byte' + lowChanged + '"><i>' + letter + 'L</i>' + fmtByte(low, regFormat) + '</div>' +
        '</div>';
    });
    main.innerHTML = html;
    $('regsPtr').innerHTML = ['si', 'di', 'bp', 'sp', 'ip'].map(function (name) {
      return '<button type="button" class="mini' + changedClass(name) + '" data-doc="' + name + '"><i>' + name.toUpperCase() + '</i>' + fmtWord(state.regs[name], regFormat) + '</button>';
    }).join('');
    $('regsSeg').innerHTML = ['cs', 'ds', 'es', 'ss'].map(function (name) {
      return '<button type="button" class="mini' + changedClass(name) + '" data-doc="' + name + '"><i>' + name.toUpperCase() + '</i>' + fmtWord(state.regs[name], regFormat) + '</button>';
    }).join('');
  }

  document.addEventListener('click', function (event) {
    var target = event.target.closest('[data-doc]');
    if (target) { showDoc(target.getAttribute('data-doc')); }
  });

  function renderFlags(state) {
    var html = '';
    G.flags.forEach(function (flag) {
      var on = state.flags[flag[0]];
      var changed = run.prev && run.prev.flags && run.prev.flags[flag[0]] !== on ? ' changed-flag' : '';
      html += '<button type="button" class="flag' + (on ? ' on' : '') + changed + '" data-flag="' + flag[0] + '" title="' + esc(flag[2]) + '">' +
        '<span class="fn">' + flag[1] + '</span><span class="fv">' + (on ? 1 : 0) + '</span><span class="fl">' + flag[2] + '</span></button>';
    });
    $('flags').innerHTML = html;
    var note = $('flagNote');
    note.textContent = state.notice || '';
    note.hidden = !state.notice;
  }
  $('flags').addEventListener('click', function (event) {
    var button = event.target.closest('.flag');
    if (!button) { return; }
    var key = button.getAttribute('data-flag');
    var flag = G.flags.filter(function (f) { return f[0] === key; })[0];
    openSheet(flag[1] + ' · ' + flag[2], function (body) {
      body.innerHTML = '<div class="doc"><span class="doc-cat">Flag</span><span class="doc-sig">' + flag[1] + ' = ' + (run.state.flags[key] ? 1 : 0) + '</span><p>' + esc(flag[3]) + '</p></div>';
    });
  });

  function consoleHtml(text) {
    var normalized = text.replace(/\r\n/g, '\n').replace(/\n\r/g, '\n').replace(/\r/g, '\n');
    return normalized.split('\n').map(function (line) {
      if (line.indexOf('Errore di esecuzione:') === 0) { return '<span class="c-err">' + esc(line) + '</span>'; }
      if (line.indexOf('Avviso:') === 0) { return '<span class="c-warn">' + esc(line) + '</span>'; }
      return esc(line);
    }).join('\n');
  }

  var wasWaiting = false;
  function renderConsole(state) {
    var box = $('console');
    var html = consoleHtml(state.output);
    if (state.waiting) { html += '<span class="c-cursor"></span>'; }
    if (box.innerHTML !== html) {
      box.innerHTML = html;
      box.scrollTop = box.scrollHeight;
    }
    $('consoleNote').textContent = state.output ? T('{0} caratteri', state.output.replace(/\r/g, '').length) : '';
    $('consoleCard').hidden = !state.output && !state.waiting;
    $('inputRow').hidden = !state.waiting;
    $('consoleCard').classList.toggle('waiting', state.waiting);
    if (state.waiting && !wasWaiting) {
      var card = $('consoleCard');
      requestAnimationFrame(function () {
        if (card.offsetParent !== null) {
          card.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
          $('inputField').focus({ preventScroll: true });
        }
      });
    }
    wasWaiting = state.waiting;
  }

  $('inputRow').addEventListener('submit', function (event) {
    event.preventDefault();
    if (!run.active || run.stale || !run.state.waiting) { return; }
    var field = $('inputField');
    var text = field.value;
    field.value = '';
    apply(engine.input(text));
    if (run.flowing) {
      if (run.state.halted) { stopFlow(); }
      else if (run.state.waiting) { renderControls(); }
      else { run.flowSteps = 0; runSlice(); }
    }
    if (run.state.waiting) { field.focus({ preventScroll: true }); }
  });

  function renderStack(state) {
    var bytes = state.stack;
    var sp = state.regs.sp;
    $('stackNote').textContent = T('{0} byte · SP = {1}', state.stackSize, hex(sp, 4));
    if (bytes.length < 2) {
      $('stack').innerHTML = '<span class="empty">' + T('Stack vuoto: SP è in cima ({0}).', hex(sp, 4)) + '</span>';
      return;
    }
    var format = store.settings.format === 'txt' ? 'hex' : store.settings.format;
    var html = '';
    var limit = Math.min(bytes.length - 1, 2 * 64);
    for (var index = 0; index + 1 < bytes.length && index < limit; index += 2) {
      var word = bytes[index] | (bytes[index + 1] << 8);
      html += '<div class="sr' + (index === 0 ? ' top' : '') + '"><span class="sp">' + (index === 0 ? 'SP →' : '') + '</span>' +
        '<span class="sa">[' + hex(sp + index, 4) + ']</span><span class="sv">' + fmtWord(word, format) + '</span></div>';
    }
    if (bytes.length > limit + 1) { html += '<span class="empty">' + T('… altri {0} valori', Math.floor((bytes.length - limit) / 2)) + '</span>'; }
    $('stack').innerHTML = html;
  }

  function renderVars(state) {
    if (!state.vars.length) {
      $('vars').innerHTML = '<span class="empty">' + T('Nessuna variabile nel segmento dati.') + '</span>';
      return;
    }
    var format = store.settings.format;
    var prevVars = run.prev && run.prev.vars ? run.prev.vars : null;
    var html = '';
    state.vars.forEach(function (variable, varIndex) {
      var width = variable.type === 'DB' ? 1 : (variable.type === 'DW' ? 2 : 4);
      var prevBytes = prevVars && prevVars[varIndex] ? prevVars[varIndex].bytes : variable.bytes;
      var count = Math.floor(variable.bytes.length / width);
      var shown = Math.min(count, 64);
      html += '<div class="var"><div class="var-head"><b>' + esc(variable.name || T('(senza nome)')) + '</b><span class="vt">' + variable.type + '</span>' +
        '<span class="vo">' + hex(variable.offset, 4) + (count > 1 ? T(' · {0} elementi', count) : '') + '</span></div><div class="cells">';
      for (var index = 0; index < shown; index++) {
        var value = 0;
        var changed = false;
        for (var b = width - 1; b >= 0; b--) {
          value = value * 256 + variable.bytes[index * width + b];
          if (prevBytes[index * width + b] !== variable.bytes[index * width + b]) { changed = true; }
        }
        var text;
        if (format === 'txt') {
          text = width === 1 ? esc(charOf(value)) + '<sub>' + hex(value, 2) + '</sub>' : hex(value, width * 2);
        } else if (width === 1) {
          text = fmtByte(value, format);
        } else if (width === 2) {
          text = fmtWord(value, format);
        } else {
          text = format === 'dec' ? String(value) : (format === 'bin' ? value.toString(2).padStart(32, '0') + 'b' : hex(value, 8));
        }
        html += '<span class="cell' + (changed && run.prev ? ' changed' : '') + '" title="' + esc(variable.name) + '[' + index * width + ']">' + text + '</span>';
      }
      if (count > shown) { html += '<span class="more-cells">+ ' + (count - shown) + '</span>'; }
      html += '</div></div>';
    });
    $('vars').innerHTML = html;
  }

  function renderControls() {
    var state = run.state;
    var ready = run.active && !run.stale && state;
    var forward = ready && !state.halted && !state.waiting;
    $('ctlStep').disabled = !forward;
    // While "Fine" is on, the button stops it, also when the program is
    // waiting for input (after the answer it would go on by itself).
    var flowing = run.flowing;
    var end = $('ctlEnd');
    end.disabled = !(ready && !state.halted) && !flowing;
    $('inputRow').querySelector('.input-label').textContent = flowing && ready && state.waiting
      ? T('Il programma aspetta un input: dopo l\'invio va avanti fino alla fine')
      : T('Il programma aspetta un input');
    if (end.classList.contains('playing') !== flowing) {
      end.classList.toggle('playing', flowing);
      end.innerHTML = '<svg class="ic"><use href="#' + (flowing ? 'i-stop' : 'i-last') + '"/></svg><span>' + (flowing ? T('Ferma') : T('Fine')) + '</span>';
      end.title = flowing ? T('Ferma il programma') : T('Vai alla fine (Fine)');
    }
    $('ctlPlay').disabled = !forward && !run.playing;
    $('ctlBack').disabled = !(ready && state.canBack);
    $('ctlReset').disabled = !(ready && state.canBack);
    $('flowRun').hidden = !ready;
    $('flowStep').disabled = !forward;
    $('flowBack').disabled = !(ready && state.canBack);
    var play = $('ctlPlay');
    play.classList.toggle('playing', run.playing);
    play.innerHTML = '<svg class="ic"><use href="#' + (run.playing ? 'i-pause' : 'i-play') + '"/></svg><span>' + (run.playing ? T('Pausa') : 'Play') + '</span>';
  }

  $('formatSeg').addEventListener('click', function (event) {
    var button = event.target.closest('button[data-format]');
    if (!button) { return; }
    store.settings.format = button.getAttribute('data-format');
    saveSoon();
    renderFormatSeg();
    if (run.state) { renderRegisters(run.state); renderStack(run.state); renderVars(run.state); }
  });
  function renderFormatSeg() {
    Array.prototype.forEach.call($('formatSeg').children, function (button) {
      button.setAttribute('aria-checked', String(button.getAttribute('data-format') === store.settings.format));
    });
  }

  /* ---------------- Flowchart ---------------- */

  var flow = { dirty: true, zoom: 0, width: 0, height: 0, timer: null, ok: false };

  function flowVisible() {
    return $('paneFlow').offsetParent !== null;
  }

  function scheduleFlow() {
    flow.dirty = true;
    clearTimeout(flow.timer);
    if (flowVisible()) { flow.timer = setTimeout(renderFlow, 300); }
  }

  function renderFlow() {
    if (!engine) { return; }
    flow.dirty = false;
    var view = $('flowView');
    var result = engine.flow(source.value, store.settings.flowMode === 'asm' ? 1 : 0);
    flow.ok = result.ok;
    if (!result.ok) {
      view.innerHTML = result.errors && result.errors.length
        ? '<div class="flow-empty">' + T('<b>Il diagramma è in pausa</b>Correggi gli errori nel codice e il diagramma si aggiorna da solo.') + '</div>'
        : '<div class="flow-empty">' + T('<b>Nessuna istruzione</b>Scrivi il programma nella scheda Codice.') + '</div>';
      return;
    }
    var scrollTop = view.scrollTop;
    var scrollLeft = view.scrollLeft;
    view.innerHTML = result.svg;
    flow.width = result.width;
    flow.height = result.height;
    applyFlowZoom();
    view.scrollTop = scrollTop;
    view.scrollLeft = scrollLeft;
    highlightFlow(true);
  }

  function fitZoom() {
    var view = $('flowView');
    var available = view.clientWidth - 24;
    return flow.width ? Math.max(0.35, Math.min(1.2, available / flow.width)) : 1;
  }

  function applyFlowZoom() {
    var svg = $('flowView').querySelector('svg');
    if (!svg) { return; }
    var zoom = flow.zoom || fitZoom();
    svg.style.width = Math.round(flow.width * zoom) + 'px';
    svg.style.height = Math.round(flow.height * zoom) + 'px';
  }

  function highlightFlow(scroll) {
    var view = $('flowView');
    var nodes = view.querySelectorAll('.fc-node');
    var active = null;
    var current = run.active && !run.stale && run.state && !run.state.halted ? String(run.state.instruction) : null;
    Array.prototype.forEach.call(nodes, function (node) {
      var on = current !== null && (',' + node.getAttribute('data-ins') + ',').indexOf(',' + current + ',') !== -1;
      node.classList.toggle('fc-active', on);
      if (on) { active = node; }
    });
    if (active && scroll && flowVisible()) {
      var box = active.getBoundingClientRect();
      var frame = view.getBoundingClientRect();
      if (box.top < frame.top + 20 || box.bottom > frame.bottom - 20) {
        view.scrollTop += box.top - frame.top - frame.height / 2 + box.height / 2;
      }
    }
  }

  function renderFlowModeSeg() {
    Array.prototype.forEach.call($('flowModeSeg').children, function (button) {
      button.setAttribute('aria-checked', String(button.getAttribute('data-mode') === store.settings.flowMode));
    });
  }

  $('flowModeSeg').addEventListener('click', function (event) {
    var button = event.target.closest('button[data-mode]');
    if (!button) { return; }
    store.settings.flowMode = button.getAttribute('data-mode');
    saveSoon();
    renderFlowModeSeg();
    renderFlow();
  });
  $('flowStep').addEventListener('click', step);
  $('flowBack').addEventListener('click', back);
  $('flowZoomIn').addEventListener('click', function () { flow.zoom = Math.min(2.5, (flow.zoom || fitZoom()) * 1.2); applyFlowZoom(); });
  $('flowZoomOut').addEventListener('click', function () { flow.zoom = Math.max(0.3, (flow.zoom || fitZoom()) / 1.2); applyFlowZoom(); });
  $('flowFit').addEventListener('click', function () { flow.zoom = 0; applyFlowZoom(); });
  window.addEventListener('resize', function () { if (!flow.zoom) { applyFlowZoom(); } });

  $('flowView').addEventListener('click', function (event) {
    var node = event.target.closest('.fc-node');
    if (!node) { return; }
    var line = Number(node.getAttribute('data-line'));
    if (line > 0) { goToLine(line); }
  });

  function programName() {
    var program = currentProgram();
    return (program ? program.name : 'programma.asm').replace(/\.asm$/i, '');
  }

  function downloadBlob(blob, name) {
    var link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = name;
    document.body.appendChild(link);
    link.click();
    setTimeout(function () { URL.revokeObjectURL(link.href); link.remove(); }, 1000);
  }

  function exportFlow(format) {
    var result = engine.flow(source.value, (store.settings.flowMode === 'asm' ? 1 : 0) | 2);
    if (!result.ok) { toast(T('Correggi gli errori prima di esportare il diagramma.')); return; }
    var name = programName() + '-diagramma';
    var svgBlob = new Blob([result.svg], { type: 'image/svg+xml' });
    if (format === 'svg') { downloadBlob(svgBlob, name + '.svg'); return; }
    var image = new Image();
    var url = URL.createObjectURL(svgBlob);
    image.onload = function () {
      var scale = 2;
      var canvas = document.createElement('canvas');
      canvas.width = Math.round(result.width * scale);
      canvas.height = Math.round(result.height * scale);
      var context = canvas.getContext('2d');
      context.scale(scale, scale);
      context.drawImage(image, 0, 0, result.width, result.height);
      URL.revokeObjectURL(url);
      canvas.toBlob(function (blob) {
        if (blob) { downloadBlob(blob, name + '.png'); }
        else { toast(T('Esportazione PNG non riuscita: prova con SVG.')); }
      }, 'image/png');
    };
    image.onerror = function () { URL.revokeObjectURL(url); toast(T('Esportazione PNG non riuscita: prova con SVG.')); };
    image.src = url;
  }

  $('flowExport').addEventListener('click', function () {
    openSheet(T('Esporta il diagramma'), function (body) {
      body.appendChild(el('p', 'muted', T('Il diagramma esce con sfondo bianco, pronto per una presentazione, una verifica o un documento. Il testo è quello scelto: ') +
        (store.settings.flowMode === 'asm' ? T('istruzioni Assembly.') : T('pseudocodice.'))));
      var actions = el('div', 'row-actions');
      actions.appendChild(button(T('Immagine PNG'), 'primary', function () { closeSheet(); exportFlow('png'); }, 'i-image'));
      actions.appendChild(button(T('Disegno SVG'), '', function () { closeSheet(); exportFlow('svg'); }, 'i-download'));
      body.appendChild(actions);
      body.appendChild(el('p', 'muted', T('SVG resta nitido a qualsiasi dimensione e si apre con Word, Google Documenti, PowerPoint e Inkscape.')));
    });
  });

  /* ---------------- Tabs ---------------- */

  function isWide() { return window.matchMedia('(min-width: 1000px)').matches; }

  function setTab(tab) {
    app.setAttribute('data-tab', tab);
    if (tab === 'run' && run.state) { requestAnimationFrame(function () { renderTrace(run.state); }); }
    if (tab === 'flow') {
      requestAnimationFrame(function () {
        if (flow.dirty) { renderFlow(); } else { applyFlowZoom(); highlightFlow(true); }
      });
    }
  }

  document.querySelector('.tabbar').addEventListener('click', function (event) {
    var button = event.target.closest('.tab');
    if (!button) { return; }
    var tab = button.getAttribute('data-tab');
    if (tab === 'run') {
      if (!run.active || run.stale) { startRun(); return; }
    }
    setTab(tab);
  });

  /* ---------------- Sheets ---------------- */

  var sheetReturnFocus = null;
  function openSheet(title, build) {
    sheetReturnFocus = document.activeElement;
    $('sheetTitle').textContent = title;
    var body = $('sheetBody');
    body.innerHTML = '';
    build(body);
    $('scrim').hidden = false;
    $('sheet').hidden = false;
    body.scrollTop = 0;
    var focusable = $('sheet').querySelector('.sheet-body button, .sheet-body input, .sheet-body a');
    if (focusable && !coarse) { focusable.focus({ preventScroll: true }); }
  }
  function closeSheet() {
    $('sheet').hidden = true;
    $('scrim').hidden = true;
    if (sheetReturnFocus && sheetReturnFocus.focus && !coarse) { sheetReturnFocus.focus({ preventScroll: true }); }
  }
  $('sheetClose').addEventListener('click', closeSheet);
  $('scrim').addEventListener('click', closeSheet);

  function el(tag, className, html) {
    var node = document.createElement(tag);
    if (className) { node.className = className; }
    if (html !== undefined) { node.innerHTML = html; }
    return node;
  }
  function esc(text) {
    return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
  }
  function button(label, className, onClick, icon) {
    var node = el('button', 'btn' + (className ? ' ' + className : ''));
    node.type = 'button';
    node.innerHTML = (icon ? '<svg class="ic"><use href="#' + icon + '"/></svg>' : '') + '<span>' + esc(label) + '</span>';
    node.addEventListener('click', onClick);
    return node;
  }

  function showErrors(beforeRun) {
    openSheet(errors.length ? (beforeRun ? T('Prima correggi gli errori') : T('Errori nel codice')) : T('Nessun errore'), function (body) {
      if (!errors.length) {
        body.appendChild(el('p', '', T('Il codice non contiene errori. Premi <b>Esegui</b> per seguirlo un\'istruzione alla volta.')));
        body.appendChild(button(T('Esegui'), 'primary', function () { closeSheet(); startRun(); }, 'i-play'));
        return;
      }
      body.appendChild(el('p', 'muted', T('Tocca un errore per andare alla riga da correggere.')));
      var list = el('div', 'list');
      errors.forEach(function (error) {
        var item = el('button', 'err-item', '<b>' + T('Riga {0}', error.line) + '</b><span>' + esc(error.message) + '</span>');
        item.type = 'button';
        item.addEventListener('click', function () { closeSheet(); goToLine(error.line); });
        list.appendChild(item);
      });
      body.appendChild(list);
    });
  }

  /* ----- files ----- */

  function relativeTime(time) {
    var seconds = (Date.now() - time) / 1000;
    if (seconds < 60) { return T('adesso'); }
    if (seconds < 3600) { return T('{0} min fa', Math.floor(seconds / 60)); }
    if (seconds < 86400) { return T('{0} ore fa', Math.floor(seconds / 3600)); }
    if (seconds < 172800) { return T('ieri'); }
    return new Date(time).toLocaleDateString(I18N.lang === 'en' ? 'en-GB' : 'it-IT', { day: 'numeric', month: 'short' });
  }

  function showFiles() {
    openSheet(T('I miei programmi'), function (body) {
      body.appendChild(el('p', 'muted', T('Salvati in questo browser, anche senza connessione. Per tenerli al sicuro scarica il file .asm.')));
      var list = el('div', 'list');
      store.programs.slice().sort(function (a, b) { return b.updated - a.updated; }).forEach(function (program) {
        var item = el('div', 'list-item' + (program.id === store.currentId ? ' active' : ''));
        var lines = program.source.split('\n').length;
        var main = el('button', 'li-main', '<span class="li-title">' + esc(program.name) + '</span><span class="li-sub">' + T('{0} righe', lines) + ' · ' + relativeTime(program.updated) + '</span>');
        main.type = 'button';
        main.style.textAlign = 'left';
        main.addEventListener('click', function () { closeSheet(); if (program.id !== store.currentId) { openProgram(program); } });
        var rename = el('button', 'icon-btn', '<svg class="ic"><use href="#i-edit"/></svg>');
        rename.type = 'button';
        rename.title = T('Rinomina');
        rename.addEventListener('click', function () { renameProgram(program); });
        var remove = el('button', 'icon-btn', '<svg class="ic"><use href="#i-trash"/></svg>');
        remove.type = 'button';
        remove.title = T('Elimina');
        remove.addEventListener('click', function () {
          if (remove.getAttribute('data-confirm') !== '1') {
            remove.setAttribute('data-confirm', '1');
            remove.innerHTML = '<span style="color:var(--err);font-weight:600;font-size:13px">' + T('Elimina?') + '</span>';
            setTimeout(function () { if (remove.isConnected) { remove.removeAttribute('data-confirm'); remove.innerHTML = '<svg class="ic"><use href="#i-trash"/></svg>'; } }, 3000);
            return;
          }
          deleteProgram(program);
          showFiles();
        });
        item.appendChild(main);
        item.appendChild(rename);
        item.appendChild(remove);
        list.appendChild(item);
      });
      body.appendChild(list);
      var actions = el('div', 'row-actions');
      actions.appendChild(button(T('Nuovo programma'), 'primary', function () { closeSheet(); createProgram('programma.asm', G.template); toast(T('Nuovo programma creato')); }, 'i-plus'));
      actions.appendChild(button(T('Apri file .asm'), '', function () { $('fileInput').click(); }, 'i-upload'));
      actions.appendChild(button(T('Scarica .asm'), '', function () { downloadCurrent(); }, 'i-download'));
      body.appendChild(actions);
    });
  }

  function renameProgram(program) {
    openSheet(T('Rinomina'), function (body) {
      var field = el('div', 'field', '<label for="renameField">' + T('Nome del file') + '</label><input id="renameField" type="text" autocomplete="off" autocapitalize="off" spellcheck="false">');
      body.appendChild(field);
      var input = field.querySelector('input');
      input.value = program.name;
      var actions = el('div', 'row-actions');
      var save = function () {
        var name = withAsm(input.value);
        if (name.toLowerCase() !== program.name.toLowerCase()) { name = uniqueName(name); }
        program.name = name;
        program.updated = Date.now();
        if (program.id === store.currentId) { $('fileName').textContent = name; document.title = name + ' · TASM2 Web'; }
        saveSoon();
        showFiles();
      };
      input.addEventListener('keydown', function (event) { if (event.key === 'Enter') { save(); } });
      actions.appendChild(button(T('Salva'), 'primary', save, 'i-check'));
      actions.appendChild(button(T('Annulla'), '', showFiles));
      body.appendChild(actions);
      setTimeout(function () { input.focus(); input.setSelectionRange(0, input.value.replace(/\.asm$/i, '').length); }, 50);
    });
  }

  function deleteProgram(program) {
    store.programs = store.programs.filter(function (p) { return p.id !== program.id; });
    if (program.id === store.currentId) {
      if (store.programs.length) { openProgram(store.programs[store.programs.length - 1]); }
      else { createProgram('programma.asm', G.template); }
    }
    saveSoon();
    toast(T('{0} eliminato', program.name));
  }

  function downloadCurrent() {
    var program = currentProgram();
    var text = source.value.replace(/\r?\n/g, '\r\n');
    var blob = new Blob([text], { type: 'text/plain;charset=utf-8' });
    var link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = program ? program.name : 'programma.asm';
    document.body.appendChild(link);
    link.click();
    setTimeout(function () { URL.revokeObjectURL(link.href); link.remove(); }, 1000);
  }

  $('fileInput').addEventListener('change', function () {
    var file = this.files && this.files[0];
    if (!file) { return; }
    var reader = new FileReader();
    reader.onload = function () {
      var text = String(reader.result).replace(/^﻿/, '').replace(/\r\n?/g, '\n');
      closeSheet();
      createProgram(file.name, text);
      toast(T('{0} aperto', file.name));
    };
    reader.readAsText(file);
    this.value = '';
  });

  $('fileBtn').addEventListener('click', showFiles);

  /* ----- examples ----- */

  function exampleInfo(example) {
    var lines = example.source.split('\n');
    var first = (lines[0] || '').replace(/^[;\s]+/, '');
    var colon = first.indexOf(':');
    var concepts = (lines[1] || '').replace(/^[;\s]+/, '').replace(/^Concetti:\s*/i, '');
    return {
      title: colon === -1 ? example.file : first.slice(0, colon).trim(),
      description: colon === -1 ? '' : first.slice(colon + 1).trim(),
      concepts: concepts
    };
  }

  function openExample(example) {
    var existing = store.programs.filter(function (p) { return p.name === example.file && p.source === example.source; })[0];
    if (existing) { openProgram(existing); }
    else { createProgram(example.file, example.source); }
    setTab('code');
  }

  function showExamples() {
    openSheet(T('Esempi commentati'), function (body) {
      body.appendChild(el('p', 'muted', T('Programmi pronti, dal più semplice al più completo. Aprili, eseguili passo passo e modificali.')));
      var list = el('div', 'list');
      examples.forEach(function (example, index) {
        var info = exampleInfo(example);
        var item = el('button', 'list-item', '<span class="li-num">' + String(index + 1).padStart(2, '0') + '</span><span class="li-main"><span class="li-title">' + esc(info.title) + '</span><span class="li-sub">' + esc(info.description) + '</span></span>');
        item.type = 'button';
        item.addEventListener('click', function () { closeSheet(); openExample(example); toast(T('Esempio aperto: premi Esegui')); });
        list.appendChild(item);
      });
      body.appendChild(list);
    });
  }
  $('examplesBtn').addEventListener('click', showExamples);

  /* ----- sharing ----- */

  function base64url(bytes) {
    var binary = '';
    for (var index = 0; index < bytes.length; index++) { binary += String.fromCharCode(bytes[index]); }
    return btoa(binary).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
  }
  function fromBase64url(text) {
    var binary = atob(text.replace(/-/g, '+').replace(/_/g, '/'));
    var bytes = new Uint8Array(binary.length);
    for (var index = 0; index < binary.length; index++) { bytes[index] = binary.charCodeAt(index); }
    return bytes;
  }
  function encodeProgram(text) {
    var bytes = new TextEncoder().encode(text);
    if (typeof CompressionStream === 'undefined') { return Promise.resolve('u' + base64url(bytes)); }
    var stream = new Blob([bytes]).stream().pipeThrough(new CompressionStream('deflate-raw'));
    return new Response(stream).arrayBuffer().then(function (buffer) { return 'z' + base64url(new Uint8Array(buffer)); });
  }
  function decodeProgram(code) {
    var bytes = fromBase64url(code.slice(1));
    if (code.charAt(0) === 'u') { return Promise.resolve(new TextDecoder().decode(bytes)); }
    var stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream('deflate-raw'));
    return new Response(stream).text();
  }
  function shareBaseUrl() {
    return location.href.split('#')[0];
  }

  function qrSvg(text) {
    var qr = window.qrcode(0, 'L');
    qr.addData(text, 'Byte');
    qr.make();
    return qr.createSvgTag({ cellSize: 4, margin: 2, scalable: true });
  }

  function showShare() {
    var program = currentProgram();
    var name = program ? program.name : 'programma.asm';
    encodeProgram(source.value).then(function (code) {
      var url = shareBaseUrl() + SHARE_PREFIX + code + '&n=' + encodeURIComponent(name);
      openSheet(T('Condividi il programma'), function (body) {
        body.appendChild(el('p', 'muted', T('Chi apre il link vede questo programma nel suo TASM2 Web. Ideale in classe: proietta il codice QR e la classe lo inquadra.')));
        if (url.length <= MAX_QR_LENGTH) {
          var box = el('div', 'qr-box', qrSvg(url));
          body.appendChild(box);
        } else {
          body.appendChild(el('p', 'muted', T('Il programma è troppo lungo per un codice QR: condividi il link oppure il file .asm.')));
        }
        var field = el('div', 'field', '<label for="shareField">Link</label><input id="shareField" type="url" readonly>');
        field.querySelector('input').value = url;
        body.appendChild(field);
        var actions = el('div', 'row-actions');
        actions.appendChild(button(T('Copia link'), 'primary', function () { copyText(url, field.querySelector('input')); }, 'i-copy'));
        if (navigator.share) {
          actions.appendChild(button(T('Invia…'), '', function () {
            navigator.share({ title: name + ' · TASM2', text: T('Programma Assembly 8086: {0}', name), url: url }).catch(function () {});
          }, 'i-share'));
        }
        if (url.length <= MAX_QR_LENGTH) {
          actions.appendChild(button(T('QR a tutto schermo'), '', function () { closeSheet(); showQrFull(url); }, 'i-qr'));
        }
        actions.appendChild(button(T('Scarica .asm'), '', downloadCurrent, 'i-download'));
        body.appendChild(actions);
      });
    }).catch(function () { toast(T('Impossibile creare il link in questo browser.')); });
  }
  $('shareBtn').addEventListener('click', showShare);

  function copyText(text, input) {
    var done = function () { toast(T('Link copiato')); };
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, function () { input.select(); toast(T('Seleziona e copia il link')); });
    } else {
      input.select();
      try { document.execCommand('copy'); done(); } catch (error) { toast(T('Seleziona e copia il link')); }
    }
  }

  function showQrFull(url) {
    $('qrFullBox').innerHTML = qrSvg(url);
    $('qrFull').hidden = false;
    $('qrFullClose').focus();
  }
  $('qrFullClose').addEventListener('click', function () { $('qrFull').hidden = true; });

  // app/#esempio=11_basic opens one of the built-in examples (links from the site).
  var EXAMPLE_PREFIX = '#esempio=';
  function openExampleFromHash(hash) {
    var wanted = decodeURIComponent(hash.slice(EXAMPLE_PREFIX.length)).replace(/\.asm$/i, '');
    var example = examples.filter(function (e) { return e.file.replace(/\.asm$/i, '') === wanted; })[0];
    try { history.replaceState(null, '', shareBaseUrl()); } catch (error) { /* ignore */ }
    if (!example) {
      toast(T('Esempio non trovato: {0}', wanted));
      return Promise.resolve(false);
    }
    openExample(example);
    toast(T('Esempio aperto: premi Esegui, poi Fine'));
    return Promise.resolve(true);
  }

  function openFromHash() {
    var hash = location.hash;
    if (hash.indexOf(EXAMPLE_PREFIX) === 0) { return openExampleFromHash(hash); }
    if (hash.indexOf(SHARE_PREFIX) !== 0) { return Promise.resolve(false); }
    var parts = hash.slice(SHARE_PREFIX.length).split('&n=');
    var name = parts[1] ? decodeURIComponent(parts[1]) : 'condiviso.asm';
    return decodeProgram(parts[0]).then(function (text) {
      var existing = store.programs.filter(function (p) { return p.source === text; })[0];
      if (existing) { openProgram(existing); }
      else { createProgram(name, text); }
      try { history.replaceState(null, '', shareBaseUrl()); } catch (error) { /* ignore */ }
      toast(T('Programma aperto dal link: {0}', name));
      return true;
    }).catch(function () {
      toast(T('Il link del programma non è valido.'));
      return false;
    });
  }
  window.addEventListener('hashchange', function () { if (engine) { openFromHash(); } });

  /* ----- settings ----- */

  function applyTheme() {
    var theme = store.settings.theme;
    if (theme === 'light' || theme === 'dark') { document.documentElement.setAttribute('data-theme', theme); }
    else { document.documentElement.removeAttribute('data-theme'); }
  }
  function applyFontSize() {
    if (store.settings.fontSize) { document.documentElement.style.setProperty('--code-size', store.settings.fontSize + 'px'); }
    else { document.documentElement.style.removeProperty('--code-size'); }
    requestAnimationFrame(measure);
  }

  var installPrompt = null;
  window.addEventListener('beforeinstallprompt', function (event) { event.preventDefault(); installPrompt = event; });

  function showMenu() {
    openSheet(T('Impostazioni'), function (body) {
      var theme = el('div', 'setting-row', '<span>' + T('Tema') + '</span>');
      var seg = el('div', 'seg');
      [['auto', T('Automatico')], ['light', T('Chiaro')], ['dark', T('Scuro')]].forEach(function (option) {
        var b = el('button', '', option[1]);
        b.type = 'button';
        b.setAttribute('aria-checked', String(store.settings.theme === option[0]));
        b.addEventListener('click', function () {
          store.settings.theme = option[0];
          applyTheme(); saveSoon();
          Array.prototype.forEach.call(seg.children, function (c) { c.setAttribute('aria-checked', String(c === b)); });
        });
        seg.appendChild(b);
      });
      theme.appendChild(seg);
      body.appendChild(theme);

      var sizeRow = el('div', 'setting-row', '<span>' + T('Testo del codice') + '</span>');
      var sizeSeg = el('div', 'seg');
      var current = function () { return store.settings.fontSize || parseFloat(getComputedStyle(document.documentElement).getPropertyValue('--code-size')) || 15; };
      var label = el('button', '', current() + ' px');
      label.type = 'button';
      label.disabled = true;
      var minus = el('button', '', 'A−'); minus.type = 'button';
      var plus = el('button', '', 'A+'); plus.type = 'button';
      var change = function (delta) {
        store.settings.fontSize = Math.max(12, Math.min(28, current() + delta));
        applyFontSize(); saveSoon();
        label.textContent = store.settings.fontSize + ' px';
        renderEditor();
      };
      minus.addEventListener('click', function () { change(-1); });
      plus.addEventListener('click', function () { change(1); });
      sizeSeg.appendChild(minus); sizeSeg.appendChild(label); sizeSeg.appendChild(plus);
      sizeRow.appendChild(sizeSeg);
      body.appendChild(sizeRow);
      body.appendChild(el('p', 'muted', T('Per la LIM o il proiettore prova 22–26 px.')));

      var wrapRow = el('div', 'setting-row', '<span>' + T('A capo automatico') + '</span>');
      var wrapSeg = el('div', 'seg');
      [['auto', T('Automatico')], ['on', T('Sì')], ['off', T('No')]].forEach(function (option) {
        var b = el('button', '', option[1]);
        b.type = 'button';
        b.setAttribute('aria-checked', String(store.settings.wrap === option[0]));
        b.addEventListener('click', function () {
          store.settings.wrap = option[0];
          applyWrap(); saveSoon();
          Array.prototype.forEach.call(wrapSeg.children, function (c) { c.setAttribute('aria-checked', String(c === b)); });
        });
        wrapSeg.appendChild(b);
      });
      wrapRow.appendChild(wrapSeg);
      body.appendChild(wrapRow);

      var speed = el('div', 'field', '<label for="speedField">' + T('Velocità di Play:') + ' <span id="speedValue"></span></label><input id="speedField" type="range" min="1" max="30" step="1">');
      var range = speed.querySelector('input');
      range.value = store.settings.speed;
      speed.querySelector('#speedValue').textContent = T('{0} istruzioni al secondo', store.settings.speed);
      range.addEventListener('input', function () {
        store.settings.speed = Number(range.value);
        speed.querySelector('#speedValue').textContent = T('{0} istruzioni al secondo', range.value);
        saveSoon();
        if (run.playing) { stopPlaying(); togglePlay(); }
      });
      body.appendChild(speed);

      var langRow = el('div', 'setting-row', '<span>Lingua · Language</span>');
      var langSeg = el('div', 'seg');
      [['it', 'Italiano'], ['en', 'English']].forEach(function (option) {
        var b = el('button', '', option[1]);
        b.type = 'button';
        b.setAttribute('aria-checked', String(I18N.lang === option[0]));
        b.addEventListener('click', function () {
          if (option[0] === I18N.lang) { return; }
          try { localStorage.setItem('ms-lang', option[0]); } catch (error) { /* ignore */ }
          saveNow();
          var url = new URL(location.href);
          if (url.searchParams.has('lang')) { url.searchParams.delete('lang'); location.replace(url.href); } else { location.reload(); }
        });
        langSeg.appendChild(b);
      });
      langRow.appendChild(langSeg);
      body.appendChild(langRow);
      body.appendChild(el('p', 'muted', T('Cambia la lingua dei menu e della guida. I messaggi del simulatore (errori, spiegazioni delle istruzioni, esempi) sono in italiano.')));

      var links = el('div', 'row-actions');
      if (installPrompt) {
        links.appendChild(button(T('Installa l\'app'), 'primary', function () {
          installPrompt.prompt();
          installPrompt.userChoice.finally(function () { installPrompt = null; closeSheet(); });
        }, 'i-download'));
      }
      links.appendChild(button(T('Guida'), '', function () { closeSheet(); setTab('guide'); }, 'i-book'));
      var site = el('a', 'btn', '<svg class="ic"><use href="#i-home"/></svg><span>' + T('Sito e download') + '</span>');
      site.href = location.protocol === 'file:' ? SITE_URL + '#scarica' : '../#scarica';
      links.appendChild(site);
      body.appendChild(links);

      body.appendChild(el('div', 'about', '<img src="icons/icon-192.png" alt="" width="44" height="44"><div><b>TASM2 Web ' + esc(engine ? engine.version : '') + '</b><br><span class="muted">' + T('Stesso motore dell\'IDE per computer. Progetto di Earl Denver Balitaan Manalili e Davide Scozzi, IIS Pacinotti-Archimede di Roma.') + '</span></div>'));
    });
  }
  $('menuBtn').addEventListener('click', showMenu);

  /* ---------------- Guide ---------------- */

  function section(title, count, inner, open) {
    return '<details' + (open ? ' open' : '') + '><summary>' + esc(title) + (count ? ' <span class="count">' + count + '</span>' : '') + '</summary><div class="gbody">' + inner + '</div></details>';
  }
  function deflist(rows, codeTerms) {
    return '<dl class="deflist">' + rows.map(function (row) {
      return '<dt>' + (codeTerms ? H.lineToHtml(row[0]) : esc(row[0])) + '</dt><dd>' + esc(row[1]) + '</dd>';
    }).join('') + '</dl>';
  }

  function buildGuide() {
    var html = '';
    html += section(T('Come si usa'), '', [
      T('<p><b>Codice</b>: scrivi il programma. Gli errori compaiono subito, in italiano, con la riga da correggere. Tocca una parola per leggerne la spiegazione.</p>'),
      T('<p>Sul telefono, sopra la tastiera trovi i tasti che servono di più: virgola, parentesi, registri e i suggerimenti per completare le istruzioni.</p>'),
      T('<p><b>Esegui</b>: il programma parte dalla prima istruzione. Usa <b>Avanti</b> e <b>Indietro</b> per muoverti un passo alla volta, <b>Play</b> per l\'esecuzione automatica. Tocca una riga del codice per eseguire fino a lì.</p>'),
      T('<p><b>Condividi</b> crea un link e un codice QR: in classe basta proiettarlo perché tutti aprano lo stesso programma.</p>'),
      T('<p>I programmi restano salvati in questo browser. TASM2 Web funziona anche offline e si può installare come app dal menu del browser.</p>')
    ].join(''), true);
    html += section(T('Struttura di un programma'), '', '<p>' + T('Ogni programma ha tre parti: lo stack, i dati (.DATA) e il codice (.CODE). Il codice inizia con l\'etichetta indicata in END e deve terminare con il servizio 4Ch di INT 21h.') + '</p><pre class="code">' + colorize(G.template.trim()) + '</pre><div class="row-actions"><button type="button" class="btn primary" id="useTemplate"><svg class="ic"><use href="#i-plus"/></svg><span>' + T('Usa come nuovo programma') + '</span></button></div>');
    var registerRows = G.registers.map(function (name) { var d = lookup(name); return [name, d.note || '']; });
    html += section(T('Registri'), G.registers.length, T('<p>L\'8086 ha 14 registri da 16 bit. AX, BX, CX e DX si possono usare anche a metà: AH è la parte alta (8 bit) di AX, AL la parte bassa.</p>') + deflist(registerRows, true));
    html += section(T('Flag'), G.flags.length - 1, T('<p>I flag sono bit che descrivono il risultato dell\'ultima operazione. I salti condizionati (JE, JG, JA…) li leggono per decidere se saltare.</p>') +
      deflist(G.flags.slice(0, 8).map(function (f) { return [f[1] + ' (' + f[2] + ')', f[3]]; })) +
      T('<p>Con segno o senza? Dopo CMP usa JG/JL/JGE/JLE per numeri con segno e JA/JB/JAE/JBE per numeri senza segno.</p>'));
    html += section(T('Modi di indirizzamento'), '', T('<p>Un operando può essere un valore, un registro o una posizione di memoria. Per la memoria si possono usare solo BX, BP, SI e DI, al massimo un registro base (BX o BP) più uno indice (SI o DI).</p>') + deflist(G.addressing, true));
    html += section(T('Tipi di dato'), '', T('<p>Le variabili si dichiarano nel segmento .DATA con una direttiva di tipo. Un valore che supera l\'intervallo del tipo viene segnalato come errore di overflow.</p>') +
      deflist(G.dataTypes.map(function (t) { return [t[0], t[1] + T(' Es. ') + t[2]]; })));
    html += section(T('Macro'), '', '<p>' + T('Una macro è un blocco di codice riusabile, espanso testualmente a ogni chiamata. I parametri sono posizionali e sostituiti come parole intere; le macro possono essere annidate fino a 50 livelli.') + '</p><pre class="code">' + colorize(G.macroExample) + '</pre>');
    html += section(T('Servizi INT 21h (DOS)'), G.dos.length, T('<p>Prima di INT 21h si mette in AH il numero del servizio.</p>') + deflist(G.dos) + '<pre class="code">' + colorize(G.dosExample) + '</pre>');
    html += section(T('Procedure e stack'), '', '<p>' + T('Lo stack è una pila: PUSH mette una word in cima e diminuisce SP di 2, POP la toglie e aumenta SP di 2. L\'ultimo valore messo è il primo a uscire, quindi le POP vanno in ordine inverso alle PUSH.') + '</p><p>' + T('CALL salva sullo stack l\'indirizzo di ritorno e salta alla procedura; RET lo riprende. I parametri si passano con PUSH e si leggono con [BP+4], [BP+6]…') + '</p><pre class="code">' + colorize(G.procedureExample) + '</pre>');
    html += section(T('Errori comuni'), G.mistakes.length, deflist(G.mistakes, false));

    var categories = [];
    var byCategory = Object.create(null);
    opcodeDocs.forEach(function (doc) {
      if (!byCategory[doc.category]) { byCategory[doc.category] = []; categories.push(doc.category); }
      byCategory[doc.category].push(doc);
    });
    var reference = '<p>' + T('Tutte le istruzioni supportate, divise per argomento. Non supportate: {0}.', G.unsupported) + '</p>';
    categories.forEach(function (category) {
      var items = byCategory[category].map(function (doc) {
        return '<details class="op-item"><summary><code>' + esc(doc.mnemonic) + '</code><span>' + esc(doc.description) + '</span></summary>' + docHtml({ kind: 'opcode', doc: doc, word: doc.mnemonic }) + '</details>';
      }).join('');
      reference += '<details class="cat"><summary>' + esc(category) + ' <span class="count">' + byCategory[category].length + '</span></summary><div class="gbody">' + items + '</div></details>';
    });
    html += section(T('Riferimento istruzioni'), opcodeDocs.length, reference);
    $('guide').innerHTML = html;
    $('useTemplate').addEventListener('click', function () { createProgram('programma.asm', G.template); setTab('code'); toast(T('Nuovo programma creato dal modello')); });
  }

  $('guideSearch').addEventListener('input', function () {
    var query = this.value.trim();
    var results = $('guideResults');
    if (!query) { results.hidden = true; results.innerHTML = ''; return; }
    var html = '';
    var direct = lookup(query);
    if (direct.kind === 'opcode' || direct.kind === 'register' || direct.kind === 'directive') {
      html += '<div class="result-card">' + docHtml(direct) + '</div>';
    }
    var upper = query.toUpperCase();
    var lower = query.toLowerCase();
    var matches = opcodeDocs.filter(function (doc) {
      if (direct.kind === 'opcode' && doc.mnemonic === direct.doc.mnemonic) { return false; }
      return doc.mnemonic.indexOf(upper) === 0 || doc.description.toLowerCase().indexOf(lower) !== -1 || doc.category.toLowerCase().indexOf(lower) !== -1;
    }).slice(0, 15);
    if (matches.length) {
      html += '<div class="list">' + matches.map(function (doc) {
        return '<button type="button" class="list-item" data-doc="' + esc(doc.mnemonic) + '"><span class="li-main"><span class="li-title">' + esc(doc.signature) + '</span><span class="li-sub">' + esc(doc.description) + '</span></span></button>';
      }).join('') + '</div>';
    }
    if (!html) { html = '<p class="muted">' + T('Nessun risultato per "{0}".', esc(query)) + '</p>'; }
    results.innerHTML = html;
    results.hidden = false;
  });

  /* ---------------- Keyboard shortcuts ---------------- */

  document.addEventListener('keydown', function (event) {
    var typingField = event.target === source || (event.target.tagName === 'INPUT');
    if (event.key === 'Escape') {
      if (!$('qrFull').hidden) { $('qrFull').hidden = true; return; }
      if (!$('sheet').hidden) { closeSheet(); return; }
      if (app.getAttribute('data-tab') !== 'code' && !isWide()) { setTab('code'); }
      return;
    }
    if (event.key === 'F5' || ((event.ctrlKey || event.metaKey) && event.key === 'Enter')) {
      event.preventDefault();
      startRun();
      return;
    }
    if (event.key === 'F1') { event.preventDefault(); setTab('guide'); return; }
    if ((event.ctrlKey || event.metaKey) && (event.key === 's' || event.key === 'S')) {
      event.preventDefault();
      downloadCurrent();
      return;
    }
    if (!$('sheet').hidden || typingField || !run.active || run.stale) { return; }
    if (event.key === 'ArrowRight' || event.key === 'F10') { event.preventDefault(); step(); }
    else if (event.key === 'ArrowLeft') { event.preventDefault(); back(); }
    else if (event.key === ' ') { event.preventDefault(); togglePlay(); }
    else if (event.key === 'Home') { event.preventDefault(); reset(); }
    else if (event.key === 'End') { event.preventDefault(); runToEnd(); }
  });

  /* ---------------- Viewport (virtual keyboard) ---------------- */

  function updateViewport() {
    var viewport = window.visualViewport;
    if (!viewport) { return; }
    app.style.setProperty('--app-h', viewport.height + 'px');
    app.style.setProperty('--app-top', viewport.offsetTop + 'px');
    if (document.activeElement === source) { requestAnimationFrame(ensureCaretVisible); }
  }
  if (window.visualViewport) {
    window.visualViewport.addEventListener('resize', updateViewport);
    window.visualViewport.addEventListener('scroll', updateViewport);
    updateViewport();
  }
  window.addEventListener('resize', function () { applyWrap(); measure(); });

  /* ---------------- Toast ---------------- */

  var toastTimer = null;
  function toast(message) {
    var node = $('toast');
    node.textContent = message;
    node.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(function () { node.hidden = true; }, 2600);
  }

  /* ---------------- Start ---------------- */

  // Opened from tasm2-web.zip there is no landing page next to the app.
  var SITE_URL = 'https://davisco8967.github.io/tasm2/';
  if (location.protocol === 'file:') {
    document.querySelector('.brand').href = SITE_URL;
  }

  function start() {
    loadStore();
    applyTheme();
    applyWrap();
    renderFormatSeg();
    renderFlowModeSeg();
    window.Tasm2Engine.load().then(function (loaded) {
      engine = loaded;
      H.setMnemonics(engine.mnemonics());
      examples = engine.examples();
      opcodeDocs = engine.opcodes();
      measure();
      buildGuide();
      return openFromHash();
    }).then(function (openedFromLink) {
      if (!openedFromLink) {
        var program = currentProgram() || store.programs[store.programs.length - 1];
        if (program) { openProgram(program); }
        else { openExample(examples[0]); }
      }
      $('loading').classList.add('gone');
      setTimeout(function () { $('loading').hidden = true; }, 300);
      measure();
    }).catch(function (error) {
      $('loading').querySelector('span').textContent = T('Impossibile avviare il simulatore: {0}', error && error.message ? error.message : error);
    });

    if ('serviceWorker' in navigator && /^https?:$/.test(location.protocol)) {
      // A page opened with the old version keeps running it: say that a
      // reload brings the new one.
      var hadWorker = !!navigator.serviceWorker.controller;
      navigator.serviceWorker.addEventListener('controllerchange', function () {
        if (hadWorker) { toast(T('C\'è una versione nuova di TASM2 Web: ricarica la pagina per usarla.')); }
      });
      navigator.serviceWorker.register('sw.js').catch(function () { /* offline mode not available */ });
    }
  }

  start();
})();
