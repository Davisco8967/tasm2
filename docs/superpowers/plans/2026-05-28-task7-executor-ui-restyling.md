# Task 7 — Restyling Esecutore Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Riorganizzare la schermata Esecutore con tabelle ordinate per registri/puntatori/segmenti/flag, un visualizzatore stack dinamico scrollabile e un visualizzatore delle variabili `.data`, più un'impostazione per mostrare i registri principali interi o suddivisi in High/Low.

**Architecture:** La logica pura (formattazione a 32 bit e decomposizione di una `Variable` in elementi) va in moduli senza ImGui (`ValueFormat`, nuovo `DataView`) testati con unit test. Il rendering dei pannelli va in un nuovo modulo ImGui `ExecutorPanels`. `ExecutorScreen` resta orchestratore (layout, controlli, console).

**Tech Stack:** C++11, Dear ImGui, GLFW/OpenGL, CMake, test custom in `tests/test_logic.cpp`.

---

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe e messaggi in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

## Comandi di build/test

- Compilare i test: `cmake --build build --target tasm2_tests`
- Eseguire i test: `./build/tasm2_tests.exe`
- Compilare l'app: `cmake --build build --target TASM2_IDE`
- Eseguire l'app: `./build/TASM2_IDE.exe`

## File toccati

- `src/ui/ValueFormat.h` / `.cpp` — aggiunta `formatDword` (MODIFICA).
- `src/ui/DataView.h` / `.cpp` — helper puri (NUOVO, no ImGui).
- `src/app/AppState.h` / `.cpp` — campo `splitMainRegisters` (MODIFICA).
- `src/ui/MenuBar.cpp` — radio modalità registri (MODIFICA).
- `src/ui/ExecutorPanels.h` / `.cpp` — rendering pannelli (NUOVO, ImGui).
- `src/ui/ExecutorScreen.cpp` — nuovo layout, rimozione `renderState`/`renderRegisterRow` (MODIFICA).
- `CMakeLists.txt` — `DataView.cpp` nel target `tasm2_tests` (MODIFICA).
- `tests/test_logic.cpp` — nuovi test (MODIFICA).

---

## Task 1: `ValueFormat::formatDword`

**Files:**
- Modify: `src/ui/ValueFormat.h`
- Modify: `src/ui/ValueFormat.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Write the failing tests**

In `tests/test_logic.cpp`, aggiungere queste funzioni (prima di `int main()`):

```cpp
void test_formatDword_hex() {
    assert(ValueFormat::formatDword(0x1234ABCDu, ENC_HEX) == "1234ABCDh");
    assert(ValueFormat::formatDword(0x0000000Au, ENC_HEX) == "0000000Ah");
}

void test_formatDword_dec() {
    assert(ValueFormat::formatDword(10u, ENC_DEC) == "10");
}

void test_formatDword_bin() {
    std::string result = ValueFormat::formatDword(0x0000000Au, ENC_BIN);
    assert(result == "00000000000000000000000000001010b");
}

void test_formatDword_text() {
    uint32_t value = (uint32_t)'A' | ((uint32_t)'B' << 8) | ((uint32_t)'C' << 16) | ((uint32_t)'D' << 24);
    assert(ValueFormat::formatDword(value, ENC_TEXT) == "ABCD");
    assert(ValueFormat::formatDword(0x00000041u, ENC_TEXT) == "A...");
}
```

In `int main()`, aggiungere le chiamate (vicino agli altri test di formato):

```cpp
    test_formatDword_hex();
    test_formatDword_dec();
    test_formatDword_bin();
    test_formatDword_text();
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `cmake --build build --target tasm2_tests`
Expected: FAIL in compilazione — `formatDword` non è membro di `ValueFormat`.

- [ ] **Step 3: Declare `formatDword` in the header**

In `src/ui/ValueFormat.h`, dentro `namespace ValueFormat`, dopo `formatRegisterWord`:

```cpp
    std::string formatDword(uint32_t value, ValueEncoding encoding);
```

- [ ] **Step 4: Implement `formatDword`**

