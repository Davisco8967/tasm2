# Task 3 — IDE, Editor, Intellisense, Esecuzione — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Trasformare il placeholder dell'IDE in editor di codice con controllo errori in tempo reale, sidebar intellisense, pulsante di esecuzione e tab Aiuto, cablando il parser di Task 2.

**Architecture:** Editor di terze parti (ImGuiColorTextEdit) vendorizzato e patchato per colorare in rosso i numeri delle righe in errore. Due moduli puri e testabili (`Documentation`, `Intellisense`) alimentano sidebar e tab Aiuto. L'istanza `TextEditor` è `static` in `IdeScreen.cpp` per tenere il target test privo di GUI; `AppState` riceve solo campi semplici e l'IDE sincronizza `editor.GetText()` in `state.content` ogni frame.

**Tech Stack:** C++11, Dear ImGui + GLFW + OpenGL3, ImGuiColorTextEdit (MIT), CMake con MinGW, test con `<cassert>` nel target `tasm2_tests`.

**Regole di stile tassative:** nessun commento nel codice (test inclusi), niente operatore ternario, identificatori in inglese e stringhe UI in italiano, nomi estesi, costrutti semplici, un solo scopo per file. Eccezione: i file vendorizzati di terze parti mantengono il loro stile.

---

## File Structure

- `external/ImGuiColorTextEdit/TextEditor.{h,cpp}` — editor di terze parti vendorizzato (patchato per numeri rossi).
- `CMakeLists.txt` — include dir imgui + ImGuiColorTextEdit, sorgente `TextEditor.cpp` nell'app, nuovi `.cpp` nel target test.
- `src/docs/Documentation.{h,cpp}` — tabelle pure di documentazione (opcode/registri/direttive) + lookup. NUOVO.
- `src/intellisense/Intellisense.{h,cpp}` — estrazione parola al cursore + classificazione suggerimento. NUOVO.
- `src/app/AppState.{h,cpp}` — enum `SCREEN_EXECUTOR`, campi `parseErrors`/`showHelpWindow`/`editorNeedsReload`/`editorNeedsParse`, init.
- `src/filesystem/FileManager.cpp` — `newFile`/`openFile` alzano `editorNeedsReload`.
- `src/ui/IdeScreen.{h,cpp}` — riscrittura: layout, editor, parsing in tempo reale, errori, sidebar, pulsante ESEGUI.
- `src/ui/ExecutorScreen.{h,cpp}` — placeholder schermata esecutore. NUOVO.
- `src/ui/HelpScreen.{h,cpp}` — finestra guida + riferimento istruzioni. NUOVO.
- `src/ui/MenuBar.cpp` — voce Aiuto che apre la finestra.
- `src/main.cpp` — routing schermata esecutore + render finestra Aiuto.
- `tests/test_logic.cpp` — test per `Documentation`, `Intellisense`, aggiornamento `test_initAppState_defaults`.

**Note build:** `APP_SOURCES` usa `GLOB_RECURSE "src/*.cpp"`, quindi i nuovi file sotto `src/` entrano automaticamente nell'app. Solo `external/ImGuiColorTextEdit/TextEditor.cpp` va aggiunto a mano. Il target `tasm2_tests` ha un elenco esplicito: vanno aggiunti `Documentation.cpp` e `Intellisense.cpp`.

**Comandi build/test (PowerShell, dalla radice del progetto):**
- Riconfigura dopo modifiche al CMake: `cmake -S . -B build`
- Compila test: `cmake --build build --target tasm2_tests`
- Esegui test: `./build/tasm2_tests.exe`
- Compila app: `cmake --build build --target TASM2_IDE`
- Avvia app: `./build/TASM2_IDE.exe`

(Se l'eseguibile non è in `build/` ma in una sottocartella di configurazione, adeguare il percorso.)

---

## Task 1: Vendorizzare ImGuiColorTextEdit e cablare CMake

**Files:**
- Create: `external/ImGuiColorTextEdit/TextEditor.h`
- Create: `external/ImGuiColorTextEdit/TextEditor.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Scaricare i due file della libreria**

Run (PowerShell, dalla radice):

```powershell
New-Item -ItemType Directory -Force external/ImGuiColorTextEdit
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/BalazsJako/ImGuiColorTextEdit/master/TextEditor.h" -OutFile external/ImGuiColorTextEdit/TextEditor.h
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/BalazsJako/ImGuiColorTextEdit/master/TextEditor.cpp" -OutFile external/ImGuiColorTextEdit/TextEditor.cpp
```

Expected: i due file esistono in `external/ImGuiColorTextEdit/`.

- [ ] **Step 2: Aggiungere include dir e sorgente al CMake**

In `CMakeLists.txt`, estendere `include_directories` (aggiungere imgui e la dir della libreria):

```cmake
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/imgui
    ${CMAKE_CURRENT_SOURCE_DIR}/external/ImGuiColorTextEdit
    ${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include
)
```

E aggiungere il sorgente della libreria al solo target app:

```cmake
add_executable(TASM2_IDE ${APP_SOURCES} ${IMGUI_SOURCES} external/ImGuiColorTextEdit/TextEditor.cpp)
```

- [ ] **Step 3: Riconfigurare e compilare l'app**

Run:

```powershell
cmake -S . -B build
cmake --build build --target TASM2_IDE
```

Expected: build OK. Se compaiono errori dovuti a differenze di API tra la versione di imgui del progetto e ImGuiColorTextEdit master (es. funzioni imgui rinominate/rimosse), applicare correzioni minime nei file vendorizzati finché la build passa. La libreria è inclusa ma non ancora usata, quindi a runtime nulla cambia.

- [ ] **Step 4: Commit**

```powershell
git add external/ImGuiColorTextEdit/TextEditor.h external/ImGuiColorTextEdit/TextEditor.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "chore: vendorizza ImGuiColorTextEdit e cabla CMake"
```

---

## Task 2: Patch del gutter per numeri di riga rossi sugli errori

**Files:**
- Modify: `external/ImGuiColorTextEdit/TextEditor.cpp`

- [ ] **Step 1: Individuare il disegno del numero di riga**

Nel metodo `TextEditor::Render(...)` di `TextEditor.cpp`, cercare la `snprintf` che formatta il numero di riga e la successiva `drawList->AddText(...)` che usa `mPalette[(int)PaletteIndex::LineNumber]`. Il blocco assomiglia a:

```cpp
snprintf(buf, 16, "%d  ", lineNo + 1);

auto lineNoWidth = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, -1.0f, buf, nullptr, nullptr).x;
drawList->AddText(ImVec2(lineStartScreenPos.x + mTextStart - lineNoWidth, lineStartScreenPos.y), mPalette[(int)PaletteIndex::LineNumber], buf);
```

- [ ] **Step 2: Sostituire il colore con uno rosso se la riga è in errore**

Sostituire il blocco individuato con:

```cpp
snprintf(buf, 16, "%d  ", lineNo + 1);

