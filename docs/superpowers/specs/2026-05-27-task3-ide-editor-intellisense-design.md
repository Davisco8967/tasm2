# Task 3 — Schermata IDE, Editor interattivo, Intellisense, Esecuzione

Data: 2026-05-27

## Obiettivo

Sostituire il placeholder vuoto della schermata IDE con l'interfaccia definitiva:
editor di codice a sinistra con numeri di riga e controllo errori in tempo reale,
sidebar di aiuto/intellisense a destra, pulsante di esecuzione, e una tab "Aiuto"
nella barra dei menu con la documentazione d'uso.

Lo stato di partenza: il parser di Task 2 (`Parser::parseSource(source)` →
`ParseResult`) è standalone e non ancora cablato all'IDE; `IdeScreen::render` è un
`Begin/End` vuoto; `AppState.content` è una singola stringa; non esiste editor.

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe UI e messaggi in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

Eccezione: il codice di terze parti vendorizzato (ImGuiColorTextEdit, come imgui)
mantiene il proprio stile e i propri commenti.

## 1. Libreria editor (ImGuiColorTextEdit)

- Scaricare `TextEditor.h` e `TextEditor.cpp` dal repo `BalazsJako/ImGuiColorTextEdit`
  (licenza MIT) in `external/ImGuiColorTextEdit/`.
- Aggiungere `TextEditor.cpp` e la include dir al solo target `TASM2_IDE` nel
  `CMakeLists.txt`. Il target `tasm2_tests` resta privo di GUI.
- Patch del gutter: nel metodo `Render()`, nel punto in cui viene disegnato il
  testo del numero di riga, se la riga corrente è in errore usare il colore rosso
  al posto del grigio normale. La fonte delle righe in errore è la mappa
  `mErrorMarkers` (riga → messaggio) già presente nella libreria.

## 2. Sorgente di verità del testo

Vincolo: `tests/test_logic.cpp` include `app/AppState.h` e compila nel target
`tasm2_tests`, che deve restare privo di GUI. Quindi `AppState` NON può contenere
un membro `TextEditor` (trascinerebbe imgui nel target test).

- L'istanza `TextEditor editor;` vive come `static` a livello di file in
  `IdeScreen.cpp` (compilato solo nel target `TASM2_IDE`). Mentre si è nell'IDE
  l'editor è la fonte di verità del testo.
- Ogni frame `IdeScreen` ricopia `editor.GetText()` in `state.content`, così
  `FileManager::saveFile` resta invariato (continua a salvare `state.content`).
- `FileManager::newFile`/`openFile` impostano `state.content` (come ora) e alzano
  un flag `state.editorNeedsReload = true`. All'inizio del frame successivo
  `IdeScreen` esegue `editor.SetText(state.content)` e azzera il flag.
- `AppState` riceve solo campi di tipo semplice (flag e `parseErrors`), nessun
  riferimento a tipi della GUI.

## 3. Parsing in tempo reale e segnalazione errori

- Ogni frame, se `editor.IsTextChanged()` è vero:
  - leggere `editor.GetText()`,
  - impostare `state.isModified = true`,
  - chiamare `Parser::parseSource(text)`.
- Salvare il risultato in `AppState`: popolare `stackLines`, `dataLines`,
  `codeLines` e un nuovo campo `std::vector<ParseError> parseErrors`.
- Costruire la mappa riga → messaggio dagli errori e passarla a
  `editor.SetErrorMarkers(...)`: la patch del gutter colora in rosso i numeri delle
  righe in errore.
- Va eseguito anche un parse iniziale all'ingresso nell'IDE (all'avvio e dopo
  apertura file), non solo sulle modifiche.
- Effetto collaterale atteso: `isModified` ora si attiva realmente a runtime,
  quindi il modale "salva prima di…" (già implementato e testato in Task 1)
  diventa operativo.

## 4. Layout schermata IDE

```
+------------------------------------------------------+
| File  Impostazioni  Aiuto            (barra menu)    |
+--------------------------------+---------------------+
|                                |  INTELLISENSE       |
|   EDITOR                       |  - firma operandi   |
|   (ImGuiColorTextEdit,         |  - descrizione      |
|    ~70% larghezza,             |  - gestione risult. |
|    numeri rossi su errore)     |                     |
|                                |                     |
|                                |                     |
|                                |        [ ESEGUI ]   |
+--------------------------------+---------------------+
```

- Editor a sinistra (~70% larghezza), sidebar a destra (~30%), realizzati con due
  child window affiancate.
- Sidebar: in alto la documentazione/intellisense; il pulsante grande **ESEGUI**
  è ancorato in basso a destra all'interno della sidebar, sotto la documentazione.
- Premere **ESEGUI** imposta `state.currentScreen = SCREEN_EXECUTOR`.

## 5. Intellisense (modulo puro, testabile)

Nuovo modulo `src/intellisense/Intellisense.{h,cpp}`:

- `std::string wordAtColumn(const std::string& line, int column)`: restituisce la
  parola sotto/accanto al cursore. Funzione pura → TDD.
- `Suggestion lookup(const std::string& word)`: classifica la parola e ne
  restituisce i contenuti:
  - opcode esatto → firma + descrizione + gestione risultato del singolo opcode;
  - prefisso di opcode (es. "AD" → ADD, ADC) → lista dei mnemonici corrispondenti;
  - registro → nota del registro;
  - direttiva → nota della direttiva;
  - parola ignota → nessun suggerimento.
  Funzione pura → TDD.

