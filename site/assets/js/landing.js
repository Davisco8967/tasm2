/* TASM2 landing page: scroll-driven chapters, download helper. */
(function () {
  'use strict';

  var STORY = window.TASM2_STORY;
  var H = window.Tasm2Highlight;
  var reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  function $(id) { return document.getElementById(id); }
  function clamp(value, min, max) { return Math.max(min, Math.min(max, value)); }
  function ramp(p, start, end) { return clamp((p - start) / (end - start), 0, 1); }
  function ease(t) { return t < 0.5 ? 2 * t * t : 1 - Math.pow(-2 * t + 2, 2) / 2; }
  function hex(value, digits) { return value.toString(16).toUpperCase().padStart(digits, '0') + 'h'; }

  H.setMnemonics(['MOV', 'ADD', 'SUB', 'PUSH', 'POP', 'LOOP', 'INT', 'CALL', 'RET', 'CMP', 'JMP', 'INC', 'DEC', 'XOR', 'AND', 'OR', 'MUL', 'DIV', 'LEA', 'NOP']);

  /* ---------------- Chip pins ---------------- */

  var PINS_LEFT = ['GND', 'AD14', 'AD13', 'AD12', 'AD11', 'AD10', 'AD9', 'AD8', 'AD7', 'AD6', 'AD5', 'AD4', 'AD3', 'AD2', 'AD1', 'AD0', 'NMI', 'INTR', 'CLK', 'GND'];
  var PINS_RIGHT = ['VCC', 'AD15', 'A16/S3', 'A17/S4', 'A18/S5', 'A19/S6', 'BHE/S7', 'MN/MX', 'RD', 'HOLD', 'HLDA', 'WR', 'M/IO', 'DT/R', 'DEN', 'ALE', 'INTA', 'TEST', 'READY', 'RESET'];

  Array.prototype.forEach.call(document.querySelectorAll('.chip-pins'), function (column) {
    var left = column.getAttribute('data-side') === 'left';
    var labels = column.getAttribute('data-labels') === '1';
    var names = left ? PINS_LEFT : PINS_RIGHT;
    var html = '';
    for (var index = 0; index < 20; index++) {
      // the signal runs down the left side (pins 1-20) and up the right (21-40)
      var seq = left ? index : 39 - index;
      html += '<i class="pin" style="--i:' + index + ';--seq:' + seq + '">' + (labels ? '<span class="pin-label">' + names[index] + '</span>' : '') + '</i>';
    }
    column.innerHTML = html;
  });

  /* ---------------- Nav ---------------- */

  var nav = $('nav');
  function updateNav() { nav.classList.toggle('scrolled', window.scrollY > 10); }

  /* ---------------- Chapter 1: inside the chip ---------------- */

  var chipBeats = $('chipBeats').children;
  var chipDots = $('chipDots').children;
  var stagePackage = $('stagePackage');
  var die = $('die');
  var chipStage = $('chipStage');
  var BEAT_AT = [0, 0.2, 0.38, 0.54, 0.7, 0.86];
  var BEAT_FOCUS = ['none', 'units', 'gen', 'ipseg', 'flags', 'all'];
  var lastBeat = -1;

  function renderChip(p) {
    var zoom = ease(ramp(p, 0.06, 0.24));
    stagePackage.style.transform = 'scale(' + (1 + zoom * 2.6) + ')';
    stagePackage.style.opacity = String(1 - ramp(p, 0.14, 0.24));
    var reveal = ease(ramp(p, 0.16, 0.28));
    die.style.opacity = String(reveal);
    die.style.transform = 'scale(' + (0.82 + reveal * 0.18) + ')';
    var beat = 0;
    for (var index = 0; index < BEAT_AT.length; index++) { if (p >= BEAT_AT[index]) { beat = index; } }
    if (beat !== lastBeat) {
      for (var b = 0; b < chipBeats.length; b++) {
        chipBeats[b].classList.toggle('on', b === beat);
        chipDots[b].classList.toggle('on', b === beat);
      }
      chipStage.setAttribute('data-focus', BEAT_FOCUS[beat]);
      lastBeat = beat;
    }
  }

  /* ---------------- Chapter 2: the program runs while you scroll ---------------- */

  var states = STORY.states;
  var LAST = states.length - 1;
  var codeLines = STORY.program.split('\n');
  var NARRATION = [
    'Il programma è pronto. La riga evidenziata è la <b>prossima istruzione</b>: IP punta lì. Scorri per eseguirla.',
    '<span class="op">MOV AX, @data</span> — AX riceve l\'indirizzo del segmento dati: <b>2000h</b>.',
    '<span class="op">MOV DS, AX</span> — ora DS punta ai dati. In DS si scrive sempre passando da un registro generale.',
    '<span class="op">MOV AL, 250</span> — AL vale <b>FAh</b>. Guarda AX: cambia solo la metà bassa, AH resta 20h.',
    '<span class="op">ADD AL, 10</span> — 250 + 10 = 260, ma in 8 bit si arriva a 255. AL diventa <b>04h</b> e si accende il <b>Carry: CF = 1</b>.',
    '<span class="op">MOV CX, 3</span> — CX è il contatore: LOOP lo userà per ripetere il ciclo tre volte.',
    '<span class="op">PUSH CX</span> — CX finisce in cima allo stack e <b>SP scende di 2</b>, da 0100h a 00FEh.',
    '<span class="op">MOV DL, \'*\'</span> — DL contiene <b>2Ah</b>, il codice ASCII dell\'asterisco.',
    '<span class="op">MOV AH, 02h</span> — in AH si sceglie il servizio DOS: <b>02h</b> vuol dire «stampa il carattere in DL».',
    '<span class="op">INT 21h</span> — il DOS esegue il servizio e in console compare il primo <b>*</b>. Il servizio copia il carattere anche in AL.',
    '<span class="op">POP CX</span> — CX torna dallo stack e SP risale a 0100h. Ogni PUSH vuole la sua POP.',
    '<span class="op">LOOP ciclo</span> — CX scende a <b>2</b>. Non è zero: si torna a «ciclo».',
    '<span class="op">PUSH CX</span> — secondo giro. Nello stack ora c\'è il 2.',
    '<span class="op">MOV DL, \'*\'</span> — stesso carattere di prima.',
    '<span class="op">MOV AH, 02h</span> — stesso servizio.',
    '<span class="op">INT 21h</span> — secondo asterisco: <b>**</b>.',
    '<span class="op">POP CX</span> — CX = 2, lo stack torna vuoto.',
    '<span class="op">LOOP ciclo</span> — CX scende a <b>1</b>: ancora un giro.',
    '<span class="op">PUSH CX</span> — terzo e ultimo giro.',
    '<span class="op">MOV DL, \'*\'</span> — ultimo asterisco in arrivo.',
    '<span class="op">MOV AH, 02h</span> — servizio di stampa.',
    '<span class="op">INT 21h</span> — in console: <b>***</b>.',
    '<span class="op">POP CX</span> — CX = 1.',
    '<span class="op">LOOP ciclo</span> — CX diventa <b>0</b>. Stavolta niente salto: si prosegue sotto.',
    '<span class="op">MOV AH, 4Ch</span> — il servizio 4Ch termina il programma.',
    '<span class="op">INT 21h</span> — fine, ' + LAST + ' istruzioni eseguite. Ora scorri <b>in su</b>: il programma torna indietro, come il tasto ◀ di TASM2.'
  ];

  var codeList = $('codeList');
  codeList.innerHTML = codeLines.map(function (line, index) {
    return '<li><span class="ln">' + (index + 1) + '</span><span>' + (H.lineToHtml(line) || ' ') + '</span></li>';
  }).join('');

  var scrubber = $('scrubber');
  scrubber.innerHTML = states.map(function (state, index) {
    var label = index === 0 ? 'START' : states[index - 1].op;
    return '<button type="button" data-step="' + index + '" title="Passo ' + index + (index ? ': ' + label : '') + '" aria-label="Vai al passo ' + index + '">' + (index === 0 ? '▸' : label) + '</button>';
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
    $('stepCount').textContent = 'passo ' + step + ' / ' + LAST;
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
      ? '<div class="srow"><i>SP → [' + hex(state.regs.sp, 4) + ']</i><span>' + hex(state.stack[0], 4) + '</span></div>'
      : '<span class="empty">vuoto: SP è in cima</span>';
    $('storyConsole').innerHTML = escapeHtml(state.out) + (state.halted ? '' : '<span class="cur">_</span>');
    $('noteCf').classList.toggle('on', step === 4 || step === 5);

    var buttons = scrubber.children;
    for (var b = 0; b < buttons.length; b++) {
      buttons[b].className = b === step ? 'now' : (b < step ? 'done' : '');
    }
  }

  function setCell(node, text, changed, inner) {
    node.textContent = text;
    var box = inner ? node.parentNode : node;
    box.classList.toggle('chg', changed);
  }

  function escapeHtml(text) {
    return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
  }

  scrubber.addEventListener('click', function (event) {
    var button = event.target.closest('button[data-step]');
    if (!button) { return; }
    var step = Number(button.getAttribute('data-step'));
    var section = sections.run;
    if (!section) { return; }
    var span = section.height - window.innerHeight;
    window.scrollTo({ top: section.top + span * ((step + 0.5) / (LAST + 1)), behavior: reduceMotion ? 'auto' : 'smooth' });
  });

  function renderRun(p) {
    renderStep(Math.min(LAST, Math.floor(p * (LAST + 1))));
  }

  /* ---------------- Chapter 3: errors ---------------- */

  var errModern = $('errModern');
  var wipeLine = $('wipeLine');
  var errMore = $('errMore');
  errMore.innerHTML = '<p class="mini-title">Altri messaggi veri di TASM2</p>' + STORY.errors.slice(1).map(function (error) {
    return '<div class="err-chip"><code>' + escapeHtml(error.code) + '</code><span>' + escapeHtml(error.message) + '</span></div>';
  }).join('');
  $('errMain').textContent = STORY.errors[0].message;
  var errChips = errMore.querySelectorAll('.err-chip');

  function renderErrors(p) {
    var wipe = ease(ramp(p, 0.12, 0.5));
    var edge = (1 - wipe) * 100;
    errModern.style.clipPath = 'inset(0 0 0 ' + edge + '%)';
    wipeLine.style.left = edge + '%';
    wipeLine.style.opacity = wipe > 0.01 && wipe < 0.99 ? '1' : '0';
    var shown = Math.floor(ramp(p, 0.5, 0.88) * errChips.length + 0.001);
    for (var index = 0; index < errChips.length; index++) { errChips[index].classList.toggle('on', index < shown); }
  }

  /* ---------------- Chapter 4: try the guide ---------------- */

  var TRY = [
    '.DATA',
    "msg  DB 'Ciao$'",
    '.CODE',
    '    mov  ax, @data',
    '    mov  dx, OFFSET msg',
    '    mov  cx, 3',
    'ciclo:',
    '    push cx',
    '    add  ax, 1',
    "    mov  dl, '*'",
    '    loop ciclo',
    '    int  21h'
  ];
  var docs = STORY.docs;
  var tryCode = $('tryCode');
  tryCode.innerHTML = TRY.map(function (line) {
    return H.tokenize(line).map(function (token) {
      var text = escapeHtml(token.text);
      var key = token.text.toUpperCase();
      var cls = token.type === 'p' || token.type === 'id' ? '' : 't-' + token.type;
      if (docs[key]) {
        return '<button type="button" class="tok ' + cls + '" data-w="' + key + '">' + text + '</button>';
      }
      return cls ? '<span class="' + cls + '">' + text + '</span>' : text;
    }).join('');
  }).join('\n');

  function showDoc(key) {
    var result = docs[key];
    var card = $('docCard');
    Array.prototype.forEach.call(tryCode.querySelectorAll('.tok'), function (token) {
      token.classList.toggle('sel', token.getAttribute('data-w') === key);
    });
    if (result.kind === 'opcode') {
      var d = result.doc;
      card.innerHTML = '<span class="cat">' + escapeHtml(d.category) + '</span><span class="sig">' + escapeHtml(d.signature) + '</span>' +
        '<p>' + escapeHtml(d.description) + '</p>' +
        '<dl><dt>Risultato</dt><dd>' + escapeHtml(d.result) + '</dd><dt>Flag</dt><dd>' + escapeHtml(d.flags) + '</dd></dl>' +
        '<pre>' + d.example.split('\n').map(H.lineToHtml).join('\n') + '</pre>';
    } else {
      card.innerHTML = '<span class="cat">' + (result.kind === 'register' ? 'Registro' : 'Direttiva') + '</span><span class="sig">' + escapeHtml(key) + '</span><p>' + escapeHtml(result.note) + '</p>';
    }
  }
  tryCode.addEventListener('click', function (event) {
    var token = event.target.closest('.tok');
    if (token) { showDoc(token.getAttribute('data-w')); }
  });
  showDoc('LOOP');

  /* ---------------- Chapter 5: editions ---------------- */

  var edTrack = $('edTrack');
  var edBar = $('edBar');
  var edOverflow = 0;
  var wideQuery = window.matchMedia('(min-width: 861px) and (min-height: 601px)');

  function sizeEditions() {
    var section = $('edizioni');
    if (!wideQuery.matches) { section.style.height = ''; edOverflow = 0; return; }
    edOverflow = Math.max(0, edTrack.scrollWidth - window.innerWidth);
    section.style.height = (edOverflow + window.innerHeight * 1.35) + 'px';
  }

  function renderEditions(p) {
    if (!wideQuery.matches) { return; }
    var t = ease(ramp(p, 0.05, 0.95));
    edTrack.style.transform = 'translateX(' + (-edOverflow * t) + 'px)';
    edBar.style.width = (t * 100) + '%';
  }

  /* ---------------- Scroll engine ---------------- */

  var handlers = { chip: renderChip, run: renderRun, errors: renderErrors, editions: renderEditions };
  var sections = {};
  var scrollies = Array.prototype.slice.call(document.querySelectorAll('[data-scrolly]'));

  function measure() {
    sizeEditions();
    scrollies.forEach(function (node) {
      var rect = node.getBoundingClientRect();
      sections[node.getAttribute('data-scrolly')] = { node: node, top: rect.top + window.scrollY, height: node.offsetHeight };
    });
    lastStep = -1;
  }

  function update() {
    ticking = false;
    updateNav();
    var y = window.scrollY;
    var vh = window.innerHeight;
    scrollies.forEach(function (node) {
      var name = node.getAttribute('data-scrolly');
      var section = sections[name];
      if (!section) { return; }
      if (y + vh < section.top - vh || y > section.top + section.height + vh) { return; }
      var span = Math.max(1, section.height - vh);
      handlers[name](clamp((y - section.top) / span, 0, 1));
    });
  }

  var ticking = false;
  function requestUpdate() {
    if (!ticking) { ticking = true; requestAnimationFrame(update); }
  }

  window.addEventListener('scroll', requestUpdate, { passive: true });
  window.addEventListener('resize', function () { measure(); requestUpdate(); });
  window.addEventListener('load', function () { measure(); requestUpdate(); });
  if (document.fonts && document.fonts.ready) { document.fonts.ready.then(function () { measure(); requestUpdate(); }); }
  measure();
  renderChip(0);
  renderStep(0);
  renderErrors(0);
  update();

  /* ---------------- Live phone ---------------- */

  var liveApp = $('liveApp');
  function loadLiveApp() {
    if (liveApp.getAttribute('src')) { return; }
    liveApp.addEventListener('load', function () { setTimeout(function () { $('phonePoster').classList.add('gone'); }, 600); });
    liveApp.setAttribute('src', liveApp.getAttribute('data-src'));
  }
  if ('IntersectionObserver' in window) {
    new IntersectionObserver(function (entries, observer) {
      if (entries.some(function (entry) { return entry.isIntersecting; })) { loadLiveApp(); observer.disconnect(); }
    }, { rootMargin: '600px 0px' }).observe(liveApp);
  } else {
    loadLiveApp();
  }

  /* ---------------- Download for this device ---------------- */

  var RELEASE = 'https://github.com/Davisco8967/tasm2/releases/latest/download/';
  var TARGETS = {
    windows: { name: 'Windows', title: 'TASM2 IDE per Windows', text: 'Un solo file .zip: estrai e fai doppio clic su TASM2_IDE.exe.', href: RELEASE + 'TASM2-IDE-windows-x64.zip', label: 'Scarica per Windows' },
    mac: { name: 'macOS', title: 'TASM2 IDE per macOS', text: 'App universale per Mac Intel e Apple Silicon.', href: RELEASE + 'TASM2-IDE-macos-universal.zip', label: 'Scarica per macOS' },
    linux: { name: 'Linux', title: 'TASM2 IDE per Linux', text: 'Un AppImage a 64 bit: rendilo eseguibile e aprilo.', href: RELEASE + 'TASM2-IDE-linux-x86_64.AppImage', label: 'Scarica per Linux' },
    web: { name: 'questo dispositivo', title: 'TASM2 Web', text: 'Su telefono, tablet e Chromebook TASM2 si usa nel browser, senza installare nulla. Funziona anche offline.', href: 'app/', label: 'Apri TASM2 Web' }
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
    $('dlDetected').textContent = 'Consigliato per ' + target.name;
    $('dlMainTitle').textContent = target.title;
    $('dlMainText').textContent = target.text;
    $('dlMainBtn').href = target.href;
    $('dlMainLabel').textContent = target.label;
    var card = document.querySelector('.dl-card[data-os="' + os + '"]');
    if (card) { card.classList.add('mine'); }
    var steps = document.querySelector('.install details[data-os="' + os + '"]');
    if (steps) { steps.open = true; }
    if (os === 'web') {
      $('heroDownload').href = 'app/';
      $('heroDownloadLabel').textContent = 'Apri TASM2 Web';
    } else {
      $('heroDownloadLabel').textContent = target.label;
    }
  } else {
    $('dlDetected').textContent = 'Scegli il tuo sistema';
    $('dlMainBtn').href = 'https://github.com/Davisco8967/tasm2/releases/latest';
    $('dlMainLabel').textContent = 'Tutti i download';
  }
})();
