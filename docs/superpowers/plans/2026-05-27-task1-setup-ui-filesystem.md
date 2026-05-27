# Task 1 — Setup di Base, UI Iniziale e File System — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Scompone il `main.cpp` monolitico in moduli per scopo, definisce le strutture dati (StackData, DataSegment, CodeSegment), e implementa schermata di benvenuto, barra dei menu, file system con dialoghi nativi Win32, flusso salva-prima-di-azione e scorciatoie da tastiera.

**Architettura:** Applicazione Dear ImGui a finestra singola con macchina a stati a due schermate (`SCREEN_WELCOME`, `SCREEN_IDE`). Lo stato condiviso vive in `AppState`. La logica di file I/O pura è separata dai dialoghi nativi per consentire i test. Il routing salva-prima-di-azione vive in un solo modulo (`Actions`) usato da menu, schermata di benvenuto e scorciatoie (DRY).

**Tech Stack:** C++11, Dear ImGui + GLFW + OpenGL3, CMake (MinGW), Win32 `comdlg32` per i dialoghi file.

**Regole di stile tassative (valgono per OGNI blocco di codice di questo piano, test inclusi):**
- Nessun commento nel codice, per nessun motivo.
- Nessun operatore ternario.
- Condizioni e variabili scritte per esteso e in chiaro.
- Costrutti più semplici possibili, leggibilità prima dell'ottimizzazione.
- Identificatori in inglese, stringhe UI in italiano.

**Nota di verifica (onestà sui limiti):** In Task 1 non esiste ancora un editor, quindi **nulla imposta `isModified = true` a runtime**. Il modale "salva prima di continuare" viene implementato e la sua logica di routing è coperta da unit test, ma il percorso visivo del modale non è attivabile manualmente finché non esiste l'editor (task futuri). Tutta la UI ImGui (rendering, click, menu) si verifica costruendo ed **eseguendo** l'app e osservandola: non è coperta da unit test automatici.

---

## Struttura dei file

```
src/
  main.cpp                       init GLFW/ImGui + loop, delega tutto
  app/
    AppState.h                   struct AppState + enum AppScreen/PendingAction + initAppState
    AppState.cpp                 initAppState
    Actions.h                    routing salva-prima-di-azione
    Actions.cpp                  requestNew/requestOpen/requestQuit/executePending
  structures/
    StackData.h                  struct StackData
    DataSegment.h                struct DataSegment + enum DataType, ValueKind
    CodeSegment.h                struct CodeSegment + enum OpCode (8086), OperandType
  filesystem/
    FileManager.h                I/O puro + dialoghi + operazioni di alto livello
    FileManager.cpp              implementazione
  ui/
    MenuBar.h / .cpp             tab File / Impostazioni / Aiuto
    WelcomeScreen.h / .cpp       due pulsanti grandi
    IdeScreen.h / .cpp           placeholder vuoto
    SaveDialog.h / .cpp          modale "salva prima?"
    Shortcuts.h / .cpp           routing Ctrl+N/O/S/C/V/X
tests/
  test_logic.cpp                 unit test della logica pura (no GUI)
```

Test target separato `tasm2_tests`: compila solo i moduli senza ImGui (`AppState.cpp`, `FileManager.cpp`, `Actions.cpp`) più `tests/test_logic.cpp`. Nessun modulo `ui/` o `main.cpp` nel test target.

---

### Task 1: CMake — glob ricorsivo + include `src/`

**Files:**
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Sostituire `CMakeLists.txt` con la versione a glob ricorsivo**

```cmake
cmake_minimum_required(VERSION 3.15)
project(TASM2_IDE CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include
)

file(GLOB IMGUI_SOURCES
    "imgui/*.cpp"
    "imgui/*.h"
)

file(GLOB_RECURSE APP_SOURCES
    "src/*.cpp"
)

add_executable(TASM2_IDE ${APP_SOURCES} ${IMGUI_SOURCES})

target_link_libraries(TASM2_IDE
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/lib/libglfw3.a
    opengl32
    gdi32
    imm32
    comdlg32
)
```

