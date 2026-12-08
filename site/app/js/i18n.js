/* Languages of TASM2 Web. The interface is written in Italian; the English
   texts are in lang-en.js (Tasm2I18n.EN), keyed by the Italian text. The
   language is the page's: <html lang="en"> gives English (the head of
   index.html sets it from ?lang=, the saved choice or the browser).
   What the engine writes (errors, the guide of each instruction, the
   examples, the flowchart) stays in Italian.

   T('Riga {0}', n)        the text in the page language, with {0}, {1}... filled in
   Texts missing from EN stay in Italian: site/tools/i18n-app.js lists them. */
(function (global) {
  'use strict';
  var I = global.Tasm2I18n = global.Tasm2I18n || {};
  var doc = global.document;
  var lang = doc && /^en/i.test(doc.documentElement.getAttribute('lang') || '') ? 'en' : 'it';
  var has = Object.prototype.hasOwnProperty;

  I.lang = lang;

  function fill(s, args) {
    for (var i = 1; i < args.length; i++) { s = s.split('{' + (i - 1) + '}').join(String(args[i])); }
    return s;
  }

  I.T = function (s) {
    var d = I.EN;
    var out = lang === 'en' && d && has.call(d, s) ? d[s] : s;
    return arguments.length > 1 ? fill(out, arguments) : out;
  };

  // Comments of an Assembly listing: the text after ; on each line (outside
  // quotes), when it is known.
  I.code = function (src) {
    if (lang !== 'en' || !I.EN || !src) { return src; }
    return src.split('\n').map(function (line) {
      var k = I.commentAt(line);
      if (k < 0) { return line; }
      var text = line.slice(k + 1).trim();
      return text && has.call(I.EN, text) ? line.slice(0, k + 1) + ' ' + I.EN[text] : line;
    }).join('\n');
  };
  I.commentAt = function (line) {
    var quote = '';
    for (var i = 0; i < line.length; i++) {
      var c = line.charAt(i);
      if (quote) { if (c === quote) { quote = ''; } } else if (c === '\'' || c === '"') { quote = c; } else if (c === ';') { return i; }
    }
    return -1;
  };

  // The fixed texts of the page (text between tags, title, aria-label,
  // placeholder, alt), written in Italian like the code.
  var ATTRS = ['title', 'aria-label', 'placeholder', 'alt'];
  I.translatePage = function (node) {
    if (lang !== 'en' || !I.EN || !doc) { return; }
    var d = I.EN;
    var tr = function (s) {
      var t = s.trim();
      return t && has.call(d, t) ? s.replace(t, d[t]) : s;
    };
    var walk = doc.createTreeWalker(node || doc.body, 4, null);
    var n;
    while ((n = walk.nextNode())) {
      var p = n.parentNode && n.parentNode.nodeName;
      if (p !== 'SCRIPT' && p !== 'STYLE' && p !== 'TEXTAREA' && !(n.parentNode.closest && n.parentNode.closest('[translate="no"]'))) { n.nodeValue = tr(n.nodeValue); }
    }
    Array.prototype.forEach.call((node || doc).querySelectorAll('[title], [aria-label], [placeholder], [alt]'), function (el) {
      ATTRS.forEach(function (a) { if (el.hasAttribute(a)) { el.setAttribute(a, tr(el.getAttribute(a))); } });
    });
    var meta = doc.querySelector('meta[name="description"]');
    if (meta) { meta.setAttribute('content', tr(meta.getAttribute('content'))); }
  };
})(typeof window !== 'undefined' ? window : this);
