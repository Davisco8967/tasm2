# Task 4 — Motore Esecutore 8086 e History — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implementare il motore logico che emula l'Assembly 8086 (registri, flag, memoria/stack, esecuzione delle istruzioni) con una history di snapshot per il time-travel, senza alcuna UI.

**Architecture:** Strutture dati pure sotto `src/executor/`. `MachineState` è lo stato snapshottabile; moduli puri `Registers`/`Memory`/`Operands`/`Flags` operano su di esso; `Executor` orchestra esecuzione e history (`ExecutionContext` con `vector<MachineState>`). L'esecuzione di un'istruzione è uno switch su `OpCode` smistato a sei handler di categoria.

**Tech Stack:** C++11, CMake con MinGW, test con `<cassert>` nel target `tasm2_tests` (niente GUI). Il parser di Task 2 (`Parser::parseSource`) produce i `CodeSegment`/`DataSegment` da eseguire.

**Regole di stile tassative:** nessun commento nel codice (test inclusi), niente operatore ternario (sempre `if`/`else`), identificatori in inglese e stringhe in italiano, nomi estesi, costrutti semplici, un solo scopo per file.

---

## File Structure

- `src/executor/MachineState.h` — struct `MachineState` e `Variable` (NUOVO).
- `src/executor/Registers.{h,cpp}` — accesso registri 8/16 bit per nome (NUOVO).
- `src/executor/Memory.{h,cpp}` — stack push/pop, accesso variabili per nome/offset (NUOVO).
- `src/executor/Operands.{h,cpp}` — `parseNumber`, read/write operandi (NUOVO).
- `src/executor/Flags.{h,cpp}` — calcolo flag 8086 (NUOVO).
- `src/executor/Executor.{h,cpp}` — `ExecutionContext`, init/step/stepBack/reset/current + handler (NUOVO).
- `CMakeLists.txt` — i nuovi `.cpp` entrano nell'app via `GLOB_RECURSE`; vanno aggiunti esplicitamente al target `tasm2_tests`.
- `tests/test_logic.cpp` — unit test dei moduli + programmi end-to-end.

**Note build:** `APP_SOURCES` usa `GLOB_RECURSE "src/*.cpp"`, quindi i nuovi file sotto `src/executor/` entrano automaticamente nell'app (anche se non ancora usati). Il target `tasm2_tests` ha un elenco esplicito: ogni task che crea un `.cpp` lo aggiunge lì e riconfigura.

**Comandi (PowerShell, dalla radice):**
- Riconfigura: `cmake -S . -B build`
- Compila test: `cmake --build build --target tasm2_tests`
- Esegui test: `& ./build/tasm2_tests.exe`
- Commit: `git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "<msg>"`

**Identità git:** il repo non ha identità configurata; usare i flag `-c user.name=... -c user.email=...` come sopra (coerente con i commit precedenti), senza toccare la config.

---

## Task 1: MachineState + modulo Registers (TDD)

**Files:**
- Create: `src/executor/MachineState.h`
- Create: `src/executor/Registers.h`
- Create: `src/executor/Registers.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare `MachineState.h`**

```cpp
#ifndef MACHINE_STATE_H
#define MACHINE_STATE_H

#include <cstdint>
#include <string>
#include <vector>
#include "structures/DataSegment.h"

struct Variable {
    std::string name;
    int offset;
    DataType type;
    std::vector<uint8_t> bytes;
};

struct MachineState {
    uint16_t ax;
    uint16_t bx;
    uint16_t cx;
    uint16_t dx;
    uint16_t si;
    uint16_t di;
    uint16_t bp;
    uint16_t sp;
    uint16_t ip;

    bool carryFlag;
    bool zeroFlag;
    bool signFlag;
    bool overflowFlag;
    bool parityFlag;
    bool auxiliaryFlag;
    bool trapFlag;
    bool interruptFlag;
    bool directionFlag;

    std::vector<Variable> variables;
    std::vector<uint8_t> stack;

    std::string outputBuffer;
    std::string inputBuffer;
    int inputPosition;
    bool waitingForInput;

    bool halted;
    int currentInstruction;
};

#endif
```

- [ ] **Step 2: Creare `Registers.h`**

```cpp
#ifndef REGISTERS_H
#define REGISTERS_H

#include <cstdint>
#include <string>
#include "executor/MachineState.h"

namespace Registers {
    bool is8BitRegister(const std::string& name);
    bool is16BitRegister(const std::string& name);
    uint16_t read16(const MachineState& state, const std::string& name);
    void write16(MachineState& state, const std::string& name, uint16_t value);
    uint8_t read8(const MachineState& state, const std::string& name);
    void write8(MachineState& state, const std::string& name, uint8_t value);
}

#endif
```

- [ ] **Step 3: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere gli include in cima:

```cpp
#include "executor/MachineState.h"
#include "executor/Registers.h"
```

Aggiungere le funzioni di test:

```cpp
void test_registers_word_roundtrip() {
    MachineState state;
    Registers::write16(state, "AX", 0x1234);
    assert(Registers::read16(state, "AX") == 0x1234);
    assert(Registers::read8(state, "AH") == 0x12);
    assert(Registers::read8(state, "AL") == 0x34);
}

void test_registers_byte_updates_word() {
    MachineState state;
    Registers::write16(state, "AX", 0x0000);
    Registers::write8(state, "AL", 0xFF);
    assert(Registers::read16(state, "AX") == 0x00FF);
    Registers::write8(state, "AH", 0x12);
    assert(Registers::read16(state, "AX") == 0x12FF);
}

void test_registers_classification() {
    assert(Registers::is8BitRegister("AL") == true);
    assert(Registers::is8BitRegister("AX") == false);
    assert(Registers::is16BitRegister("SI") == true);
    assert(Registers::is16BitRegister("AH") == false);
}
```

Registrare in `main()` (prima di `printf`):

```cpp
    test_registers_word_roundtrip();
    test_registers_byte_updates_word();
    test_registers_classification();
```

- [ ] **Step 4: Aggiungere `Registers.cpp` al target test e verificare il fallimento**

In `CMakeLists.txt`, dentro `add_executable(tasm2_tests ...)`, aggiungere:

```cmake
    src/executor/Registers.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Registers.cpp`, simboli non definiti / `MachineState` usato senza init va bene perché i test scrivono prima di leggere).

- [ ] **Step 5: Implementare `Registers.cpp`**

```cpp
#include "executor/Registers.h"
#include "parser/Tokens.h"

bool Registers::is8BitRegister(const std::string& name) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL" || upper == "AH" || upper == "BL" || upper == "BH" ||
        upper == "CL" || upper == "CH" || upper == "DL" || upper == "DH") {
        return true;
    }
    return false;
}

bool Registers::is16BitRegister(const std::string& name) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX" || upper == "BX" || upper == "CX" || upper == "DX" ||
        upper == "SI" || upper == "DI" || upper == "BP" || upper == "SP" ||
        upper == "IP") {
        return true;
    }
    return false;
}

uint16_t Registers::read16(const MachineState& state, const std::string& name) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX") { return state.ax; }
    if (upper == "BX") { return state.bx; }
    if (upper == "CX") { return state.cx; }
    if (upper == "DX") { return state.dx; }
    if (upper == "SI") { return state.si; }
    if (upper == "DI") { return state.di; }
    if (upper == "BP") { return state.bp; }
    if (upper == "SP") { return state.sp; }
    if (upper == "IP") { return state.ip; }
    return 0;
}

void Registers::write16(MachineState& state, const std::string& name, uint16_t value) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX") { state.ax = value; return; }
    if (upper == "BX") { state.bx = value; return; }
    if (upper == "CX") { state.cx = value; return; }
    if (upper == "DX") { state.dx = value; return; }
    if (upper == "SI") { state.si = value; return; }
    if (upper == "DI") { state.di = value; return; }
    if (upper == "BP") { state.bp = value; return; }
    if (upper == "SP") { state.sp = value; return; }
    if (upper == "IP") { state.ip = value; return; }
}

uint8_t Registers::read8(const MachineState& state, const std::string& name) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL") { return (uint8_t)(state.ax & 0x00FF); }
    if (upper == "AH") { return (uint8_t)((state.ax >> 8) & 0x00FF); }
    if (upper == "BL") { return (uint8_t)(state.bx & 0x00FF); }
    if (upper == "BH") { return (uint8_t)((state.bx >> 8) & 0x00FF); }
    if (upper == "CL") { return (uint8_t)(state.cx & 0x00FF); }
    if (upper == "CH") { return (uint8_t)((state.cx >> 8) & 0x00FF); }
    if (upper == "DL") { return (uint8_t)(state.dx & 0x00FF); }
    if (upper == "DH") { return (uint8_t)((state.dx >> 8) & 0x00FF); }
    return 0;
}