- [ ] **Step 2: Configurare e costruire per confermare che il progetto attuale compila ancora**

Run:
```bash
cmake -S . -B build
cmake --build build
```
(Se è la prima configurazione e CMake non trova un generatore, usare `cmake -S . -B build -G "MinGW Makefiles"`.)
Expected: build riuscita, eseguibile `build/TASM2_IDE.exe` prodotto dal `src/main.cpp` esistente.

- [ ] **Step 3: Commit**

```bash
git init
git add CMakeLists.txt docs/
git commit -m "build: glob ricorsivo src e include directory src"
```
(Il repo non è ancora inizializzato: `git init` solo se `git status` fallisce.)

---

### Task 2: Strutture dati + AppState

**Files:**
- Create: `src/structures/StackData.h`
- Create: `src/structures/DataSegment.h`
- Create: `src/structures/CodeSegment.h`
- Create: `src/app/AppState.h`
- Create: `src/app/AppState.cpp`
- Create: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare `src/structures/StackData.h`**

```cpp
#ifndef STACK_DATA_H
#define STACK_DATA_H

#include <string>

struct StackData {
    std::string directive;
    int size;
    bool hasStart;
};

#endif
```

- [ ] **Step 2: Creare `src/structures/DataSegment.h`**

```cpp
#ifndef DATA_SEGMENT_H
#define DATA_SEGMENT_H

#include <string>
#include <vector>

enum DataType {
    TYPE_DB,
    TYPE_DW,
    TYPE_DD
};

enum ValueKind {
    VALUE_STRING,
    VALUE_NUMBER
};

struct DataSegment {
    std::string name;
    DataType type;
    std::string initValue;
    ValueKind kind;
    bool isArray;
    std::vector<std::string> elements;
    bool isDup;
    int dupCount;
    std::string dupValue;
};

#endif
```

- [ ] **Step 3: Creare `src/structures/CodeSegment.h`**

```cpp
#ifndef CODE_SEGMENT_H
#define CODE_SEGMENT_H

#include <string>

enum OperandType {
    OPERAND_NONE,
    OPERAND_MEMORY,
    OPERAND_REGISTER,
    OPERAND_IMMEDIATE,
    OPERAND_INDEXED
};

enum OpCode {
    OP_MOV,
    OP_XCHG,
    OP_PUSH,
    OP_POP,
    OP_LEA,
    OP_ADD,
    OP_ADC,
    OP_SUB,
    OP_SBB,
    OP_INC,
    OP_DEC,
    OP_MUL,
    OP_IMUL,
    OP_DIV,
    OP_IDIV,
    OP_NEG,
    OP_CMP,
    OP_AND,
    OP_OR,
    OP_XOR,
    OP_NOT,
    OP_TEST,
    OP_SHL,
    OP_SHR,
    OP_SAR,
    OP_ROL,
    OP_ROR,
    OP_RCL,
    OP_RCR,
    OP_JMP,
    OP_JE,
    OP_JNE,
    OP_JZ,
    OP_JNZ,
    OP_JG,
    OP_JGE,
    OP_JL,
    OP_JLE,
    OP_JA,
    OP_JAE,
    OP_JB,
    OP_JBE,
    OP_JC,
    OP_JNC,
    OP_JO,
    OP_JNO,
    OP_JS,
    OP_JNS,
    OP_LOOP,
    OP_CALL,
    OP_RET,
    OP_INT,
    OP_NOP,
    OP_HLT,
    OP_NONE
};

struct CodeSegment {
    OpCode opcode;
    std::string operand1;
    std::string operand2;
    OperandType op1Type;
    OperandType op2Type;
    bool isLabel;
    std::string labelName;
    bool isComment;
    std::string commentText;
};

#endif
```

- [ ] **Step 4: Creare `src/app/AppState.h`**

```cpp
#ifndef APP_STATE_H
#define APP_STATE_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

enum AppScreen {
    SCREEN_WELCOME,
    SCREEN_IDE
};

enum PendingAction {
    ACTION_NONE,
    ACTION_NEW,
    ACTION_OPEN,
    ACTION_QUIT
};

struct AppState {
    AppScreen currentScreen;
    std::string filePath;
    std::string content;
    bool isModified;
    PendingAction pendingAction;
    bool showSaveDialog;
    bool confirmedQuit;
    std::vector<StackData> stackLines;
    std::vector<DataSegment> dataLines;
    std::vector<CodeSegment> codeLines;
};

void initAppState(AppState& state);

#endif
```

