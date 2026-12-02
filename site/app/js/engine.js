/* TASM2 engine bridge: wraps the WebAssembly build of the C++ engine
   (engine/tasm2-engine.js, from src/web/EngineApi.cpp) in a small JS API. */
(function (global) {
  'use strict';

  function wrap(module) {
    function call(name, text) {
      var fn = module['_' + name];
      var pointer = 0;
      var result;
      if (text === undefined) {
        result = fn();
      } else {
        var size = module.lengthBytesUTF8(text) + 1;
        pointer = module._malloc(size);
        module.stringToUTF8(text, pointer, size);
        result = fn(pointer);
        module._free(pointer);
      }
      return module.UTF8ToString(result);
    }
    function json(name, text) {
      return JSON.parse(call(name, text));
    }
    return {
      version: call('tasm2_version'),
      check: function (source) { return json('tasm2_check', source).errors; },
      load: function (source) { return json('tasm2_load', source); },
      state: function () { return json('tasm2_state'); },
      step: function () { return json('tasm2_step'); },
      back: function () { return json('tasm2_back'); },
      reset: function () { return json('tasm2_reset'); },
      run: function (maxSteps) { return JSON.parse(module.UTF8ToString(module._tasm2_run(maxSteps || 0))); },
      runToLine: function (line, maxSteps) {
        return JSON.parse(module.UTF8ToString(module._tasm2_run_to_line(line, maxSteps || 0)));
      },
      input: function (text) { return json('tasm2_input', text); },
      doc: function (word) { return json('tasm2_doc', word); },
      flow: function (source, flags) {
        var size = module.lengthBytesUTF8(source) + 1;
        var pointer = module._malloc(size);
        module.stringToUTF8(source, pointer, size);
        var result = module.UTF8ToString(module._tasm2_flow(pointer, flags || 0));
        module._free(pointer);
        return JSON.parse(result);
      },
      opcodes: function () { return json('tasm2_opcodes'); },
      mnemonics: function () { return json('tasm2_mnemonics'); },
      examples: function () { return json('tasm2_examples'); }
    };
  }

  var pending = null;
  global.Tasm2Engine = {
    load: function () {
      if (pending === null) {
        pending = global.createTasm2Engine().then(wrap);
      }
      return pending;
    }
  };
})(typeof window !== 'undefined' ? window : globalThis);