void Registers::write8(MachineState& state, const std::string& name, uint8_t value) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AL") { state.ax = (uint16_t)((state.ax & 0xFF00) | value); return; }
    if (upper == "AH") { state.ax = (uint16_t)((state.ax & 0x00FF) | ((uint16_t)value << 8)); return; }
    if (upper == "BL") { state.bx = (uint16_t)((state.bx & 0xFF00) | value); return; }
    if (upper == "BH") { state.bx = (uint16_t)((state.bx & 0x00FF) | ((uint16_t)value << 8)); return; }
    if (upper == "CL") { state.cx = (uint16_t)((state.cx & 0xFF00) | value); return; }
    if (upper == "CH") { state.cx = (uint16_t)((state.cx & 0x00FF) | ((uint16_t)value << 8)); return; }
    if (upper == "DL") { state.dx = (uint16_t)((state.dx & 0xFF00) | value); return; }
    if (upper == "DH") { state.dx = (uint16_t)((state.dx & 0x00FF) | ((uint16_t)value << 8)); return; }
}
```

- [ ] **Step 6: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 7: Commit**

```powershell
git add src/executor/MachineState.h src/executor/Registers.h src/executor/Registers.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: MachineState e modulo Registers (accesso 8/16 bit)"
```

---

## Task 2: Modulo Memory (TDD)

**Files:**
- Create: `src/executor/Memory.h`
- Create: `src/executor/Memory.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare `Memory.h`**

```cpp
#ifndef MEMORY_H
#define MEMORY_H

#include <cstdint>
#include <string>
#include "executor/MachineState.h"

namespace Memory {
    void pushWord(MachineState& state, uint16_t value);
    uint16_t popWord(MachineState& state);
    bool findVariable(const MachineState& state, const std::string& name, int& outIndex);
    bool findVariableByOffset(const MachineState& state, int offset, int& outIndex);
    uint16_t readVarWord(const MachineState& state, const std::string& name);
    void writeVarWord(MachineState& state, const std::string& name, uint16_t value);
    uint8_t readVarByte(const MachineState& state, const std::string& name);
    void writeVarByte(MachineState& state, const std::string& name, uint8_t value);
    uint16_t readWordAtOffset(const MachineState& state, int offset);
    void writeWordAtOffset(MachineState& state, int offset, uint16_t value);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include:

```cpp
#include "executor/Memory.h"
```

Aggiungere le funzioni:

```cpp
void test_memory_push_pop() {
    MachineState state;
    state.stack.assign(256, 0);
    state.sp = 256;
    Memory::pushWord(state, 0x1234);
    assert(state.sp == 254);
    assert(state.stack[254] == 0x34);
    assert(state.stack[255] == 0x12);
    uint16_t value = Memory::popWord(state);
    assert(value == 0x1234);
    assert(state.sp == 256);
}

void test_memory_variable_word() {
    MachineState state;
    Variable var;
    var.name = "num";
    var.offset = 0;
    var.type = TYPE_DW;
    var.bytes.push_back(0x00);
    var.bytes.push_back(0x00);
    state.variables.push_back(var);
    Memory::writeVarWord(state, "num", 0xABCD);
    assert(Memory::readVarWord(state, "num") == 0xABCD);
    assert(state.variables[0].bytes[0] == 0xCD);
    assert(state.variables[0].bytes[1] == 0xAB);
}

void test_memory_variable_byte() {
    MachineState state;
    Variable var;
    var.name = "ch";
    var.offset = 0;
    var.type = TYPE_DB;
    var.bytes.push_back(0x00);
    state.variables.push_back(var);
    Memory::writeVarByte(state, "ch", 0x41);
    assert(Memory::readVarByte(state, "ch") == 0x41);
}

void test_memory_find_by_offset() {
    MachineState state;
    Variable first;
    first.name = "a";
    first.offset = 0;
    first.type = TYPE_DB;
    first.bytes.assign(3, 0);
    Variable second;
    second.name = "b";
    second.offset = 3;
    second.type = TYPE_DW;
    second.bytes.assign(2, 0);
    state.variables.push_back(first);
    state.variables.push_back(second);
    int index = -1;
    assert(Memory::findVariableByOffset(state, 4, index) == true);
    assert(index == 1);
    assert(Memory::findVariableByOffset(state, 99, index) == false);
}
```

Registrare in `main()`:

```cpp
    test_memory_push_pop();
    test_memory_variable_word();
    test_memory_variable_byte();
    test_memory_find_by_offset();
```

- [ ] **Step 3: Aggiungere `Memory.cpp` al target test e verificare il fallimento**

In `CMakeLists.txt`, sotto `src/executor/Registers.cpp`, aggiungere:

```cmake
    src/executor/Memory.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Memory.cpp`).

- [ ] **Step 4: Implementare `Memory.cpp`**

```cpp
#include "executor/Memory.h"
#include "parser/Tokens.h"

void Memory::pushWord(MachineState& state, uint16_t value) {
    state.sp = (uint16_t)(state.sp - 2);
    state.stack[state.sp] = (uint8_t)(value & 0x00FF);
    state.stack[state.sp + 1] = (uint8_t)((value >> 8) & 0x00FF);
}

uint16_t Memory::popWord(MachineState& state) {
    uint8_t low = state.stack[state.sp];
    uint8_t high = state.stack[state.sp + 1];
    state.sp = (uint16_t)(state.sp + 2);
    return (uint16_t)(low | ((uint16_t)high << 8));
}

bool Memory::findVariable(const MachineState& state, const std::string& name, int& outIndex) {
    std::string upper = Tokens::toUpper(name);
    for (size_t index = 0; index < state.variables.size(); index = index + 1) {
        if (Tokens::toUpper(state.variables[index].name) == upper) {
            outIndex = (int)index;
            return true;
        }
    }
    return false;
}

bool Memory::findVariableByOffset(const MachineState& state, int offset, int& outIndex) {
    for (size_t index = 0; index < state.variables.size(); index = index + 1) {
        const Variable& var = state.variables[index];
        int start = var.offset;
        int end = var.offset + (int)var.bytes.size();
        if (offset >= start && offset < end) {
            outIndex = (int)index;
            return true;
        }
    }
    return false;
}

uint16_t Memory::readVarWord(const MachineState& state, const std::string& name) {
    int index = 0;
    if (findVariable(state, name, index) == false) {
        return 0;
    }
    const Variable& var = state.variables[index];
    uint8_t low = 0;
    uint8_t high = 0;
    if (var.bytes.size() >= 1) { low = var.bytes[0]; }
    if (var.bytes.size() >= 2) { high = var.bytes[1]; }
    return (uint16_t)(low | ((uint16_t)high << 8));
}

void Memory::writeVarWord(MachineState& state, const std::string& name, uint16_t value) {
    int index = 0;
    if (findVariable(state, name, index) == false) {
        return;
    }
    Variable& var = state.variables[index];
    if (var.bytes.size() < 2) {
        var.bytes.assign(2, 0);
    }
    var.bytes[0] = (uint8_t)(value & 0x00FF);
    var.bytes[1] = (uint8_t)((value >> 8) & 0x00FF);
}

uint8_t Memory::readVarByte(const MachineState& state, const std::string& name) {
    int index = 0;
    if (findVariable(state, name, index) == false) {
        return 0;
    }
    const Variable& var = state.variables[index];
    if (var.bytes.empty()) {
        return 0;
    }
    return var.bytes[0];
}

void Memory::writeVarByte(MachineState& state, const std::string& name, uint8_t value) {
    int index = 0;
    if (findVariable(state, name, index) == false) {
        return;
    }
    Variable& var = state.variables[index];
    if (var.bytes.empty()) {
        var.bytes.assign(1, 0);
    }
    var.bytes[0] = value;
}

uint16_t Memory::readWordAtOffset(const MachineState& state, int offset) {
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false) {
        return 0;
    }
    const Variable& var = state.variables[index];
    int start = offset - var.offset;
    uint8_t low = 0;
    uint8_t high = 0;
    if (start >= 0 && start < (int)var.bytes.size()) { low = var.bytes[start]; }
    if (start + 1 >= 0 && start + 1 < (int)var.bytes.size()) { high = var.bytes[start + 1]; }
    return (uint16_t)(low | ((uint16_t)high << 8));
}

void Memory::writeWordAtOffset(MachineState& state, int offset, uint16_t value) {
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false) {
        return;
    }
    Variable& var = state.variables[index];
    int start = offset - var.offset;
    if (start >= 0 && start < (int)var.bytes.size()) {
        var.bytes[start] = (uint8_t)(value & 0x00FF);
    }
    if (start + 1 >= 0 && start + 1 < (int)var.bytes.size()) {
        var.bytes[start + 1] = (uint8_t)((value >> 8) & 0x00FF);
    }
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/executor/Memory.h src/executor/Memory.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo Memory (stack push/pop e variabili per nome/offset)"
```

---

## Task 3: Operands::parseNumber (TDD)

**Files:**
- Create: `src/executor/Operands.h`
- Create: `src/executor/Operands.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

In questo task creiamo l'header completo di `Operands` (con anche `readOperand`/`writeOperand` dichiarate, implementate nel Task 5) ma implementiamo solo `parseNumber`. Per far linkare, `readOperand`/`writeOperand` vengono fornite come stub minimi qui e completate nel Task 5.

- [ ] **Step 1: Creare `Operands.h`**

```cpp
#ifndef OPERANDS_H
#define OPERANDS_H

#include <string>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"

namespace Operands {
    bool parseNumber(const std::string& token, int& outValue);
    int readOperand(const MachineState& state, const std::string& operand, OperandType type);
    void writeOperand(MachineState& state, const std::string& operand, OperandType type, int value);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include:

```cpp
#include "executor/Operands.h"
```

Aggiungere:

```cpp
void test_operands_parse_decimal() {
    int value = -1;
    assert(Operands::parseNumber("42", value) == true);
    assert(value == 42);
    assert(Operands::parseNumber("-7", value) == true);
    assert(value == -7);
}