- [ ] **Step 5: Creare `src/app/AppState.cpp`**

```cpp
#include "app/AppState.h"

void initAppState(AppState& state) {
    state.currentScreen = SCREEN_WELCOME;
    state.filePath = "";
    state.content = "";
    state.isModified = false;
    state.pendingAction = ACTION_NONE;
    state.showSaveDialog = false;
    state.confirmedQuit = false;
    state.stackLines.clear();
    state.dataLines.clear();
    state.codeLines.clear();
}
```

- [ ] **Step 6: Scrivere il test che fallisce — `tests/test_logic.cpp`**

```cpp
#include <cassert>
#include <cstdio>
#include "app/AppState.h"

void test_initAppState_defaults() {
    AppState state;
    initAppState(state);
    assert(state.currentScreen == SCREEN_WELCOME);
    assert(state.filePath.empty());
    assert(state.content.empty());
    assert(state.isModified == false);
    assert(state.pendingAction == ACTION_NONE);
    assert(state.showSaveDialog == false);
    assert(state.confirmedQuit == false);
    assert(state.stackLines.empty());
    assert(state.dataLines.empty());
    assert(state.codeLines.empty());
}

int main() {
    test_initAppState_defaults();
    printf("All tests passed.\n");
    return 0;
}
```

- [ ] **Step 7: Aggiungere il test target in `CMakeLists.txt`**

Aggiungere in fondo al file (dopo il blocco `target_link_libraries(TASM2_IDE ...)`):
```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/app/AppState.cpp
)
```

- [ ] **Step 8: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.` ed exit code 0. (Le strutture dati sono dichiarazioni: la loro correttezza è verificata dalla compilazione e dall'uso in `AppState`.)

- [ ] **Step 9: Commit**

```bash
git add src/structures src/app/AppState.h src/app/AppState.cpp tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: strutture dati e AppState con initAppState"
```

---

### Task 3: FileManager — I/O puro + dialoghi + operazioni

**Files:**
- Create: `src/filesystem/FileManager.h`
- Create: `src/filesystem/FileManager.cpp`
- Modify: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare `src/filesystem/FileManager.h`**

```cpp
#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <string>
#include "app/AppState.h"

