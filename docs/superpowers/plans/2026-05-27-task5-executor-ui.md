# Task 5 — UI Esecutore, Controlli e Impostazioni — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Sostituire il placeholder della Schermata Esecutore con una UI completa che collega il motore di Task 4 ai controlli di riproduzione, alla visualizzazione dello stato macchina e a due impostazioni live (codifica valori, velocità auto-play).

**Architecture:** Tutto lo stato di esecuzione (`ExecutionContext`) e le impostazioni vivono in `AppState`, già passato per riferimento a menu, schermate e shortcut. Un nuovo modulo puro `ValueFormat` (senza ImGui) gestisce la formattazione dei valori e il calcolo del numero di step dell'auto-play, ed è coperto da unit test. La schermata, i controlli, il menu impostazioni e le scorciatoie leggono/scrivono `AppState`.

**Tech Stack:** C++11, ImGui (immediate mode), GLFW/OpenGL, CMake (MinGW Makefiles), test con `<cassert>` nel target `tasm2_tests`.

**Vincoli di stile (tassativi):** nessun commento nel codice (test inclusi); vietato l'operatore ternario (sempre `if`/`else`); identificatori in inglese, stringhe in italiano; nomi estesi; un solo scopo per file, divisione `.h`/`.cpp`.

**Comandi build/test (dalla root `C:/Users/earld/Documents/TASM2_IDE`):**
- Riconfigura (necessario quando si aggiungono file o si modifica `CMakeLists.txt`): `cmake -S . -B build -G "MinGW Makefiles"`
- Build test: `cmake --build build --target tasm2_tests`
- Esegui test: `./build/tasm2_tests.exe`
- Build app: `cmake --build build --target TASM2_IDE`
- Esegui app: `./build/TASM2_IDE.exe`

---

## File Structure

- `src/ui/ValueFormat.h` (NUOVO) — enum `ValueEncoding`; dichiarazioni delle funzioni pure di formato e di `autoPlayStepCount`. Nessun include ImGui.
- `src/ui/ValueFormat.cpp` (NUOVO) — implementazione pura.
- `src/app/AppState.h` (MODIFICA) — include `ValueFormat.h` ed `executor/Executor.h`; nuovi campi.
- `src/app/AppState.cpp` (MODIFICA) — init nuovi campi.
- `src/ui/IdeScreen.cpp` (MODIFICA) — ESEGUI esegue parse fresco e imposta `executorNeedsInit`.
- `src/ui/ExecutorScreen.cpp` (MODIFICA) — riscrittura completa: init on-entry, vista errori, layout tre-regioni, evidenziazione, stack visivo, controlli, auto-play.
- `src/ui/MenuBar.cpp` (MODIFICA) — controlli "Impostazioni" inline.
- `src/ui/Shortcuts.cpp` (MODIFICA) — frecce/spazio sulla schermata esecutore.
- `CMakeLists.txt` (MODIFICA) — aggiunge `src/ui/ValueFormat.cpp` al target `tasm2_tests`.
- `tests/test_logic.cpp` (MODIFICA) — test di `ValueFormat`, `autoPlayStepCount`, e default dei nuovi campi di `AppState`.

`ExecutorScreen.h` resta invariato (namespace con `void render(AppState&)`).

---

## Task 1: Modulo ValueFormat — formattazione valori (TDD)

