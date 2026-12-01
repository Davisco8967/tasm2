// Checks that the WebAssembly engine used by TASM2 Web gives the same output
// as the CLI on every example (examples/*.expected, input from *.input).
// Usage: node site/tools/test-engine.js
const path = require('path');
const fs = require('fs');
const root = path.join(__dirname, '..', '..');
globalThis.createTasm2Engine = require(path.join(root, 'site/app/engine/tasm2-engine.js'));
require(path.join(root, 'site/app/js/engine.js'));

Tasm2Engine.load().then((engine) => {
  let failures = 0;
  const examples = engine.examples();
  if (examples.length < 10) { throw new Error('esempi incorporati mancanti'); }
  examples.forEach((example) => {
    const base = path.join(root, 'examples', example.file.replace(/\.asm$/, ''));
    const loaded = engine.load(example.source);
    if (!loaded.ok) { console.error('FAIL ' + example.file + ': ' + JSON.stringify(loaded.errors)); failures++; return; }
    const input = fs.existsSync(base + '.input') ? fs.readFileSync(base + '.input', 'utf8').split('\n') : [];
    let state = engine.run(0);
    while (state.waiting) {
      state = engine.input((input.shift() || '').replace(/\r$/, ''));
      if (!state.halted) { state = engine.run(0); }
    }
    const actual = state.output.replace(/\r/g, '').trim();
    const expectedFile = base + '.expected';
    if (!state.halted) { console.error('FAIL ' + example.file + ': non termina'); failures++; return; }
    if (fs.existsSync(expectedFile)) {
      const expected = fs.readFileSync(expectedFile, 'utf8').replace(/\r/g, '').trim();
      if (actual !== expected) {
        console.error('FAIL ' + example.file + '\n--- atteso ---\n' + expected + '\n--- ottenuto ---\n' + actual);
        failures++;
        return;
      }
    }
    console.log('ok   ' + example.file + ' (' + state.steps + ' istruzioni)');
  });
  const bom = engine.check('﻿.MODEL SMALL\n.CODE\ninizio:\n    mov ah, 4Ch\n    int 21h\nEND inizio\n');
  if (bom.length) { console.error('FAIL BOM: ' + JSON.stringify(bom)); failures++; }
  if (failures) { process.exit(1); }
  console.log('Motore web: tutti gli esempi danno lo stesso output della CLI.');
});