In `src/ui/ValueFormat.cpp`, dopo `formatWord` (la funzione `binaryString` e `asciiChar` nell'anonymous namespace sono già disponibili):

```cpp
std::string ValueFormat::formatDword(uint32_t value, ValueEncoding encoding)
{
    if (encoding == ENC_HEX)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%08Xh", value);
        return std::string(buffer);
    }
    if (encoding == ENC_DEC)
    {
        return std::to_string((unsigned long)value);
    }
    if (encoding == ENC_BIN)
    {
        return binaryString(value, 32);
    }
    std::string text;
    text.push_back(asciiChar((uint8_t)(value & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 8) & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 16) & 0xFF)));
    text.push_back(asciiChar((uint8_t)((value >> 24) & 0xFF)));
    return text;
}
```

- [ ] **Step 5: Run tests to verify they pass**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: PASS — "All tests passed."

- [ ] **Step 6: Commit**

```bash
git add src/ui/ValueFormat.h src/ui/ValueFormat.cpp tests/test_logic.cpp
git commit -m "feat: formato a 32 bit (formatDword) per ValueFormat"
```

---

## Task 2: Modulo puro `DataView`

**Files:**
- Create: `src/ui/DataView.h`
- Create: `src/ui/DataView.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Write the failing tests**

In `tests/test_logic.cpp`, aggiungere `#include "ui/DataView.h"` con gli altri include in cima al file. Poi aggiungere queste funzioni prima di `int main()`:

```cpp
void test_dataView_typeName() {
    assert(DataView::dataTypeName(TYPE_DB) == "DB");
    assert(DataView::dataTypeName(TYPE_DW) == "DW");
    assert(DataView::dataTypeName(TYPE_DD) == "DD");
}

void test_dataView_typeWidth() {
    assert(DataView::typeByteWidth(TYPE_DB) == 1);
    assert(DataView::typeByteWidth(TYPE_DW) == 2);
    assert(DataView::typeByteWidth(TYPE_DD) == 4);
}

void test_dataView_singleByte() {
    Variable variable;
    variable.name = "x";
    variable.offset = 0;
    variable.type = TYPE_DB;
    variable.bytes.push_back(0x0A);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "0Ah");
}

void test_dataView_wordArray() {
    Variable variable;
    variable.name = "arr";
    variable.offset = 0;
    variable.type = TYPE_DW;
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    variable.bytes.push_back(0x78);
    variable.bytes.push_back(0x56);
    variable.bytes.push_back(0xCD);
    variable.bytes.push_back(0xAB);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 3);
    assert(elements[0] == "1234h");
    assert(elements[1] == "5678h");
    assert(elements[2] == "ABCDh");
}

void test_dataView_dwordArray() {
    Variable variable;
    variable.name = "d";
    variable.offset = 0;
    variable.type = TYPE_DD;
    variable.bytes.push_back(0xCD);
    variable.bytes.push_back(0xAB);
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "1234ABCDh");
}

void test_dataView_residualBytes() {
    Variable variable;
    variable.name = "p";
    variable.offset = 0;
    variable.type = TYPE_DW;
    variable.bytes.push_back(0x34);
    variable.bytes.push_back(0x12);
    variable.bytes.push_back(0xFF);
    std::vector<std::string> elements = DataView::formatVariableElements(variable, ENC_HEX);
    assert(elements.size() == 1);
    assert(elements[0] == "1234h");
}
```

In `int main()`, aggiungere:

```cpp
    test_dataView_typeName();
    test_dataView_typeWidth();
    test_dataView_singleByte();
    test_dataView_wordArray();
    test_dataView_dwordArray();
    test_dataView_residualBytes();
```

- [ ] **Step 2: Run tests to verify they fail**

Run: `cmake --build build --target tasm2_tests`
Expected: FAIL — `ui/DataView.h` non trovato.

- [ ] **Step 3: Create the header `src/ui/DataView.h`**

```cpp
#ifndef DATA_VIEW_H
#define DATA_VIEW_H

#include <string>
#include <vector>
#include "executor/MachineState.h"
#include "ui/ValueFormat.h"

namespace DataView
{
    std::string dataTypeName(DataType type);
    int typeByteWidth(DataType type);
    std::vector<std::string> formatVariableElements(const Variable &variable, ValueEncoding encoding);
}

#endif
```

- [ ] **Step 4: Create the implementation `src/ui/DataView.cpp`**

```cpp
#include "ui/DataView.h"

std::string DataView::dataTypeName(DataType type)
{
    if (type == TYPE_DB)
    {
        return "DB";
    }
    if (type == TYPE_DW)
    {
        return "DW";
    }
    return "DD";
}

int DataView::typeByteWidth(DataType type)
{
    if (type == TYPE_DB)
    {
        return 1;
    }
    if (type == TYPE_DW)
    {
        return 2;
    }
    return 4;
}

std::vector<std::string> DataView::formatVariableElements(const Variable &variable, ValueEncoding encoding)
{
    std::vector<std::string> result;
    int width = typeByteWidth(variable.type);
    size_t index = 0;
    while (index + (size_t)width <= variable.bytes.size())
    {
        if (width == 1)
        {
            uint8_t value = variable.bytes[index];
            result.push_back(ValueFormat::formatByte(value, encoding));
        }
        else if (width == 2)
        {
            uint16_t value = (uint16_t)((unsigned int)variable.bytes[index] | ((unsigned int)variable.bytes[index + 1] << 8));
            result.push_back(ValueFormat::formatWord(value, encoding));
        }
        else
        {
            uint32_t value = (uint32_t)variable.bytes[index]
                | ((uint32_t)variable.bytes[index + 1] << 8)
                | ((uint32_t)variable.bytes[index + 2] << 16)
                | ((uint32_t)variable.bytes[index + 3] << 24);
            result.push_back(ValueFormat::formatDword(value, encoding));
        }
        index = index + (size_t)width;
    }
    return result;
}
```

- [ ] **Step 5: Add `DataView.cpp` to the test target**

In `CMakeLists.txt`, dentro `add_executable(tasm2_tests ...)`, aggiungere la riga dopo `src/ui/ValueFormat.cpp`:

```cmake
    src/ui/DataView.cpp
```

(L'app usa `GLOB_RECURSE` su `src/*.cpp`, quindi `DataView.cpp` entra automaticamente nel target `TASM2_IDE`.)

- [ ] **Step 6: Run tests to verify they pass**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: PASS — "All tests passed."

- [ ] **Step 7: Commit**

```bash
git add src/ui/DataView.h src/ui/DataView.cpp CMakeLists.txt tests/test_logic.cpp
git commit -m "feat: modulo DataView per decomposizione variabili .data"
```

---

## Task 3: Campo `splitMainRegisters` in `AppState`

**Files:**
- Modify: `src/app/AppState.h`
- Modify: `src/app/AppState.cpp`

- [ ] **Step 1: Add the field to the struct**

In `src/app/AppState.h`, dentro `struct AppState`, dopo `bool executorNeedsInit;`:

```cpp
    bool splitMainRegisters;
```

- [ ] **Step 2: Initialize the field**

In `src/app/AppState.cpp`, in fondo a `initAppState`, dopo `state.executorNeedsInit = false;`:

```cpp
    state.splitMainRegisters = false;
```

- [ ] **Step 3: Verify it still builds**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: PASS — "All tests passed." (nessun nuovo test; conferma che la struct compila ancora.)

- [ ] **Step 4: Commit**

```bash
git add src/app/AppState.h src/app/AppState.cpp
git commit -m "feat: campo splitMainRegisters in AppState"
```

---

## Task 4: Radio modalità registri nel menu Impostazioni

**Files:**
- Modify: `src/ui/MenuBar.cpp`

- [ ] **Step 1: Add the register-mode radio group**

In `src/ui/MenuBar.cpp`, dentro `if (ImGui::BeginMenu("Impostazioni"))`, subito dopo il blocco della velocità (dopo il clamp `if (state.autoPlaySpeed > 20.0f) { ... }`) e prima di `ImGui::EndMenu();`:

```cpp
            ImGui::Separator();
            ImGui::TextUnformatted("Registri principali");
            int registerMode = 0;
            if (state.splitMainRegisters)
            {
                registerMode = 1;
            }
            ImGui::RadioButton("Intero (16-bit)", &registerMode, 0);
            ImGui::RadioButton("High e Low (XH/XL)", &registerMode, 1);
            if (registerMode == 1)
            {
                state.splitMainRegisters = true;
            }
            else
            {
                state.splitMainRegisters = false;
            }
```

- [ ] **Step 2: Verify the app builds**

Run: `cmake --build build --target TASM2_IDE`
Expected: build OK, nessun errore.

- [ ] **Step 3: Commit**

```bash
git add src/ui/MenuBar.cpp
git commit -m "feat: impostazione modalita registri (intero / High-Low)"
```

---

## Task 5: Modulo `ExecutorPanels` — registri, puntatori, segmenti, flag

**Files:**
- Create: `src/ui/ExecutorPanels.h`
- Create: `src/ui/ExecutorPanels.cpp`

Questo task crea il modulo e le prime quattro funzioni. Le funzioni `renderStack` e `renderVariables` vengono aggiunte in Task 6, ma le dichiariamo già nell'header per non rimetterci mano. Il modulo usa ImGui e non è unit-testabile: la verifica è il build (e la verifica manuale a fine Task 7).

- [ ] **Step 1: Create the header `src/ui/ExecutorPanels.h`**

```cpp
#ifndef EXECUTOR_PANELS_H
#define EXECUTOR_PANELS_H

#include "app/AppState.h"
#include "executor/MachineState.h"

namespace ExecutorPanels
{
    void renderMainRegisters(AppState &state, const MachineState &machine);
    void renderPointers(AppState &state, const MachineState &machine);
    void renderSegments(AppState &state, const MachineState &machine);
    void renderFlags(const MachineState &machine);
    void renderStack(AppState &state, const MachineState &machine);
    void renderVariables(AppState &state, const MachineState &machine);
}

#endif
```

- [ ] **Step 2: Create the implementation `src/ui/ExecutorPanels.cpp` with the four register/flag panels**

```cpp
#include "ui/ExecutorPanels.h"
#include "ui/ValueFormat.h"
#include "ui/DataView.h"
#include <imgui/imgui.h>
#include <string>
#include <vector>

void ExecutorPanels::renderMainRegisters(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Registri principali");
    const char *names[4] = {"AX", "BX", "CX", "DX"};
    uint16_t values[4] = {machine.ax, machine.bx, machine.cx, machine.dx};
    if (state.splitMainRegisters == false)
    {
        if (ImGui::BeginTable("MainRegistersFull", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Registro");
            ImGui::TableSetupColumn("Valore");
            ImGui::TableHeadersRow();
            for (int index = 0; index < 4; index = index + 1)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(names[index]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
            }
            ImGui::EndTable();
        }
    }
    else
    {
        const char *highNames[4] = {"AH", "BH", "CH", "DH"};
        const char *lowNames[4] = {"AL", "BL", "CL", "DL"};
        if (ImGui::BeginTable("MainRegistersSplit", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Registro");
            ImGui::TableSetupColumn("High");
            ImGui::TableSetupColumn("Low");
            ImGui::TableHeadersRow();
            for (int index = 0; index < 4; index = index + 1)
            {
                uint8_t high = (uint8_t)((values[index] >> 8) & 0xFF);
                uint8_t low = (uint8_t)(values[index] & 0xFF);
                std::string highText = std::string(highNames[index]) + "=" + ValueFormat::formatRegisterByte(high, state.encoding);
                std::string lowText = std::string(lowNames[index]) + "=" + ValueFormat::formatRegisterByte(low, state.encoding);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(names[index]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(highText.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(lowText.c_str());
            }
            ImGui::EndTable();
        }
    }
}

void ExecutorPanels::renderPointers(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Puntatori");
    if (ImGui::BeginTable("Pointers", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Registro");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[5] = {"IP", "SP", "BP", "SI", "DI"};
        uint16_t values[5] = {machine.ip, machine.sp, machine.bp, machine.si, machine.di};
        for (int index = 0; index < 5; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
        }
        ImGui::EndTable();
    }
}

void ExecutorPanels::renderSegments(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Segmenti");
    if (ImGui::BeginTable("Segments", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Registro");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[4] = {"CS", "DS", "ES", "SS"};
        uint16_t values[4] = {machine.cs, machine.ds, machine.es, machine.ss};
        for (int index = 0; index < 4; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
        }
        ImGui::EndTable();
    }
}

void ExecutorPanels::renderFlags(const MachineState &machine)
{
    ImGui::TextUnformatted("Flag");
    if (ImGui::BeginTable("Flags", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Flag");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[9] = {"C (Carry)", "Z (Zero)", "S (Sign)", "O (Overflow)", "P (Parity)", "A (Auxiliary)", "T (Trap)", "I (Interrupt)", "D (Direction)"};
        bool values[9] = {machine.carryFlag, machine.zeroFlag, machine.signFlag, machine.overflowFlag, machine.parityFlag, machine.auxiliaryFlag, machine.trapFlag, machine.interruptFlag, machine.directionFlag};
        for (int index = 0; index < 9; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            if (values[index])
            {
                ImGui::TextUnformatted("1");
            }
            else
            {
                ImGui::TextUnformatted("0");
            }
        }
        ImGui::EndTable();
    }
}
```

- [ ] **Step 3: Verify the app builds**

Run: `cmake --build build --target TASM2_IDE`
Expected: build OK. (Le funzioni `renderStack`/`renderVariables` sono dichiarate ma non ancora definite: questo è OK finché nessuno le chiama; il linker non si lamenta perché non sono referenziate.)

- [ ] **Step 4: Commit**

```bash
git add src/ui/ExecutorPanels.h src/ui/ExecutorPanels.cpp
git commit -m "feat: ExecutorPanels con tabelle registri, puntatori, segmenti, flag"
```

---

## Task 6: `ExecutorPanels` — visualizzatore stack e variabili

**Files:**
- Modify: `src/ui/ExecutorPanels.cpp`

Queste due funzioni renderizzano solo il contenuto (intestazione + righe). Il child scrollabile contenitore viene creato da `ExecutorScreen` in Task 7, così le larghezze restano controllabili.

- [ ] **Step 1: Implement `renderStack`**

In `src/ui/ExecutorPanels.cpp`, dopo `renderFlags`:

```cpp
void ExecutorPanels::renderStack(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Stack");
    ImGui::Separator();
    int stackTop = (int)machine.stack.size();
    int stackPointer = (int)machine.sp;
    if (stackPointer >= stackTop)
    {
        ImGui::TextUnformatted("(stack vuoto)");
        return;
    }
    int offset = stackPointer;
    while (offset + 1 < stackTop)
    {
        uint16_t word = (uint16_t)((unsigned int)machine.stack[offset] | ((unsigned int)machine.stack[offset + 1] << 8));
        std::string value = ValueFormat::formatWord(word, state.encoding);
        if (offset == stackPointer)
        {
            ImGui::Text("SP -> [%04X] %s", offset, value.c_str());
        }
        else
        {
            ImGui::Text("       [%04X] %s", offset, value.c_str());
        }
        offset = offset + 2;
    }
}
```

- [ ] **Step 2: Implement `renderVariables`**

In `src/ui/ExecutorPanels.cpp`, dopo `renderStack`:

```cpp
void ExecutorPanels::renderVariables(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Variabili (.data)");
    ImGui::Separator();
    if (machine.variables.empty())
    {
        ImGui::TextUnformatted("(nessuna variabile)");
        return;
    }
    if (ImGui::BeginTable("Variables", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Nome");
        ImGui::TableSetupColumn("Tipo");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        for (size_t index = 0; index < machine.variables.size(); index = index + 1)
        {
            const Variable &variable = machine.variables[index];
            std::vector<std::string> elements = DataView::formatVariableElements(variable, state.encoding);
            std::string joined;
            for (size_t elementIndex = 0; elementIndex < elements.size(); elementIndex = elementIndex + 1)
            {
                if (elementIndex > 0)
                {
                    joined = joined + " ";
                }
                joined = joined + elements[elementIndex];
            }
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(variable.name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(DataView::dataTypeName(variable.type).c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(joined.c_str());
        }
        ImGui::EndTable();
    }
}
```

- [ ] **Step 3: Verify the app builds**

Run: `cmake --build build --target TASM2_IDE`
Expected: build OK.

- [ ] **Step 4: Commit**

```bash
git add src/ui/ExecutorPanels.cpp
git commit -m "feat: ExecutorPanels stack dinamico e visualizzatore variabili"
```

---

## Task 7: Nuovo layout in `ExecutorScreen`

**Files:**
- Modify: `src/ui/ExecutorScreen.cpp`

- [ ] **Step 1: Add the include**

In `src/ui/ExecutorScreen.cpp`, dopo `#include "executor/Executor.h"`:

```cpp
#include "ui/ExecutorPanels.h"
```

- [ ] **Step 2: Delete the obsolete functions**

Rimuovere completamente le due funzioni statiche ora sostituite dai pannelli:
- `static void renderRegisterRow(AppState &state, const char *name, uint16_t value)` (intero corpo).
- `static void renderState(AppState &state)` (intero corpo).

(Tutto il loro contenuto è stato spostato in `ExecutorPanels`.)

- [ ] **Step 3: Rewrite `ExecutorScreen::render` layout**

Sostituire il corpo di `ExecutorScreen::render` dal blocco `advanceAutoPlay(state);` in poi (mantenendo invariato il blocco `if (state.executorNeedsInit)`, l'apertura della finestra `ImGui::Begin("Esecutore", ...)` e il blocco `if (errorMode) { renderErrors(state); ImGui::End(); return; }`).

Dopo `advanceAutoPlay(state);`, il resto diventa:

```cpp
    advanceAutoPlay(state);

    const MachineState &machine = Executor::current(state.execCtx);

    renderControls(state);
    ImGui::Separator();

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float consoleHeight = 130.0f;
    float panesHeight = totalSize.y - consoleHeight - 8.0f;
    float leftWidth = totalSize.x * 0.40f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("RegistersColumn", ImVec2(leftWidth, panesHeight), true);
    ExecutorPanels::renderMainRegisters(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderPointers(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderSegments(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderFlags(machine);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("RightColumn", ImVec2(rightWidth, panesHeight), false);
    float codeHeight = panesHeight * 0.50f;
    ImGui::BeginChild("CodePane", ImVec2(0.0f, codeHeight), true);
    renderCode(state);
    ImGui::EndChild();

    ImVec2 bottomSize = ImGui::GetContentRegionAvail();
    float stackWidth = bottomSize.x * 0.45f;
    float varsWidth = bottomSize.x - stackWidth - 8.0f;

    ImGui::BeginChild("StackPane", ImVec2(stackWidth, 0.0f), true);
    ExecutorPanels::renderStack(state, machine);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("VariablesPane", ImVec2(varsWidth, 0.0f), true);
    ExecutorPanels::renderVariables(state, machine);
    ImGui::EndChild();

    ImGui::EndChild();

    ImGui::BeginChild("ConsolePane", ImVec2(0.0f, consoleHeight), true);
    renderConsole(state);
    ImGui::EndChild();

    ImGui::End();
}
```

- [ ] **Step 4: Verify the app builds**

Run: `cmake --build build --target TASM2_IDE`
Expected: build OK, nessun warning su funzioni inutilizzate (renderState/renderRegisterRow rimosse).

- [ ] **Step 5: Manual verification (golden path)**

Run: `./build/TASM2_IDE.exe`

Verificare con un programma che usi `.data`, PUSH/POP e i registri:
1. I registri AX–DX appaiono in una tabella a 4 righe. In "Impostazioni → Registri principali" passando a "High e Low (XH/XL)" la tabella mostra 3 colonne con AH/AL ecc.; tornando a "Intero (16-bit)" torna a 2 colonne.
2. Tabelle separate per Puntatori (IP, SP, BP, SI, DI), Segmenti (CS, DS, ES, SS) e Flag (9 righe, valori 0/1).
3. Eseguendo PUSH lo stack mostra una nuova riga in cima con marcatore `SP ->`; eseguendo POP la riga sparisce. Con molte PUSH compare la scrollbar verticale.
4. Le variabili `.data` appaiono con Nome / Tipo (DB/DW/DD) / Valore; un array mostra tutti gli elementi sulla stessa riga. Cambiando la codifica (hex/dec/bin/text) i valori si aggiornano.
5. Console e controlli restano sempre visibili; "Torna all'IDE" funziona.

Annotare l'esito (la UI ImGui non è coperta da unit test).

- [ ] **Step 6: Commit**

```bash
git add src/ui/ExecutorScreen.cpp
git commit -m "feat: nuovo layout esecutore con pannelli, stack e variabili"
```

---

## Self-Review (svolto in fase di scrittura del piano)

- **Copertura spec:** split registri (Task 3+4+5), tabelle registri/puntatori/segmenti/flag (Task 5), stack dinamico scrollabile (Task 6+7), visualizzatore variabili (Task 2+6+7), `formatDword` (Task 1), layout (Task 7). Tutte le sezioni della spec hanno un task.
- **Placeholder:** nessun TBD/TODO; ogni step di codice mostra il codice completo.
- **Coerenza tipi:** firme `ExecutorPanels::render*` identiche tra header (Task 5) e definizioni (Task 5/6) e chiamate (Task 7). `DataView::dataTypeName/typeByteWidth/formatVariableElements` coerenti tra header, impl e test. `formatDword(uint32_t, ValueEncoding)` coerente tra header, impl, test e uso in `DataView`.