void test_operands_parse_hex() {
    int value = -1;
    assert(Operands::parseNumber("0Ah", value) == true);
    assert(value == 10);
    assert(Operands::parseNumber("100h", value) == true);
    assert(value == 256);
}

void test_operands_parse_binary() {
    int value = -1;
    assert(Operands::parseNumber("1010b", value) == true);
    assert(value == 10);
}

void test_operands_parse_char() {
    int value = -1;
    assert(Operands::parseNumber("'A'", value) == true);
    assert(value == 65);
}

void test_operands_parse_invalid() {
    int value = -1;
    assert(Operands::parseNumber("xyz", value) == false);
    assert(Operands::parseNumber("", value) == false);
}
```

Registrare in `main()`:

```cpp
    test_operands_parse_decimal();
    test_operands_parse_hex();
    test_operands_parse_binary();
    test_operands_parse_char();
    test_operands_parse_invalid();
```

- [ ] **Step 3: Aggiungere `Operands.cpp` al target test e verificare il fallimento**

In `CMakeLists.txt`, sotto `src/executor/Memory.cpp`, aggiungere:

```cmake
    src/executor/Operands.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Operands.cpp`).

- [ ] **Step 4: Implementare `Operands.cpp` (parseNumber completo, read/write come stub)**

```cpp
#include "executor/Operands.h"
#include "parser/Tokens.h"

bool Operands::parseNumber(const std::string& token, int& outValue) {
    std::string trimmed = Tokens::trim(token);
    if (trimmed.empty()) {
        return false;
    }
    if (trimmed.size() >= 3 && trimmed[0] == '\'' && trimmed[trimmed.size() - 1] == '\'') {
        outValue = (int)(unsigned char)trimmed[1];
        return true;
    }
    char lastChar = trimmed[trimmed.size() - 1];
    if (lastChar == 'h' || lastChar == 'H') {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty()) {
            return false;
        }
        int value = 0;
        for (size_t index = 0; index < digits.size(); index = index + 1) {
            char current = digits[index];
            int digit = 0;
            if (current >= '0' && current <= '9') {
                digit = current - '0';
            }
            else if (current >= 'a' && current <= 'f') {
                digit = 10 + (current - 'a');
            }
            else if (current >= 'A' && current <= 'F') {
                digit = 10 + (current - 'A');
            }
            else {
                return false;
            }
            value = value * 16 + digit;
        }
        outValue = value;
        return true;
    }
    if (lastChar == 'b' || lastChar == 'B') {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty()) {
            return false;
        }
        bool allBinary = true;
        for (size_t index = 0; index < digits.size(); index = index + 1) {
            if (digits[index] != '0' && digits[index] != '1') {
                allBinary = false;
            }
        }
        if (allBinary) {
            int value = 0;
            for (size_t index = 0; index < digits.size(); index = index + 1) {
                value = value * 2 + (digits[index] - '0');
            }
            outValue = value;
            return true;
        }
        return false;
    }
    size_t start = 0;
    bool negative = false;
    if (trimmed[0] == '-') {
        negative = true;
        start = 1;
    }
    if (start >= trimmed.size()) {
        return false;
    }
    int value = 0;
    for (size_t index = start; index < trimmed.size(); index = index + 1) {
        char current = trimmed[index];
        if (current < '0' || current > '9') {
            return false;
        }
        value = value * 10 + (current - '0');
    }
    if (negative) {
        value = -value;
    }
    outValue = value;
    return true;
}

int Operands::readOperand(const MachineState& state, const std::string& operand, OperandType type) {
    return 0;
}

void Operands::writeOperand(MachineState& state, const std::string& operand, OperandType type, int value) {
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/executor/Operands.h src/executor/Operands.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: Operands::parseNumber (dec/hex/bin/char)"
```

---

## Task 4: Modulo Flags (TDD)

**Files:**
- Create: `src/executor/Flags.h`
- Create: `src/executor/Flags.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare `Flags.h`**

```cpp
#ifndef FLAGS_H
#define FLAGS_H

#include "executor/MachineState.h"

namespace Flags {
    void updateZeroSignParity(MachineState& state, int result, bool isByte);
    void updateAddFlags(MachineState& state, int a, int b, int result, bool isByte);
    void updateSubFlags(MachineState& state, int a, int b, int result, bool isByte);
    void clearCarryOverflow(MachineState& state);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include:

```cpp
#include "executor/Flags.h"
```

Aggiungere:

```cpp
void test_flags_zero_sign() {
    MachineState state;
    Flags::updateZeroSignParity(state, 0, false);
    assert(state.zeroFlag == true);
    assert(state.signFlag == false);
    Flags::updateZeroSignParity(state, 0x8000, false);
    assert(state.zeroFlag == false);
    assert(state.signFlag == true);
}

void test_flags_add_carry() {
    MachineState state;
    Flags::updateAddFlags(state, 0xFFFF, 0x0001, 0x10000, false);
    assert(state.carryFlag == true);
    assert(state.zeroFlag == true);
    Flags::updateAddFlags(state, 1, 2, 3, false);
    assert(state.carryFlag == false);
}

void test_flags_sub_borrow() {
    MachineState state;
    Flags::updateSubFlags(state, 0, 1, -1, false);
    assert(state.carryFlag == true);
    assert(state.signFlag == true);
    Flags::updateSubFlags(state, 5, 5, 0, false);
    assert(state.carryFlag == false);
    assert(state.zeroFlag == true);
}

void test_flags_clear_carry_overflow() {
    MachineState state;
    state.carryFlag = true;
    state.overflowFlag = true;
    Flags::clearCarryOverflow(state);
    assert(state.carryFlag == false);
    assert(state.overflowFlag == false);
}
```

Registrare in `main()`:

```cpp
    test_flags_zero_sign();
    test_flags_add_carry();
    test_flags_sub_borrow();
    test_flags_clear_carry_overflow();
```

- [ ] **Step 3: Aggiungere `Flags.cpp` al target test e verificare il fallimento**

In `CMakeLists.txt`, sotto `src/executor/Operands.cpp`, aggiungere:

```cmake
    src/executor/Flags.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Flags.cpp`).

- [ ] **Step 4: Implementare `Flags.cpp`**

```cpp
#include "executor/Flags.h"

void Flags::updateZeroSignParity(MachineState& state, int result, bool isByte) {
    int masked = 0;
    if (isByte) {
        masked = result & 0xFF;
    }
    else {
        masked = result & 0xFFFF;
    }
    if (masked == 0) {
        state.zeroFlag = true;
    }
    else {
        state.zeroFlag = false;
    }
    int signBit = 0;
    if (isByte) {
        signBit = masked & 0x80;
    }
    else {
        signBit = masked & 0x8000;
    }
    if (signBit != 0) {
        state.signFlag = true;
    }
    else {
        state.signFlag = false;
    }
    int lowByte = masked & 0xFF;
    int ones = 0;
    for (int bit = 0; bit < 8; bit = bit + 1) {
        if ((lowByte & (1 << bit)) != 0) {
            ones = ones + 1;
        }
    }
    if (ones % 2 == 0) {
        state.parityFlag = true;
    }
    else {
        state.parityFlag = false;
    }
}

void Flags::updateAddFlags(MachineState& state, int a, int b, int result, bool isByte) {
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte) {
        mask = 0xFF;
        signBit = 0x80;
    }
    if ((result & ~mask) != 0) {
        state.carryFlag = true;
    }
    else {
        state.carryFlag = false;
    }
    int signA = a & signBit;
    int signB = b & signBit;
    int signR = result & signBit;
    if (signA == signB && signR != signA) {
        state.overflowFlag = true;
    }
    else {
        state.overflowFlag = false;
    }
    if (((a & 0xF) + (b & 0xF)) > 0xF) {
        state.auxiliaryFlag = true;
    }
    else {
        state.auxiliaryFlag = false;
    }
    updateZeroSignParity(state, result, isByte);
}

void Flags::updateSubFlags(MachineState& state, int a, int b, int result, bool isByte) {
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte) {
        mask = 0xFF;
        signBit = 0x80;
    }
    int unsignedA = a & mask;
    int unsignedB = b & mask;
    if (unsignedA < unsignedB) {
        state.carryFlag = true;
    }
    else {
        state.carryFlag = false;
    }
    int signA = a & signBit;
    int signB = b & signBit;
    int signR = result & signBit;
    if (signA != signB && signR != signA) {
        state.overflowFlag = true;
    }
    else {
        state.overflowFlag = false;
    }
    if ((a & 0xF) < (b & 0xF)) {
        state.auxiliaryFlag = true;
    }
    else {
        state.auxiliaryFlag = false;
    }
    updateZeroSignParity(state, result, isByte);
}

