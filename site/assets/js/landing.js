/* TASM2 website: theme, feature tour, scroll-driven demo, download for this device. */
(function () {
  'use strict';

  var STORY = window.TASM2_STORY;
  var H = window.Tasm2Highlight;
  var reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  function $(id) { return document.getElementById(id); }
  function clamp(value, min, max) { return Math.max(min, Math.min(max, value)); }
  function hex(value, digits) { return value.toString(16).toUpperCase().padStart(digits, '0') + 'h'; }
  function escapeHtml(text) { return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }

  H.setMnemonics(['MOV', 'ADD', 'SUB', 'PUSH', 'POP', 'LOOP', 'INT', 'CALL', 'RET', 'CMP', 'JMP', 'INC', 'DEC', 'XOR', 'AND', 'OR', 'MUL', 'DIV', 'LEA', 'NOP']);

  /* ---------------- Navigation ---------------- */

  var nav = $('nav');
  function updateNav() { nav.classList.toggle('scrolled', window.scrollY > 8); }

  /* ---------------- Theme ---------------- */

  var root = document.documentElement;
  var themeToggle = $('themeToggle');
  var systemDark = window.matchMedia('(prefers-color-scheme: dark)');

  function currentTheme() {
    var chosen = root.getAttribute('data-theme');
    if (chosen === 'light' || chosen === 'dark') { return chosen; }
    return systemDark.matches ? 'dark' : 'light';
  }

  function showTheme() {
    var dark = currentTheme() === 'dark';
    themeToggle.setAttribute('aria-pressed', String(dark));
    themeToggle.setAttribute('aria-label', dark ? 'Tema chiaro' : 'Tema scuro');
    themeToggle.title = dark ? 'Passa al tema chiaro' : 'Passa al tema scuro';
    Array.prototype.forEach.call(document.querySelectorAll('meta[name="theme-color"]'), function (meta) {
      meta.content = dark ? '#0B121C' : '#FFFFFF';
    });
  }

  themeToggle.addEventListener('click', function () {
    var next = currentTheme() === 'dark' ? 'light' : 'dark';
    root.setAttribute('data-theme', next);
    try { localStorage.setItem('tasm2-site-theme', next); } catch (e) {}
    showTheme();
  });
  if (systemDark.addEventListener) { systemDark.addEventListener('change', showTheme); }
  showTheme();

  /* ---------------- Feature tour ---------------- */

  var tourSteps = Array.prototype.slice.call(document.querySelectorAll('.tour-step'));
  var tourShots = Array.prototype.slice.call(document.querySelectorAll('.tour-shots img'));
  var activeShot = 0;

  function updateTour() {
    if (!tourSteps.length) { return; }
    var line = window.innerHeight * 0.5;
    var index = 0;
    tourSteps.forEach(function (step, i) {
      if (step.getBoundingClientRect().top < line) { index = i; }
    });
    if (index === activeShot) { return; }
    activeShot = index;
    tourSteps.forEach(function (step, i) { step.classList.toggle('is-active', i === index); });
    tourShots.forEach(function (img, i) { img.classList.toggle('is-active', i === index); });
  }

  /* ---------------- Scroll demo ---------------- */

  var states = STORY.states;
  var LAST = states.length - 1;
  var NARRATION = [
    'Il programma è pronto. La riga evidenziata è la prossima istruzione da eseguire: scorri per eseguirla.',
    '<span class="op">mov ax, @data</span> AX riceve l\'indirizzo del segmento dati, <b>2000h</b>.',
    '<span class="op">mov ds, ax</span> Ora DS punta ai dati. Nei registri di segmento si scrive sempre passando da un registro generale.',
    '<span class="op">mov al, 250</span> AL vale <b>FAh</b>. Cambia solo la metà bassa di AX: AH resta 20h.',
    '<span class="op">add al, 10</span> 250 + 10 fa 260, che non sta in 8 bit. AL diventa <b>04h</b> e si accende il flag di riporto, <b>CF = 1</b>.',
    '<span class="op">mov cx, 3</span> CX fa da contatore: LOOP ripeterà il ciclo tre volte.',
    '<span class="op">push cx</span> CX viene salvato in cima allo stack e SP scende di 2, da 0100h a <b>00FEh</b>.',
    '<span class="op">mov dl, \'*\'</span> DL contiene <b>2Ah</b>, il codice ASCII dell\'asterisco.',
    '<span class="op">mov ah, 02h</span> AH sceglie il servizio DOS: 02h stampa il carattere che si trova in DL.',
    '<span class="op">int 21h</span> In console compare il primo <b>*</b>. Il servizio copia il carattere anche in AL.',
    '<span class="op">pop cx</span> CX torna dallo stack e SP risale a 0100h.',
    '<span class="op">loop ciclo</span> CX scende a <b>2</b>. Non è zero, quindi l\'esecuzione torna all\'etichetta ciclo.',
    '<span class="op">push cx</span> Secondo giro: nello stack ora c\'è 2.',
    '<span class="op">mov dl, \'*\'</span> Stesso carattere di prima.',
    '<span class="op">mov ah, 02h</span> Stesso servizio di stampa.',
    '<span class="op">int 21h</span> Secondo asterisco.',
    '<span class="op">pop cx</span> CX vale di nuovo 2 e lo stack torna vuoto.',
    '<span class="op">loop ciclo</span> CX scende a <b>1</b>: ancora un giro.',
    '<span class="op">push cx</span> Terzo e ultimo giro.',
    '<span class="op">mov dl, \'*\'</span> Ultimo asterisco in arrivo.',
    '<span class="op">mov ah, 02h</span> Servizio di stampa.',
    '<span class="op">int 21h</span> In console ora ci sono tre asterischi.',
    '<span class="op">pop cx</span> CX vale 1.',
    '<span class="op">loop ciclo</span> CX diventa <b>0</b>, quindi niente salto: si prosegue con l\'istruzione successiva.',
    '<span class="op">mov ah, 4Ch</span> Il servizio 4Ch chiude il programma.',
    '<span class="op">int 21h</span> Fine: ' + LAST + ' istruzioni eseguite. Scorrendo verso l\'alto torni indietro un passo alla volta.'
  ];

  var codeList = $('codeList');
  codeList.innerHTML = STORY.program.split('\n').map(function (line, index) {
    return '<li><span class="ln">' + (index + 1) + '</span><span>' + (H.lineToHtml(line) || ' ') + '</span></li>';
  }).join('');

  var progress = $('scrubber');
  progress.innerHTML = states.map(function (state, index) {
    return '<button type="button" data-step="' + index + '" aria-label="Vai al passo ' + index + '"></button>';
  }).join('');

  var REGS = ['ax', 'bx', 'cx', 'dx'];
  var FLAGS = [['cf', 'CF'], ['zf', 'ZF'], ['sf', 'SF'], ['of', 'OF'], ['pf', 'PF'], ['af', 'AF']];
  var regsBox = $('storyRegs');
  regsBox.innerHTML = REGS.map(function (name) {
    var letter = name.charAt(0).toUpperCase();
    return '<div class="sreg"><b>' + name.toUpperCase() + '</b><span class="cellv word" data-r="' + name + '"></span>' +
      '<span class="cellv byte" data-r="' + name + 'h"><i>' + letter + 'H</i><span></span></span>' +
      '<span class="cellv byte" data-r="' + name + 'l"><i>' + letter + 'L</i><span></span></span></div>';
  }).join('');
  var flagsBox = $('storyFlags');
  flagsBox.innerHTML = FLAGS.map(function (flag) {
    return '<span class="sflag" data-f="' + flag[0] + '"><b>' + flag[1] + '</b><span>0</span></span>';
  }).join('');

  var lastStep = -1;

  function setCell(node, text, changed, inner) {
    node.textContent = text;
    (inner ? node.parentNode : node).classList.toggle('chg', changed);
  }

  function renderStep(step) {
    if (step === lastStep) { return; }
    lastStep = step;
    var state = states[step];
    var before = states[Math.max(0, step - 1)];
    var rows = codeList.children;
    for (var index = 0; index < rows.length; index++) {
      var number = index + 1;
      rows[index].className = number === state.line ? 'cur' : (number === state.prev && step > 0 ? 'prev' : '');
    }
    var focusLine = state.line > 0 ? state.line : state.prev;
    var windowBox = $('codeWindow');
    var row = rows[focusLine - 1];
    if (row) {
      var overflow = codeList.scrollHeight - windowBox.clientHeight + 20;
      var offset = overflow > 0 ? clamp(row.offsetTop - windowBox.clientHeight / 2 + row.offsetHeight, 0, overflow) : 0;
      codeList.style.transform = 'translateY(' + (-offset) + 'px)';
    }
    $('stepCount').textContent = 'Passo ' + step + ' di ' + LAST;
    $('narration').innerHTML = NARRATION[step] || '';
    $('ipValue').textContent = hex(state.regs.ip, 4);
    REGS.forEach(function (name) {
      var value = state.regs[name];
      var old = before.regs[name];
      setCell(regsBox.querySelector('[data-r="' + name + '"]'), hex(value, 4), step > 0 && value !== old);
      setCell(regsBox.querySelector('[data-r="' + name + 'h"] span'), hex(value >> 8, 2), step > 0 && (value >> 8) !== (old >> 8), true);
      setCell(regsBox.querySelector('[data-r="' + name + 'l"] span'), hex(value & 255, 2), step > 0 && (value & 255) !== (old & 255), true);
    });
    FLAGS.forEach(function (flag) {
      var cell = flagsBox.querySelector('[data-f="' + flag[0] + '"]');
      var on = state.flags[flag[0]];
      cell.classList.toggle('on', on);
      cell.classList.toggle('chg', step > 0 && on !== before.flags[flag[0]]);
      cell.lastChild.textContent = on ? '1' : '0';
    });
    $('spValue').textContent = 'SP = ' + hex(state.regs.sp, 4);
    $('storyStack').innerHTML = state.stack.length
      ? '<div class="srow"><i>[' + hex(state.regs.sp, 4) + ']</i><span>' + hex(state.stack[0], 4) + '</span></div>'
      : '<span class="empty">vuoto</span>';
    $('storyConsole').innerHTML = escapeHtml(state.out) + (state.halted ? '' : '<span class="cur">_</span>');
    var buttons = progress.children;
    for (var b = 0; b < buttons.length; b++) {
      buttons[b].className = b === step ? 'now' : (b < step ? 'done' : '');
    }
  }

  var demo = $('demo');
  var demoTop = 0;
  var demoHeight = 1;

  function measure() {
    demoTop = demo.getBoundingClientRect().top + window.scrollY;
    demoHeight = demo.offsetHeight;
    lastStep = -1;
  }

  function updateDemo() {
    var span = Math.max(1, demoHeight - window.innerHeight);
    var p = clamp((window.scrollY - demoTop) / span, 0, 1);
    renderStep(Math.min(LAST, Math.floor(p * (LAST + 1))));
  }

  progress.addEventListener('click', function (event) {
    var button = event.target.closest('button[data-step]');
    if (!button) { return; }
    var step = Number(button.getAttribute('data-step'));
    var span = demoHeight - window.innerHeight;
    window.scrollTo({ top: demoTop + span * ((step + 0.5) / (LAST + 1)), behavior: reduceMotion ? 'auto' : 'smooth' });
  });

  /* ---------------- Scroll loop ---------------- */

  var ticking = false;
  function update() {
    ticking = false;
    updateNav();
    updateTour();
    updateDemo();
  }
  function requestUpdate() {
    if (!ticking) { ticking = true; requestAnimationFrame(update); }
  }
  window.addEventListener('scroll', requestUpdate, { passive: true });
  window.addEventListener('resize', function () { measure(); requestUpdate(); });
  window.addEventListener('load', function () { measure(); requestUpdate(); });
  if (document.fonts && document.fonts.ready) { document.fonts.ready.then(function () { measure(); requestUpdate(); }); }
  measure();
  renderStep(0);
  update();

  /* ---------------- Download for this device ---------------- */

  var RELEASE = 'https://github.com/Davisco8967/tasm2/releases/latest/download/';
  var TARGETS = {
    windows: { title: 'TASM2 IDE per Windows', text: 'Per Windows 10 e 11. Estrai lo zip e avvia TASM2_IDE.exe.', href: RELEASE + 'TASM2-IDE-windows-x64.zip', label: 'Scarica per Windows' },
    mac: { title: 'TASM2 IDE per macOS', text: 'App universale per Mac con processore Intel o Apple Silicon.', href: RELEASE + 'TASM2-IDE-macos-universal.zip', label: 'Scarica per macOS' },
    linux: { title: 'TASM2 IDE per Linux', text: 'AppImage a 64 bit: rendilo eseguibile e aprilo.', href: RELEASE + 'TASM2-IDE-linux-x86_64.AppImage', label: 'Scarica per Linux' },
    web: { title: 'TASM2 Web', text: 'Su telefono, tablet e Chromebook TASM2 si usa nel browser, senza installare nulla.', href: 'app/', label: 'Apri TASM2 Web' }
  };

  function detectOs() {
    var ua = navigator.userAgent || '';
    var platform = (navigator.userAgentData && navigator.userAgentData.platform) || navigator.platform || '';
    if (/Android|iPhone|iPad|iPod|CrOS/i.test(ua) || (/Mac/i.test(platform) && navigator.maxTouchPoints > 1)) { return 'web'; }
    if (/Win/i.test(platform) || /Windows/i.test(ua)) { return 'windows'; }
    if (/Mac/i.test(platform) || /Mac OS X/i.test(ua)) { return 'mac'; }
    if (/Linux/i.test(platform) || /Linux|X11/i.test(ua)) { return 'linux'; }
    return '';
  }

  var os = detectOs();
  var target = TARGETS[os];
  if (target) {
    $('dlMainTitle').textContent = target.title;
    $('dlMainText').textContent = target.text;
    $('dlMainBtn').href = target.href;
    $('dlMainLabel').textContent = target.label;
    var row = document.querySelector('.dl-row[data-os="' + os + '"]');
    if (row) { row.classList.add('mine'); }
    var steps = document.querySelector('.install details[data-os="' + os + '"]');
    if (steps) { steps.open = true; }
    if (os === 'web') {
      $('heroDownload').href = 'app/';
      $('heroDownloadIcon').remove();
      $('dlMainIcon').remove();
      $('heroSecondary').href = '#scarica';
      $('heroSecondary').textContent = 'Versioni per computer';
    }
    $('heroDownloadLabel').textContent = target.label;
  } else {
    $('dlMainLabel').textContent = 'Tutti i download';
  }
})();