namespace FileManager {
    bool readTextFile(const std::string& path, std::string& outContent);
    bool writeTextFile(const std::string& path, const std::string& content);
    bool openOpenDialog(std::string& outPath);
    bool openSaveDialog(std::string& outPath);
    bool newFile(AppState& state);
    bool openFile(AppState& state);
    bool saveFile(AppState& state);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Sostituire l'intero contenuto di `tests/test_logic.cpp` con:
```cpp
#include <cassert>
#include <cstdio>
#include <string>
#include "app/AppState.h"
#include "filesystem/FileManager.h"

void test_initAppState_defaults() {
    AppState state;
    initAppState(state);
    assert(state.currentScreen == SCREEN_WELCOME);
    assert(state.filePath.empty());
    assert(state.content.empty());
    assert(state.isModified == false);
    assert(state.pendingAction == ACTION_NONE);
    assert(state.showSaveDialog == false);
    assert(state.confirmedQuit == false);
    assert(state.stackLines.empty());
    assert(state.dataLines.empty());
    assert(state.codeLines.empty());
}

void test_writeThenRead_roundTrip() {
    std::string path = "test_roundtrip.asm";
    std::string original = "MOV AX, 5\nADD AX, 3\n";
    bool wrote = FileManager::writeTextFile(path, original);
    assert(wrote == true);
    std::string readBack;
    bool read = FileManager::readTextFile(path, readBack);
    assert(read == true);
    assert(readBack == original);
    std::remove(path.c_str());
}

void test_readMissingFile_returnsFalse() {
    std::string readBack;
    bool read = FileManager::readTextFile("definitely_missing_file_12345.asm", readBack);
    assert(read == false);
}

int main() {
    test_initAppState_defaults();
    test_writeThenRead_roundTrip();
    test_readMissingFile_returnsFalse();
    printf("All tests passed.\n");
    return 0;
}
```

- [ ] **Step 3: Aggiornare il test target in `CMakeLists.txt`**

Sostituire il blocco `add_executable(tasm2_tests ...)` con:
```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/app/AppState.cpp
    src/filesystem/FileManager.cpp
)
target_link_libraries(tasm2_tests comdlg32)
```

- [ ] **Step 4: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
```
Expected: errore di link `undefined reference to FileManager::writeTextFile` (e simili). Il file `FileManager.cpp` non esiste ancora.

- [ ] **Step 5: Creare `src/filesystem/FileManager.cpp`**

```cpp
#include "filesystem/FileManager.h"
#include <fstream>
#include <cstdio>
#include <windows.h>
#include <commdlg.h>

bool FileManager::writeTextFile(const std::string& path, const std::string& content) {
    std::ofstream output(path.c_str(), std::ios::binary);
    if (!output.is_open()) {
        return false;
    }
    output.write(content.data(), (std::streamsize)content.size());
    output.close();
    return true;
}

bool FileManager::readTextFile(const std::string& path, std::string& outContent) {
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input.is_open()) {
        return false;
    }
    std::string allText;
    char buffer[4096];
    while (true) {
        input.read(buffer, sizeof(buffer));
        std::streamsize readCount = input.gcount();
        if (readCount > 0) {
            allText.append(buffer, (size_t)readCount);
        }
        if (readCount < (std::streamsize)sizeof(buffer)) {
            break;
        }
    }
    input.close();
    outContent = allText;
    return true;
}

bool FileManager::openOpenDialog(std::string& outPath) {
    char fileName[260];
    fileName[0] = '\0';
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    BOOL result = GetOpenFileNameA(&ofn);
    if (result == TRUE) {
        outPath = fileName;
        return true;
    }
    return false;
}

bool FileManager::openSaveDialog(std::string& outPath) {
    char fileName[260];
    fileName[0] = '\0';
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    BOOL result = GetSaveFileNameA(&ofn);
    if (result == TRUE) {
        outPath = fileName;
        return true;
    }
    return false;
}

bool FileManager::newFile(AppState& state) {
    std::string chosenPath;
    bool chosen = openSaveDialog(chosenPath);
    if (chosen == false) {
        return false;
    }
    bool wrote = writeTextFile(chosenPath, "");
    if (wrote == false) {
        return false;
    }
    state.filePath = chosenPath;
    state.content = "";
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    return true;
}

bool FileManager::openFile(AppState& state) {
    std::string chosenPath;
    bool chosen = openOpenDialog(chosenPath);
    if (chosen == false) {
        return false;
    }
    std::string fileContent;
    bool read = readTextFile(chosenPath, fileContent);
    if (read == false) {
        return false;
    }
    state.filePath = chosenPath;
    state.content = fileContent;
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    return true;
}

bool FileManager::saveFile(AppState& state) {
    if (state.filePath.empty()) {
        std::string chosenPath;
        bool chosen = openSaveDialog(chosenPath);
        if (chosen == false) {
            return false;
        }
        state.filePath = chosenPath;
    }
    bool wrote = writeTextFile(state.filePath, state.content);
    if (wrote == false) {
        return false;
    }
    state.isModified = false;
    return true;
}
```

- [ ] **Step 6: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.` (I dialoghi e le operazioni di alto livello `newFile`/`openFile`/`saveFile` richiedono interazione utente e non sono coperti da unit test; saranno verificati manualmente nei Task 5–6.)

- [ ] **Step 7: Commit**

```bash
git add src/filesystem tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: FileManager con I/O puro, dialoghi nativi e operazioni file"
```

---

### Task 4: Actions — routing salva-prima-di-azione

**Files:**
- Create: `src/app/Actions.h`
- Create: `src/app/Actions.cpp`
- Modify: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare `src/app/Actions.h`**