auto lineNoWidth = ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX, -1.0f, buf, nullptr, nullptr).x;
ImU32 lineNumberColor = mPalette[(int)PaletteIndex::LineNumber];
if (mErrorMarkers.find(lineNo + 1) != mErrorMarkers.end())
{
    lineNumberColor = IM_COL32(255, 70, 70, 255);
}
drawList->AddText(ImVec2(lineStartScreenPos.x + mTextStart - lineNoWidth, lineStartScreenPos.y), lineNumberColor, buf);
```

(Questo è codice di terze parti: lo stile della libreria è ammesso.)

- [ ] **Step 3: Compilare l'app**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK. (La verifica visiva del colore rosso avverrà alla fine, quando l'editor sarà collegato al parser.)

- [ ] **Step 4: Commit**

```powershell
git add external/ImGuiColorTextEdit/TextEditor.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: numero di riga rosso sulle righe in errore (patch ImGuiColorTextEdit)"
```

---

## Task 3: Modulo Documentation (TDD)

**Files:**
- Create: `src/docs/Documentation.h`
- Create: `src/docs/Documentation.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare l'header**

Create `src/docs/Documentation.h`:

```cpp
#ifndef DOCUMENTATION_H
#define DOCUMENTATION_H

#include <string>
#include <vector>

namespace Documentation {
    struct OpcodeDoc {
        std::string mnemonic;
        std::string signature;
        std::string description;
        std::string resultHandling;
    };

    bool lookupOpcode(const std::string& mnemonic, OpcodeDoc& out);
    bool lookupRegister(const std::string& name, std::string& out);
    bool lookupDirective(const std::string& name, std::string& out);
    std::vector<std::string> allOpcodeMnemonics();
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include in cima:

```cpp
#include "docs/Documentation.h"
```

E aggiungere queste funzioni di test:

```cpp
void test_documentation_opcode() {
    Documentation::OpcodeDoc doc;
    assert(Documentation::lookupOpcode("MOV", doc) == true);
    assert(doc.mnemonic == "MOV");
    assert(doc.signature.empty() == false);
    assert(doc.description.empty() == false);
    assert(doc.resultHandling.empty() == false);
    assert(Documentation::lookupOpcode("mov", doc) == true);
    assert(Documentation::lookupOpcode("XYZ", doc) == false);
}

void test_documentation_register() {
    std::string note;
    assert(Documentation::lookupRegister("AX", note) == true);
    assert(note.empty() == false);
    assert(Documentation::lookupRegister("ax", note) == true);
    assert(Documentation::lookupRegister("ZZ", note) == false);
}

void test_documentation_directive() {
    std::string note;
    assert(Documentation::lookupDirective(".DATA", note) == true);
    assert(note.empty() == false);
    assert(Documentation::lookupDirective("DB", note) == true);
    assert(Documentation::lookupDirective(".foo", note) == false);
}

void test_documentation_allOpcodes_count() {
    std::vector<std::string> all = Documentation::allOpcodeMnemonics();
    assert(all.size() == 54);
}
```

E registrare le chiamate in `main()` (prima di `printf`):

```cpp
    test_documentation_opcode();
    test_documentation_register();
    test_documentation_directive();
    test_documentation_allOpcodes_count();
```

- [ ] **Step 3: Aggiungere i sorgenti al target test e verificare il fallimento**

In `CMakeLists.txt`, aggiungere a `add_executable(tasm2_tests ...)` la riga sorgente:

```cmake
    src/docs/Documentation.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL in compilazione/link (manca `Documentation.cpp`, simboli non definiti).

- [ ] **Step 4: Implementare il modulo**

Create `src/docs/Documentation.cpp`:

```cpp
#include "docs/Documentation.h"
#include "parser/Tokens.h"

namespace {
    struct OpcodeEntry {
        const char* mnemonic;
        const char* signature;
        const char* description;
        const char* resultHandling;
    };

    const OpcodeEntry opcodeTable[] = {
        {"MOV", "MOV dest, src", "Copia il valore di src in dest.", "dest riceve il valore, src resta invariato."},
        {"XCHG", "XCHG op1, op2", "Scambia il contenuto dei due operandi.", "op1 e op2 si scambiano il valore."},
        {"PUSH", "PUSH src", "Inserisce src in cima allo stack.", "SP viene decrementato e il valore salvato."},
        {"POP", "POP dest", "Estrae il valore in cima allo stack in dest.", "dest riceve il valore, SP viene incrementato."},
        {"LEA", "LEA dest, src", "Carica l'indirizzo (offset) di src in dest.", "dest riceve l'offset, non il contenuto della memoria."},
        {"ADD", "ADD dest, src", "Somma src a dest.", "Il risultato va in dest; aggiorna CF, ZF, SF, OF."},
        {"ADC", "ADC dest, src", "Somma src e il carry a dest.", "Il risultato va in dest; usa e aggiorna CF."},
        {"SUB", "SUB dest, src", "Sottrae src da dest.", "Il risultato va in dest; aggiorna i flag."},
        {"SBB", "SBB dest, src", "Sottrae src e il borrow (CF) da dest.", "Il risultato va in dest; usa e aggiorna CF."},
        {"INC", "INC dest", "Incrementa dest di 1.", "Il risultato va in dest; aggiorna i flag tranne CF."},
        {"DEC", "DEC dest", "Decrementa dest di 1.", "Il risultato va in dest; aggiorna i flag tranne CF."},
        {"MUL", "MUL src", "Moltiplicazione senza segno di AL o AX per src.", "Il risultato va in AX oppure in DX:AX."},
        {"IMUL", "IMUL src", "Moltiplicazione con segno di AL o AX per src.", "Il risultato va in AX oppure in DX:AX."},
        {"DIV", "DIV src", "Divisione senza segno di AX o DX:AX per src.", "Quoziente in AL/AX, resto in AH/DX."},
        {"IDIV", "IDIV src", "Divisione con segno di AX o DX:AX per src.", "Quoziente in AL/AX, resto in AH/DX."},
        {"NEG", "NEG dest", "Calcola il complemento a due (cambio di segno) di dest.", "Il risultato va in dest; aggiorna i flag."},
        {"CMP", "CMP op1, op2", "Confronta op1 con op2 come una sottrazione non salvata.", "Aggiorna i flag; gli operandi restano invariati."},
        {"AND", "AND dest, src", "AND bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"OR", "OR dest, src", "OR bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"XOR", "XOR dest, src", "XOR bit a bit tra dest e src.", "Il risultato va in dest; azzera CF e OF."},
        {"NOT", "NOT dest", "Complemento a uno: inverte tutti i bit di dest.", "Il risultato va in dest; i flag restano invariati."},
        {"TEST", "TEST op1, op2", "AND bit a bit senza salvare il risultato.", "Aggiorna i flag; gli operandi restano invariati."},
        {"SHL", "SHL dest, count", "Scorrimento logico a sinistra di dest di count posizioni.", "Il risultato va in dest; l'ultimo bit uscito va in CF."},
        {"SHR", "SHR dest, count", "Scorrimento logico a destra di dest di count posizioni.", "Il risultato va in dest; l'ultimo bit uscito va in CF."},
        {"SAR", "SAR dest, count", "Scorrimento aritmetico a destra che mantiene il segno.", "Il risultato va in dest; aggiorna CF."},
        {"ROL", "ROL dest, count", "Rotazione a sinistra di dest di count posizioni.", "Il risultato va in dest; il bit ruotato va anche in CF."},
        {"ROR", "ROR dest, count", "Rotazione a destra di dest di count posizioni.", "Il risultato va in dest; il bit ruotato va anche in CF."},
        {"RCL", "RCL dest, count", "Rotazione a sinistra attraverso il carry.", "Il risultato va in dest; coinvolge il flag CF."},
        {"RCR", "RCR dest, count", "Rotazione a destra attraverso il carry.", "Il risultato va in dest; coinvolge il flag CF."},
        {"JMP", "JMP label", "Salto incondizionato all'etichetta.", "L'esecuzione prosegue dall'etichetta indicata."},
        {"JE", "JE label", "Salta se uguale (ZF = 1).", "Salto condizionato in base ai flag."},
        {"JNE", "JNE label", "Salta se diverso (ZF = 0).", "Salto condizionato in base ai flag."},
        {"JZ", "JZ label", "Salta se zero (ZF = 1).", "Salto condizionato in base ai flag."},
        {"JNZ", "JNZ label", "Salta se non zero (ZF = 0).", "Salto condizionato in base ai flag."},
        {"JG", "JG label", "Salta se maggiore, con segno.", "Salto condizionato in base ai flag."},
        {"JGE", "JGE label", "Salta se maggiore o uguale, con segno.", "Salto condizionato in base ai flag."},
        {"JL", "JL label", "Salta se minore, con segno.", "Salto condizionato in base ai flag."},
        {"JLE", "JLE label", "Salta se minore o uguale, con segno.", "Salto condizionato in base ai flag."},
        {"JA", "JA label", "Salta se sopra, senza segno.", "Salto condizionato in base ai flag."},
        {"JAE", "JAE label", "Salta se sopra o uguale, senza segno.", "Salto condizionato in base ai flag."},
        {"JB", "JB label", "Salta se sotto, senza segno.", "Salto condizionato in base ai flag."},
        {"JBE", "JBE label", "Salta se sotto o uguale, senza segno.", "Salto condizionato in base ai flag."},
        {"JC", "JC label", "Salta se carry (CF = 1).", "Salto condizionato in base ai flag."},
        {"JNC", "JNC label", "Salta se non carry (CF = 0).", "Salto condizionato in base ai flag."},
        {"JO", "JO label", "Salta se overflow (OF = 1).", "Salto condizionato in base ai flag."},
        {"JNO", "JNO label", "Salta se non overflow (OF = 0).", "Salto condizionato in base ai flag."},
        {"JS", "JS label", "Salta se segno negativo (SF = 1).", "Salto condizionato in base ai flag."},
        {"JNS", "JNS label", "Salta se segno positivo (SF = 0).", "Salto condizionato in base ai flag."},
        {"LOOP", "LOOP label", "Decrementa CX e salta all'etichetta se CX diverso da 0.", "Ripete il ciclo finche' CX non raggiunge 0."},
        {"CALL", "CALL label", "Chiama una procedura all'etichetta.", "Salva l'indirizzo di ritorno sullo stack e salta."},
        {"RET", "RET", "Ritorna da una procedura.", "Ripristina l'indirizzo di ritorno dallo stack."},
        {"INT", "INT num", "Genera un'interruzione software numero num.", "Esegue il servizio associato (es. INT 21h)."},
        {"NOP", "NOP", "Nessuna operazione.", "Non produce effetti; consuma un ciclo."},
        {"HLT", "HLT", "Arresta il processore.", "Ferma l'esecuzione del programma."}
    };

    struct NoteEntry {
        const char* name;
        const char* note;
    };

    const NoteEntry registerTable[] = {
        {"AX", "Accumulatore a 16 bit. Usato in operazioni aritmetiche e di I/O."},
        {"BX", "Registro base a 16 bit. Spesso usato per l'indirizzamento in memoria."},
        {"CX", "Registro contatore a 16 bit. Usato da LOOP e dalle istruzioni di scorrimento."},
        {"DX", "Registro dati a 16 bit. Usato in moltiplicazione, divisione e I/O."},
        {"AL", "Parte bassa (8 bit) del registro AX."},
        {"AH", "Parte alta (8 bit) del registro AX."},
        {"BL", "Parte bassa (8 bit) del registro BX."},
        {"BH", "Parte alta (8 bit) del registro BX."},
        {"CL", "Parte bassa (8 bit) del registro CX. Usato come contatore di scorrimento."},
        {"CH", "Parte alta (8 bit) del registro CX."},
        {"DL", "Parte bassa (8 bit) del registro DX."},
        {"DH", "Parte alta (8 bit) del registro DX."},
        {"SI", "Indice sorgente a 16 bit. Usato nelle operazioni su stringhe e array."},
        {"DI", "Indice destinazione a 16 bit. Usato nelle operazioni su stringhe e array."},
        {"BP", "Base pointer a 16 bit. Riferimento ai dati nello stack frame."},
        {"SP", "Stack pointer a 16 bit. Punta alla cima dello stack."},
        {"CS", "Registro di segmento del codice."},
        {"DS", "Registro di segmento dei dati."},
        {"ES", "Registro di segmento extra."},
        {"SS", "Registro di segmento dello stack."},
        {"IP", "Instruction pointer: offset della prossima istruzione."}
    };

    const NoteEntry directiveTable[] = {
        {".DATA", "Inizio del segmento dati: qui si dichiarano variabili e costanti."},
        {".CODE", "Inizio del segmento codice: qui si scrivono le istruzioni."},
        {".STACK", "Definisce la dimensione dello stack, es. .stack 100h."},
        {"DB", "Define Byte: dichiara dati da 8 bit."},
        {"DW", "Define Word: dichiara dati da 16 bit."},
        {"DUP", "Duplica un valore: es. 10 DUP(0) crea 10 elementi pari a 0."}
    };
}

bool Documentation::lookupOpcode(const std::string& mnemonic, OpcodeDoc& out) {
    std::string upper = Tokens::toUpper(mnemonic);
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1) {
        if (upper == opcodeTable[index].mnemonic) {
            out.mnemonic = opcodeTable[index].mnemonic;
            out.signature = opcodeTable[index].signature;
            out.description = opcodeTable[index].description;
            out.resultHandling = opcodeTable[index].resultHandling;
            return true;
        }
    }
    return false;
}

bool Documentation::lookupRegister(const std::string& name, std::string& out) {
    std::string upper = Tokens::toUpper(name);
    int count = (int)(sizeof(registerTable) / sizeof(registerTable[0]));
    for (int index = 0; index < count; index = index + 1) {
        if (upper == registerTable[index].name) {
            out = registerTable[index].note;
            return true;
        }
    }
    return false;
}

bool Documentation::lookupDirective(const std::string& name, std::string& out) {
    std::string upper = Tokens::toUpper(name);
    int count = (int)(sizeof(directiveTable) / sizeof(directiveTable[0]));
    for (int index = 0; index < count; index = index + 1) {
        if (upper == directiveTable[index].name) {
            out = directiveTable[index].note;
            return true;
        }
    }
    return false;
}

std::vector<std::string> Documentation::allOpcodeMnemonics() {
    std::vector<std::string> result;
    int count = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));
    for (int index = 0; index < count; index = index + 1) {
        result.push_back(opcodeTable[index].mnemonic);
    }
    return result;
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/docs/Documentation.h src/docs/Documentation.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo Documentation con tabelle opcode/registri/direttive"
```