void Flags::clearCarryOverflow(MachineState& state) {
    state.carryFlag = false;
    state.overflowFlag = false;
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/executor/Flags.h src/executor/Flags.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo Flags (zero/sign/parity, carry/overflow add e sub)"
```

---

## Task 5: Operands read/write (TDD)

**Files:**
- Modify: `src/executor/Operands.cpp`
- Test: `tests/test_logic.cpp`

Sostituisce gli stub di `readOperand`/`writeOperand` con l'implementazione completa (register / immediate / memory / indexed). Usa `Registers` e `Memory`.

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_operands_read_register() {
    MachineState state;
    Registers::write16(state, "BX", 0x00AA);
    assert(Operands::readOperand(state, "BX", OPERAND_REGISTER) == 0x00AA);
    Registers::write8(state, "CL", 0x05);
    assert(Operands::readOperand(state, "CL", OPERAND_REGISTER) == 5);
}

void test_operands_read_immediate() {
    MachineState state;
    assert(Operands::readOperand(state, "10", OPERAND_IMMEDIATE) == 10);
    assert(Operands::readOperand(state, "0Fh", OPERAND_IMMEDIATE) == 15);
}

void test_operands_write_register() {
    MachineState state;
    Operands::writeOperand(state, "AX", OPERAND_REGISTER, 0x1234);
    assert(Registers::read16(state, "AX") == 0x1234);
    Operands::writeOperand(state, "AL", OPERAND_REGISTER, 0x99);
    assert(Registers::read8(state, "AL") == 0x99);
}

void test_operands_read_write_memory() {
    MachineState state;
    Variable var;
    var.name = "num";
    var.offset = 0;
    var.type = TYPE_DW;
    var.bytes.assign(2, 0);
    state.variables.push_back(var);
    Operands::writeOperand(state, "num", OPERAND_MEMORY, 0x0102);
    assert(Operands::readOperand(state, "num", OPERAND_MEMORY) == 0x0102);
}
```

Registrare in `main()`:

```cpp
    test_operands_read_register();
    test_operands_read_immediate();
    test_operands_write_register();
    test_operands_read_write_memory();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (gli stub restituiscono 0 / non scrivono → asserzioni falliscono).

- [ ] **Step 3: Implementare read/write in `Operands.cpp`**

Aggiungere gli include in cima a `src/executor/Operands.cpp` (sotto quelli esistenti):

```cpp
#include "executor/Registers.h"
#include "executor/Memory.h"
#include <vector>
```

Aggiungere un namespace anonimo con gli helper per l'indirizzamento indicizzato (subito dopo gli include):

```cpp
namespace {
    std::vector<std::string> splitByPlus(const std::string& text) {
        std::vector<std::string> parts;
        std::string current;
        for (size_t index = 0; index < text.size(); index = index + 1) {
            if (text[index] == '+') {
                parts.push_back(Tokens::trim(current));
                current = "";
            }
            else {
                current += text[index];
            }
        }
        parts.push_back(Tokens::trim(current));
        return parts;
    }

    int effectiveOffset(const MachineState& state, const std::string& operand) {
        std::string inner = operand;
        size_t open = inner.find('[');
        size_t close = inner.find(']');
        if (open != std::string::npos && close != std::string::npos && close > open) {
            inner = inner.substr(open + 1, close - open - 1);
        }
        std::vector<std::string> parts = splitByPlus(inner);
        int total = 0;
        for (size_t index = 0; index < parts.size(); index = index + 1) {
            std::string part = parts[index];
            if (part.empty()) {
                continue;
            }
            if (Registers::is16BitRegister(part)) {
                total = total + (int)Registers::read16(state, part);
            }
            else if (Registers::is8BitRegister(part)) {
                total = total + (int)Registers::read8(state, part);
            }
            else {
                int number = 0;
                if (Operands::parseNumber(part, number)) {
                    total = total + number;
                }
                else {
                    int varIndex = 0;
                    if (Memory::findVariable(state, part, varIndex)) {
                        total = total + state.variables[varIndex].offset;
                    }
                }
            }
        }
        return total;
    }
}
```

Sostituire le due funzioni stub `readOperand`/`writeOperand` con:

```cpp
int Operands::readOperand(const MachineState& state, const std::string& operand, OperandType type) {
    if (type == OPERAND_REGISTER) {
        if (Registers::is8BitRegister(operand)) {
            return (int)Registers::read8(state, operand);
        }
        return (int)Registers::read16(state, operand);
    }
    if (type == OPERAND_IMMEDIATE) {
        int value = 0;
        Operands::parseNumber(operand, value);
        return value;
    }
    if (type == OPERAND_MEMORY) {
        int index = 0;
        if (Memory::findVariable(state, operand, index)) {
            if (state.variables[index].type == TYPE_DB) {
                return (int)Memory::readVarByte(state, operand);
            }
            return (int)Memory::readVarWord(state, operand);
        }
        return 0;
    }
    if (type == OPERAND_INDEXED) {
        int offset = effectiveOffset(state, operand);
        return (int)Memory::readWordAtOffset(state, offset);
    }
    return 0;
}

void Operands::writeOperand(MachineState& state, const std::string& operand, OperandType type, int value) {
    if (type == OPERAND_REGISTER) {
        if (Registers::is8BitRegister(operand)) {
            Registers::write8(state, operand, (uint8_t)(value & 0xFF));
        }
        else {
            Registers::write16(state, operand, (uint16_t)(value & 0xFFFF));
        }
        return;
    }
    if (type == OPERAND_MEMORY) {
        int index = 0;
        if (Memory::findVariable(state, operand, index)) {
            if (state.variables[index].type == TYPE_DB) {
                Memory::writeVarByte(state, operand, (uint8_t)(value & 0xFF));
            }
            else {
                Memory::writeVarWord(state, operand, (uint16_t)(value & 0xFFFF));
            }
        }
        return;
    }
    if (type == OPERAND_INDEXED) {
        int offset = effectiveOffset(state, operand);
        Memory::writeWordAtOffset(state, offset, (uint16_t)(value & 0xFFFF));
        return;
    }
}
```

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Operands.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: Operands read/write (register/immediate/memory/indexed)"
```

---

## Task 6: Executor scaffolding — init, history, dispatch (TDD)

**Files:**
- Create: `src/executor/Executor.h`
- Create: `src/executor/Executor.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

Crea l'engine con `init` (caricamento variabili `.data`, mappa label, snapshot iniziale), `step`/`stepBack`/`reset`/`current`, la dispatch `executeInstruction` e i sei handler come **stub che ritornano false**. Gli handler verranno implementati nei Task 7-13.

- [ ] **Step 1: Creare `Executor.h`**

```cpp
#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <vector>
#include <map>
#include <string>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"
#include "parser/ParseResult.h"

struct ExecutionContext {
    std::vector<CodeSegment> code;
    std::map<std::string, int> labels;
    std::vector<MachineState> history;
};

namespace Executor {
    void init(ExecutionContext& ctx, const ParseResult& parseResult);
    bool step(ExecutionContext& ctx);
    bool stepBack(ExecutionContext& ctx);
    void reset(ExecutionContext& ctx);
    const MachineState& current(const ExecutionContext& ctx);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include:

```cpp
#include "executor/Executor.h"
```

Aggiungere:

```cpp
void test_executor_init_loads_variables() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "num DB 5\n"
        "word1 DW 0ABCDh\n"
        ".code\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.history.size() == 1);
    const MachineState& state = Executor::current(ctx);
    assert(state.variables.size() == 2);
    assert(state.variables[0].name == "num");
    assert(state.variables[0].offset == 0);
    assert(state.variables[0].bytes.size() == 1);
    assert(state.variables[0].bytes[0] == 5);
    assert(state.variables[1].name == "word1");
    assert(state.variables[1].offset == 1);
    assert(state.variables[1].bytes.size() == 2);
    assert(state.variables[1].bytes[0] == 0xCD);
    assert(state.variables[1].bytes[1] == 0xAB);
}

void test_executor_init_state_defaults() {
    ParseResult result = Parser::parseSource(".code\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    const MachineState& state = Executor::current(ctx);
    assert(state.ax == 0);
    assert(state.halted == false);
    assert(state.sp == state.stack.size());
    assert(state.currentInstruction == 0);
}

void test_executor_init_labels() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "done: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.labels.find("DONE") != ctx.labels.end());
    assert(ctx.labels["DONE"] == 1);
}

void test_executor_stepback_at_start() {
    ParseResult result = Parser::parseSource(".code\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(Executor::stepBack(ctx) == false);
    assert(ctx.history.size() == 1);
}
```

Registrare in `main()`:

```cpp
    test_executor_init_loads_variables();
    test_executor_init_state_defaults();
    test_executor_init_labels();
    test_executor_stepback_at_start();
```

- [ ] **Step 3: Aggiungere `Executor.cpp` al target test e verificare il fallimento**

In `CMakeLists.txt`, sotto `src/executor/Flags.cpp`, aggiungere:

```cmake
    src/executor/Executor.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Executor.cpp`).

- [ ] **Step 4: Implementare `Executor.cpp` (scaffolding completo, handler stub)**

```cpp
#include "executor/Executor.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include "executor/Operands.h"
#include "executor/Flags.h"
#include "parser/Tokens.h"

namespace {
    int firstExecutable(const std::vector<CodeSegment>& code, int from) {
        int index = from;
        while (index < (int)code.size()) {
            if (code[index].isComment == false && code[index].opcode != OP_NONE) {
                return index;
            }
            index = index + 1;
        }
        return (int)code.size();
    }

    void appendValueBytes(std::vector<uint8_t>& bytes, const std::string& value, DataType type) {
        std::string trimmed = Tokens::trim(value);
        if (trimmed.size() >= 2 && (trimmed[0] == '"' || trimmed[0] == '\'')) {
            char quote = trimmed[0];
            for (size_t index = 1; index < trimmed.size(); index = index + 1) {
                if (trimmed[index] == quote) {
                    break;
                }
                bytes.push_back((uint8_t)trimmed[index]);
            }
            return;
        }
        if (trimmed == "?") {
            int count = 1;
            if (type == TYPE_DW) {
                count = 2;
            }
            if (type == TYPE_DD) {
                count = 4;
            }
            for (int index = 0; index < count; index = index + 1) {
                bytes.push_back(0);
            }
            return;
        }
        int numberValue = 0;
        Operands::parseNumber(trimmed, numberValue);
        bytes.push_back((uint8_t)(numberValue & 0xFF));
        if (type == TYPE_DW || type == TYPE_DD) {
            bytes.push_back((uint8_t)((numberValue >> 8) & 0xFF));
        }
        if (type == TYPE_DD) {
            bytes.push_back((uint8_t)((numberValue >> 16) & 0xFF));
            bytes.push_back((uint8_t)((numberValue >> 24) & 0xFF));
        }
    }

    Variable buildVariable(const DataSegment& data, int offset) {
        Variable var;
        var.name = data.name;
        var.offset = offset;
        var.type = data.type;
        if (data.isDup) {
            for (int index = 0; index < data.dupCount; index = index + 1) {
                appendValueBytes(var.bytes, data.dupValue, data.type);
            }
        }
        else if (data.isArray) {
            for (size_t index = 0; index < data.elements.size(); index = index + 1) {
                appendValueBytes(var.bytes, data.elements[index], data.type);
            }
        }
        else {
            appendValueBytes(var.bytes, data.initValue, data.type);
        }
        return var;
    }

    void initMachineState(MachineState& state, const ParseResult& parseResult) {
        state.ax = 0;
        state.bx = 0;
        state.cx = 0;
        state.dx = 0;
        state.si = 0;
        state.di = 0;
        state.bp = 0;
        state.ip = 0;
        state.carryFlag = false;
        state.zeroFlag = false;
        state.signFlag = false;
        state.overflowFlag = false;
        state.parityFlag = false;
        state.auxiliaryFlag = false;
        state.trapFlag = false;
        state.interruptFlag = false;
        state.directionFlag = false;
        state.variables.clear();
        int offset = 0;
        for (size_t index = 0; index < parseResult.dataLines.size(); index = index + 1) {
            Variable var = buildVariable(parseResult.dataLines[index], offset);
            offset = offset + (int)var.bytes.size();
            state.variables.push_back(var);
        }
        int stackSize = 256;
        if (parseResult.stackLines.empty() == false) {
            if (parseResult.stackLines[0].size > 0) {
                stackSize = parseResult.stackLines[0].size;
            }
        }
        state.stack.assign(stackSize, 0);
        state.sp = (uint16_t)stackSize;
        state.outputBuffer = "";
        state.inputBuffer = "";
        state.inputPosition = 0;
        state.waitingForInput = false;
        state.halted = false;
        state.currentInstruction = firstExecutable(parseResult.codeLines, 0);
        state.ip = (uint16_t)state.currentInstruction;
    }

    bool operandIsByte(const MachineState& state, const std::string& operand, OperandType type) {
        if (type == OPERAND_REGISTER) {
            return Registers::is8BitRegister(operand);
        }
        if (type == OPERAND_MEMORY) {
            int index = 0;
            if (Memory::findVariable(state, operand, index)) {
                return state.variables[index].type == TYPE_DB;
            }
        }
        return false;
    }

    bool executeDataMove(MachineState& state, const CodeSegment& line) {
        return false;
    }

    bool executeArithmetic(MachineState& state, const CodeSegment& line) {
        return false;
    }

    bool executeLogic(MachineState& state, const CodeSegment& line) {
        return false;
    }

    bool executeShift(MachineState& state, const CodeSegment& line) {
        return false;
    }

    bool executeControlFlow(ExecutionContext& ctx, MachineState& state, const CodeSegment& line, int fallthrough) {
        return false;
    }

    bool executeInterrupt(MachineState& state, const CodeSegment& line) {
        return false;
    }

    void executeInstruction(ExecutionContext& ctx, MachineState& state, const CodeSegment& line, int fallthrough) {
        state.currentInstruction = fallthrough;
        if (executeDataMove(state, line)) {
            return;
        }
        if (executeArithmetic(state, line)) {
            return;
        }
        if (executeLogic(state, line)) {
            return;
        }
        if (executeShift(state, line)) {
            return;
        }
        if (executeControlFlow(ctx, state, line, fallthrough)) {
            return;
        }
        if (executeInterrupt(state, line)) {
            return;
        }
    }
}

void Executor::init(ExecutionContext& ctx, const ParseResult& parseResult) {
    ctx.code = parseResult.codeLines;
    ctx.labels.clear();
    for (size_t index = 0; index < ctx.code.size(); index = index + 1) {
        if (ctx.code[index].isLabel) {
            ctx.labels[Tokens::toUpper(ctx.code[index].labelName)] = (int)index;
        }
    }
    MachineState state;
    initMachineState(state, parseResult);
    ctx.history.clear();
    ctx.history.push_back(state);
}

bool Executor::step(ExecutionContext& ctx) {
    if (ctx.history.back().halted) {
        return false;
    }
    MachineState state = ctx.history.back();
    state.waitingForInput = false;
    if (state.currentInstruction >= (int)ctx.code.size()) {
        state.halted = true;
        ctx.history.push_back(state);
        return false;
    }
    CodeSegment line = ctx.code[state.currentInstruction];
    int fallthrough = firstExecutable(ctx.code, state.currentInstruction + 1);
    executeInstruction(ctx, state, line, fallthrough);
    if (state.waitingForInput) {
        ctx.history.back().waitingForInput = true;
        return false;
    }
    state.ip = (uint16_t)state.currentInstruction;
    ctx.history.push_back(state);
    if (state.halted) {
        return false;
    }
    return true;
}

bool Executor::stepBack(ExecutionContext& ctx) {
    if (ctx.history.size() <= 1) {
        return false;
    }
    ctx.history.pop_back();
    return true;
}

void Executor::reset(ExecutionContext& ctx) {
    if (ctx.history.empty()) {
        return;
    }
    MachineState first = ctx.history[0];
    ctx.history.clear();
    ctx.history.push_back(first);
}

const MachineState& Executor::current(const ExecutionContext& ctx) {
    return ctx.history.back();
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/executor/Executor.h src/executor/Executor.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: Executor scaffolding (init, history, dispatch con handler stub)"
```

---

## Task 7: Handler executeDataMove (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

Implementa MOV, XCHG, PUSH, POP, LEA.

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_mov() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nMOV BX, AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 5);
    assert(Registers::read16(state, "BX") == 5);
}