```cpp
#ifndef ACTIONS_H
#define ACTIONS_H

#include "app/AppState.h"

namespace Actions {
    void requestNew(AppState& state);
    void requestOpen(AppState& state);
    void requestQuit(AppState& state);
    void executePending(AppState& state);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono — sostituire `tests/test_logic.cpp`**

Sostituire l'intero contenuto con:
```cpp
#include <cassert>
#include <cstdio>
#include <string>
#include "app/AppState.h"
#include "filesystem/FileManager.h"
#include "app/Actions.h"

void test_initAppState_defaults() {
    AppState state;
    initAppState(state);
    assert(state.currentScreen == SCREEN_WELCOME);
    assert(state.filePath.empty());
    assert(state.content.empty());
    assert(state.isModified == false);
    assert(state.pendingAction == ACTION_NONE);
    assert(state.showSaveDialog == false);
    assert(state.confirmedQuit == false);
    assert(state.stackLines.empty());
    assert(state.dataLines.empty());
    assert(state.codeLines.empty());
}

void test_writeThenRead_roundTrip() {
    std::string path = "test_roundtrip.asm";
    std::string original = "MOV AX, 5\nADD AX, 3\n";
    bool wrote = FileManager::writeTextFile(path, original);
    assert(wrote == true);
    std::string readBack;
    bool read = FileManager::readTextFile(path, readBack);
    assert(read == true);
    assert(readBack == original);
    std::remove(path.c_str());
}

void test_readMissingFile_returnsFalse() {
    std::string readBack;
    bool read = FileManager::readTextFile("definitely_missing_file_12345.asm", readBack);
    assert(read == false);
}

void test_requestNew_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == true);
}

void test_requestNew_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == false);
}

void test_requestOpen_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestOpen(state);
    assert(state.pendingAction == ACTION_OPEN);
    assert(state.showSaveDialog == true);
}

void test_requestQuit_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestQuit(state);
    assert(state.pendingAction == ACTION_QUIT);
    assert(state.showSaveDialog == false);
}

void test_executePending_quit_setsConfirmedQuit() {
    AppState state;
    initAppState(state);
    state.pendingAction = ACTION_QUIT;
    Actions::executePending(state);
    assert(state.confirmedQuit == true);
    assert(state.pendingAction == ACTION_NONE);
}

int main() {
    test_initAppState_defaults();
    test_writeThenRead_roundTrip();
    test_readMissingFile_returnsFalse();
    test_requestNew_whenModified_opensDialog();
    test_requestNew_whenClean_noDialog();
    test_requestOpen_whenModified_opensDialog();
    test_requestQuit_whenClean_noDialog();
    test_executePending_quit_setsConfirmedQuit();
    printf("All tests passed.\n");
    return 0;
}
```

- [ ] **Step 3: Aggiornare il test target in `CMakeLists.txt`**

Sostituire il blocco `add_executable(tasm2_tests ...)` con:
```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/app/AppState.cpp
    src/filesystem/FileManager.cpp
    src/app/Actions.cpp
)
target_link_libraries(tasm2_tests comdlg32)
```

- [ ] **Step 4: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
```
Expected: errore di link `undefined reference to Actions::requestNew` (e simili).

- [ ] **Step 5: Creare `src/app/Actions.cpp`**

```cpp
#include "app/Actions.h"
#include "filesystem/FileManager.h"

void Actions::requestNew(AppState& state) {
    state.pendingAction = ACTION_NEW;
    if (state.isModified) {
        state.showSaveDialog = true;
    }
    else {
        state.showSaveDialog = false;
    }
}

void Actions::requestOpen(AppState& state) {
    state.pendingAction = ACTION_OPEN;
    if (state.isModified) {
        state.showSaveDialog = true;
    }
    else {
        state.showSaveDialog = false;
    }
}

void Actions::requestQuit(AppState& state) {
    state.pendingAction = ACTION_QUIT;
    if (state.isModified) {
        state.showSaveDialog = true;
    }
    else {
        state.showSaveDialog = false;
    }
}

void Actions::executePending(AppState& state) {
    if (state.pendingAction == ACTION_NEW) {
        FileManager::newFile(state);
    }
    else if (state.pendingAction == ACTION_OPEN) {
        FileManager::openFile(state);
    }
    else if (state.pendingAction == ACTION_QUIT) {
        state.confirmedQuit = true;
    }
    state.pendingAction = ACTION_NONE;
}
```

