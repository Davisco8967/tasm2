# Task 5 — UI Schermata Esecutore, Controlli e Impostazioni

Data: 2026-05-27

## Obiettivo

Sostituire il placeholder della Schermata Esecutore con una UI completa che
collega il motore di Task 4 (`Executor` + `ExecutionContext` + history) ai
controlli di riproduzione e alla visualizzazione dello stato macchina. Aggiungere
nella barra dei menu due impostazioni con effetto immediato: codifica di
visualizzazione dei valori e velocità di riproduzione automatica.

Questo Task **cabla per la prima volta il parser e il motore all'IDE**: finora il
pulsante ESEGUI cambiava solo schermata senza costruire alcun `ExecutionContext`.

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe e messaggi in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

## Punto di partenza

- `ExecutorScreen::render(AppState&)` è un placeholder (testo + pulsante "Torna
  all'IDE").
- `IdeScreen` pulsante ESEGUI: salva il testo in `state.content` e imposta
  `state.currentScreen = SCREEN_EXECUTOR`. Non costruisce nulla.
- Motore disponibile (Task 4), namespace `Executor`:
  `init(ctx, parseResult)`, `step(ctx)`, `stepBack(ctx)`, `reset(ctx)`,
  `current(ctx)`. `ExecutionContext { vector<CodeSegment> code; map<string,int>
  labels; vector<MachineState> history; }`.
- `MachineState` contiene registri (ax/bx/cx/dx/si/di/bp/sp/ip), nove flag,
  `variables`, `stack` (vector<uint8_t>), `outputBuffer`, `halted`,
  `currentInstruction`. `currentInstruction` (== `ip`) è l'indice in `code` della
  prossima riga da eseguire: **è la riga da evidenziare**.
- `MenuBar` ha il menu "Impostazioni" vuoto.
- `Shortcuts::handle(AppState&)` è chiamato ogni frame e gestisce le scorciatoie
  globali.

## Scelta architetturale: stato in `AppState`

`ExecutionContext` e le impostazioni vivono in `AppState`, unica fonte di verità
già passata per riferimento a menu, schermate e shortcut. Questo permette sia ai
pulsanti della schermata sia alla gestione delle frecce in `Shortcuts.cpp` di
guidare lo stepping in modo uniforme. Le impostazioni devono comunque stare in
`AppState` perché è `MenuBar` a modificarle e `ExecutorScreen` a leggerle.

Alternative scartate: `ExecutionContext` come `static` di file in
`ExecutorScreen.cpp` (le frecce in `Shortcuts.cpp` non lo raggiungerebbero
pulito); modulo `ExecutorController` dedicato (separazione più netta ma più
plumbing e diverge dallo stile attuale a `AppState&`).

## 1. Nuovi campi in `AppState`

```cpp
enum ValueEncoding {
    ENC_HEX,
    ENC_DEC,
    ENC_BIN,
    ENC_TEXT
};
```

Campi aggiunti a `struct AppState`:
- `ExecutionContext execCtx;`
- `ValueEncoding encoding;` (init `ENC_HEX`)
- `float autoPlaySpeed;` (init `2.0f`, istruzioni al secondo)
- `bool isPlaying;` (init `false`)
- `float playAccumulator;` (init `0.0f`)
- `bool executorNeedsInit;` (init `false`)

`initAppState` inizializza i nuovi campi. `AppState.h` includerà `ValueFormat.h`
(che definisce `ValueEncoding`) e `executor/Executor.h` (per `ExecutionContext`).

## 2. Cablaggio ESEGUI → motore

In `IdeScreen` ESEGUI: oltre a salvare `state.content`, eseguire
`Parser::parseSource` sul testo corrente, salvare `codeLines/dataLines/stackLines/
parseErrors` in `AppState`, impostare `state.executorNeedsInit = true` e
`state.currentScreen = SCREEN_EXECUTOR`. (Il parse già avviene in `runParse`; qui
si garantisce un parse fresco al momento dell'esecuzione.)

All'ingresso di `ExecutorScreen::render`, se `executorNeedsInit`:
- se `state.parseErrors` non è vuoto → **non** inizializzare il motore, alzare un
  flag interno di "schermata errori".
- altrimenti costruire un `ParseResult` dai campi di `AppState` e chiamare
  `Executor::init(state.execCtx, parseResult)` una sola volta.
- in entrambi i casi azzerare `executorNeedsInit`, `isPlaying`, `playAccumulator`.

## 3. Modulo `ui/ValueFormat` (puro, testabile)

Funzioni di formattazione pure, **senza alcuna dipendenza da ImGui**, così
compilano nel target `tasm2_tests`.

```cpp
std::string formatWord(uint16_t value, ValueEncoding encoding);
std::string formatByte(uint8_t value, ValueEncoding encoding);
std::string formatRegisterWord(uint16_t value, ValueEncoding encoding);
std::string formatRegisterByte(uint8_t value, ValueEncoding encoding);
```

Regole:
- `ENC_HEX`: `formatWord` → `"%04X" + "h"` (es. `1234h`); `formatByte` → `"%02Xh"`.
- `ENC_DEC`: valore decimale senza segno (es. `4660`).
- `ENC_BIN`: binario a larghezza fissa (16 bit per word, 8 per byte), suffisso
  `b` (es. `0001001000110100b`).
- `ENC_TEXT`: solo per **stack e variabili** (`formatByte`/`formatWord`); un byte
  diventa il suo carattere ASCII se stampabile (0x20–0x7E), altrimenti `.`; una
  word diventa i suoi due byte come due caratteri in **ordine di memoria**: prima
  il byte basso (`value & 0xFF`), poi il byte alto (`value >> 8`).
- `formatRegisterWord`/`formatRegisterByte`: come le `format*` per HEX/DEC/BIN, ma
  con `ENC_TEXT` ricadono su HEX (i registri/puntatori non sono stringhe).

Flag sempre mostrati come `0`/`1`, indipendenti dalla codifica.

## 4. Layout schermata (finestra a tutto viewport, come l'IDE)

Finestra unica `ImGuiWindowFlags_NoDecoration | NoMove | NoBringToFrontOnFocus`,
posizionata su `WorkPos/WorkSize`. Tre regioni:

- **Pannello destro** (~40% larghezza): lista istruzioni.
- **Pannello sinistro** (~60% larghezza): stato macchina.
- **Barra inferiore** a tutta larghezza: controlli di riproduzione.

Se `parseErrors` non è vuoto al momento dell'init, la finestra mostra invece la
lista degli errori (riga + messaggio) e un pulsante "Torna all'IDE"; nessun
motore, nessun controllo.

### 4a. Pannello destro — lista istruzioni

Child scrollabile che itera `state.execCtx.code`. Per ogni `CodeSegment`:
- riga commento (`isComment`) o solo-label → testo attenuato (colore grigio).
- riga eseguibile → testo normale, ricostruito da `opcode` + `operand1/operand2`
  (mnemonico leggibile).
- la riga con indice `== current(ctx).currentInstruction` ha sfondo evidenziato
  (riga colorata, es. `ImGui::Selectable` con flag selezionato o un rettangolo di
  background). Auto-scroll per tenerla visibile durante lo stepping.

### 4b. Pannello sinistro — stato macchina

Quattro blocchi separati da `Separator`/intestazioni:

1. **Registri principali** AX/BX/CX/DX: per ciascuno mostrare la parte H, la parte
   L e il valore a 16 bit. Esempio tabella a 3 colonne: `AX | AH=.. AL=.. | =....`.
   Formattazione via `formatRegisterByte` (H/L) e `formatRegisterWord` (16 bit).
2. **Stack visivo "a pila"**: vedi §5.
3. **Flag**: C, Z, S, O, P, A, T, I, D ciascuno con valore `0/1` (Carry, Zero,
   Sign, Overflow, Parity, Auxiliary, Trap, Interrupt, Direction).
4. **Puntatori**: IP, SP, SI, DI, BP via `formatRegisterWord`.

(Opzionale, fuori scope minimo: `outputBuffer`. Non richiesto da Task 5; se c'è
spazio si può mostrare in fondo al pannello, ma non è obbligatorio.)

## 5. Stack visivo

`stack` è `vector<uint8_t>`; `sp` parte da `stack.size()` (cima vuota) e le `PUSH`
sono word (SP decrementa di 2). La porzione usata è `[sp, stack.size())`.

Visualizzazione **a celle word (16 bit), cima dello stack in alto**:
- iterare per word dall'offset `sp` verso `stack.size()` (dal basso indirizzo al
  più alto), stampando ogni cella in ordine così che la **cima (SP) sia la prima
  riga in alto**.
- ogni riga mostra l'offset e il valore word formattato con `formatWord`
  (codifica corrente; `ENC_TEXT` → due caratteri ASCII).
- la riga corrispondente a SP è marcata (etichetta `SP →` o evidenziazione).
- mostrare qualche cella vuota sotto la cima per rendere il "fondo" non è
  necessario; basta la porzione usata più l'indicatore di SP. Se lo stack è vuoto
  (`sp == stack.size()`), mostrare un messaggio "stack vuoto".

## 6. Barra inferiore — controlli

Pulsanti in riga:
- **Riproduci / Pausa** (toggle su `isPlaying`): etichetta "Riproduci" quando
  fermo, "Pausa" quando in riproduzione.
- **Step Avanti** (`Executor::step`).
- **Step Indietro** (`Executor::stepBack`).
- **Vai all'Inizio** (`Executor::reset`).
- **Vai alla Fine**: chiama `step` in loop finché ritorna `false` / `halted`
  (con un limite di sicurezza di iterazioni per evitare loop infiniti).

Stati disabilitati:
- Step Indietro e Vai all'Inizio disabilitati quando `history.size() <= 1`.
- Riproduci, Step Avanti e Vai alla Fine disabilitati quando `current(ctx).halted`.
- Avviare la riproduzione mette `isPlaying = true`; raggiunto `halted`,
  `isPlaying` torna `false` automaticamente.

Includere anche un pulsante "Torna all'IDE".

## 7. Riproduzione automatica (timing)

Dentro `ExecutorScreen::render`, quando `isPlaying` e non `halted`:
- `state.playAccumulator += ImGui::GetIO().DeltaTime;`
- `float interval = 1.0f / state.autoPlaySpeed;`
- `while (state.playAccumulator >= interval && !current(ctx).halted) { step;
  state.playAccumulator -= interval; }`
- al raggiungimento di `halted`, `isPlaying = false` e azzerare l'accumulatore.

Uno step manuale (pulsante o freccia) azzera `playAccumulator` per evitare scatti.

## 8. Tastiera (`Shortcuts.cpp`)

Solo quando `state.currentScreen == SCREEN_EXECUTOR` e non si sta scrivendo in un
campo di testo:
- Freccia Destra → `step`.
- Freccia Sinistra → `stepBack`.
- Barra spaziatrice → toggle `isPlaying`.

Rispettare gli stessi stati disabilitati della barra (niente step oltre `halted`,
niente stepBack sotto `history[0]`).

## 9. Impostazioni (`MenuBar.cpp`)

Menu "Impostazioni" con controlli **inline nel dropdown**, effetto immediato:
- **Codifica**: quattro `MenuItem`/`RadioButton` mutuamente esclusivi —
  Esadecimale (`ENC_HEX`), Decimale (`ENC_DEC`), Binario (`ENC_BIN`), Testo
  (`ENC_TEXT`). Scrivono `state.encoding`.
- **Velocità (istruzioni/secondo)**: `ImGui::InputFloat` su `state.autoPlaySpeed`
  con **step dinamico** calcolato ogni frame: se `value < 1.0f` step `0.1f`,
  altrimenti `1.0f`. Clamp finale in `[0.1f, 20.0f]`.

## 10. Strategia di test (TDD)

Unit test puri nel target `tasm2_tests` (asserzioni `<cassert>`, niente GUI):
- `ValueFormat::formatWord` / `formatByte` per HEX, DEC, BIN (larghezza e suffissi
  corretti, es. `0x1234 → "1234h"`, `10 → "10"`, byte `0x0A → "00001010b"`).
- `ENC_TEXT`: byte stampabile → carattere; non stampabile → `.`; word → due
  caratteri nell'ordine atteso.
- `formatRegisterWord`/`formatRegisterByte` con `ENC_TEXT` → ricaduta su HEX.
- Logica di timing della riproduzione automatica come funzione pura testabile:
  dato `accumulator`, `deltaTime`, `speed`, calcolare quanti step eseguire (es.
  helper `int autoPlayStepCount(float& accumulator, float deltaTime, float speed)`
  che decrementa l'accumulatore). Verificare: 1 IPS + 1.0s → 1 step; 2 IPS + 1.0s
  → 2 step; accumulo sotto soglia → 0 step e accumulatore conservato.

La UI ImGui (rendering, evidenziazione, layout) **non** è unit-testata: verifica
manuale eseguendo l'app.

## Componenti / file

- `src/app/AppState.h` / `.cpp` — nuovi campi (`execCtx`, `encoding`,
  `autoPlaySpeed`, `isPlaying`, `playAccumulator`, `executorNeedsInit`), enum
  `ValueEncoding` via include, init (MODIFICA).
- `src/ui/ValueFormat.h` / `.cpp` — enum `ValueEncoding` + funzioni di formato +
  `autoPlayStepCount` (NUOVO, no ImGui).
- `src/ui/ExecutorScreen.cpp` — riscrittura completa: init on-entry, layout
  tre-regioni, evidenziazione, stack visivo, controlli, timing (MODIFICA).
- `src/ui/IdeScreen.cpp` — ESEGUI esegue parse fresco e imposta `executorNeedsInit`
  (MODIFICA).
- `src/ui/MenuBar.cpp` — controlli "Impostazioni" inline (MODIFICA).
- `src/ui/Shortcuts.cpp` — frecce/spazio sulla schermata esecutore (MODIFICA).
- `CMakeLists.txt` — `src/*.cpp` entra nell'app via `GLOB_RECURSE`; aggiungere
  `src/ui/ValueFormat.cpp` esplicitamente al target `tasm2_tests` (MODIFICA).
- `tests/test_logic.cpp` — test di `ValueFormat` e `autoPlayStepCount` (MODIFICA).

## Fuori scope

- Gestione dell'input interattivo `INT 21h` (waitingForInput) dalla UI: il motore
  lo supporta ma la casella di input runtime non è richiesta da Task 5; se la
  riproduzione incontra `waitingForInput` lo step semplicemente non avanza.
- Persistenza delle impostazioni su disco tra sessioni.
- Disassemblaggio fedele/colorazione sintattica della lista istruzioni (basta una
  ricostruzione leggibile del mnemonico).
- Memoria flat 64KB, viewer di memoria byte-per-byte completo.
