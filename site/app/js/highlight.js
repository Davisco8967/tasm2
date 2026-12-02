/* Syntax highlighting for 8086 assembly, line by line.
   The list of mnemonics comes from the engine (Tasm2Highlight.setMnemonics). */
(function (global) {
  'use strict';

  var REGISTERS = toSet('AX BX CX DX AH AL BH BL CH CL DH DL SI DI BP SP CS DS ES SS IP');
  var DIRECTIVES = toSet(
    '.MODEL .STACK .DATA .CODE .STARTUP .EXIT .8086 .186 .286 DB DW DD DUP EQU PROC ENDP END OFFSET PTR BYTE WORD DWORD ' +
    'MACRO ENDM SMALL TINY MEDIUM COMPACT LARGE HUGE DATASEG CODESEG STARTUPCODE EXITCODE IDEAL MASM MODEL STACK ' +
    'NEAR FAR SEG @DATA @CODE REP REPE REPZ REPNE REPNZ LOCAL'
  );
  var mnemonics = toSet('MOV ADD SUB INT');

  function toSet(text) {
    var set = Object.create(null);
    text.split(/\s+/).forEach(function (word) { if (word) { set[word] = true; } });
    return set;
  }

  function escapeHtml(text) {
    return text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
  }

  function isWordChar(ch) {
    return /[A-Za-z0-9_.@?$]/.test(ch);
  }

  function classifyWord(word, isFirst, nextChar) {
    var upper = word.toUpperCase();
    if (/^[0-9]/.test(word)) {
      if (/^[0-9][0-9A-F]*H$/.test(upper) || /^[01]+B$/.test(upper) || /^[0-9]+D?$/.test(upper)) {
        return 'num';
      }
      return 'bad';
    }
    if (REGISTERS[upper]) { return 'reg'; }
    if (mnemonics[upper]) { return 'op'; }
    if (DIRECTIVES[upper]) { return 'dir'; }
    if (isFirst && nextChar === ':') { return 'label'; }
    return 'id';
  }

  // Splits one line into tokens: {type, text}.
  function tokenize(line) {
    var tokens = [];
    var index = 0;
    var first = true;
    while (index < line.length) {
      var ch = line[index];
      if (ch === ';') {
        tokens.push({ type: 'com', text: line.slice(index) });
        break;
      }
      if (ch === "'" || ch === '"') {
        var end = line.indexOf(ch, index + 1);
        end = end === -1 ? line.length : end + 1;
        tokens.push({ type: 'str', text: line.slice(index, end) });
        index = end;
        first = false;
        continue;
      }
      if (isWordChar(ch)) {
        var start = index;
        while (index < line.length && isWordChar(line[index])) { index++; }
        var word = line.slice(start, index);
        var type = classifyWord(word, first, line[index]);
        tokens.push({ type: type, text: word });
        first = false;
        continue;
      }
      tokens.push({ type: 'p', text: ch });
      index++;
    }
    return tokens;
  }

  function lineToHtml(line) {
    var html = '';
    var tokens = tokenize(line);
    for (var index = 0; index < tokens.length; index++) {
      var token = tokens[index];
      var text = escapeHtml(token.text);
      if (token.type === 'p' || token.type === 'id') {
        html += text;
      } else {
        html += '<span class="t-' + token.type + '">' + text + '</span>';
      }
    }
    return html;
  }

  // The word under the caret, using the same characters as the desktop IDE.
  function wordAt(line, column) {
    var start = column;
    var end = column;
    while (start > 0 && /[A-Za-z0-9_.@]/.test(line[start - 1])) { start--; }
    while (end < line.length && /[A-Za-z0-9_.@]/.test(line[end])) { end++; }
    return { word: line.slice(start, end), start: start, end: end };
  }

  global.Tasm2Highlight = {
    setMnemonics: function (list) { mnemonics = toSet(list.join(' ')); },
    isMnemonic: function (word) { return !!mnemonics[word.toUpperCase()]; },
    isRegister: function (word) { return !!REGISTERS[word.toUpperCase()]; },
    registers: Object.keys(REGISTERS),
    directives: Object.keys(DIRECTIVES),
    mnemonicList: function () { return Object.keys(mnemonics); },
    tokenize: tokenize,
    lineToHtml: lineToHtml,
    escapeHtml: escapeHtml,
    wordAt: wordAt
  };
})(window);
