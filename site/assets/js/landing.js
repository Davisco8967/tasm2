/* TASM2 website.
   Everything that moves on the page: boot screen, the memory field and the
   running program in the hero, the instruction ticker, headings that decode
   from hexadecimal, the feature stack, the live tiles, the scroll-driven demo,
   the flowchart, the download for this device.
   All program data (registers, flags, output, errors, guide, flowchart) comes
   from site/assets/js/story-data.js, generated with the real TASM2 engine.
   Each part runs on its own: if one fails, the rest of the page still works. */
(function () {
  'use strict';

  var S = window.TASM2_STORY;
  var H = window.Tasm2Highlight;
  var root = document.documentElement;
  var reduceMotion = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
  var finePointer = window.matchMedia('(hover: hover) and (pointer: fine)').matches;
  var HEXDIGITS = '0123456789ABCDEF';
  var EN = root.lang === 'en';
  function tr(it, en) { return EN ? en : it; }
  var APP = EN ? '../app/?lang=en' : 'app/';

  function $(id) { return document.getElementById(id); }
  function all(selector, scope) { return Array.prototype.slice.call((scope || document).querySelectorAll(selector)); }
  function clamp(value, min, max) { return Math.max(min, Math.min(max, value)); }
  function hex(value, digits) { return (value >>> 0).toString(16).toUpperCase().padStart(digits, '0') + 'h'; }
  function escapeHtml(text) { return String(text).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;'); }
  function safe(name, fn) {
    try { return fn(); } catch (error) { if (window.console) { console.warn('[tasm2] ' + name, error); } }
    return null;
  }
  function randomHex() { return HEXDIGITS.charAt(Math.floor(Math.random() * 16)); }

  /* Runs `cb(true/false)` when an element enters or leaves the viewport. */
  function watch(element, cb, margin) {
    if (!element) { return; }
    if (!('IntersectionObserver' in window)) { cb(true); return; }
    new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) { cb(entry.isIntersecting); });
    }, { rootMargin: margin || '0px' }).observe(element);
  }
  function once(element, cb, margin) {
    if (!element) { return; }
    if (!('IntersectionObserver' in window)) { cb(); return; }
    var io = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (entry.isIntersecting) { io.disconnect(); cb(); }
      });
    }, { rootMargin: margin || '0px 0px -12% 0px' });
    io.observe(element);
  }

  /* A loop that ticks only while its element is on screen and the tab is visible. */
  function Ticker(element, interval, tick) {
    var timer = null;
    var visible = false;
    var self = { paused: false };
    function stop() { if (timer) { clearInterval(timer); timer = null; } }
    function sync() {
      var run = visible && !self.paused && !document.hidden;
      if (run && !timer) { timer = setInterval(tick, interval); }
      if (!run) { stop(); }
    }
    self.sync = sync;
    self.restart = function () { stop(); sync(); };
    watch(element, function (isVisible) { visible = isVisible; sync(); }, '80px');
    document.addEventListener('visibilitychange', sync);
    return self;
  }

  if (H && S && S.mnemonics) { H.setMnemonics(S.mnemonics); }
  function codeHtml(line) { return H ? (H.lineToHtml(line) || ' ') : escapeHtml(line || ' '); }

  /* ---------------- Text from the engine ---------------- */

  safe('numbers', function () {
    $('heroVersion').textContent = S.version;
    $('tickerCount').textContent = S.instructions;
    all('[data-instructions]').forEach(function (node) { node.textContent = S.instructions; });
  });

  /* ---------------- Boot screen ---------------- */

  safe('boot', function () {
    if (!root.classList.contains('booting')) { return; }
    var box = $('boot');
    var text = $('bootText');
    var lines = [
      tr('TASM2 BIOS · versione ', 'TASM2 BIOS · version ') + S.version,
      tr('Processore 8086 ............ ', '8086 processor ............. ') + '<span class="ok">OK</span>',
      tr('Memoria 640 KB ............. ', 'Memory 640 KB .............. ') + '<span class="ok">OK</span>',
      tr('Registri AX BX CX DX SI .... ', 'Registers AX BX CX DX SI ... ') + '<span class="ok">OK</span>',
      tr('Guida: ', 'Guide: ') + S.instructions + tr(' istruzioni ....... ', ' instructions ..... ') + '<span class="ok">OK</span>',
      '<span class="hi">C:\\&gt; tasm2</span>'
    ];
    var shown = 0;
    var finished = false;
    function finish() {
      if (finished) { return; }
      finished = true;
      try { sessionStorage.setItem('tasm2-boot', '1'); } catch (e) {}
      box.classList.add('off');
      setTimeout(function () { root.classList.remove('booting'); }, 560);
    }
    (function next() {
      if (finished) { return; }
      text.innerHTML = lines.slice(0, ++shown).join('\n') + (shown < lines.length ? '' : '<span class="cur"></span>');
      if (shown < lines.length) { setTimeout(next, shown === 1 ? 220 : 130); } else { setTimeout(finish, 380); }
    })();
    box.addEventListener('click', finish);
    window.addEventListener('keydown', finish, { once: true });
  });

  /* ---------------- Navigation: scrolled state, IP readout, current section ---------------- */

  var navParts = safe('nav', function () {
    var nav = $('nav');
    var ipNode = $('navIp');
    var labelNode = $('navLabel');
    var links = all('.nav-links a');
    var marks = [{ el: $('top'), addr: 0, label: 'inizio:' }];
    all('main .label').forEach(function (label) {
      var section = label.closest('section');
      var addr = label.querySelector('.addr');
      if (!section || !addr) { return; }
      marks.push({ el: section, addr: parseInt(addr.textContent, 16), label: label.textContent.replace(addr.textContent, '').trim() });
    });
    var tops = [];
    function measure() {
      tops = marks.map(function (m) { return m.el.getBoundingClientRect().top + window.scrollY; });
    }
    var lastIp = '';
    var lastLabel = '';
    function update() {
      nav.classList.toggle('scrolled', window.scrollY > 8);
      var y = window.scrollY + window.innerHeight * 0.35;
      var i = 0;
      while (i < tops.length - 1 && tops[i + 1] <= y) { i++; }
      var nextTop = i < tops.length - 1 ? tops[i + 1] : document.documentElement.scrollHeight;
      var nextAddr = i < marks.length - 1 ? marks[i + 1].addr : marks[i].addr + 0x20;
      var frac = clamp((y - tops[i]) / Math.max(1, nextTop - tops[i]), 0, 0.999);
      var ip = hex((marks[i].addr + Math.floor(frac * (nextAddr - marks[i].addr) / 2) * 2) & 0xFFFF, 4);
      if (ip !== lastIp) { ipNode.textContent = ip; lastIp = ip; }
      if (marks[i].label !== lastLabel) {
        lastLabel = marks[i].label;
        labelNode.textContent = lastLabel;
        var id = marks[i].el.id === 'demo' ? 'prova' : marks[i].el.id;
        links.forEach(function (a) { a.classList.toggle('on', a.getAttribute('href') === '#' + id); });
      }
    }
    return { measure: measure, update: update };
  });

  /* ---------------- Hero: memory field ---------------- */

  var hexField = safe('hexfield', function () {
    var canvas = $('hexfield');
    var hero = $('top');
    var ctx = canvas.getContext('2d');
    if (!ctx) { return null; }
    var base = document.createElement('canvas');
    var bctx = base.getContext('2d');
    var CW = 30, CH = 22;
    var cols = 0, rows = 0, w = 0, h = 0, dpr = 1;
    var bytes = [];
    var flashes = [];
    var pointer = { x: -1e4, y: -1e4, active: false, last: 0 };
    var running = false;
    var visible = true;
    var seed = 8086;
    function rnd() { seed = (seed * 1103515245 + 12345) & 0x7fffffff; return seed / 0x7fffffff; }
    var FONT = '500 12px "Plex Mono", ui-monospace, Menlo, monospace';

    function byteText(i) { return (bytes[i] < 16 ? '0' : '') + bytes[i].toString(16).toUpperCase(); }
    function drawBaseCell(i) {
      var x = (i % cols) * CW + CW / 2;
      var y = Math.floor(i / cols) * CH + CH / 2;
      bctx.clearRect(x - CW / 2, y - CH / 2, CW, CH);
      bctx.fillText(byteText(i), x, y);
    }
    function resize() {
      dpr = Math.min(2, window.devicePixelRatio || 1);
      w = hero.clientWidth; h = hero.clientHeight;
      canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
      base.width = canvas.width; base.height = canvas.height;
      cols = Math.ceil(w / CW) + 1; rows = Math.ceil(h / CH) + 1;
      seed = 8086; bytes = [];
      for (var i = 0; i < cols * rows; i++) {
        var r = rnd();
        bytes.push(r < 0.42 ? 0 : (r < 0.5 ? 0xFF : Math.floor(rnd() * 256)));
      }
      bctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      bctx.font = FONT; bctx.textAlign = 'center'; bctx.textBaseline = 'middle';
      bctx.fillStyle = 'rgba(140, 170, 210, 0.11)';
      for (var j = 0; j < bytes.length; j++) { drawBaseCell(j); }
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.font = FONT; ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
      draw(performance.now());
    }
    function lightCell(i, alpha, color) {
      if (i < 0 || i >= bytes.length || alpha <= 0.01) { return; }
      ctx.globalAlpha = Math.min(1, alpha);
      ctx.fillStyle = color;
      ctx.fillText(byteText(i), (i % cols) * CW + CW / 2, Math.floor(i / cols) * CH + CH / 2);
    }
    function draw(now) {
      ctx.globalAlpha = 1;
      ctx.clearRect(0, 0, w, h);
      ctx.drawImage(base, 0, 0, w, h);
      if (reduceMotion) { return; }
      // Without a mouse the light wanders slowly by itself.
      var px = pointer.x, py = pointer.y;
      if (!pointer.active || now - pointer.last > 4000) {
        var t = now / 1000;
        px = w * (0.62 + 0.25 * Math.sin(t * 0.21));
        py = h * (0.45 + 0.28 * Math.sin(t * 0.33 + 1.2));
      }
      var R = 190;
      var c0 = Math.max(0, Math.floor((px - R) / CW)), c1 = Math.min(cols - 1, Math.ceil((px + R) / CW));
      var r0 = Math.max(0, Math.floor((py - R) / CH)), r1 = Math.min(rows - 1, Math.ceil((py + R) / CH));
      for (var r = r0; r <= r1; r++) {
        for (var c = c0; c <= c1; c++) {
          var dx = c * CW + CW / 2 - px, dy = r * CH + CH / 2 - py;
          var d = Math.sqrt(dx * dx + dy * dy);
          if (d < R) { lightCell(r * cols + c, Math.pow(1 - d / R, 1.6) * 0.85, '#9CC8FF'); }
        }
      }
      // A slow scan line, like an old monitor refreshing.
      var scanY = ((now / 7000) % 1) * (h + 120) - 60;
      var sr0 = Math.max(0, Math.floor((scanY - 40) / CH)), sr1 = Math.min(rows - 1, Math.ceil((scanY + 40) / CH));
      for (var sr = sr0; sr <= sr1; sr++) {
        var a = (1 - Math.abs(sr * CH + CH / 2 - scanY) / 40) * 0.3;
        if (a > 0) { for (var sc = 0; sc < cols; sc++) { lightCell(sr * cols + sc, a, '#4D9BFF'); } }
      }
      // Bytes just written by the running program.
      flashes = flashes.filter(function (f) {
        var age = (now - f.t) / 1100;
        if (age >= 1) { return false; }
        lightCell(f.i, 1 - age, '#FF8A3D');
        return true;
      });
      ctx.globalAlpha = 1;
    }
    function frame(now) {
      if (!running) { return; }
      draw(now);
      requestAnimationFrame(frame);
    }
    function sync() {
      var run = visible && !document.hidden && !reduceMotion;
      if (run && !running) { running = true; requestAnimationFrame(frame); }
      if (!run) { running = false; }
    }
    hero.addEventListener('pointermove', function (event) {
      var rect = hero.getBoundingClientRect();
      pointer.x = event.clientX - rect.left; pointer.y = event.clientY - rect.top;
      pointer.active = true; pointer.last = performance.now();
    });
    hero.addEventListener('pointerleave', function () { pointer.active = false; });
    watch(hero, function (isVisible) { visible = isVisible; sync(); });
    document.addEventListener('visibilitychange', sync);
    var resizeTimer = null;
    window.addEventListener('resize', function () { clearTimeout(resizeTimer); resizeTimer = setTimeout(resize, 150); });
    resize();
    if (document.fonts && document.fonts.ready) { document.fonts.ready.then(resize); }
    return {
      // Called at every step of the hero program: a few bytes change value.
      write: function () {
        if (reduceMotion || !bytes.length) { return; }
        var n = 1 + Math.floor(Math.random() * 2);
        for (var k = 0; k < n; k++) {
          var i = Math.floor(Math.random() * bytes.length);
          bytes[i] = Math.floor(Math.random() * 256);
          drawBaseCell(i);
          flashes.push({ i: i, t: performance.now() });
        }
      }
    };
  });

  /* ---------------- Hero: the running program ---------------- */

  safe('cpu', function () {
    var hero = S.hero;
    var states = hero.states;
    var LAST = states.length - 1;
    var lines = hero.program.split('\n');
    var reel = $('cpuReel');
    var codeBox = $('cpuCode');
    reel.innerHTML = lines.map(function (line, i) {
      return '<li><span class="ln">' + (i + 1) + '</span><span>' + codeHtml(line) + '</span></li>';
    }).join('');
    var rows = reel.children;

    var REGS = ['ax', 'bx', 'cx', 'dx', 'si'];
    $('cpuRegs').innerHTML = REGS.map(function (name) {
      return '<div class="reg"><span class="reg-k">' + name.toUpperCase() + '</span><span class="reg-v" data-r="' + name + '">' +
        '<span class="d">0</span><span class="d">0</span><span class="d">0</span><span class="d">0</span><span class="h">h</span></span></div>';
    }).join('');
    var regDigits = {};
    REGS.forEach(function (name) { regDigits[name] = all('[data-r="' + name + '"] .d'); });

    var FLAGS = ['cf', 'zf', 'sf', 'of', 'pf', 'af'];
    $('cpuFlags').innerHTML = FLAGS.map(function (f) { return '<span class="flag" data-f="' + f + '"><i></i>' + f.toUpperCase() + '</span>'; }).join('');
    var flagNodes = {};
    FLAGS.forEach(function (f) { flagNodes[f] = document.querySelector('.flag[data-f="' + f + '"]'); });

    var mem = hero.memory;
    $('cpuMemAddr').textContent = 'DS:' + hex(mem.offset, 4).slice(0, 4) + ' · ' + mem.name;
    $('cpuMem').innerHTML = mem.bytes.map(function (b) {
      var ch = b === 32 ? '␣' : String.fromCharCode(b);
      return '<span class="mcell"><b>' + hex(b, 2).slice(0, 2) + '</b><span>' + escapeHtml(ch) + '</span></span>';
    }).join('') + '<span class="si-ptr" id="siPtr">▲ SI</span>';
    var cells = all('.mcell', $('cpuMem'));
    var siPtr = $('siPtr');

    var outNode = $('cpuOut');
    var stepNode = $('cpuStep');
    var stateNode = $('cpuState');
    var stateText = $('cpuStateText');
    var pauseBtn = $('cpuPause');
    var step = 0;
    var shown = -1;
    var holdUntil = 0;

    function render(index, animate) {
      var s = states[index];
      var before = states[Math.max(0, index - 1)];
      var line = s.line > 0 ? s.line : s.prev;
      for (var i = 0; i < rows.length; i++) { rows[i].className = i + 1 === line ? 'now' : ''; }
      var center = codeBox.clientHeight / 2 - 14;
      reel.style.transform = 'translateY(' + (center - (line - 1) * 28) + 'px)';
      REGS.forEach(function (name) {
        var text = s.regs[name].toString(16).toUpperCase().padStart(4, '0');
        var old = before.regs[name].toString(16).toUpperCase().padStart(4, '0');
        regDigits[name].forEach(function (node, k) {
          if (node.textContent !== text.charAt(k)) { node.textContent = text.charAt(k); }
          var changed = animate && index > 0 && text.charAt(k) !== old.charAt(k);
          if (changed) { node.classList.remove('chg'); void node.offsetWidth; node.classList.add('chg'); }
          else if (!animate) { node.classList.remove('chg'); }
        });
      });
      FLAGS.forEach(function (f) {
        var node = flagNodes[f];
        node.classList.toggle('on', !!s.flags[f]);
        node.classList.toggle('chg', animate && index > 0 && s.flags[f] !== before.flags[f]);
      });
      var si = s.regs.si - mem.offset;
      cells.forEach(function (cell, k) {
        cell.classList.toggle('read', k < si);
        cell.classList.toggle('now', k === si && !s.halted);
      });
      var target = cells[clamp(si, 0, cells.length - 1)];
      if (target) { siPtr.style.transform = 'translateX(' + target.offsetLeft + 'px)'; }
      siPtr.style.opacity = s.halted ? '0.35' : '1';
      outNode.textContent = s.out;
      stepNode.textContent = tr('passo ', 'step ') + index + '/' + LAST;
      if (s.halted) {
        stateNode.className = 'cpu-state done';
        stateText.textContent = tr('terminato', 'finished');
      } else if (pauseBtn.getAttribute('aria-pressed') === 'true') {
        stateNode.className = 'cpu-state paused';
        stateText.textContent = tr('in pausa', 'paused');
      } else {
        stateNode.className = 'cpu-state';
        stateText.textContent = tr('in esecuzione', 'running');
      }
      shown = index;
    }

    var loop = Ticker($('cpu'), 560, function () {
      if (performance.now() < holdUntil) { return; }
      if (step >= LAST) {
        step = 0;
        render(0, false);
        holdUntil = performance.now() + 500;
        return;
      }
      step++;
      render(step, true);
      if (hexField) { hexField.write(); }
      if (step >= LAST) { holdUntil = performance.now() + 2800; }
    });

    function setPaused(paused) {
      pauseBtn.setAttribute('aria-pressed', String(paused));
      pauseBtn.setAttribute('aria-label', paused ? tr('Riprendi', 'Resume') : tr('Metti in pausa', 'Pause'));
      loop.paused = paused;
      loop.sync();
      render(shown < 0 ? step : shown, false);
    }
    pauseBtn.addEventListener('click', function () { setPaused(pauseBtn.getAttribute('aria-pressed') !== 'true'); });

    if (reduceMotion) {
      step = LAST;
      render(LAST, false);
      setPaused(true);
    } else {
      render(0, false);
      // Wait for the boot screen before starting.
      if (root.classList.contains('booting')) { loop.paused = true; setTimeout(function () { loop.paused = false; loop.sync(); }, 1500); }
    }
    window.addEventListener('resize', function () { render(shown, false); });
    if (document.fonts && document.fonts.ready) { document.fonts.ready.then(function () { render(shown, false); }); }

    // The panel leans a little towards the pointer.
    if (finePointer && !reduceMotion) {
      var tilt = $('cpuTilt');
      var heroEl = $('top');
      heroEl.addEventListener('pointermove', function (event) {
        var rect = tilt.getBoundingClientRect();
        var x = (event.clientX - rect.left) / rect.width - 0.5;
        var y = (event.clientY - rect.top) / rect.height - 0.5;
        tilt.style.setProperty('--ry', (clamp(x, -1, 1) * 5).toFixed(2) + 'deg');
        tilt.style.setProperty('--rx', (clamp(-y, -1, 1) * 4).toFixed(2) + 'deg');
      });
      heroEl.addEventListener('pointerleave', function () {
        tilt.style.setProperty('--ry', '0deg'); tilt.style.setProperty('--rx', '0deg');
      });
    }
  });

  /* ---------------- Instruction ticker (speeds up with the scroll) ---------------- */

  var ticker = safe('ticker', function () {
    var track = $('tickerTrack');
    var words = S.mnemonics.slice();
    var html = words.map(function (word, i) {
      var cls = i % 7 === 3 ? 'o' : (i % 3 === 0 ? 'f' : '');
      return '<span class="' + cls + '">' + word + '</span>';
    }).join('');
    track.innerHTML = html + html;
    if (reduceMotion) { return null; }
    var x = 0;
    var half = 0;
    var boost = 0;
    var lastY = window.scrollY;
    var running = false;
    var visible = false;
    var lastT = 0;
    function measure() { half = track.scrollWidth / 2; }
    function frame(t) {
      if (!running) { return; }
      var dt = lastT ? Math.min(64, t - lastT) : 16;
      lastT = t;
      boost *= 0.92;
      x -= (0.045 + boost) * dt;
      if (half > 0) { while (x <= -half) { x += half; } while (x > 0) { x -= half; } }
      track.style.transform = 'translate3d(' + x.toFixed(1) + 'px, 0, 0)';
      requestAnimationFrame(frame);
    }
    function sync() {
      var run = visible && !document.hidden;
      if (run && !running) { running = true; lastT = 0; requestAnimationFrame(frame); }
      if (!run) { running = false; }
    }
    watch(track, function (v) { visible = v; sync(); }, '100px');
    document.addEventListener('visibilitychange', sync);
    measure();
    if (document.fonts && document.fonts.ready) { document.fonts.ready.then(measure); }
    window.addEventListener('resize', measure);
    return {
      scroll: function () {
        var dy = window.scrollY - lastY;
        lastY = window.scrollY;
        boost = clamp(boost + Math.abs(dy) * 0.004, 0, 1.6);
      }
    };
  });

  /* ---------------- Headings that decode from hexadecimal ---------------- */

  function scramble(node, text, duration) {
    var chars = text.split('');
    var start = performance.now();
    var delays = chars.map(function (c, i) { return (i / chars.length) * 0.65 + Math.random() * 0.25; });
    node.setAttribute('aria-label', text);
    function frame(now) {
      var p = (now - start) / duration;
      var html = '';
      var done = true;
      for (var i = 0; i < chars.length; i++) {
        var c = chars[i];
        if (c === ' ' || p >= delays[i]) { html += escapeHtml(c); }
        else { html += '<span class="sc" aria-hidden="true">' + randomHex() + '</span>'; done = false; }
      }
      node.innerHTML = html;
      if (!done) { requestAnimationFrame(frame); } else { node.textContent = text; }
    }
    requestAnimationFrame(frame);
  }

  safe('scramble', function () {
    if (reduceMotion) { return; }
    all('[data-scramble]').forEach(function (heading) {
      var text = heading.textContent;
      heading.setAttribute('aria-label', text);
      once(heading, function () { scramble(heading, text, 900); }, '0px 0px -18% 0px');
    });
  });

  /* ---------------- Reveal on scroll and CRT screenshots ---------------- */

  safe('reveal', function () {
    if (reduceMotion || !('IntersectionObserver' in window)) { return; }
    var groups = ['.tile', '.stat', '.edition', '.authors > *', '.symbols li', '.checks li', '.faq details', '.install details', '.recommend', '.downloads', '.flow-panel'];
    groups.forEach(function (selector) {
      all(selector).forEach(function (el, i) {
        el.setAttribute('data-reveal', '');
        el.style.setProperty('--rd', ((i % 4) * 0.08).toFixed(2) + 's');
        once(el, function () { el.classList.add('on'); }, '0px 0px -8% 0px');
      });
    });
  });

  function crtOn(win) {
    if (win.classList.contains('on')) { return; }
    var img = win.querySelector('img');
    if (img) { win.style.setProperty('--scan-h', img.offsetHeight + 'px'); }
    win.classList.add('on');
  }

  /* ---------------- Feature stack (push on scroll) ---------------- */

  var stack = safe('stack', function () {
    var scroller = $('stackScroll');
    var sticky = scroller.querySelector('.stack-sticky');
    var cards = all('.scard', scroller);
    var items = all('#stackList li');
    var spNode = $('stackSp');
    var N = cards.length;
    var lastTop = -1;
    if (reduceMotion) { cards.forEach(function (card) { crtOn(card.querySelector('.crt')); }); return null; }

    function isSticky() { return getComputedStyle(sticky).position === 'sticky'; }
    function update() {
      if (!isSticky()) {
        cards.forEach(function (card) {
          card.style.removeProperty('--enter'); card.style.removeProperty('--depth');
        });
        return;
      }
      var rect = scroller.getBoundingClientRect();
      var span = Math.max(1, scroller.offsetHeight - window.innerHeight);
      var p = clamp(-rect.top / span, 0, 1);
      var a = clamp(p * N - 0.35, 0, N - 1);
      cards.forEach(function (card, i) {
        var enter = clamp(i - a, 0, 1);
        card.style.setProperty('--enter', enter.toFixed(4));
        card.style.setProperty('--depth', clamp(a - i, 0, N).toFixed(4));
        if (enter < 0.4 && rect.top < window.innerHeight * 0.5) { crtOn(card.querySelector('.crt')); }
      });
      var top = Math.round(a);
      if (top !== lastTop) {
        lastTop = top;
        items.forEach(function (li) {
          var i = Number(li.getAttribute('data-i'));
          li.classList.toggle('in', i <= top);
          li.classList.toggle('top', i === top);
        });
        spNode.textContent = hex(0x100 - 2 * (top + 1), 4);
      }
    }
    // Without the sticky layout (phone, short screens) screenshots reveal as they appear.
    all('.crt', scroller).forEach(function (win) {
      once(win, function () { if (!isSticky()) { crtOn(win); } });
    });
    return { update: update };
  });

  /* ---------------- Live tiles ---------------- */

  safe('errors', function () {
    var list = S.errors;
    var codeNode = $('errCode');
    var msg = $('errMsg');
    var count = $('errCount');
    $('errList').innerHTML = list.map(function (e) { return '<li>' + escapeHtml(e.code) + ': ' + escapeHtml(e.message) + '</li>'; }).join('');
    var index = 0;
    var timers = [];
    var active = false;
    function later(fn, ms) { timers.push(setTimeout(fn, ms)); }
    function clear() { timers.forEach(clearTimeout); timers = []; }
    var rows = 0;
    // Empty numbered lines fill the editor down to the message, like a real file.
    function fit(e) {
      codeNode.innerHTML = e.source.split('\n').map(function () { return '<li><span class="ln">0</span></li>'; }).join('');
      rows = Math.floor((codeNode.clientHeight - 24) / 26);
    }
    function show(e, typed) {
      var src = e.source.split('\n');
      while (src.length < rows) { src.push(''); }
      codeNode.innerHTML = src.map(function (line, i) {
        var n = i + 1;
        var body;
        if (n === e.line) {
          var lead = line.match(/^\s*/)[0];
          var shownText = typed === null ? line : lead + e.code.slice(0, typed);
          body = '<span class="' + (typed !== null ? 'typing' : '') + '">' + (typed === null ? escapeHtml(lead) + '<span class="squig">' + codeHtml(e.code) + '</span>' : codeHtml(shownText)) + '</span>';
        } else {
          body = '<span>' + codeHtml(line) + '</span>';
        }
        return '<li' + (n === e.line && typed === null ? ' class="bad"' : '') + '><span class="ln">' + n + '</span>' + body + '</li>';
      }).join('');
    }
    function play() {
      clear();
      var e = list[index % list.length];
      fit(e);
      msg.classList.remove('on');
      count.classList.remove('bad');
      count.textContent = tr('0 errori', '0 errors');
      var len = e.code.length;
      for (var k = 0; k <= len; k++) {
        (function (k) { later(function () { show(e, k); }, 300 + k * (reduceMotion ? 0 : 55)); })(k);
      }
      later(function () {
        show(e, null);
        count.textContent = tr('1 errore', '1 error');
        count.classList.add('bad');
        $('errWhere').textContent = tr('Riga ', 'Line ') + e.line;
        $('errText').textContent = e.message;
        msg.classList.add('on');
      }, 300 + len * 55 + 450);
      later(function () { index++; if (active) { play(); } }, 300 + len * 55 + 450 + 3800);
    }
    fit(list[0]);
    if (reduceMotion) { show(list[0], null); $('errWhere').textContent = tr('Riga ', 'Line ') + list[0].line; $('errText').textContent = list[0].message; msg.classList.add('on'); count.textContent = tr('1 errore', '1 error'); count.classList.add('bad'); return; }
    show(list[0], 0);
    watch($('errEditor'), function (v) {
      if (v && !active) { active = true; play(); }
      if (!v && active) { active = false; clear(); }
    }, '60px');
  });

  safe('guide', function () {
    var words = ['MOV', 'LOOP', 'PUSH', 'INT', 'CMP', 'MUL', 'AX', '.DATA'];
    var chips = $('docChips');
    var card = $('docCard');
    chips.innerHTML = words.map(function (w) { return '<button type="button" aria-pressed="false">' + w + '</button>'; }).join('');
    var buttons = all('button', chips);
    var KIND = { register: tr('Registro', 'Register'), directive: tr('Direttiva', 'Directive'), opcode: '' };
    var current = -1;
    function show(i, animate) {
      current = i;
      var entry = S.docs[words[i]];
      buttons.forEach(function (b, k) { b.setAttribute('aria-pressed', String(k === i)); });
      function fill() {
        var d = entry.doc;
        $('docCat').textContent = d ? d.category : (KIND[entry.kind] || '');
        $('docSig').textContent = d ? d.signature : words[i];
        $('docDesc').textContent = d ? d.description + ' ' + (d.result || '') : entry.note;
        $('docFlags').textContent = d ? d.flags : '—';
        $('docEx').textContent = d ? d.example : '';
        $('docEx').style.display = d ? '' : 'none';
        card.classList.remove('swap');
      }
      if (animate && !reduceMotion) {
        card.classList.add('swap');
        scramble($('docWord'), words[i], 420);
        setTimeout(fill, 180);
      } else {
        $('docWord').textContent = words[i];
        fill();
      }
    }
    var auto = Ticker(card, 3600, function () { show((current + 1) % words.length, true); });
    chips.addEventListener('click', function (event) {
      var b = event.target.closest('button');
      if (!b) { return; }
      auto.paused = true; auto.sync();
      show(buttons.indexOf(b), true);
    });
    show(1, false);
    if (reduceMotion) { auto.paused = true; auto.sync(); }
  });

  safe('back', function () {
    var states = S.states;
    var lines = S.program.split('\n');
    var FROM = 2, TO = 11;
    var pos = FROM;
    var track = $('backTrack');
    var prevBtn = $('backPrev'), nextBtn = $('backNext');
    var total = TO - FROM + 1;
    track.innerHTML = new Array(total + 1).join('<i></i>');
    var marks = all('i', track);
    var last = null;
    function setVal(node, text) {
      if (node.textContent !== text) {
        node.textContent = text;
        if (last !== null) { node.classList.remove('chg'); void node.offsetWidth; node.classList.add('chg'); setTimeout(function () { node.classList.remove('chg'); }, 700); }
      }
    }
    function render() {
      var s = states[pos];
      var line = s.line > 0 ? s.line : s.prev;
      $('backLine').innerHTML = codeHtml(lines[line - 1].trim());
      setVal($('backAl'), hex(s.regs.ax & 255, 2));
      setVal($('backCx'), hex(s.regs.cx, 4));
      setVal($('backCf'), s.flags.cf ? '1' : '0');
      marks.forEach(function (m, i) { m.className = i + FROM === pos ? 'now' : (i + FROM < pos ? 'done' : ''); });
      prevBtn.disabled = false; nextBtn.disabled = false;
      last = pos;
    }
    function press(btn) {
      btn.classList.add('press');
      setTimeout(function () { btn.classList.remove('press'); }, 220);
    }
    function move(dir, btn) {
      var next = pos + dir;
      if (next < FROM || next > TO) { return false; }
      pos = next;
      if (btn) { press(btn); }
      render();
      return true;
    }
    var pattern = [1, 1, 1, -1, -1, 1, 1, 1, 1, -1, 1, 1, 1, 1];
    var k = 0;
    var auto = Ticker($('backTrack'), 1100, function () {
      var dir = pattern[k % pattern.length];
      k++;
      if (!move(dir, dir > 0 ? nextBtn : prevBtn)) {
        pos = FROM; k = 0; last = null; render();
      }
    });
    var resumeTimer = null;
    function manual(dir, btn) {
      auto.paused = true; auto.sync();
      move(dir, btn);
      clearTimeout(resumeTimer);
      if (!reduceMotion) { resumeTimer = setTimeout(function () { auto.paused = false; auto.sync(); }, 8000); }
    }
    prevBtn.addEventListener('click', function () { manual(-1, prevBtn); });
    nextBtn.addEventListener('click', function () { manual(1, nextBtn); });
    render();
    if (reduceMotion) { auto.paused = true; auto.sync(); }
  });

  /* "Da provare": the console of 11_basic.asm replays a real session,
     typing the commands (in white) and printing what the program answered. */
  safe('try', function () {
    var term = $('tryTerm');
    if (!term || reduceMotion) { return; }
    var lines = term.textContent.split('\n');
    var script = [];
    lines.forEach(function (line, index) {
      var answer = /^(.+\? )(-?\d+)$/.exec(line);
      if (/^> ./.test(line)) { script.push(['out', '> '], ['in', line.slice(2)]); }
      else if (answer) { script.push(['out', answer[1]], ['in', answer[2]]); }
      else { script.push(['out', line]); }
      if (index < lines.length - 1) { script.push(['nl']); }
    });
    var html = '';
    var at = 0;
    var typed = 0;
    var timer = null;
    var visible = false;
    function draw() {
      term.innerHTML = html + '<span class="cur"></span>';
      term.scrollTop = term.scrollHeight;
    }
    function next() {
      timer = null;
      if (!visible || document.hidden) { return; }
      var wait = 0;
      if (at >= script.length) {
        html = ''; at = 0; typed = 0;
        draw();
        schedule(700);
        return;
      }
      var item = script[at];
      if (item[0] === 'in') {
        typed = typed + 1;
        if (typed === 1) { html += '<span class="in">'; }
        html = html.replace(/<\/span>$/, '') + escapeHtml(item[1].charAt(typed - 1)) + '</span>';
        wait = 55 + Math.random() * 70;
        if (typed >= item[1].length) { typed = 0; at = at + 1; wait = 450; }
      } else {
        html += item[0] === 'nl' ? '\n' : escapeHtml(item[1]);
        at = at + 1;
        wait = item[0] === 'nl' ? 0 : (item[1] === '> ' ? 600 : 90);
      }
      draw();
      schedule(at >= script.length ? 6000 : wait);
    }
    function schedule(ms) {
      if (timer) { clearTimeout(timer); }
      timer = setTimeout(next, ms);
    }
    html = '';
    draw();
    watch(term, function (isVisible) {
      visible = isVisible;
      if (visible && !timer) { schedule(400); }
    }, '0px');
    document.addEventListener('visibilitychange', function () { if (!document.hidden && visible && !timer) { schedule(300); } });
  });

  safe('examples', function () {
    var list = $('exList');
    list.innerHTML = S.examples.map(function (e, i) {
      return '<li><b>' + String(i + 1).padStart(2, '0') + '</b><span>' + escapeHtml(e.title) + '</span></li>';
    }).join('');
    var items = list.children;
    var i = -1;
    function next() {
      i = (i + 1) % items.length;
      for (var k = 0; k < items.length; k++) { items[k].classList.toggle('on', k === i); }
    }
    next();
    if (!reduceMotion) { Ticker(list, 1500, next); }
  });

  safe('counters', function () {
    all('[data-count]').forEach(function (node) {
      var key = node.getAttribute('data-count');
      var target = key === 'instructions' ? S.instructions : (key === 'examples' ? S.examples.length : Number(key));
      node.textContent = target;
      if (reduceMotion) { return; }
      node.textContent = '0';
      once(node, function () {
        var start = performance.now();
        (function frame(now) {
          var p = clamp((now - start) / 1200, 0, 1);
          var eased = 1 - Math.pow(1 - p, 3);
          node.textContent = Math.round(target * eased);
          if (p < 1) { requestAnimationFrame(frame); }
        })(start);
      });
    });
  });

  /* ---------------- Scroll demo ---------------- */

  var demoParts = safe('demo', function () {
    var states = S.states;
    var LAST = states.length - 1;
    var NARRATION = EN ? [
      'The program is ready. The highlighted line is the next instruction to run: scroll to run it.',
      '<span class="op">mov ax, @data</span> AX gets the address of the data segment, <b>2000h</b>.',
      '<span class="op">mov ds, ax</span> Now DS points to the data. Segment registers are always written through a general register.',
      '<span class="op">mov al, 250</span> AL is <b>FAh</b>. Only the low half of AX changes: AH stays 20h.',
      '<span class="op">add al, 10</span> 250 + 10 is 260, which does not fit in 8 bits. AL becomes <b>04h</b> and the carry flag turns on, <b>CF = 1</b>.',
      '<span class="op">mov cx, 3</span> CX is the counter: LOOP will repeat the loop three times.',
      '<span class="op">push cx</span> CX is saved on top of the stack and SP goes down by 2, from 0100h to <b>00FEh</b>.',
      '<span class="op">mov dl, \'*\'</span> DL holds <b>2Ah</b>, the ASCII code of the asterisk.',
      '<span class="op">mov ah, 02h</span> AH picks the DOS service: 02h prints the character in DL.',
      '<span class="op">int 21h</span> The first <b>*</b> appears in the console. The service also copies the character into AL.',
      '<span class="op">pop cx</span> CX comes back from the stack and SP goes up to 0100h.',
      '<span class="op">loop ciclo</span> CX goes down to <b>2</b>. It is not zero, so the run jumps back to the label ciclo.',
      '<span class="op">push cx</span> Second round: the stack now holds 2.',
      '<span class="op">mov dl, \'*\'</span> Same character as before.',
      '<span class="op">mov ah, 02h</span> Same print service.',
      '<span class="op">int 21h</span> Second asterisk.',
      '<span class="op">pop cx</span> CX is 2 again and the stack is empty again.',
      '<span class="op">loop ciclo</span> CX goes down to <b>1</b>: one more round.',
      '<span class="op">push cx</span> Third and last round.',
      '<span class="op">mov dl, \'*\'</span> Last asterisk on its way.',
      '<span class="op">mov ah, 02h</span> Print service.',
      '<span class="op">int 21h</span> The console now shows three asterisks.',
      '<span class="op">pop cx</span> CX is 1.',
      '<span class="op">loop ciclo</span> CX becomes <b>0</b>, so no jump: the run goes on with the next instruction.',
      '<span class="op">mov ah, 4Ch</span> Service 4Ch ends the program.',
      '<span class="op">int 21h</span> End: ' + LAST + ' instructions run. Scrolling back up takes you back one step at a time.'
    ] : [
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
    codeList.innerHTML = S.program.split('\n').map(function (line, index) {
      return '<li><span class="ln">' + (index + 1) + '</span><span>' + codeHtml(line) + '</span></li>';
    }).join('');

    var progress = $('scrubber');
    progress.innerHTML = states.map(function (state, index) {
      return '<button type="button" data-step="' + index + '" aria-label="' + tr('Vai al passo ', 'Go to step ') + index + '"></button>';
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
      $('stepCount').textContent = tr('Passo ', 'Step ') + step + tr(' di ', ' of ') + LAST;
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
        : '<span class="empty">' + tr('vuoto', 'empty') + '</span>';
      $('storyConsole').innerHTML = escapeHtml(state.out) + (state.halted ? '' : '<span class="cur"></span>');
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
    function update() {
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
    measure();
    renderStep(0);
    return { measure: measure, update: update };
  });

  /* ---------------- Flowchart drawn by TASM2 ---------------- */

  safe('flow', function () {
    var box = $('flowSvg');
    box.innerHTML = S.flow.svg;
    var svg = box.querySelector('svg');
    svg.removeAttribute('width'); svg.removeAttribute('height');
    svg.setAttribute('aria-hidden', 'true');
    var nodes = all('.fc-node', svg);
    var edges = all('.fc-edge', svg);
    var nowNode = $('flowNow');
    function nodeText(node) { return all('tspan', node).map(function (t) { return t.textContent; }).join(' · '); }
    var byIns = {};
    nodes.forEach(function (node) {
      (node.getAttribute('data-ins') || '').split(',').forEach(function (n) { if (n) { byIns[n] = node; } });
    });
    var terminals = all('.fc-terminal', svg);
    var endNode = terminals[terminals.length - 1];
    var startNode = terminals[0];

    if (!reduceMotion) {
      box.classList.add('draw');
      edges.forEach(function (edge, i) {
        var len = 600;
        try { len = Math.ceil(edge.getTotalLength()) + 2; } catch (e) {}
        edge.style.setProperty('--len', len);
        edge.style.setProperty('--d', (i * 0.09).toFixed(2) + 's');
      });
      nodes.forEach(function (node, i) { node.style.setProperty('--d', (0.1 + i * 0.09).toFixed(2) + 's'); });
      all('.fc-label, .fc-dot', svg).forEach(function (n) { n.style.setProperty('--d', '0.8s'); });
    }

    var states = S.states;
    var step = -1;
    var hold = 0;
    function highlight(node) {
      nodes.forEach(function (n) { n.classList.remove('now'); });
      if (node) { node.classList.add('now', 'seen'); nowNode.textContent = nodeText(node); }
    }
    function tick() {
      if (hold > 0) { hold--; return; }
      step++;
      if (step > states.length - 1) {
        step = -1;
        nodes.forEach(function (n) { n.classList.remove('seen'); });
        highlight(startNode);
        hold = 1;
        return;
      }
      var s = states[step];
      if (s.halted) { highlight(endNode); hold = 3; return; }
      highlight(byIns[String(s.ins)]);
    }
    highlight(startNode);
    var player = null;
    once(box, function () {
      box.classList.add('drawn');
      if (!reduceMotion) { setTimeout(function () { player = Ticker(box, 850, tick); }, 1400); }
    }, '0px 0px -20% 0px');
  });

  /* ---------------- Phones fan out on scroll ---------------- */

  var phones = safe('phones', function () {
    var box = $('phones');
    var wide = window.matchMedia('(min-width: 961px)');
    if (reduceMotion) { return null; }
    return {
      update: function () {
        if (!wide.matches) { box.style.removeProperty('--fan'); return; }
        var rect = box.getBoundingClientRect();
        var p = clamp((window.innerHeight - rect.top) / (window.innerHeight * 0.75), 0, 1);
        box.style.setProperty('--fan', (1 - (1 - Math.pow(1 - p, 2))).toFixed(3));
      }
    };
  });

  /* ---------------- Terminals that type themselves ---------------- */

  safe('typed', function () {
    if (reduceMotion) { return; }
    all('[data-typed]').forEach(function (pre) {
      var chars = [];
      (function wrap(node) {
        Array.prototype.slice.call(node.childNodes).forEach(function (child) {
          if (child.nodeType === 3) {
            var frag = document.createDocumentFragment();
            child.textContent.split('').forEach(function (c) {
              if (c === '\n') { frag.appendChild(document.createTextNode(c)); return; }
              var span = document.createElement('span');
              span.className = 'tc';
              span.textContent = c;
              frag.appendChild(span);
              chars.push(span);
            });
            node.replaceChild(frag, child);
          } else if (child.nodeType === 1) { wrap(child); }
        });
      })(pre);
      once(pre, function () {
        var i = 0;
        (function next() {
          var n = i < 22 ? 1 : 3;
          for (var k = 0; k < n && i < chars.length; k++) { chars[i++].classList.add('v'); }
          if (i < chars.length) { setTimeout(next, i < 22 ? 45 : 12); }
        })();
      });
    });
  });

  /* ---------------- Pointer glow on cards ---------------- */

  safe('glow', function () {
    if (!finePointer) { return; }
    all('[data-glow]').forEach(function (card) {
      card.addEventListener('pointermove', function (event) {
        var rect = card.getBoundingClientRect();
        card.style.setProperty('--mx', (event.clientX - rect.left) + 'px');
        card.style.setProperty('--my', (event.clientY - rect.top) + 'px');
      });
    });
  });

  /* ---------------- Scroll loop ---------------- */

  var ticking = false;
  function update() {
    ticking = false;
    if (navParts) { safe('nav update', navParts.update); }
    if (stack) { safe('stack update', stack.update); }
    if (demoParts) { safe('demo update', demoParts.update); }
    if (phones) { safe('phones update', phones.update); }
    if (ticker) { ticker.scroll(); }
  }
  function requestUpdate() {
    if (!ticking) { ticking = true; requestAnimationFrame(update); }
  }
  function measureAll() {
    if (navParts) { navParts.measure(); }
    if (demoParts) { demoParts.measure(); }
    requestUpdate();
  }
  window.addEventListener('scroll', requestUpdate, { passive: true });
  window.addEventListener('resize', measureAll);
  window.addEventListener('load', measureAll);
  if (document.fonts && document.fonts.ready) { document.fonts.ready.then(measureAll); }
  measureAll();
  update();

  /* ---------------- Download for this device ---------------- */

  safe('download', function () {
    var RELEASE = 'https://github.com/Davisco8967/tasm2/releases/latest/download/';
    var TARGETS = {
      windows: { title: tr('TASM2 IDE per Windows', 'TASM2 IDE for Windows'), text: tr('Per Windows 10 e 11. Estrai lo zip e avvia TASM2_IDE.exe.', 'For Windows 10 and 11. Extract the zip and start TASM2_IDE.exe.'), href: RELEASE + 'TASM2-IDE-windows-x64.zip', label: tr('Scarica per Windows', 'Download for Windows') },
      mac: { title: tr('TASM2 IDE per macOS', 'TASM2 IDE for macOS'), text: tr('App universale per Mac con processore Intel o Apple Silicon.', 'Universal app for Macs with an Intel or Apple Silicon processor.'), href: RELEASE + 'TASM2-IDE-macos-universal.zip', label: tr('Scarica per macOS', 'Download for macOS') },
      linux: { title: tr('TASM2 IDE per Linux', 'TASM2 IDE for Linux'), text: tr('AppImage a 64 bit: rendilo eseguibile e aprilo.', '64-bit AppImage: make it executable and open it.'), href: RELEASE + 'TASM2-IDE-linux-x86_64.AppImage', label: tr('Scarica per Linux', 'Download for Linux') },
      web: { title: 'TASM2 Web', text: tr('Su telefono, tablet e Chromebook TASM2 si usa nel browser, senza installare nulla.', 'On phones, tablets and Chromebooks TASM2 runs in the browser, with nothing to install.'), href: APP, label: tr('Apri TASM2 Web', 'Open TASM2 Web') }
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
        $('heroDownload').href = APP;
        $('heroDownloadIcon').remove();
        $('dlMainIcon').remove();
        $('heroSecondary').href = '#scarica';
        $('heroSecondary').textContent = tr('Versioni per computer', 'Desktop versions');
      }
      $('heroDownloadLabel').textContent = target.label;
    } else {
      $('dlMainLabel').textContent = tr('Tutti i download', 'All downloads');
    }
  });
})();