In `IdeScreen`: ottenere riga e colonna del cursore con
`editor.GetCursorPosition()`, estrarre la riga corrente, ricavare la parola con
`wordAtColumn`, chiamare `lookup` e renderizzare il risultato nella sidebar.

`Suggestion` è una struttura semplice (tipo del match, eventuale lista di
mnemonici, firma, descrizione, gestione risultato) definita nel modulo.

## 6. Documentazione (modulo puro, testabile)

Nuovo modulo `src/docs/Documentation.{h,cpp}`:

- Tabella per tutti i ~54 opcode della tabella di `Tokens.cpp`: per ciascuno
  firma (es. `ADD dest, src`), descrizione in italiano, gestione del risultato in
  italiano.
- Note brevi in italiano per i registri (AX/BX/CX/DX, parti L/H, SI/DI/BP/SP,
  segmento) con dimensione e uso tipico.
- Note brevi in italiano per le direttive (`.data`, `.code`, `.stack`, `DB`, `DW`,
  `DUP`).
- API: `lookupOpcode`, `lookupRegister`, `lookupDirective`. Funzioni pure → TDD.
- Riusata sia dall'intellisense (sidebar) sia dalla tab Aiuto.

## 7. Schermata Esecutore (placeholder)

- Aggiungere il valore `SCREEN_EXECUTOR` all'enum `AppScreen`.
- Nuovo `src/ui/ExecutorScreen.{h,cpp}`: placeholder con testo
  "Schermata Esecutore — in arrivo" e un pulsante "Torna all'IDE" che riporta
  `state.currentScreen = SCREEN_IDE` (usabilità; la spec non lo vieta).
- `main.cpp`: renderizzare `ExecutorScreen` quando `currentScreen == SCREEN_EXECUTOR`.

## 8. Tab Aiuto (barra menu)

- La voce "Aiuto" del `MenuBar` commuta `state.showHelpWindow`.
- Nuovo `src/ui/HelpScreen.{h,cpp}`: finestra con la guida d'uso del programma
  (editor, errori in tempo reale, intellisense, esecuzione, menu File e
  scorciatoie) e la documentazione degli opcode (riusa `Documentation`).
- La finestra di aiuto viene renderizzata da `main.cpp` quando `showHelpWindow`.

## 9. Modifiche ad AppState

```cpp
enum AppScreen { SCREEN_WELCOME, SCREEN_IDE, SCREEN_EXECUTOR };

struct AppState {
    // campi esistenti...
    std::vector<ParseError> parseErrors;
    bool showHelpWindow;
    bool editorNeedsReload;
    bool editorNeedsParse;
};
```

`AppState.h` include `parser/ParseResult.h` per `ParseError`. Nessun tipo GUI.
`initAppState` inizializza `showHelpWindow = false`, `editorNeedsReload = false`,
`editorNeedsParse = true` e azzera `parseErrors`. L'istanza `TextEditor` vive in
`IdeScreen.cpp` (vedi §2), non in `AppState`.

## 10. Strategia di test (TDD)

Logica pura testabile nel target `tasm2_tests`:

- `Documentation`: `lookupOpcode`/`lookupRegister`/`lookupDirective` restituiscono i
  contenuti attesi per voci note e segnalano l'assenza per voci ignote.
- `Intellisense`:
  - `wordAtColumn` con cursore a inizio/centro/fine parola, su spazi, oltre i
    confini, riga vuota;
  - `lookup` con opcode esatto, prefisso multiplo, registro, direttiva, parola
    ignota.

Il parser è già coperto dai test di Task 2.

GUI (editor, sidebar, layout, pulsante ESEGUI, finestra Aiuto, schermata
Esecutore) non è unit-testabile: verifica manuale con build + avvio + osservazione
(verifica visiva a carico dell'utente).

## Fuori scope

- Logica di esecuzione/simulazione delle istruzioni: solo placeholder.
- Syntax highlighting personalizzato oltre al comportamento di default della
  libreria.
- Autocompletamento che inserisce testo nell'editor (la sidebar mostra solo
  suggerimenti informativi).

## File toccati / creati

- `external/ImGuiColorTextEdit/TextEditor.{h,cpp}` (vendorizzati + patch gutter).
- `CMakeLists.txt` (sorgente + include per `TASM2_IDE`).
- `src/app/AppState.{h,cpp}` (enum, campi, init).
- `src/filesystem/FileManager.cpp` (open/save via editor).
- `src/ui/IdeScreen.{h,cpp}` (riscrittura: layout, parsing, errori, sidebar, run).
- `src/ui/MenuBar.cpp` (toggle Aiuto).
- `src/ui/ExecutorScreen.{h,cpp}` (nuovo placeholder).
- `src/ui/HelpScreen.{h,cpp}` (nuovo).
- `src/docs/Documentation.{h,cpp}` (nuovo).
- `src/intellisense/Intellisense.{h,cpp}` (nuovo).
- `src/main.cpp` (routing Esecutore + finestra Aiuto).
- `tests/test_logic.cpp` (test Documentation + Intellisense).
