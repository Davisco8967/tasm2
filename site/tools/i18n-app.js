#!/usr/bin/env node
/* The English texts of TASM2 Web (app/js/lang-en.js), keyed by the Italian ones.

     node tools/i18n-app.js                check: how many texts still have no English
     node tools/i18n-app.js missing        numbered list of the Italian texts without English
     node tools/i18n-app.js merge FILE     add the translations of FILE (same numbers, "### n" + text;
                                           "=" keeps the Italian text)

   The texts are: the first argument of every T('...') in app/js, the fixed
   texts of app/index.html and the comments of the code listings in the guide.
   What the engine writes (errors, instruction notes, examples) is not here:
   it stays in Italian. */
'use strict';
var fs = require('fs');
var path = require('path');
var vm = require('vm');

var root = path.join(__dirname, '..');
var DICT = path.join(root, 'app/js/lang-en.js');
var SOURCES = fs.readdirSync(path.join(root, 'app/js')).filter(function (f) { return /\.js$/.test(f) && f !== 'lang-en.js'; })
  .map(function (f) { return 'app/js/' + f; });

function load(files) {
  var sb = { console: console };
  sb.self = sb; sb.window = sb;
  sb.document = { documentElement: { getAttribute: function () { return 'it'; } } };
  vm.createContext(sb);
  files.forEach(function (f) { vm.runInContext(fs.readFileSync(path.join(root, f), 'utf8'), sb, { filename: f }); });
  return sb;
}

function dict() { return (load(['app/js/lang-en.js']).Tasm2I18n || {}).EN || {}; }

function keys() {
  var out = [];
  var add = function (s) { if (s && /[A-Za-zÀ-ÿ]{2,}/.test(s) && out.indexOf(s) < 0) { out.push(s); } };
  SOURCES.forEach(function (f) {
    var src = fs.readFileSync(path.join(root, f), 'utf8');
    var re = /\bT\(\s*('(?:[^'\\\n]|\\.)*'|"(?:[^"\\\n]|\\.)*")/g, m;
    while ((m = re.exec(src))) { add(Function('return ' + m[1])()); }
  });
  // fixed texts of the app page (translated at start by Tasm2I18n.translatePage)
  var page = fs.readFileSync(path.join(root, 'app/index.html'), 'utf8').replace(/<(script|style)\b[\s\S]*?<\/\1>/g, '')
    .replace(/<([a-z]+)\b[^>]*translate="no"[^>]*>[\s\S]*?<\/\1>/g, '');
  var dec = function (s) { return s.replace(/&amp;/g, '&').replace(/&lt;/g, '<').replace(/&gt;/g, '>').replace(/&quot;/g, '"').replace(/&#39;/g, "'"); };
  var m;
  var reText = />([^<>]+)</g;
  while ((m = reText.exec(page))) { add(dec(m[1]).trim()); }
  var reAttr = /\s(?:title|aria-label|placeholder|alt)="([^"]+)"/g;
  while ((m = reAttr.exec(page))) { add(dec(m[1]).trim()); }
  var meta = /<meta name="description" content="([^"]+)"/.exec(page);
  if (meta) { add(dec(meta[1])); }
  // comments of the code listings in the guide
  var sb = load(['app/js/i18n.js', 'app/js/guide.js']);
  var I = sb.Tasm2I18n, G = sb.Tasm2Guide;
  [G.template, G.macroExample, G.dosExample, G.procedureExample].concat(G.dataTypes.map(function (t) { return t[2]; })).forEach(function (code) {
    code.split('\n').forEach(function (line) {
      var k = I.commentAt(line);
      if (k >= 0) { add(line.slice(k + 1).trim()); }
    });
  });
  return out;
}

function missing() { var d = dict(); return keys().filter(function (k) { return !Object.prototype.hasOwnProperty.call(d, k); }); }

function write(d) {
  var body = Object.keys(d).map(function (k) { return '    ' + JSON.stringify(k) + ': ' + JSON.stringify(d[k]); }).join(',\n');
  fs.writeFileSync(DICT, '/* English texts of TASM2 Web, keyed by the Italian ones (see i18n.js).\n' +
    '   Written by site/tools/i18n-app.js: run "node site/tools/i18n-app.js missing" to see what is left. */\n' +
    '(function (root) {\n  \'use strict\';\n  var I = root.Tasm2I18n = root.Tasm2I18n || {};\n  I.EN = {\n' + body + '\n  };\n' +
    '}(typeof self !== \'undefined\' ? self : this));\n');
}

var cmd = process.argv[2];
if (!fs.existsSync(DICT)) { write({}); }
if (cmd === 'missing') {
  missing().forEach(function (k, i) { console.log('### ' + (i + 1) + '\n' + k); });
} else if (cmd === 'merge') {
  var list = missing();
  var parts = fs.readFileSync(process.argv[3], 'utf8').split(/^### (\d+)\n/m);
  var d = dict();
  var n = 0;
  for (var i = 1; i < parts.length; i += 2) {
    var k = list[+parts[i] - 1];
    var v = parts[i + 1].replace(/\s+$/, '');
    if (k === undefined) { console.error('no text number ' + parts[i]); continue; }
    // spaces at the ends of the Italian text stay where they are
    d[k] = v === '=' ? k : k.match(/^\s*/)[0] + v.trim() + k.match(/\s*$/)[0];
    n++;
  }
  write(d);
  console.log('merged ' + n + ' of ' + list.length + '; still missing ' + missing().length);
} else {
  var left = missing();
  console.log(keys().length + ' texts, ' + left.length + ' without English');
  process.exit(left.length ? 1 : 0);
}