---

## Task 4: Modulo Intellisense (TDD)

**Files:**
- Create: `src/intellisense/Intellisense.h`
- Create: `src/intellisense/Intellisense.cpp`
- Modify: `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Creare l'header**

Create `src/intellisense/Intellisense.h`:

```cpp
#ifndef INTELLISENSE_H
#define INTELLISENSE_H

#include <string>
#include <vector>
#include "docs/Documentation.h"

namespace Intellisense {
    enum SuggestionKind {
        SUGGESTION_NONE,
        SUGGESTION_OPCODE,
        SUGGESTION_OPCODE_LIST,
        SUGGESTION_REGISTER,
        SUGGESTION_DIRECTIVE
    };

    struct Suggestion {
        SuggestionKind kind;
        std::string word;
        Documentation::OpcodeDoc opcodeDoc;
        std::vector<std::string> matches;
        std::string note;
    };

    std::string wordAtColumn(const std::string& line, int column);
    Suggestion lookup(const std::string& word);
}

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono**

In `tests/test_logic.cpp`, aggiungere l'include:

```cpp
#include "intellisense/Intellisense.h"
```

E aggiungere queste funzioni:

```cpp
void test_intellisense_wordAtColumn() {
    assert(Intellisense::wordAtColumn("MOV AX, BX", 0) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 2) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 3) == "MOV");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 4) == "AX");
    assert(Intellisense::wordAtColumn("MOV AX, BX", 6) == "AX");
    assert(Intellisense::wordAtColumn("", 0) == "");
    assert(Intellisense::wordAtColumn("MOV  AX", 3) == "MOV");
    assert(Intellisense::wordAtColumn(".data", 5) == ".data");
}

void test_intellisense_lookup_opcode() {
    Intellisense::Suggestion s = Intellisense::lookup("ADD");
    assert(s.kind == Intellisense::SUGGESTION_OPCODE);
    assert(s.opcodeDoc.mnemonic == "ADD");
}

void test_intellisense_lookup_prefix() {
    Intellisense::Suggestion s = Intellisense::lookup("AD");
    assert(s.kind == Intellisense::SUGGESTION_OPCODE_LIST);
    bool hasAdd = false;
    bool hasAdc = false;
    for (size_t index = 0; index < s.matches.size(); index = index + 1) {
        if (s.matches[index] == "ADD") {
            hasAdd = true;
        }
        if (s.matches[index] == "ADC") {
            hasAdc = true;
        }
    }
    assert(hasAdd == true);
    assert(hasAdc == true);
}

void test_intellisense_lookup_register() {
    Intellisense::Suggestion s = Intellisense::lookup("AX");
    assert(s.kind == Intellisense::SUGGESTION_REGISTER);
    assert(s.note.empty() == false);
}

void test_intellisense_lookup_directive() {
    Intellisense::Suggestion s = Intellisense::lookup(".data");
    assert(s.kind == Intellisense::SUGGESTION_DIRECTIVE);
}

void test_intellisense_lookup_unknown() {
    Intellisense::Suggestion s = Intellisense::lookup("zzz");
    assert(s.kind == Intellisense::SUGGESTION_NONE);
}

void test_intellisense_lookup_empty() {
    Intellisense::Suggestion s = Intellisense::lookup("");
    assert(s.kind == Intellisense::SUGGESTION_NONE);
}
```