void test_executor_xchg() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nMOV BX, 2\nXCHG AX, BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
    assert(Registers::read16(state, "BX") == 1);
}

void test_executor_push_pop() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1234h\nPUSH AX\nMOV AX, 0\nPOP BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 0x1234);
}

void test_executor_lea() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "first DB 0\n"
        "second DB 0\n"
        ".code\n"
        "LEA BX, second\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 1);
}
```

Registrare in `main()`:

```cpp
    test_executor_mov();
    test_executor_xchg();
    test_executor_push_pop();
    test_executor_lea();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (lo stub `executeDataMove` non fa nulla).

- [ ] **Step 3: Implementare `executeDataMove` in `Executor.cpp`**

Sostituire lo stub:

```cpp
    bool executeDataMove(MachineState& state, const CodeSegment& line) {
        return false;
    }
```

con:

```cpp
    int variableOffset(const MachineState& state, const std::string& name) {
        int index = 0;
        if (Memory::findVariable(state, name, index)) {
            return state.variables[index].offset;
        }
        return 0;
    }

    bool executeDataMove(MachineState& state, const CodeSegment& line) {
        if (line.opcode == OP_MOV) {
            int value = Operands::readOperand(state, line.operand2, line.op2Type);
            Operands::writeOperand(state, line.operand1, line.op1Type, value);
            return true;
        }
        if (line.opcode == OP_XCHG) {
            int first = Operands::readOperand(state, line.operand1, line.op1Type);
            int second = Operands::readOperand(state, line.operand2, line.op2Type);
            Operands::writeOperand(state, line.operand1, line.op1Type, second);
            Operands::writeOperand(state, line.operand2, line.op2Type, first);
            return true;
        }
        if (line.opcode == OP_PUSH) {
            int value = Operands::readOperand(state, line.operand1, line.op1Type);
            Memory::pushWord(state, (uint16_t)(value & 0xFFFF));
            return true;
        }
        if (line.opcode == OP_POP) {
            uint16_t value = Memory::popWord(state);
            Operands::writeOperand(state, line.operand1, line.op1Type, (int)value);
            return true;
        }
        if (line.opcode == OP_LEA) {
            int offset = variableOffset(state, line.operand2);
            Operands::writeOperand(state, line.operand1, line.op1Type, offset);
            return true;
        }
        return false;
    }
```