- [ ] **Step 6: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.` (I test esercitano solo i rami `ACTION_QUIT` e la logica di decisione di `request*`. I rami `ACTION_NEW`/`ACTION_OPEN` di `executePending` aprono dialoghi nativi e non vengono chiamati nei test.)

- [ ] **Step 7: Commit**

```bash
git add src/app/Actions.h src/app/Actions.cpp tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: Actions per routing salva-prima-di-azione"
```

---

### Task 5: UI — MenuBar, WelcomeScreen, IdeScreen + cablaggio main

**Files:**
- Create: `src/ui/MenuBar.h`, `src/ui/MenuBar.cpp`
- Create: `src/ui/WelcomeScreen.h`, `src/ui/WelcomeScreen.cpp`
- Create: `src/ui/IdeScreen.h`, `src/ui/IdeScreen.cpp`
- Modify: `src/main.cpp` (riscrittura completa)

Questa task produce un'app eseguibile: schermata di benvenuto con due pulsanti grandi, barra dei menu, e transizione alla schermata IDE (placeholder vuoto) dopo creazione/apertura riuscita. Verifica manuale eseguendo l'app.

- [ ] **Step 1: Creare `src/ui/MenuBar.h`**

```cpp
#ifndef MENU_BAR_H
#define MENU_BAR_H

#include "app/AppState.h"

namespace MenuBar {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 2: Creare `src/ui/MenuBar.cpp`**

```cpp
#include "ui/MenuBar.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void MenuBar::render(AppState& state) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("Nuovo file", "Ctrl+N")) {
                Actions::requestNew(state);
            }
            if (ImGui::MenuItem("Apri file", "Ctrl+O")) {
                Actions::requestOpen(state);
            }
            if (ImGui::MenuItem("Salva file", "Ctrl+S")) {
                FileManager::saveFile(state);
            }
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Impostazioni")) {
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Aiuto")) {
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
```

- [ ] **Step 3: Creare `src/ui/WelcomeScreen.h`**

```cpp
#ifndef WELCOME_SCREEN_H
#define WELCOME_SCREEN_H

#include "app/AppState.h"

namespace WelcomeScreen {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 4: Creare `src/ui/WelcomeScreen.cpp`**

```cpp
#include "ui/WelcomeScreen.h"
#include "app/Actions.h"
#include <imgui/imgui.h>

void WelcomeScreen::render(AppState& state) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Benvenuto", NULL, flags);

    ImVec2 buttonSize = ImVec2(300.0f, 80.0f);
    float windowWidth = ImGui::GetWindowSize().x;
    float buttonX = (windowWidth - buttonSize.x) / 2.0f;