E registrare in `main()`:

```cpp
    test_intellisense_wordAtColumn();
    test_intellisense_lookup_opcode();
    test_intellisense_lookup_prefix();
    test_intellisense_lookup_register();
    test_intellisense_lookup_directive();
    test_intellisense_lookup_unknown();
    test_intellisense_lookup_empty();
```

- [ ] **Step 3: Aggiungere il sorgente al target test e verificare il fallimento**

In `CMakeLists.txt`, aggiungere a `add_executable(tasm2_tests ...)`:

```cmake
    src/intellisense/Intellisense.cpp
```

Run:

```powershell
cmake -S . -B build
cmake --build build --target tasm2_tests
```

Expected: FAIL (manca `Intellisense.cpp`, simboli non definiti).

- [ ] **Step 4: Implementare il modulo**

Create `src/intellisense/Intellisense.cpp`:

```cpp
#include "intellisense/Intellisense.h"
#include "parser/Tokens.h"

namespace {
    bool isTokenChar(char value) {
        if (value >= 'a' && value <= 'z') {
            return true;
        }
        if (value >= 'A' && value <= 'Z') {
            return true;
        }
        if (value >= '0' && value <= '9') {
            return true;
        }
        if (value == '.') {
            return true;
        }
        if (value == '_') {
            return true;
        }
        return false;
    }
}

std::string Intellisense::wordAtColumn(const std::string& line, int column) {
    if (line.empty()) {
        return "";
    }
    int size = (int)line.size();
    int clamped = column;
    if (clamped < 0) {
        clamped = 0;
    }
    if (clamped > size) {
        clamped = size;
    }
    int start = clamped;
    while (start > 0 && isTokenChar(line[start - 1])) {
        start = start - 1;
    }
    int end = clamped;
    while (end < size && isTokenChar(line[end])) {
        end = end + 1;
    }
    return line.substr(start, end - start);
}

Intellisense::Suggestion Intellisense::lookup(const std::string& word) {
    Suggestion suggestion;
    suggestion.kind = SUGGESTION_NONE;
    suggestion.word = word;
    if (word.empty()) {
        return suggestion;
    }

    std::string upper = Tokens::toUpper(word);

    Documentation::OpcodeDoc doc;
    if (Documentation::lookupOpcode(upper, doc)) {
        suggestion.kind = SUGGESTION_OPCODE;
        suggestion.opcodeDoc = doc;
        return suggestion;
    }

    std::string registerNote;
    if (Documentation::lookupRegister(upper, registerNote)) {
        suggestion.kind = SUGGESTION_REGISTER;
        suggestion.note = registerNote;
        return suggestion;
    }

    std::string directiveNote;
    if (Documentation::lookupDirective(upper, directiveNote)) {
        suggestion.kind = SUGGESTION_DIRECTIVE;
        suggestion.note = directiveNote;
        return suggestion;
    }

    std::vector<std::string> all = Documentation::allOpcodeMnemonics();
    std::vector<std::string> matches;
    for (size_t index = 0; index < all.size(); index = index + 1) {
        const std::string& candidate = all[index];
        if (candidate.size() >= upper.size() && candidate.compare(0, upper.size(), upper) == 0) {
            matches.push_back(candidate);
        }
    }
    if (matches.empty() == false) {
        suggestion.kind = SUGGESTION_OPCODE_LIST;
        suggestion.matches = matches;
        return suggestion;
    }

    return suggestion;
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/intellisense/Intellisense.h src/intellisense/Intellisense.cpp tests/test_logic.cpp CMakeLists.txt
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo Intellisense (parola al cursore + classificazione suggerimento)"
```

---

## Task 5: Estendere AppState (TDD)

**Files:**
- Modify: `src/app/AppState.h`
- Modify: `src/app/AppState.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Aggiornare il test che fallisce**

In `tests/test_logic.cpp`, dentro `test_initAppState_defaults()`, aggiungere in fondo:

```cpp
    assert(state.parseErrors.empty());
    assert(state.showHelpWindow == false);
    assert(state.editorNeedsReload == false);
    assert(state.editorNeedsParse == true);