(`variableOffset` va inserita nel namespace anonimo, subito sopra `executeDataMove`.)

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: esecuzione istruzioni dati (MOV, XCHG, PUSH, POP, LEA)"
```

---

## Task 8: Handler executeArithmetic — ADD/ADC/SUB/SBB/INC/DEC/NEG/CMP (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_add() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nADD AX, 3\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.zeroFlag == false);
    assert(state.carryFlag == false);
}

void test_executor_sub_to_zero() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nSUB AX, 5\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0);
    assert(state.zeroFlag == true);
}

void test_executor_sub_below_zero() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nSUB AX, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0xFFFF);
    assert(state.carryFlag == true);
    assert(state.signFlag == true);
}

void test_executor_inc_dec() {
    ParseResult result = Parser::parseSource(".code\nMOV CX, 10\nINC CX\nDEC CX\nDEC CX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "CX") == 9);
}

void test_executor_cmp_sets_flags_not_dest() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 7\nCMP AX, 7\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 7);
    assert(state.zeroFlag == true);
}
```

Registrare in `main()`:

```cpp
    test_executor_add();
    test_executor_sub_to_zero();
    test_executor_sub_below_zero();
    test_executor_inc_dec();
    test_executor_cmp_sets_flags_not_dest();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (lo stub `executeArithmetic` non fa nulla).

- [ ] **Step 3: Implementare `executeArithmetic` in `Executor.cpp`**

Sostituire lo stub:

```cpp
    bool executeArithmetic(MachineState& state, const CodeSegment& line) {
        return false;
    }
```

con:

```cpp
    bool executeArithmetic(MachineState& state, const CodeSegment& line) {
        if (line.opcode == OP_ADD || line.opcode == OP_ADC) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int carryIn = 0;
            if (line.opcode == OP_ADC && state.carryFlag) {
                carryIn = 1;
            }
            int result = a + b + carryIn;
            Flags::updateAddFlags(state, a, b + carryIn, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_SUB || line.opcode == OP_SBB) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int borrow = 0;
            if (line.opcode == OP_SBB && state.carryFlag) {
                borrow = 1;
            }
            int result = a - b - borrow;
            Flags::updateSubFlags(state, a, b + borrow, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_CMP) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = a - b;
            Flags::updateSubFlags(state, a, b, result, isByte);
            return true;
        }
        if (line.opcode == OP_INC) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = a + 1;
            bool savedCarry = state.carryFlag;
            Flags::updateAddFlags(state, a, 1, result, isByte);
            state.carryFlag = savedCarry;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_DEC) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = a - 1;
            bool savedCarry = state.carryFlag;
            Flags::updateSubFlags(state, a, 1, result, isByte);
            state.carryFlag = savedCarry;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_NEG) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = 0 - a;
            Flags::updateSubFlags(state, 0, a, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        return false;
    }
```

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: aritmetica base (ADD/ADC/SUB/SBB/INC/DEC/NEG/CMP)"
```

---

## Task 9: Aritmetica MUL/IMUL/DIV/IDIV (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

Estende `executeArithmetic` con moltiplicazione e divisione (con e senza segno), che usano AL/AX/DX implicitamente.

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_mul_byte() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 4\nMOV BL, 5\nMUL BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 20);
}

void test_executor_mul_word() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1000\nMOV BX, 3\nMUL BX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 3000);
    assert(Registers::read16(state, "DX") == 0);
}

void test_executor_div_byte() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 23\nMOV BL, 5\nDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 4);
    assert(Registers::read8(state, "AH") == 3);
}

void test_executor_idiv_negative() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nSUB AX, 20\nMOV BL, 5\nIDIV BL\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert((int8_t)Registers::read8(state, "AL") == -4);
}
```

Registrare in `main()`:

```cpp
    test_executor_mul_byte();
    test_executor_mul_word();
    test_executor_div_byte();
    test_executor_idiv_negative();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (MUL/DIV non gestiti).

- [ ] **Step 3: Estendere `executeArithmetic`**

In `executeArithmetic`, subito prima della riga finale `return false;`, inserire:

```cpp
        if (line.opcode == OP_MUL) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int source = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte) {
                int product = (int)Registers::read8(state, "AL") * (source & 0xFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                if ((product & 0xFF00) != 0) {
                    state.carryFlag = true;
                    state.overflowFlag = true;
                }
                else {
                    state.carryFlag = false;
                    state.overflowFlag = false;
                }
            }
            else {
                unsigned int product = (unsigned int)Registers::read16(state, "AX") * (unsigned int)(source & 0xFFFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                Registers::write16(state, "DX", (uint16_t)((product >> 16) & 0xFFFF));
                if (((product >> 16) & 0xFFFF) != 0) {
                    state.carryFlag = true;
                    state.overflowFlag = true;
                }
                else {
                    state.carryFlag = false;
                    state.overflowFlag = false;
                }
            }
            return true;
        }
        if (line.opcode == OP_IMUL) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int source = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte) {
                int product = (int)(int8_t)Registers::read8(state, "AL") * (int)(int8_t)(source & 0xFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
            }
            else {
                int product = (int)(int16_t)Registers::read16(state, "AX") * (int)(int16_t)(source & 0xFFFF);
                Registers::write16(state, "AX", (uint16_t)(product & 0xFFFF));
                Registers::write16(state, "DX", (uint16_t)((product >> 16) & 0xFFFF));
            }
            return true;
        }
        if (line.opcode == OP_DIV) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int divisor = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte) {
                int d = divisor & 0xFF;
                if (d == 0) {
                    state.halted = true;
                    return true;
                }
                int dividend = (int)Registers::read16(state, "AX");
                Registers::write8(state, "AL", (uint8_t)(dividend / d));
                Registers::write8(state, "AH", (uint8_t)(dividend % d));
            }
            else {
                unsigned int d = (unsigned int)(divisor & 0xFFFF);
                if (d == 0) {
                    state.halted = true;
                    return true;
                }
                unsigned int dividend = ((unsigned int)Registers::read16(state, "DX") << 16) | (unsigned int)Registers::read16(state, "AX");
                Registers::write16(state, "AX", (uint16_t)(dividend / d));
                Registers::write16(state, "DX", (uint16_t)(dividend % d));
            }
            return true;
        }
        if (line.opcode == OP_IDIV) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int divisor = Operands::readOperand(state, line.operand1, line.op1Type);
            if (isByte) {
                int d = (int)(int8_t)(divisor & 0xFF);
                if (d == 0) {
                    state.halted = true;
                    return true;
                }
                int dividend = (int)(int16_t)Registers::read16(state, "AX");
                Registers::write8(state, "AL", (uint8_t)(dividend / d));
                Registers::write8(state, "AH", (uint8_t)(dividend % d));
            }
            else {
                int d = (int)(int16_t)(divisor & 0xFFFF);
                if (d == 0) {
                    state.halted = true;
                    return true;
                }
                int dividend = (int)((((unsigned int)Registers::read16(state, "DX")) << 16) | (unsigned int)Registers::read16(state, "AX"));
                Registers::write16(state, "AX", (uint16_t)(dividend / d));
                Registers::write16(state, "DX", (uint16_t)(dividend % d));
            }
            return true;
        }
```

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: moltiplicazione e divisione (MUL/IMUL/DIV/IDIV)"
```

---

## Task 10: Handler executeLogic — AND/OR/XOR/NOT/TEST (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_and() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 12\nAND AX, 10\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.carryFlag == false);
    assert(state.overflowFlag == false);
}

void test_executor_or_xor() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 12\nOR AX, 1\nXOR AX, 13\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0);
    assert(state.zeroFlag == true);
}

void test_executor_not() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 0\nNOT AX\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 0xFFFF);
}

void test_executor_test_keeps_dest() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 8\nTEST AX, 8\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
    assert(state.zeroFlag == false);
}
```

Registrare in `main()`:

```cpp
    test_executor_and();
    test_executor_or_xor();
    test_executor_not();
    test_executor_test_keeps_dest();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (stub `executeLogic`).

- [ ] **Step 3: Implementare `executeLogic`**

Sostituire lo stub:

```cpp
    bool executeLogic(MachineState& state, const CodeSegment& line) {
        return false;
    }
```

con:

```cpp
    bool executeLogic(MachineState& state, const CodeSegment& line) {
        if (line.opcode == OP_AND || line.opcode == OP_OR || line.opcode == OP_XOR) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = 0;
            if (line.opcode == OP_AND) {
                result = a & b;
            }
            else if (line.opcode == OP_OR) {
                result = a | b;
            }
            else {
                result = a ^ b;
            }
            Flags::clearCarryOverflow(state);
            Flags::updateZeroSignParity(state, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_NOT) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int result = ~a;
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            return true;
        }
        if (line.opcode == OP_TEST) {
            bool isByte = operandIsByte(state, line.operand1, line.op1Type);
            int a = Operands::readOperand(state, line.operand1, line.op1Type);
            int b = Operands::readOperand(state, line.operand2, line.op2Type);
            int result = a & b;
            Flags::clearCarryOverflow(state);
            Flags::updateZeroSignParity(state, result, isByte);
            return true;
        }
        return false;
    }
```

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: operazioni logiche (AND/OR/XOR/NOT/TEST)"
```

---

## Task 11: Handler executeShift — SHL/SHR/SAR/ROL/ROR/RCL/RCR (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

Il conteggio di scorrimento è `operand2` se presente, altrimenti 1.

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_shl() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nSHL AX, 3\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 8);
}

void test_executor_shr() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 8\nSHR AX, 2\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
}

void test_executor_rol() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 81h\nROL AL, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 0x03);
    assert(state.carryFlag == true);
}