    ImGui::Dummy(ImVec2(0.0f, 120.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Crea nuovo file", buttonSize)) {
        Actions::requestNew(state);
    }

    ImGui::Dummy(ImVec2(0.0f, 30.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Apri file", buttonSize)) {
        Actions::requestOpen(state);
    }

    ImGui::End();
}
```

- [ ] **Step 5: Creare `src/ui/IdeScreen.h`**

```cpp
#ifndef IDE_SCREEN_H
#define IDE_SCREEN_H

#include "app/AppState.h"

namespace IdeScreen {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 6: Creare `src/ui/IdeScreen.cpp`**

```cpp
#include "ui/IdeScreen.h"
#include <imgui/imgui.h>

void IdeScreen::render(AppState& state) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("IDE", NULL, flags);
    ImGui::End();
}
```

- [ ] **Step 7: Riscrivere `src/main.cpp`**

```cpp
#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include "app/AppState.h"
#include "app/Actions.h"
#include "ui/MenuBar.h"
#include "ui/WelcomeScreen.h"
#include "ui/IdeScreen.h"

int main() {
    if (!glfwInit()) {
        return 1;
    }

    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "TASM2 IDE", nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    AppState state;
    initAppState(state);

    bool keepRunning = true;
    while (keepRunning) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        MenuBar::render(state);

        if (state.currentScreen == SCREEN_WELCOME) {
            WelcomeScreen::render(state);
        }
        else {
            IdeScreen::render(state);
        }

        if (state.pendingAction != ACTION_NONE && state.showSaveDialog == false) {
            Actions::executePending(state);
        }

        ImGui::Render();
        int display_w;
        int display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.15f, 0.16f, 0.21f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

        if (glfwWindowShouldClose(window)) {
            keepRunning = false;
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
```

- [ ] **Step 8: Costruire l'app**

Run:
```bash
cmake -S . -B build
cmake --build build --target TASM2_IDE
```
Expected: build riuscita, nessun errore. (`GLOB_RECURSE` raccoglie automaticamente i nuovi `.cpp` in `src/ui` e `src/app`.)

- [ ] **Step 9: Verifica manuale (eseguire e osservare)**

Run: `./build/TASM2_IDE.exe`
Verificare:
- All'avvio appare la **schermata di benvenuto** con due pulsanti grandi centrati ("Crea nuovo file", "Apri file").
- In alto c'è la **barra dei menu** con le tab "File", "Impostazioni", "Aiuto"; la tab "File" mostra "Nuovo file", "Apri file", "Salva file".
- Click su "Crea nuovo file" → si apre il dialogo nativo Salva; scegliendo un percorso `.asm`, la schermata passa all'**IDE vuoto**.
- Riavviare; click su "Apri file" → dialogo nativo Apri; scegliendo un `.asm` esistente, si passa all'IDE vuoto.
- Annullando il dialogo si resta sulla schermata di benvenuto.

Nota: in questa task il modale "salva prima?" e le scorciatoie non sono ancora cablati (Task 6).

- [ ] **Step 10: Commit**

```bash
git add src/ui/MenuBar.h src/ui/MenuBar.cpp src/ui/WelcomeScreen.h src/ui/WelcomeScreen.cpp src/ui/IdeScreen.h src/ui/IdeScreen.cpp src/main.cpp
git commit -m "feat: schermata benvenuto, barra menu, schermata IDE e cablaggio main"
```

---

### Task 6: SaveDialog + Shortcuts + cablaggio finale

**Files:**
- Create: `src/ui/SaveDialog.h`, `src/ui/SaveDialog.cpp`
- Create: `src/ui/Shortcuts.h`, `src/ui/Shortcuts.cpp`
- Modify: `src/main.cpp`

- [ ] **Step 1: Creare `src/ui/SaveDialog.h`**

```cpp
#ifndef SAVE_DIALOG_H
#define SAVE_DIALOG_H

#include "app/AppState.h"

namespace SaveDialog {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 2: Creare `src/ui/SaveDialog.cpp`**

```cpp
#include "ui/SaveDialog.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void SaveDialog::render(AppState& state) {
    if (state.showSaveDialog == false) {
        return;
    }

    ImGui::OpenPopup("Salvare le modifiche?");

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal("Salvare le modifiche?", NULL, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Il file contiene modifiche non salvate.");
        ImGui::Text("Vuoi salvarle prima di continuare?");
        ImGui::Separator();

        if (ImGui::Button("Si", ImVec2(100.0f, 0.0f))) {
            bool saved = FileManager::saveFile(state);
            if (saved) {
                state.showSaveDialog = false;
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("No", ImVec2(100.0f, 0.0f))) {
            state.isModified = false;
            state.showSaveDialog = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Annulla", ImVec2(100.0f, 0.0f))) {
            state.pendingAction = ACTION_NONE;
            state.showSaveDialog = false;
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
```

- [ ] **Step 3: Creare `src/ui/Shortcuts.h`**

```cpp
#ifndef SHORTCUTS_H
#define SHORTCUTS_H

#include "app/AppState.h"

namespace Shortcuts {
    void handle(AppState& state);
}

#endif
```

- [ ] **Step 4: Creare `src/ui/Shortcuts.cpp`**

```cpp
#include "ui/Shortcuts.h"
#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include <imgui/imgui.h>

void Shortcuts::handle(AppState& state) {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) {
        return;
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N)) {
        Actions::requestNew(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O)) {
        Actions::requestOpen(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
        FileManager::saveFile(state);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_C)) {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_V)) {
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_X)) {
    }
}
```

- [ ] **Step 5: Aggiornare `src/main.cpp` (aggiungere include, chiamate e gestione chiusura)**

Aggiungere agli include (dopo `#include "ui/IdeScreen.h"`):
```cpp
#include "ui/SaveDialog.h"
#include "ui/Shortcuts.h"
```

Sostituire l'intero corpo del `while (keepRunning)` con:
```cpp
    while (keepRunning) {
        glfwPollEvents();

        if (glfwWindowShouldClose(window)) {
            glfwSetWindowShouldClose(window, GLFW_FALSE);
            Actions::requestQuit(state);
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        MenuBar::render(state);

        if (state.currentScreen == SCREEN_WELCOME) {
            WelcomeScreen::render(state);
        }
        else {
            IdeScreen::render(state);
        }

        Shortcuts::handle(state);
        SaveDialog::render(state);

        if (state.pendingAction != ACTION_NONE && state.showSaveDialog == false) {
            Actions::executePending(state);
        }

        ImGui::Render();
        int display_w;
        int display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.15f, 0.16f, 0.21f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

        if (state.confirmedQuit) {
            keepRunning = false;
        }
    }
```

- [ ] **Step 6: Costruire l'app**

Run:
```bash
cmake -S . -B build
cmake --build build --target TASM2_IDE
```
Expected: build riuscita. Se la versione di ImGui in bundle non riconosce `ImGuiKey_N` (API tasti < 1.87), il build fallisce qui — in tal caso verificare la versione di ImGui prima di procedere.

- [ ] **Step 7: Verifica manuale (eseguire e osservare)**

Run: `./build/TASM2_IDE.exe`
Verificare:
- **Ctrl+N** apre il dialogo Salva (nuovo file); **Ctrl+O** apre il dialogo Apri; **Ctrl+S** salva (apre dialogo Salva con nome se nessun file è ancora associato).
- Chiudendo la finestra (tasto X) con stato pulito, l'app termina normalmente.
- Le scorciatoie e i menu producono lo stesso effetto.

Limite noto e atteso: poiché non esiste ancora un editor, **`isModified` resta sempre `false`**, quindi il modale "Salvare le modifiche?" non compare alla chiusura/nuovo/apri. La sua logica di routing è coperta dagli unit test in `tests/test_logic.cpp` e il modale si attiverà automaticamente quando l'editor imposterà `isModified` (task futuri).

- [ ] **Step 8: Eseguire l'intera suite di unit test (nessuna regressione)**

Run:
```bash
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 9: Commit**

```bash
git add src/ui/SaveDialog.h src/ui/SaveDialog.cpp src/ui/Shortcuts.h src/ui/Shortcuts.cpp src/main.cpp
git commit -m "feat: modale salva-prima-di-azione e scorciatoie da tastiera"
```

---

## Copertura rispetto alla spec

- Strutture dati StackData / DataSegment / Dup / CodeSegment / OpCode 8086 / OperandType / etichette / commenti → Task 2.
- Tre vector in AppState → Task 2.
- Barra dei menu File / Impostazioni / Aiuto → Task 5.
- Opzioni Nuovo / Apri / Salva (aggiorna il `.asm`) → Task 3 (I/O) + Task 5 (menu).
- Raccomandazione di salvataggio prima di chiudere/aprire/nuovo → Task 4 (routing) + Task 6 (modale + chiusura finestra).
- Scorciatoie Ctrl+N/O/S/C/V/X → Task 6 (C/V/X stub come da spec).
- Schermata di benvenuto con due pulsanti → Task 5.
- Schermata IDE placeholder vuoto → Task 5.

## Fuori scope (come da spec)
Parsing Assembly, editor di testo funzionante, esecuzione/simulazione, contenuti reali di Impostazioni/Aiuto.