```

E aggiungere il riferimento a `SCREEN_EXECUTOR` con un test nuovo:

```cpp
void test_appScreen_hasExecutor() {
    AppScreen screen = SCREEN_EXECUTOR;
    assert(screen == SCREEN_EXECUTOR);
    assert(screen != SCREEN_IDE);
}
```

Registrare in `main()`:

```cpp
    test_appScreen_hasExecutor();
```

- [ ] **Step 2: Verificare il fallimento**

Run:

```powershell
cmake --build build --target tasm2_tests
```

Expected: FAIL (campi `parseErrors`/`showHelpWindow`/`editorNeedsReload`/`editorNeedsParse` e valore `SCREEN_EXECUTOR` non esistono).

- [ ] **Step 3: Aggiornare l'header**

Modificare `src/app/AppState.h` così (aggiungere include e campi, estendere l'enum):

```cpp
#ifndef APP_STATE_H
#define APP_STATE_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"
#include "parser/ParseResult.h"

enum AppScreen {
    SCREEN_WELCOME,
    SCREEN_IDE,
    SCREEN_EXECUTOR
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
    std::vector<ParseError> parseErrors;
    bool showHelpWindow;
    bool editorNeedsReload;
    bool editorNeedsParse;
};

void initAppState(AppState& state);

#endif
```

- [ ] **Step 4: Aggiornare l'inizializzazione**

Modificare `src/app/AppState.cpp`:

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
    state.parseErrors.clear();
    state.showHelpWindow = false;
    state.editorNeedsReload = false;
    state.editorNeedsParse = true;
}
```

- [ ] **Step 5: Verificare che i test passino**

Run:

```powershell
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/app/AppState.h src/app/AppState.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: AppState con stato editor/parser e schermata esecutore"
```

---

## Task 6: FileManager imposta il reload dell'editor

**Files:**
- Modify: `src/filesystem/FileManager.cpp`

- [ ] **Step 1: Alzare il flag in newFile**

In `src/filesystem/FileManager.cpp`, dentro `newFile`, dopo `state.currentScreen = SCREEN_IDE;` (prima di `return true;`), aggiungere:

```cpp
    state.editorNeedsReload = true;
```

- [ ] **Step 2: Alzare il flag in openFile**

Dentro `openFile`, dopo `state.currentScreen = SCREEN_IDE;` (prima di `return true;`), aggiungere:

```cpp
    state.editorNeedsReload = true;
```

- [ ] **Step 3: Compilare app e test**

Run:

```powershell
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
cmake --build build --target TASM2_IDE
```

Expected: test `All tests passed.` e build app OK.

- [ ] **Step 4: Commit**

```powershell
git add src/filesystem/FileManager.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: ricarica editor dopo nuovo/apri file"
```

---

## Task 7: Schermata Esecutore (placeholder)

**Files:**
- Create: `src/ui/ExecutorScreen.h`
- Create: `src/ui/ExecutorScreen.cpp`

- [ ] **Step 1: Creare l'header**

Create `src/ui/ExecutorScreen.h`:

```cpp
#ifndef EXECUTOR_SCREEN_H
#define EXECUTOR_SCREEN_H

#include "app/AppState.h"

namespace ExecutorScreen {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 2: Creare l'implementazione**

Create `src/ui/ExecutorScreen.cpp`:

```cpp
#include "ui/ExecutorScreen.h"
#include <imgui/imgui.h>

void ExecutorScreen::render(AppState& state) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Esecutore", NULL, flags);

    ImGui::Dummy(ImVec2(0.0f, 120.0f));
    ImGui::TextUnformatted("Schermata Esecutore - in arrivo");
    ImGui::Spacing();
    if (ImGui::Button("Torna all'IDE", ImVec2(200.0f, 50.0f))) {
        state.currentScreen = SCREEN_IDE;
    }

    ImGui::End();
}
```

- [ ] **Step 3: Compilare l'app**

Run:

```powershell
cmake -S . -B build
cmake --build build --target TASM2_IDE
```

Expected: build OK (la schermata non è ancora collegata al routing).

- [ ] **Step 4: Commit**

```powershell
git add src/ui/ExecutorScreen.h src/ui/ExecutorScreen.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: placeholder schermata esecutore"
```

---

## Task 8: Finestra Aiuto

**Files:**
- Create: `src/ui/HelpScreen.h`
- Create: `src/ui/HelpScreen.cpp`

- [ ] **Step 1: Creare l'header**

Create `src/ui/HelpScreen.h`:

```cpp
#ifndef HELP_SCREEN_H
#define HELP_SCREEN_H

#include "app/AppState.h"

namespace HelpScreen {
    void render(AppState& state);
}

#endif
```

- [ ] **Step 2: Creare l'implementazione**

Create `src/ui/HelpScreen.cpp`:

```cpp
#include "ui/HelpScreen.h"
#include "docs/Documentation.h"
#include <imgui/imgui.h>
#include <vector>
#include <string>

