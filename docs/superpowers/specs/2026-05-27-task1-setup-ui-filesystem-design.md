# Task 1 — Setup di Base, UI Iniziale e File System

**Data:** 2026-05-27
**Progetto:** TASM2_IDE — simulatore/esecutore Assembly 8086 con IDE integrato (livello didattico)
**Stack:** C++11, Dear ImGui + GLFW + OpenGL3, CMake, Windows (dialoghi nativi `comdlg32`)

## Decisioni concordate

- **Lingua identificatori:** inglese per struct/campi/funzioni/enum. **Stringhe UI:** italiano.
- **Schermata IDE:** placeholder vuoto in Task 1. Il buffer `content` esiste ma resta vuoto (nessun editor).
- **Enum opCode:** set 8086 completo gia in Task 1.

## Regole di stile (tassative)

- Nessun commento nel codice, per nessun motivo.
- Nessun operatore ternario.
- Condizioni e variabili scritte per esteso e in chiaro.
- Costrutti piu semplici possibili, leggibilita prima dell'ottimizzazione.
- Un solo scopo per file (.h/.cpp come librerie special-purpose incluse in main.cpp).

## Architettura

Applicazione ImGui a finestra singola, due schermate gestite da una macchina a stati.
Il `main.cpp` attuale viene scomposto in file dedicati per scopo.

Macchina a stati: `AppScreen { SCREEN_WELCOME, SCREEN_IDE }`. Avvio su `SCREEN_WELCOME`.
Creazione o apertura file con successo → passaggio a `SCREEN_IDE`.

## Struttura dei file

```
src/
  main.cpp                  init GLFW/ImGui + loop, delega tutto
  app/
    AppState.h              struct di stato centrale + enum
  structures/
    StackData.h             struct StackData
    DataSegment.h           struct DataSegment + enum DataType, ValueKind
    CodeSegment.h           struct CodeSegment + enum OpCode (8086 completo), OperandType
  filesystem/
    FileManager.h / .cpp    newFile, openFile, saveFile + dialoghi nativi Win32
  ui/
    MenuBar.h / .cpp        tab File / Impostazioni / Aiuto
    WelcomeScreen.h / .cpp  due pulsanti grandi
    IdeScreen.h / .cpp      placeholder vuoto
    Shortcuts.h / .cpp      routing Ctrl+N/O/S/C/V/X
    SaveDialog.h / .cpp     modale "salva prima?"
```

CMakeLists: GLOB ricorsivo di `src/*.cpp`, aggiunta di `src/` alle include directories.

## Stato condiviso (AppState.h)

```cpp
enum AppScreen { SCREEN_WELCOME, SCREEN_IDE };
enum PendingAction { ACTION_NONE, ACTION_NEW, ACTION_OPEN, ACTION_QUIT };

struct AppState {
    AppScreen currentScreen;
    std::string filePath;
    std::string content;
    bool isModified;
    PendingAction pendingAction;
    bool showSaveDialog;
    std::vector<StackData> stackLines;
    std::vector<DataSegment> dataLines;
    std::vector<CodeSegment> codeLines;
};
```

I tre vector sono definiti ora e verranno popolati dal parser nei task successivi.

## Strutture dati

**StackData**
```cpp
std::string directive;
int size;
bool hasStart;
```

**DataSegment**
```cpp
enum DataType { TYPE_DB, TYPE_DW, TYPE_DD };
enum ValueKind { VALUE_STRING, VALUE_NUMBER };

std::string name;
DataType type;
std::string initValue;          // "?" se non inizializzato
ValueKind kind;
bool isArray;
std::vector<std::string> elements;
bool isDup;
int dupCount;
std::string dupValue;
```

**CodeSegment**
```cpp
enum OperandType { OPERAND_NONE, OPERAND_MEMORY, OPERAND_REGISTER, OPERAND_IMMEDIATE, OPERAND_INDEXED };
enum OpCode { /* set 8086 completo: MOV, ADD, SUB, ... */ };

OpCode opcode;
std::string operand1;           // vuoto = NULL
std::string operand2;           // vuoto = NULL
OperandType op1Type;
OperandType op2Type;
bool isLabel;                   // etichetta termina con ':'
std::string labelName;
bool isComment;                 // commento inizia con ';'
std::string commentText;
```

## Flusso: salva-prima-di-azione

Trigger: Nuovo file / Apri file / chiusura finestra mentre `isModified == true`.
Imposta `pendingAction`, apre la modale SaveDialog con tre scelte (Si / No / Annulla).

- **Si** → `saveFile`, poi esegue `pendingAction`.
- **No** → scarta le modifiche, poi esegue `pendingAction`.
- **Annulla** → azzera `pendingAction`, resta nella schermata corrente.

Chiusura finestra: il loop controlla `glfwWindowShouldClose`; se `isModified`, annulla la
chiusura (`glfwSetWindowShouldClose(window, GLFW_FALSE)`) e mostra la modale.

## Scorciatoie da tastiera

`Shortcuts::handle(AppState&)` ogni frame, con `io.KeyCtrl && ImGui::IsKeyPressed(...)`.

- **Ctrl+N** → nuovo file (con controllo salva).
- **Ctrl+O** → apri file (con controllo salva).
- **Ctrl+S** → salva file.
- **Ctrl+C / Ctrl+V / Ctrl+X** → stub in Task 1 (nessun editor presente). ImGui gestisce
  copia/incolla/taglia automaticamente dentro i campi di testo; le versioni globali verranno
  collegate all'editor nei task futuri.

## FileManager

- `newFile(AppState&)` → dialogo Salva nativo, crea/azzera file, imposta `filePath`, svuota
  `content`, `isModified = false`, passa a `SCREEN_IDE`.
- `openFile(AppState&)` → dialogo Apri nativo, legge il file in `content`, imposta `filePath`,
  `isModified = false`, passa a `SCREEN_IDE`.
- `saveFile(AppState&)` → scrive `content` su `filePath` (se vuoto, apre dialogo Salva con nome),
  `isModified = false`.

Tutte le funzioni restituiscono `bool` di esito; la transizione di schermata avviene solo su
successo.

## Schermate UI

- **WelcomeScreen:** due pulsanti grandi centrati, "Crea nuovo file" e "Apri file", stesso
  effetto delle voci del menu File.
- **MenuBar:** tab "File" (Nuovo file, Apri file, Salva file), "Impostazioni", "Aiuto".
- **IdeScreen:** placeholder vuoto (riempito nei task successivi).

## Fuori scope (Task 1)

- Parsing del codice Assembly (le strutture sono definite ma non popolate).
- Editor di testo funzionante.
- Esecuzione/simulazione.
- Contenuti reali di "Impostazioni" e "Aiuto".