void test_executor_ror() {
    ParseResult result = Parser::parseSource(".code\nMOV AL, 01h\nROR AL, 1\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == 0x80);
    assert(state.carryFlag == true);
}
```

Registrare in `main()`:

```cpp
    test_executor_shl();
    test_executor_shr();
    test_executor_rol();
    test_executor_ror();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (stub `executeShift`).

- [ ] **Step 3: Implementare `executeShift`**

Sostituire lo stub:

```cpp
    bool executeShift(MachineState& state, const CodeSegment& line) {
        return false;
    }
```

con:

```cpp
    int shiftCount(const MachineState& state, const CodeSegment& line) {
        if (line.op2Type == OPERAND_NONE) {
            return 1;
        }
        return Operands::readOperand(state, line.operand2, line.op2Type);
    }

    bool executeShift(MachineState& state, const CodeSegment& line) {
        if (line.opcode != OP_SHL && line.opcode != OP_SHR && line.opcode != OP_SAR &&
            line.opcode != OP_ROL && line.opcode != OP_ROR && line.opcode != OP_RCL &&
            line.opcode != OP_RCR) {
            return false;
        }
        bool isByte = operandIsByte(state, line.operand1, line.op1Type);
        int width = 16;
        int mask = 0xFFFF;
        int topMask = 0x8000;
        if (isByte) {
            width = 8;
            mask = 0xFF;
            topMask = 0x80;
        }
        int value = Operands::readOperand(state, line.operand1, line.op1Type) & mask;
        int count = shiftCount(state, line);
        for (int iteration = 0; iteration < count; iteration = iteration + 1) {
            if (line.opcode == OP_SHL) {
                if ((value & topMask) != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
                value = (value << 1) & mask;
            }
            else if (line.opcode == OP_SHR) {
                if ((value & 1) != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
                value = (value & mask) >> 1;
            }
            else if (line.opcode == OP_SAR) {
                if ((value & 1) != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
                bool negative = (value & topMask) != 0;
                value = (value & mask) >> 1;
                if (negative) {
                    value = value | topMask;
                }
            }
            else if (line.opcode == OP_ROL) {
                int top = 0;
                if ((value & topMask) != 0) {
                    top = 1;
                }
                value = ((value << 1) | top) & mask;
                if (top != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_ROR) {
                int bottom = value & 1;
                value = ((value >> 1) | (bottom << (width - 1))) & mask;
                if (bottom != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_RCL) {
                int oldCarry = 0;
                if (state.carryFlag) {
                    oldCarry = 1;
                }
                int top = 0;
                if ((value & topMask) != 0) {
                    top = 1;
                }
                value = ((value << 1) | oldCarry) & mask;
                if (top != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
            }
            else if (line.opcode == OP_RCR) {
                int oldCarry = 0;
                if (state.carryFlag) {
                    oldCarry = 1;
                }
                int bottom = value & 1;
                value = ((value >> 1) | (oldCarry << (width - 1))) & mask;
                if (bottom != 0) {
                    state.carryFlag = true;
                }
                else {
                    state.carryFlag = false;
                }
            }
        }
        Flags::updateZeroSignParity(state, value, isByte);
        Operands::writeOperand(state, line.operand1, line.op1Type, value);
        return true;
    }
```

(`shiftCount` va nel namespace anonimo, subito sopra `executeShift`.)

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: shift e rotate (SHL/SHR/SAR/ROL/ROR/RCL/RCR)"
```

---

## Task 12: Handler executeControlFlow — JMP/Jcc/LOOP/CALL/RET/NOP/HLT (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_jmp() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "JMP fine\n"
        "MOV AX, 99\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 1);
}

void test_executor_je_taken() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 5\n"
        "CMP AX, 5\n"
        "JE uguale\n"
        "MOV BX, 1\n"
        "JMP fine\n"
        "uguale: MOV BX, 2\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 2);
}

void test_executor_jne_not_taken() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 5\n"
        "CMP AX, 5\n"
        "JNE diverso\n"
        "MOV BX, 7\n"
        "JMP fine\n"
        "diverso: MOV BX, 8\n"
        "fine: HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "BX") == 7);
}

void test_executor_loop() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV CX, 3\n"
        "MOV AX, 0\n"
        "ancora: INC AX\n"
        "LOOP ancora\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 3);
    assert(Registers::read16(state, "CX") == 0);
}

void test_executor_call_ret() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AX, 1\n"
        "CALL imposta\n"
        "INC AX\n"
        "HLT\n"
        "imposta: MOV BX, 7\n"
        "RET\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read16(state, "AX") == 2);
    assert(Registers::read16(state, "BX") == 7);
}

void test_executor_hlt_stops() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nHLT\nMOV AX, 99\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(Registers::read16(state, "AX") == 1);
}
```

Registrare in `main()`:

```cpp
    test_executor_jmp();
    test_executor_je_taken();
    test_executor_jne_not_taken();
    test_executor_loop();
    test_executor_call_ret();
    test_executor_hlt_stops();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (stub `executeControlFlow`).

- [ ] **Step 3: Implementare `executeControlFlow`**

Sostituire lo stub:

```cpp
    bool executeControlFlow(ExecutionContext& ctx, MachineState& state, const CodeSegment& line, int fallthrough) {
        return false;
    }
```

con:

```cpp
    void jumpTo(ExecutionContext& ctx, MachineState& state, const std::string& label) {
        std::string upper = Tokens::toUpper(label);
        std::map<std::string, int>::const_iterator found = ctx.labels.find(upper);
        if (found != ctx.labels.end()) {
            state.currentInstruction = firstExecutable(ctx.code, found->second);
        }
    }

    bool isConditionalJump(OpCode opcode) {
        if (opcode == OP_JE || opcode == OP_JNE || opcode == OP_JZ || opcode == OP_JNZ ||
            opcode == OP_JG || opcode == OP_JGE || opcode == OP_JL || opcode == OP_JLE ||
            opcode == OP_JA || opcode == OP_JAE || opcode == OP_JB || opcode == OP_JBE ||
            opcode == OP_JC || opcode == OP_JNC || opcode == OP_JO || opcode == OP_JNO ||
            opcode == OP_JS || opcode == OP_JNS) {
            return true;
        }
        return false;
    }

    bool conditionMet(const MachineState& state, OpCode opcode) {
        if (opcode == OP_JE || opcode == OP_JZ) {
            return state.zeroFlag;
        }
        if (opcode == OP_JNE || opcode == OP_JNZ) {
            return state.zeroFlag == false;
        }
        if (opcode == OP_JS) {
            return state.signFlag;
        }
        if (opcode == OP_JNS) {
            return state.signFlag == false;
        }
        if (opcode == OP_JC || opcode == OP_JB) {
            return state.carryFlag;
        }
        if (opcode == OP_JNC || opcode == OP_JAE) {
            return state.carryFlag == false;
        }
        if (opcode == OP_JO) {
            return state.overflowFlag;
        }
        if (opcode == OP_JNO) {
            return state.overflowFlag == false;
        }
        if (opcode == OP_JG) {
            return state.zeroFlag == false && state.signFlag == state.overflowFlag;
        }
        if (opcode == OP_JGE) {
            return state.signFlag == state.overflowFlag;
        }
        if (opcode == OP_JL) {
            return state.signFlag != state.overflowFlag;
        }
        if (opcode == OP_JLE) {
            return state.zeroFlag || state.signFlag != state.overflowFlag;
        }
        if (opcode == OP_JA) {
            return state.carryFlag == false && state.zeroFlag == false;
        }
        if (opcode == OP_JBE) {
            return state.carryFlag || state.zeroFlag;
        }
        return false;
    }

    bool executeControlFlow(ExecutionContext& ctx, MachineState& state, const CodeSegment& line, int fallthrough) {
        if (line.opcode == OP_NOP) {
            return true;
        }
        if (line.opcode == OP_HLT) {
            state.halted = true;
            return true;
        }
        if (line.opcode == OP_JMP) {
            jumpTo(ctx, state, line.operand1);
            return true;
        }
        if (isConditionalJump(line.opcode)) {
            if (conditionMet(state, line.opcode)) {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_LOOP) {
            uint16_t counter = Registers::read16(state, "CX");
            counter = (uint16_t)(counter - 1);
            Registers::write16(state, "CX", counter);
            if (counter != 0) {
                jumpTo(ctx, state, line.operand1);
            }
            return true;
        }
        if (line.opcode == OP_CALL) {
            Memory::pushWord(state, (uint16_t)fallthrough);
            jumpTo(ctx, state, line.operand1);
            return true;
        }
        if (line.opcode == OP_RET) {
            int target = (int)Memory::popWord(state);
            state.currentInstruction = target;
            return true;
        }
        return false;
    }
```

(`jumpTo`, `isConditionalJump`, `conditionMet` vanno nel namespace anonimo, subito sopra `executeControlFlow`.)

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: controllo di flusso (JMP, jump condizionali, LOOP, CALL, RET, NOP, HLT)"
```

---

## Task 13: Handler executeInterrupt — INT 20h/21h (TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

Servizi: `INT 20h` termina; `INT 21h` con `AH=4Ch` termina, `AH=02h` stampa carattere (DL), `AH=09h` stampa stringa `$`-terminata all'offset DX, `AH=01h` legge un carattere in AL (con echo), `AH=0Ah` input bufferizzato in una variabile.

- [ ] **Step 1: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_int_print_string() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "msg DB \"Ciao\", '$'\n"
        ".code\n"
        "LEA DX, msg\n"
        "MOV AH, 9\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.outputBuffer == "Ciao");
    assert(state.halted == true);
}

void test_executor_int_print_char() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV DL, 'X'\n"
        "MOV AH, 2\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.outputBuffer == "X");
}