void HelpScreen::render(AppState& state) {
    if (state.showHelpWindow == false) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(640.0f, 480.0f), ImGuiCond_FirstUseEver);
    bool open = true;
    ImGui::Begin("Aiuto", &open);

    ImGui::TextWrapped("TASM2 IDE - Guida all'uso");
    ImGui::Separator();
    ImGui::TextWrapped("Editor: scrivi il codice Assembly 8086 nel pannello a sinistra. Il numero di una riga diventa rosso quando quella riga contiene un errore di sintassi.");
    ImGui::TextWrapped("Sidebar: mentre digiti, nel pannello a destra compaiono i suggerimenti relativi a istruzioni, registri e direttive sotto il cursore.");
    ImGui::TextWrapped("Esegui: il pulsante ESEGUI in basso a destra apre la schermata dell'esecutore.");
    ImGui::TextWrapped("File: dal menu File puoi creare, aprire e salvare i file. Scorciatoie: Ctrl+N nuovo, Ctrl+O apri, Ctrl+S salva.");
    ImGui::Separator();

    if (ImGui::CollapsingHeader("Riferimento istruzioni")) {
        std::vector<std::string> mnemonics = Documentation::allOpcodeMnemonics();
        for (size_t index = 0; index < mnemonics.size(); index = index + 1) {
            Documentation::OpcodeDoc doc;
            bool found = Documentation::lookupOpcode(mnemonics[index], doc);
            if (found) {
                ImGui::TextWrapped("%s  -  %s", doc.signature.c_str(), doc.description.c_str());
            }
        }
    }

    ImGui::End();

    if (open == false) {
        state.showHelpWindow = false;
    }
}
```

- [ ] **Step 3: Compilare l'app**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK (la finestra non è ancora renderizzata dal main).

- [ ] **Step 4: Commit**

```powershell
git add src/ui/HelpScreen.h src/ui/HelpScreen.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: finestra Aiuto con guida e riferimento istruzioni"
```

---

## Task 9: Voce di menu Aiuto

**Files:**
- Modify: `src/ui/MenuBar.cpp`

- [ ] **Step 1: Collegare la voce Aiuto**

In `src/ui/MenuBar.cpp`, sostituire il blocco:

```cpp
        if (ImGui::BeginMenu("Aiuto")) {
            ImGui::EndMenu();
        }
```

con:

```cpp
        if (ImGui::BeginMenu("Aiuto")) {
            if (ImGui::MenuItem("Guida e documentazione")) {
                state.showHelpWindow = true;
            }
            ImGui::EndMenu();
        }
```

- [ ] **Step 2: Compilare l'app**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK.

- [ ] **Step 3: Commit**

```powershell
git add src/ui/MenuBar.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: voce di menu Aiuto apre la finestra guida"
```

---

## Task 10: Riscrittura IdeScreen (editor, parsing, errori, sidebar, ESEGUI)

**Files:**
- Modify: `src/ui/IdeScreen.cpp`

(L'header `src/ui/IdeScreen.h` resta invariato: `namespace IdeScreen { void render(AppState& state); }`.)

- [ ] **Step 1: Riscrivere IdeScreen.cpp**

Sostituire interamente `src/ui/IdeScreen.cpp` con:

```cpp
#include "ui/IdeScreen.h"
#include "parser/Parser.h"
#include "intellisense/Intellisense.h"
#include <imgui/imgui.h>
#include <TextEditor.h>
#include <string>

static TextEditor codeEditor;
static bool editorConfigured = false;

static void configureEditor() {
    codeEditor.SetShowWhitespaces(false);
    editorConfigured = true;
}

static void runParse(AppState& state) {
    std::string source = codeEditor.GetText();
    ParseResult result = Parser::parseSource(source);
    state.stackLines = result.stackLines;
    state.dataLines = result.dataLines;
    state.codeLines = result.codeLines;
    state.parseErrors = result.errors;

    TextEditor::ErrorMarkers markers;
    for (size_t index = 0; index < result.errors.size(); index = index + 1) {
        markers[result.errors[index].lineNumber] = result.errors[index].message;
    }
    codeEditor.SetErrorMarkers(markers);
}