**Files:**
- Create: `src/ui/ValueFormat.h`
- Create: `src/ui/ValueFormat.cpp`
- Modify: `CMakeLists.txt:34-48` (target `tasm2_tests`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare l'header `src/ui/ValueFormat.h`**

```cpp
#ifndef VALUE_FORMAT_H
#define VALUE_FORMAT_H

#include <cstdint>
#include <string>

enum ValueEncoding {
    ENC_HEX,
    ENC_DEC,
    ENC_BIN,
    ENC_TEXT
};

namespace ValueFormat {
    std::string formatByte(uint8_t value, ValueEncoding encoding);
    std::string formatWord(uint16_t value, ValueEncoding encoding);
    std::string formatRegisterByte(uint8_t value, ValueEncoding encoding);
    std::string formatRegisterWord(uint16_t value, ValueEncoding encoding);
    int autoPlayStepCount(float& accumulator, float deltaTime, float speed);
}

#endif
```

- [ ] **Step 2: Aggiungere `src/ui/ValueFormat.cpp` al target test in `CMakeLists.txt`**

Nella lista sorgenti di `add_executable(tasm2_tests ...)` aggiungere la riga `src/ui/ValueFormat.cpp` subito dopo `tests/test_logic.cpp`:

```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/ui/ValueFormat.cpp
    src/app/AppState.cpp
    src/filesystem/FileManager.cpp
    src/app/Actions.cpp
    src/parser/Tokens.cpp
    src/parser/Parser.cpp
    src/docs/Documentation.cpp
    src/intellisense/Intellisense.cpp
    src/executor/Registers.cpp
    src/executor/Memory.cpp
    src/executor/Operands.cpp
    src/executor/Flags.cpp
    src/executor/Executor.cpp
)
```

- [ ] **Step 3: Scrivere i test che falliscono in `tests/test_logic.cpp`**

Aggiungere `#include "ui/ValueFormat.h"` nel blocco di include in cima al file (dopo `#include "executor/Executor.h"`), poi aggiungere queste funzioni di test prima di `int main()`:

```cpp
void test_valueformat_byte_hex() {
    assert(ValueFormat::formatByte(0x0A, ENC_HEX) == "0Ah");
    assert(ValueFormat::formatByte(0xFF, ENC_HEX) == "FFh");
}

void test_valueformat_word_hex() {
    assert(ValueFormat::formatWord(0x1234, ENC_HEX) == "1234h");
    assert(ValueFormat::formatWord(0x0000, ENC_HEX) == "0000h");
}

void test_valueformat_decimal() {
    assert(ValueFormat::formatByte(10, ENC_DEC) == "10");
    assert(ValueFormat::formatWord(4660, ENC_DEC) == "4660");
}

void test_valueformat_binary() {
    assert(ValueFormat::formatByte(0x0A, ENC_BIN) == "00001010b");
    assert(ValueFormat::formatWord(0x0001, ENC_BIN) == "0000000000000001b");
}

void test_valueformat_text_printable() {
    assert(ValueFormat::formatByte((uint8_t)'A', ENC_TEXT) == "A");
}

void test_valueformat_text_nonprintable() {
    assert(ValueFormat::formatByte(0x0A, ENC_TEXT) == ".");
}

void test_valueformat_text_word_memory_order() {
    uint16_t value = (uint16_t)('B' << 8 | 'A');
    assert(ValueFormat::formatWord(value, ENC_TEXT) == "AB");
}

void test_valueformat_register_text_falls_back_to_hex() {
    assert(ValueFormat::formatRegisterWord(0x1234, ENC_TEXT) == "1234h");
    assert(ValueFormat::formatRegisterByte(0x0A, ENC_TEXT) == "0Ah");
    assert(ValueFormat::formatRegisterWord(4660, ENC_DEC) == "4660");
}
```

Registrare le chiamate in `main()` (subito dopo `test_appScreen_hasExecutor();`):

```cpp
    test_valueformat_byte_hex();
    test_valueformat_word_hex();
    test_valueformat_decimal();
    test_valueformat_binary();
    test_valueformat_text_printable();
    test_valueformat_text_nonprintable();
    test_valueformat_text_word_memory_order();
    test_valueformat_register_text_falls_back_to_hex();
```

- [ ] **Step 4: Riconfigurare e verificare che la build fallisca (linker: ValueFormat non definito)**

Run: `cmake -S . -B build -G "MinGW Makefiles" && cmake --build build --target tasm2_tests`
Expected: errore di link/compilazione perché `src/ui/ValueFormat.cpp` non esiste ancora (o funzioni non definite).

- [ ] **Step 5: Implementare `src/ui/ValueFormat.cpp` (solo le funzioni di formato; `autoPlayStepCount` nel Task 2)**

```cpp
#include "ui/ValueFormat.h"
#include <cstdio>

namespace {
    char asciiChar(uint8_t value) {
        if (value >= 0x20 && value <= 0x7E) {
            return (char)value;
        }
        return '.';
    }

    std::string binaryString(unsigned int value, int bits) {
        std::string result;
        int bit = bits - 1;
        while (bit >= 0) {
            if (((value >> bit) & 1u) == 1u) {
                result.push_back('1');
            }
            else {
                result.push_back('0');
            }
            bit = bit - 1;
        }
        result.push_back('b');
        return result;
    }
}

std::string ValueFormat::formatByte(uint8_t value, ValueEncoding encoding) {
    if (encoding == ENC_HEX) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "%02Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC) {
        return std::to_string((unsigned int)value);
    }
    if (encoding == ENC_BIN) {
        return binaryString(value, 8);
    }
    std::string text;
    text.push_back(asciiChar(value));
    return text;
}

std::string ValueFormat::formatWord(uint16_t value, ValueEncoding encoding) {
    if (encoding == ENC_HEX) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), "%04Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC) {
        return std::to_string((unsigned int)value);
    }
    if (encoding == ENC_BIN) {
        return binaryString(value, 16);
    }
    std::string text;
    text.push_back(asciiChar((uint8_t)(value & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 8) & 0xFF)));
    return text;
}

std::string ValueFormat::formatRegisterByte(uint8_t value, ValueEncoding encoding) {
    ValueEncoding effective = encoding;
    if (effective == ENC_TEXT) {
        effective = ENC_HEX;
    }
    return formatByte(value, effective);
}

std::string ValueFormat::formatRegisterWord(uint16_t value, ValueEncoding encoding) {
    ValueEncoding effective = encoding;
    if (effective == ENC_TEXT) {
        effective = ENC_HEX;
    }
    return formatWord(value, effective);
}
```

(Nota: `autoPlayStepCount` è dichiarata nell'header ma non è ancora referenziata da alcun test, quindi una dichiarazione senza definizione non causa errori di link in questo Task; la sua implementazione e i suoi test arrivano nel Task 2.)

- [ ] **Step 6: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `All tests passed.` (le funzioni di formato sono definite; `autoPlayStepCount` non è ancora referenziata).

- [ ] **Step 7: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/ValueFormat.h src/ui/ValueFormat.cpp CMakeLists.txt tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo ValueFormat (formattazione hex/dec/bin/testo)"
```

---

## Task 2: Timing auto-play — `autoPlayStepCount` (TDD)

`autoPlayStepCount` è dichiarata nell'header (Task 1) ma non ancora definita. Qui si scrivono prima i test (che provocano un errore di link), poi l'implementazione.

**Files:**
- Modify: `src/ui/ValueFormat.cpp` (aggiunge `autoPlayStepCount`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Aggiungere `#include <cmath>` in cima a `tests/test_logic.cpp`**

Aggiungere dopo `#include <cstdio>`:

```cpp
#include <cmath>
```

- [ ] **Step 2: Scrivere i test in `tests/test_logic.cpp`**

Aggiungere prima di `int main()`:

```cpp
void test_autoplay_one_step_at_one_ips() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 1.0f);
    assert(steps == 1);
    assert(std::fabs(accumulator) < 0.001f);
}

void test_autoplay_two_steps_at_two_ips() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 2.0f);
    assert(steps == 2);
}

void test_autoplay_accumulates_below_threshold() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 0);
    assert(std::fabs(accumulator - 0.4f) < 0.001f);
    steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 0);
    assert(std::fabs(accumulator - 0.8f) < 0.001f);
    steps = ValueFormat::autoPlayStepCount(accumulator, 0.4f, 1.0f);
    assert(steps == 1);
    assert(std::fabs(accumulator - 0.2f) < 0.001f);
}

void test_autoplay_zero_speed_no_steps() {
    float accumulator = 0.0f;
    int steps = ValueFormat::autoPlayStepCount(accumulator, 1.0f, 0.0f);
    assert(steps == 0);
}
```

Registrare in `main()` (dopo `test_valueformat_register_text_falls_back_to_hex();`):

```cpp
    test_autoplay_one_step_at_one_ips();
    test_autoplay_two_steps_at_two_ips();
    test_autoplay_accumulates_below_threshold();
    test_autoplay_zero_speed_no_steps();
```

- [ ] **Step 3: Build e verifica fallimento (link)**

Run: `cmake --build build --target tasm2_tests`
Expected: errore di link `undefined reference to ValueFormat::autoPlayStepCount` (i test ora la referenziano).

- [ ] **Step 4: Implementare `autoPlayStepCount` in `src/ui/ValueFormat.cpp`**

Aggiungere in fondo al file:

```cpp
int ValueFormat::autoPlayStepCount(float& accumulator, float deltaTime, float speed) {
    if (speed <= 0.0f) {
        return 0;
    }
    accumulator = accumulator + deltaTime;
    float interval = 1.0f / speed;
    int steps = 0;
    while (accumulator >= interval) {
        accumulator = accumulator - interval;
        steps = steps + 1;
    }
    return steps;
}
```

- [ ] **Step 5: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/ValueFormat.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: autoPlayStepCount (timing riproduzione automatica)"
```

---

## Task 3: Estendere `AppState` con stato di esecuzione e impostazioni

**Files:**
- Modify: `src/app/AppState.h`
- Modify: `src/app/AppState.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Aggiornare il test dei default in `tests/test_logic.cpp`**

In `test_initAppState_defaults()`, aggiungere queste asserzioni prima della chiusura `}`:

```cpp
    assert(state.encoding == ENC_HEX);
    assert(state.autoPlaySpeed == 2.0f);
    assert(state.isPlaying == false);
    assert(state.playAccumulator == 0.0f);
    assert(state.executorNeedsInit == false);
    assert(state.execCtx.code.empty());
    assert(state.execCtx.history.empty());
```

- [ ] **Step 2: Build test e verifica fallimento**

Run: `cmake --build build --target tasm2_tests`
Expected: errore di compilazione (membri `encoding`, `autoPlaySpeed`, ecc. inesistenti in `AppState`).

- [ ] **Step 3: Aggiungere include e campi in `src/app/AppState.h`**

Aggiungere nel blocco include (dopo `#include "parser/ParseResult.h"`):

```cpp
#include "ui/ValueFormat.h"
#include "executor/Executor.h"
```

Aggiungere dentro `struct AppState`, dopo `bool editorNeedsParse;`:

```cpp
    ExecutionContext execCtx;
    ValueEncoding encoding;
    float autoPlaySpeed;
    bool isPlaying;
    float playAccumulator;
    bool executorNeedsInit;
```

- [ ] **Step 4: Inizializzare i campi in `src/app/AppState.cpp`**

Aggiungere in `initAppState`, dopo `state.editorNeedsParse = true;`:

```cpp
    state.execCtx.code.clear();
    state.execCtx.labels.clear();
    state.execCtx.history.clear();
    state.encoding = ENC_HEX;
    state.autoPlaySpeed = 2.0f;
    state.isPlaying = false;
    state.playAccumulator = 0.0f;
    state.executorNeedsInit = false;
```

- [ ] **Step 5: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/app/AppState.h src/app/AppState.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: stato esecutore e impostazioni in AppState"
```

---

## Task 4: Cablaggio ESEGUI → parse fresco + init richiesto

**Files:**
- Modify: `src/ui/IdeScreen.cpp:113-116`

- [ ] **Step 1: Sostituire il blocco del pulsante ESEGUI in `src/ui/IdeScreen.cpp`**

Sostituire:

```cpp
    if (ImGui::Button("ESEGUI", buttonSize)) {
        state.content = codeEditor.GetText();
        state.currentScreen = SCREEN_EXECUTOR;
    }
```

con:

```cpp
    if (ImGui::Button("ESEGUI", buttonSize)) {
        state.content = codeEditor.GetText();
        ParseResult runResult = Parser::parseSource(state.content);
        state.stackLines = runResult.stackLines;
        state.dataLines = runResult.dataLines;
        state.codeLines = runResult.codeLines;
        state.parseErrors = runResult.errors;
        state.executorNeedsInit = true;
        state.currentScreen = SCREEN_EXECUTOR;
    }
```

(`Parser.h` è già incluso a riga 2; `ParseResult` arriva tramite `AppState.h`/`Parser.h`.)

- [ ] **Step 2: Build app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compilazione senza errori.

- [ ] **Step 3: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/IdeScreen.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: ESEGUI esegue parse fresco e richiede init esecutore"
```

---

## Task 5: Riscrittura completa di `ExecutorScreen.cpp`

**Files:**
- Modify: `src/ui/ExecutorScreen.cpp` (riscrittura completa)

- [ ] **Step 1: Sostituire interamente il contenuto di `src/ui/ExecutorScreen.cpp`**

```cpp
#include "ui/ExecutorScreen.h"
#include "ui/ValueFormat.h"
#include "executor/Executor.h"
#include "parser/ParseResult.h"
#include <imgui/imgui.h>
#include <string>

static int lastHighlighted = -1;
static bool errorMode = false;

static std::string opcodeMnemonic(OpCode opcode) {
    if (opcode == OP_MOV) { return "MOV"; }
    if (opcode == OP_XCHG) { return "XCHG"; }
    if (opcode == OP_PUSH) { return "PUSH"; }
    if (opcode == OP_POP) { return "POP"; }
    if (opcode == OP_LEA) { return "LEA"; }
    if (opcode == OP_ADD) { return "ADD"; }
    if (opcode == OP_ADC) { return "ADC"; }
    if (opcode == OP_SUB) { return "SUB"; }
    if (opcode == OP_SBB) { return "SBB"; }
    if (opcode == OP_INC) { return "INC"; }
    if (opcode == OP_DEC) { return "DEC"; }
    if (opcode == OP_MUL) { return "MUL"; }
    if (opcode == OP_IMUL) { return "IMUL"; }
    if (opcode == OP_DIV) { return "DIV"; }
    if (opcode == OP_IDIV) { return "IDIV"; }
    if (opcode == OP_NEG) { return "NEG"; }
    if (opcode == OP_CMP) { return "CMP"; }
    if (opcode == OP_AND) { return "AND"; }
    if (opcode == OP_OR) { return "OR"; }
    if (opcode == OP_XOR) { return "XOR"; }
    if (opcode == OP_NOT) { return "NOT"; }
    if (opcode == OP_TEST) { return "TEST"; }
    if (opcode == OP_SHL) { return "SHL"; }
    if (opcode == OP_SHR) { return "SHR"; }
    if (opcode == OP_SAR) { return "SAR"; }
    if (opcode == OP_ROL) { return "ROL"; }
    if (opcode == OP_ROR) { return "ROR"; }
    if (opcode == OP_RCL) { return "RCL"; }
    if (opcode == OP_RCR) { return "RCR"; }
    if (opcode == OP_JMP) { return "JMP"; }
    if (opcode == OP_JE) { return "JE"; }
    if (opcode == OP_JNE) { return "JNE"; }
    if (opcode == OP_JZ) { return "JZ"; }
    if (opcode == OP_JNZ) { return "JNZ"; }
    if (opcode == OP_JG) { return "JG"; }
    if (opcode == OP_JGE) { return "JGE"; }
    if (opcode == OP_JL) { return "JL"; }
    if (opcode == OP_JLE) { return "JLE"; }
    if (opcode == OP_JA) { return "JA"; }
    if (opcode == OP_JAE) { return "JAE"; }
    if (opcode == OP_JB) { return "JB"; }
    if (opcode == OP_JBE) { return "JBE"; }
    if (opcode == OP_JC) { return "JC"; }
    if (opcode == OP_JNC) { return "JNC"; }
    if (opcode == OP_JO) { return "JO"; }
    if (opcode == OP_JNO) { return "JNO"; }
    if (opcode == OP_JS) { return "JS"; }
    if (opcode == OP_JNS) { return "JNS"; }
    if (opcode == OP_LOOP) { return "LOOP"; }
    if (opcode == OP_CALL) { return "CALL"; }
    if (opcode == OP_RET) { return "RET"; }
    if (opcode == OP_INT) { return "INT"; }
    if (opcode == OP_NOP) { return "NOP"; }
    if (opcode == OP_HLT) { return "HLT"; }
    return "";
}

static std::string instructionText(const CodeSegment& segment) {
    std::string text;
    if (segment.isLabel && segment.labelName.empty() == false) {
        text = segment.labelName + ":";
    }
    if (segment.opcode != OP_NONE) {
        if (text.empty() == false) {
            text = text + " ";
        }
        text = text + opcodeMnemonic(segment.opcode);
        if (segment.operand1.empty() == false) {
            text = text + " " + segment.operand1;
        }
        if (segment.operand2.empty() == false) {
            text = text + ", " + segment.operand2;
        }
    }
    if (segment.isComment && segment.commentText.empty() == false) {
        if (text.empty() == false) {
            text = text + "  ";
        }
        text = text + segment.commentText;
    }
    if (text.empty()) {
        text = " ";
    }
    return text;
}

static void renderRegisterRow(AppState& state, const char* name, uint16_t value) {
    uint8_t high = (uint8_t)((value >> 8) & 0xFF);
    uint8_t low = (uint8_t)(value & 0xFF);
    std::string full = ValueFormat::formatRegisterWord(value, state.encoding);
    std::string highText = ValueFormat::formatRegisterByte(high, state.encoding);
    std::string lowText = ValueFormat::formatRegisterByte(low, state.encoding);
    ImGui::Text("%s = %s    H=%s  L=%s", name, full.c_str(), highText.c_str(), lowText.c_str());
}

static void renderState(AppState& state) {
    const MachineState& machine = Executor::current(state.execCtx);

    ImGui::TextUnformatted("Registri");
    ImGui::Separator();
    renderRegisterRow(state, "AX", machine.ax);
    renderRegisterRow(state, "BX", machine.bx);
    renderRegisterRow(state, "CX", machine.cx);
    renderRegisterRow(state, "DX", machine.dx);

    ImGui::Spacing();
    ImGui::TextUnformatted("Stack");
    ImGui::Separator();
    int stackTop = (int)machine.stack.size();
    int stackPointer = (int)machine.sp;
    if (stackPointer >= stackTop) {
        ImGui::TextUnformatted("(stack vuoto)");
    }
    else {
        int offset = stackPointer;
        while (offset + 1 < stackTop) {
            uint16_t word = (uint16_t)((unsigned int)machine.stack[offset] | ((unsigned int)machine.stack[offset + 1] << 8));
            std::string value = ValueFormat::formatWord(word, state.encoding);
            if (offset == stackPointer) {
                ImGui::Text("SP -> [%04X] %s", offset, value.c_str());
            }
            else {
                ImGui::Text("      [%04X] %s", offset, value.c_str());
            }
            offset = offset + 2;
        }
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("Flag");
    ImGui::Separator();
    ImGui::Text("C=%d  Z=%d  S=%d  O=%d  P=%d  A=%d  T=%d  I=%d  D=%d",
        (int)machine.carryFlag, (int)machine.zeroFlag, (int)machine.signFlag,
        (int)machine.overflowFlag, (int)machine.parityFlag, (int)machine.auxiliaryFlag,
        (int)machine.trapFlag, (int)machine.interruptFlag, (int)machine.directionFlag);

    ImGui::Spacing();
    ImGui::TextUnformatted("Puntatori");
    ImGui::Separator();
    ImGui::Text("IP = %s", ValueFormat::formatRegisterWord(machine.ip, state.encoding).c_str());
    ImGui::Text("SP = %s", ValueFormat::formatRegisterWord(machine.sp, state.encoding).c_str());
    ImGui::Text("SI = %s", ValueFormat::formatRegisterWord(machine.si, state.encoding).c_str());
    ImGui::Text("DI = %s", ValueFormat::formatRegisterWord(machine.di, state.encoding).c_str());
    ImGui::Text("BP = %s", ValueFormat::formatRegisterWord(machine.bp, state.encoding).c_str());
}

static void renderCode(AppState& state) {
    const MachineState& machine = Executor::current(state.execCtx);
    int currentIndex = machine.currentInstruction;
    for (size_t index = 0; index < state.execCtx.code.size(); index = index + 1) {
        const CodeSegment& segment = state.execCtx.code[index];
        std::string line = instructionText(segment);
        bool isCurrent = ((int)index == currentIndex);
        bool dimmed = (segment.isComment || segment.opcode == OP_NONE);
        ImGui::PushID((int)index);
        if (dimmed && isCurrent == false) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
            ImGui::TextUnformatted(line.c_str());
            ImGui::PopStyleColor();
        }
        else {
            ImGui::Selectable(line.c_str(), isCurrent);
        }
        if (isCurrent && lastHighlighted != currentIndex) {
            ImGui::SetScrollHereY(0.5f);
        }
        ImGui::PopID();
    }
    lastHighlighted = currentIndex;
}

static void renderControls(AppState& state) {
    const MachineState& machine = Executor::current(state.execCtx);
    bool halted = machine.halted;
    bool atStart = (state.execCtx.history.size() <= 1);

    std::string playLabel = "Riproduci";
    if (state.isPlaying) {
        playLabel = "Pausa";
    }

    ImGui::BeginDisabled(halted);
    if (ImGui::Button(playLabel.c_str(), ImVec2(110.0f, 0.0f))) {
        if (state.isPlaying) {
            state.isPlaying = false;
        }
        else {
            state.isPlaying = true;
            state.playAccumulator = 0.0f;
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(halted);
    if (ImGui::Button("Step Avanti")) {
        Executor::step(state.execCtx);
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(atStart);
    if (ImGui::Button("Step Indietro")) {
        Executor::stepBack(state.execCtx);
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(atStart);
    if (ImGui::Button("Vai all'Inizio")) {
        Executor::reset(state.execCtx);
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(halted);
    if (ImGui::Button("Vai alla Fine")) {
        int guard = 0;
        while (Executor::current(state.execCtx).halted == false && guard < 100000) {
            Executor::step(state.execCtx);
            guard = guard + 1;
        }
        state.isPlaying = false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    if (ImGui::Button("Torna all'IDE")) {
        state.isPlaying = false;
        state.currentScreen = SCREEN_IDE;
    }
}

static void renderErrors(AppState& state) {
    ImGui::TextUnformatted("Errori di parsing - correggi nell'IDE prima di eseguire:");
    ImGui::Separator();
    for (size_t index = 0; index < state.parseErrors.size(); index = index + 1) {
        ImGui::Text("Riga %d: %s", state.parseErrors[index].lineNumber, state.parseErrors[index].message.c_str());
    }
    ImGui::Spacing();
    if (ImGui::Button("Torna all'IDE", ImVec2(200.0f, 40.0f))) {
        state.currentScreen = SCREEN_IDE;
    }
}

static void advanceAutoPlay(AppState& state) {
    if (state.isPlaying == false) {
        return;
    }
    if (Executor::current(state.execCtx).halted) {
        state.isPlaying = false;
        return;
    }
    float deltaTime = ImGui::GetIO().DeltaTime;
    if (deltaTime > 0.25f) {
        deltaTime = 0.25f;
    }
    int steps = ValueFormat::autoPlayStepCount(state.playAccumulator, deltaTime, state.autoPlaySpeed);
    int index = 0;
    while (index < steps) {
        if (Executor::current(state.execCtx).halted) {
            break;
        }
        Executor::step(state.execCtx);
        index = index + 1;
    }
    if (Executor::current(state.execCtx).halted) {
        state.isPlaying = false;
    }
}

void ExecutorScreen::render(AppState& state) {
    if (state.executorNeedsInit) {
        state.executorNeedsInit = false;
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
        lastHighlighted = -1;
        if (state.parseErrors.empty() == false) {
            errorMode = true;
        }
        else {
            errorMode = false;
            ParseResult parseResult;
            parseResult.stackLines = state.stackLines;
            parseResult.dataLines = state.dataLines;
            parseResult.codeLines = state.codeLines;
            parseResult.errors = state.parseErrors;
            Executor::init(state.execCtx, parseResult);
        }
    }

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Esecutore", NULL, flags);

    if (errorMode) {
        renderErrors(state);
        ImGui::End();
        return;
    }

    advanceAutoPlay(state);

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float controlsHeight = 48.0f;
    float panesHeight = totalSize.y - controlsHeight - 8.0f;
    float leftWidth = totalSize.x * 0.60f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("StatePane", ImVec2(leftWidth, panesHeight), true);
    renderState(state);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("CodePane", ImVec2(rightWidth, panesHeight), true);
    renderCode(state);
    ImGui::EndChild();

    renderControls(state);

    ImGui::End();
}
```

- [ ] **Step 2: Build app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compilazione senza errori.

- [ ] **Step 3: Verifica manuale**

Run: `./build/TASM2_IDE.exe`
- Aprire/scrivere un programma valido (es. `.data` con una stringa, `.code` con MOV/ADD/INT 21h/4Ch), premere ESEGUI.
- Verificare: lista istruzioni a destra con la prima riga eseguibile evidenziata; registri/stack/flag/puntatori a sinistra; barra controlli in basso.
- Premere "Step Avanti": l'evidenziazione avanza, i registri cambiano. "Step Indietro" torna indietro. "Vai alla Fine" arriva a `halted` (pulsanti play/step si disabilitano). "Vai all'Inizio" ripristina.
- Scrivere un programma con errore di parsing e premere ESEGUI: appare la lista errori + "Torna all'IDE".

- [ ] **Step 4: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/ExecutorScreen.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: UI schermata esecutore (lista istruzioni, stato, controlli)"
```

---

## Task 6: Impostazioni inline nel menu

**Files:**
- Modify: `src/ui/MenuBar.cpp:20-22`

- [ ] **Step 1: Sostituire il blocco del menu "Impostazioni" in `src/ui/MenuBar.cpp`**

Sostituire:

```cpp
        if (ImGui::BeginMenu("Impostazioni")) {
            ImGui::EndMenu();
        }
```

con:

```cpp
        if (ImGui::BeginMenu("Impostazioni")) {
            ImGui::TextUnformatted("Codifica valori");
            int encoding = (int)state.encoding;
            ImGui::RadioButton("Esadecimale", &encoding, ENC_HEX);
            ImGui::RadioButton("Decimale", &encoding, ENC_DEC);
            ImGui::RadioButton("Binario", &encoding, ENC_BIN);
            ImGui::RadioButton("Testo", &encoding, ENC_TEXT);
            state.encoding = (ValueEncoding)encoding;

            ImGui::Separator();
            ImGui::TextUnformatted("Velocita (istruzioni/sec)");
            float step = 1.0f;
            if (state.autoPlaySpeed < 1.0f) {
                step = 0.1f;
            }
            ImGui::SetNextItemWidth(160.0f);
            ImGui::InputFloat("##autoPlaySpeed", &state.autoPlaySpeed, step, step, "%.1f");
            if (state.autoPlaySpeed < 0.1f) {
                state.autoPlaySpeed = 0.1f;
            }
            if (state.autoPlaySpeed > 20.0f) {
                state.autoPlaySpeed = 20.0f;
            }
            ImGui::EndMenu();
        }
```

(`ENC_*` e `ValueEncoding` sono visibili tramite `AppState.h` → `ValueFormat.h`.)

- [ ] **Step 2: Build app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compilazione senza errori.

- [ ] **Step 3: Verifica manuale**

Run: `./build/TASM2_IDE.exe`
- Menu "Impostazioni": cambiare codifica → i valori di registri/stack si aggiornano subito nella schermata esecutore (Esadecimale/Decimale/Binario; Testo → stack/variabili come ASCII, registri restano hex).
- Cambiare la velocità: sotto 1.0 lo step delle frecce è 0.1, sopra è 1.0; clamp a [0.1, 20].

- [ ] **Step 4: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/MenuBar.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: impostazioni codifica e velocita auto-play nel menu"
```

---

## Task 7: Scorciatoie da tastiera sulla schermata esecutore

**Files:**
- Modify: `src/ui/Shortcuts.cpp`

- [ ] **Step 1: Aggiungere include e gestione frecce/spazio in `src/ui/Shortcuts.cpp`**

Aggiungere in cima, dopo `#include "filesystem/FileManager.h"`:

```cpp
#include "executor/Executor.h"
```

Aggiungere dentro `Shortcuts::handle`, subito prima della chiusura `}` della funzione:

```cpp
    if (state.currentScreen == SCREEN_EXECUTOR && state.execCtx.history.empty() == false) {
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) {
            if (Executor::current(state.execCtx).halted == false) {
                Executor::step(state.execCtx);
                state.playAccumulator = 0.0f;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) {
            if (state.execCtx.history.size() > 1) {
                Executor::stepBack(state.execCtx);
                state.isPlaying = false;
                state.playAccumulator = 0.0f;
            }
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Space)) {
            if (Executor::current(state.execCtx).halted == false) {
                state.isPlaying = (state.isPlaying == false);
            }
        }
    }
```

(La guardia `history.empty() == false` evita di chiamare `Executor::current` quando la schermata è in modalità errori o non ancora inizializzata.)

- [ ] **Step 2: Build app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compilazione senza errori.

- [ ] **Step 3: Verifica manuale**

Run: `./build/TASM2_IDE.exe`
- Nella schermata esecutore: freccia Destra = step avanti, freccia Sinistra = step indietro, Barra spaziatrice = play/pausa. Le frecce non devono agire mentre si scrive nell'editor IDE (gestito dal controllo `io.WantTextInput` già presente in cima a `handle`).

- [ ] **Step 4: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/Shortcuts.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: frecce e barra spaziatrice per controllo esecutore"
```

---

## Task 8: Verifica finale end-to-end

**Files:** nessuna modifica (solo verifica).

- [ ] **Step 1: Build completa (app + test) e run test**

Run: `cmake --build build && ./build/tasm2_tests.exe`
Expected: tutti i target compilano; `All tests passed.`

- [ ] **Step 2: Verifica manuale completa**

Run: `./build/TASM2_IDE.exe`
Scrivere un programma che eserciti stack e stringhe, ad esempio:

```asm
.data
    msg db "Ciao$"
.stack 256
.code
    mov ax, 0041h
    push ax
    mov dx, offset msg
    mov ah, 09h
    int 21h
    pop bx
    mov ah, 4Ch
    int 21h
```

Verificare nell'ordine:
1. ESEGUI apre l'esecutore con la prima istruzione evidenziata.
2. Step Avanti fino a `push ax`: lo stack mostra una cella con `SP ->`.
3. Cambiare codifica in Decimale/Binario/Testo dal menu: registri e stack si aggiornano subito; in Testo lo stack mostra caratteri ASCII, i registri restano hex.
4. Riproduci: l'esecuzione avanza alla velocità impostata; raggiunto `int 21h`/`4Ch` lo stato diventa halted e i pulsanti play/step si disabilitano.
5. Vai all'Inizio riporta allo stato iniziale; Step Indietro funziona dopo qualche step.
6. Frecce e barra spaziatrice replicano Step e Play/Pausa.
7. Programma con errore → vista errori e ritorno all'IDE.

- [ ] **Step 3: Commit finale (se restano modifiche non committate)**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" status
```

Se ci sono modifiche residue, committarle con un messaggio appropriato; altrimenti il Task 5 è completo.

---

## Note di esecuzione

- Identità git non configurata globalmente: usare l'override per-comando `git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local"` come nei commit di esempio (coerente con l'autore esistente del repo, nessuna modifica alla config).
- `CMakeLists.txt` usa `GLOB_RECURSE` per l'app: dopo aver creato `src/ui/ValueFormat.cpp` serve un `cmake -S . -B build` (Task 1 Step 4) perché venga incluso nell'eseguibile dell'app; il target `tasm2_tests` lo riceve esplicitamente.