void test_executor_int_read_char() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 1\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    ctx.history[0].inputBuffer = "Z";
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(Registers::read8(state, "AL") == (uint8_t)'Z');
}

void test_executor_int_terminate() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n"
        "MOV AX, 99\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    while (Executor::step(ctx)) { }
    const MachineState& state = Executor::current(ctx);
    assert(state.halted == true);
    assert(Registers::read16(state, "AX") != 99);
}

void test_executor_int_waiting_for_input() {
    ParseResult result = Parser::parseSource(
        ".code\n"
        "MOV AH, 1\n"
        "INT 21h\n"
        "MOV AH, 4Ch\n"
        "INT 21h\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    bool progressed = Executor::step(ctx);
    const MachineState& state = Executor::current(ctx);
    assert(progressed == false);
    assert(state.waitingForInput == true);
    assert(state.halted == false);
}
```

Registrare in `main()`:

```cpp
    test_executor_int_print_string();
    test_executor_int_print_char();
    test_executor_int_read_char();
    test_executor_int_terminate();
    test_executor_int_waiting_for_input();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: FAIL (stub `executeInterrupt`).

- [ ] **Step 3: Implementare `executeInterrupt`**

Sostituire lo stub:

```cpp
    bool executeInterrupt(MachineState& state, const CodeSegment& line) {
        return false;
    }
```

con:

```cpp
    bool executeInterrupt(MachineState& state, const CodeSegment& line) {
        if (line.opcode != OP_INT) {
            return false;
        }
        int number = Operands::readOperand(state, line.operand1, line.op1Type);
        if (number == 0x20) {
            state.halted = true;
            return true;
        }
        if (number != 0x21) {
            return true;
        }
        int service = Registers::read8(state, "AH");
        if (service == 0x4C) {
            state.halted = true;
            return true;
        }
        if (service == 0x02) {
            char character = (char)Registers::read8(state, "DL");
            state.outputBuffer.push_back(character);
            return true;
        }
        if (service == 0x09) {
            int offset = (int)Registers::read16(state, "DX");
            int varIndex = 0;
            if (Memory::findVariableByOffset(state, offset, varIndex)) {
                const Variable& var = state.variables[varIndex];
                int start = offset - var.offset;
                for (int index = start; index < (int)var.bytes.size(); index = index + 1) {
                    char character = (char)var.bytes[index];
                    if (character == '$') {
                        break;
                    }
                    state.outputBuffer.push_back(character);
                }
            }
            return true;
        }
        if (service == 0x01) {
            if (state.inputPosition < (int)state.inputBuffer.size()) {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                Registers::write8(state, "AL", (uint8_t)character);
                state.outputBuffer.push_back(character);
            }
            else {
                state.waitingForInput = true;
            }
            return true;
        }
        if (service == 0x0A) {
            int offset = (int)Registers::read16(state, "DX");
            int varIndex = 0;
            if (Memory::findVariableByOffset(state, offset, varIndex) == false) {
                return true;
            }
            Variable& var = state.variables[varIndex];
            int base = offset - var.offset;
            if (base + 1 >= (int)var.bytes.size()) {
                return true;
            }
            int maxLength = var.bytes[base];
            std::string lineRead;
            while (state.inputPosition < (int)state.inputBuffer.size()) {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                if (character == '\n') {
                    break;
                }
                lineRead.push_back(character);
            }
            if ((int)lineRead.size() > maxLength) {
                lineRead = lineRead.substr(0, maxLength);
            }
            var.bytes[base + 1] = (uint8_t)lineRead.size();
            for (int index = 0; index < (int)lineRead.size(); index = index + 1) {
                int position = base + 2 + index;
                if (position < (int)var.bytes.size()) {
                    var.bytes[position] = (uint8_t)lineRead[index];
                }
            }
            state.outputBuffer += lineRead;
            return true;
        }
        return true;
    }
```

- [ ] **Step 4: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```powershell
git add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: servizi INT 20h/21h (stampa, lettura, terminazione)"
```

---

## Task 14: History / Time-Travel end-to-end (TDD) + build app

**Files:**
- Test: `tests/test_logic.cpp`

L'API `stepBack`/`reset` è già implementata (Task 6). Qui si aggiungono i test end-to-end della history e si verifica che l'app compili ancora con i nuovi sorgenti inclusi via glob.

- [ ] **Step 1: Scrivere i test della history**

In `tests/test_logic.cpp`, aggiungere:

```cpp
void test_executor_history_growth_and_stepback() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 1\nMOV AX, 2\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    assert(ctx.history.size() == 1);
    assert(Executor::current(ctx).ax == 0);
    Executor::step(ctx);
    assert(ctx.history.size() == 2);
    assert(Executor::current(ctx).ax == 1);
    Executor::step(ctx);
    assert(ctx.history.size() == 3);
    assert(Executor::current(ctx).ax == 2);
    bool back = Executor::stepBack(ctx);
    assert(back == true);
    assert(ctx.history.size() == 2);
    assert(Executor::current(ctx).ax == 1);
}

void test_executor_reset_restores_initial() {
    ParseResult result = Parser::parseSource(".code\nMOV AX, 5\nMOV BX, 6\nHLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    Executor::reset(ctx);
    assert(ctx.history.size() == 1);
    const MachineState& state = Executor::current(ctx);
    assert(state.ax == 0);
    assert(state.bx == 0);
    assert(Executor::stepBack(ctx) == false);
}

void test_executor_stepback_restores_memory() {
    ParseResult result = Parser::parseSource(
        ".data\n"
        "num DW 0\n"
        ".code\n"
        "MOV AX, 42\n"
        "MOV num, AX\n"
        "HLT\n");
    ExecutionContext ctx;
    Executor::init(ctx, result);
    Executor::step(ctx);
    Executor::step(ctx);
    assert(Memory::readVarWord(Executor::current(ctx), "num") == 42);
    Executor::stepBack(ctx);
    assert(Memory::readVarWord(Executor::current(ctx), "num") == 0);
}
```

Registrare in `main()`:

```cpp
    test_executor_history_growth_and_stepback();
    test_executor_reset_restores_initial();
    test_executor_stepback_restores_memory();
```

- [ ] **Step 2: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
& ./build/tasm2_tests.exe
```

Expected: `All tests passed.` (l'API era già implementata; questi test la confermano end-to-end.)

- [ ] **Step 3: Verificare che l'app compili ancora**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK (i sorgenti `src/executor/*.cpp` entrano via glob nell'app, non ancora usati ma devono compilare).

- [ ] **Step 4: Commit**

```powershell
git add tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "test: history time-travel end-to-end (stepBack, reset, ripristino memoria)"
```

---

## Self-Review (compilata in fase di scrittura)

**Copertura spec:**
- §1 MachineState (registri/flag/variabili/stack/buffer/controllo) → Task 1; i 9 flag inclusi.
- §2 Registers H/L → Task 1.
- §3 Memory (stack push/pop, variabili per nome/offset, word at offset) → Task 2.
- §4 Operands (parseNumber + read/write register/immediate/memory/indexed) → Task 3 e 5.
- §5 Flags (ZSP, add, sub, clear) → Task 4.
- §6 Executor (init, step, stepBack, reset, current, dispatch) → Task 6.
- §7 salti/CALL/RET/LOOP → Task 12.
- §8 INT 21h (4Ch/02h/09h/01h/0Ah) + INT 20h, I/O via buffer, waitingForInput → Task 13.
- §9 history/time-travel → Task 6 (API) + Task 14 (test end-to-end).
- §10 strategia di test → distribuita su tutti i task (unit + end-to-end). Tutte le istruzioni delle 54: dati (Task 7), aritmetica (Task 8-9), logica (Task 10), shift/rotate (Task 11), controllo (Task 12), INT (Task 13).

**Placeholder:** nessun "TBD/TODO". Gli stub degli handler nel Task 6 sono intenzionali (scaffolding TDD) e vengono sostituiti integralmente nei Task 7-13.

**Consistenza tipi/firme:** `MachineState`/`Variable` (Task 1) usati identici ovunque. `ExecutionContext` (Task 6) con `code`/`labels`/`history`. Firme `Registers::*`, `Memory::*`, `Operands::*`, `Flags::*`, `Executor::*` coerenti tra dichiarazione (header) e uso nei test e negli handler. `OpCode`/`OperandType`/`DataType` da `structures/*.h`; `ParseResult`/`ParseError` da `parser/ParseResult.h`. Helper interni (`firstExecutable`, `operandIsByte`, `jumpTo`, `shiftCount`, `variableOffset`, `appendValueBytes`, `buildVariable`, `initMachineState`) tutti nel namespace anonimo di `Executor.cpp`, definiti prima dell'uso.

**Note di scope (dallo spec):** l'indirizzamento indicizzato e l'I/O 0Ah sono in forma semplificata; nessun collegamento alla UI in questo Task. Coerente con la sezione "Fuori scope" dello spec.