static void renderSidebarContent(AppState& state) {
    TextEditor::Coordinates cursor = codeEditor.GetCursorPosition();
    std::string lineText = codeEditor.GetCurrentLineText();
    std::string word = Intellisense::wordAtColumn(lineText, cursor.mColumn);
    Intellisense::Suggestion suggestion = Intellisense::lookup(word);

    ImGui::TextUnformatted("Aiuto contestuale");
    ImGui::Separator();

    if (suggestion.kind == Intellisense::SUGGESTION_OPCODE) {
        ImGui::TextWrapped("Istruzione: %s", suggestion.opcodeDoc.mnemonic.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Sintassi: %s", suggestion.opcodeDoc.signature.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Descrizione: %s", suggestion.opcodeDoc.description.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("Risultato: %s", suggestion.opcodeDoc.resultHandling.c_str());
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_OPCODE_LIST) {
        ImGui::TextWrapped("Istruzioni che iniziano con \"%s\":", suggestion.word.c_str());
        ImGui::Spacing();
        for (size_t index = 0; index < suggestion.matches.size(); index = index + 1) {
            ImGui::BulletText("%s", suggestion.matches[index].c_str());
        }
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_REGISTER) {
        ImGui::TextWrapped("Registro: %s", suggestion.word.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_DIRECTIVE) {
        ImGui::TextWrapped("Direttiva: %s", suggestion.word.c_str());
        ImGui::Spacing();
        ImGui::TextWrapped("%s", suggestion.note.c_str());
    }
    else {
        ImGui::TextWrapped("Inizia a digitare un'istruzione (es. ADD), un registro (es. AX) o una direttiva (es. .data) per vedere qui i suggerimenti.");
    }
}

void IdeScreen::render(AppState& state) {
    if (editorConfigured == false) {
        configureEditor();
    }

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("IDE", NULL, flags);

    if (state.editorNeedsReload) {
        codeEditor.SetText(state.content);
        state.editorNeedsReload = false;
        state.editorNeedsParse = true;
    }

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float editorWidth = totalSize.x * 0.70f;
    float sidebarWidth = totalSize.x - editorWidth - 8.0f;

    ImGui::BeginChild("EditorPane", ImVec2(editorWidth, totalSize.y), true);
    codeEditor.Render("CodeEditor");
    ImGui::EndChild();

    if (codeEditor.IsTextChanged()) {
        state.isModified = true;
        state.editorNeedsParse = true;
    }

    ImGui::SameLine();

    ImGui::BeginChild("SidebarPane", ImVec2(sidebarWidth, totalSize.y), true);
    float buttonHeight = 60.0f;
    float docsHeight = ImGui::GetContentRegionAvail().y - buttonHeight - 8.0f;
    ImGui::BeginChild("DocsPane", ImVec2(0.0f, docsHeight), false);
    renderSidebarContent(state);
    ImGui::EndChild();

    ImVec2 buttonSize = ImVec2(160.0f, buttonHeight);
    float sidebarAvailWidth = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sidebarAvailWidth - buttonSize.x);
    if (ImGui::Button("ESEGUI", buttonSize)) {
        state.content = codeEditor.GetText();
        state.currentScreen = SCREEN_EXECUTOR;
    }
    ImGui::EndChild();

    state.content = codeEditor.GetText();

    if (state.editorNeedsParse) {
        runParse(state);
        state.editorNeedsParse = false;
    }

    ImGui::End();
}
```

- [ ] **Step 2: Compilare l'app**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK. Se l'API di ImGuiColorTextEdit differisce (es. nome del metodo `GetCurrentLineText`, `SetShowWhitespaces`, `Coordinates::mColumn`, `ErrorMarkers`), adeguare le chiamate ai nomi reali presenti in `external/ImGuiColorTextEdit/TextEditor.h` mantenendo lo stesso comportamento.

- [ ] **Step 3: Commit**

```powershell
git add src/ui/IdeScreen.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: IDE con editor, parsing in tempo reale, sidebar intellisense e pulsante ESEGUI"
```

---

## Task 11: Routing nel main (esecutore + finestra Aiuto) e verifica finale

**Files:**
- Modify: `src/main.cpp`

- [ ] **Step 1: Aggiungere gli include**

In `src/main.cpp`, dopo `#include <ui/IdeScreen.h>`, aggiungere:

```cpp
#include <ui/ExecutorScreen.h>
#include <ui/HelpScreen.h>
```

- [ ] **Step 2: Aggiornare il routing delle schermate**

Sostituire il blocco:

```cpp
        if (state.currentScreen == SCREEN_WELCOME) {
            WelcomeScreen::render(state);
        }
        else {
            IdeScreen::render(state);
        }
```

con:

```cpp
        if (state.currentScreen == SCREEN_WELCOME) {
            WelcomeScreen::render(state);
        }
        else if (state.currentScreen == SCREEN_IDE) {
            IdeScreen::render(state);
        }
        else {
            ExecutorScreen::render(state);
        }

        HelpScreen::render(state);
```

- [ ] **Step 3: Compilare l'app**

Run:

```powershell
cmake --build build --target TASM2_IDE
```

Expected: build OK.

- [ ] **Step 4: Verifica manuale (visiva, a carico dell'utente)**

Run:

```powershell
./build/TASM2_IDE.exe
```

Controllare:
- Dalla schermata di benvenuto, "Crea nuovo file" o "Apri file" porta all'IDE.
- L'editor a sinistra permette di scrivere liberamente; i numeri di riga sono visibili.
- Scrivendo codice non valido (es. `.foo` su una riga, o `MOV AX` senza secondo operando dentro `.code`) il numero di quella riga diventa rosso; correggendo torna normale.
- La sidebar a destra mostra: per `ADD` la sintassi/descrizione/risultato; per `AX` la nota del registro; per `.data` la nota della direttiva; per un prefisso come `J` l'elenco delle istruzioni.
- Il pulsante ESEGUI in basso a destra apre la schermata Esecutore; "Torna all'IDE" riporta indietro mantenendo il testo.
- Il menu Aiuto apre la finestra con guida e riferimento istruzioni; si chiude con la X.
- Dopo aver modificato il testo, tentare Nuovo/Apri/chiusura: deve comparire il modale "salva modifiche" (ora `isModified` si attiva davvero).

- [ ] **Step 5: Eseguire i test di regressione**

Run:

```powershell
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```

Expected: `All tests passed.`

- [ ] **Step 6: Commit**

```powershell
git add src/main.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: routing schermata esecutore e render finestra Aiuto"
```

---

## Self-Review (compilata in fase di scrittura)

**Copertura spec:**
- §1 libreria + CMake → Task 1. §1 patch gutter → Task 2.
- §2 editor static + sync content + reload flag → Task 5 (campi), Task 6 (flag), Task 10 (static + sync).
- §3 parsing tempo reale + parseErrors + ErrorMarkers + parse iniziale → Task 10 (`runParse`, `editorNeedsParse`).
- §4 layout 70/30 + ESEGUI in basso a destra → Task 10.
- §5 Intellisense (wordAtColumn, lookup) → Task 4.
- §6 Documentation (opcode/registri/direttive, allOpcodeMnemonics) → Task 3.
- §7 SCREEN_EXECUTOR + ExecutorScreen + routing → Task 5, 7, 11.
- §8 menu Aiuto + HelpScreen → Task 8, 9.
- §9 modifiche AppState → Task 5.
- §10 test Documentation/Intellisense → Task 3, 4.

**Placeholder:** nessun "TBD/TODO". Le note "adeguare ai nomi reali dell'API" riguardano solo i file di terze parti vendorizzati, il cui contenuto esatto è noto solo dopo il download (Task 1/2/10) — sono istruzioni di adattamento, non logica del progetto mancante.

**Consistenza tipi:** `Documentation::OpcodeDoc` (mnemonic/signature/description/resultHandling) usato identico in Task 3, 4, 8, 10. `Intellisense::Suggestion`/`SuggestionKind` coerenti tra Task 4 e 10. Campi `AppState` (`parseErrors`, `showHelpWindow`, `editorNeedsReload`, `editorNeedsParse`) coerenti tra Task 5, 6, 10, 11. `ParseError.lineNumber`/`.message` come definiti in `parser/ParseResult.h`.
