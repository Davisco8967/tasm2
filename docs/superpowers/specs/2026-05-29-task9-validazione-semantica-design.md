# Task 9 — Validazione semantica + rifiniture UI/build

Data: 2026-05-29

## Obiettivo

Fase di rifinitura e validazione semantica del simulatore Assembly 8086. Tre aree:

1. Controlli semantici nel parser (esistenza operandi, overflow per tipo).
2. Rifiniture UI/UX (pulsante ESEGUI, documentazione interna).
3. Configurazione eseguibile (console nascosta, icona applicazione).

## Vincoli di stile (tassativi)

- Codice diviso in `.cpp`/`.h` per scopo.
- Costrutti semplici, leggibilità prima dell'ottimizzazione.
- Condizioni e variabili per esteso e in chiaro.
- Vietato l'operatore ternario.
- Nessun commento nel codice.
- Identificatori in inglese, stringhe utente in italiano.

## Architettura esistente di riferimento

- Parser single-pass `Parser::parseSource(source)` → `ParseResult` con `stackLines`/`dataLines`/`codeLines`/`errors`.
- Errori: `ParseError { lineNumber, lineText, message, type }`, mostrati nell'IDE come numero di riga rosso (patch su `TextEditor.cpp`/`mErrorMarkers`).
- `DataSegment { name, type (TYPE_DB/DW/DD), initValue, kind, isArray, elements, isDup, dupCount, dupValue }`.
- `CodeSegment { opcode, operand1, operand2, op1Type, op2Type, isLabel, labelName, isComment, commentText }` — **non contiene numero di riga**.
- `Tokens::isRegister`, `Tokens::classifyOperand` (REGISTER/IMMEDIATE/INDEXED/MEMORY/NONE), `Tokens::classifyValue`.
- Esecutore: 6 handler di dispatch; flag CF/OF già calcolati; `MachineState.outputBuffer` per la console; `raiseRuntimeError` per gli errori a runtime.
- Build: CMake + MinGW (g++ MSYS2). Due target: `TASM2_IDE` (app) e `tasm2_tests` (logica pura, niente GUI).

## Decisioni di design (confermate)

- Overflow rilevato a parse-time = **errore bloccante** (riusa `ParseError`, riga rossa, blocca l'esecuzione).
- Range numerico per tipo = **signed + unsigned uniti**: DB `-128..255`, DW `-32768..65535`, DD `-2^31..2^32-1`.
- Overflow nelle operazioni matematiche a runtime = **messaggio in console** (oltre ai flag, nessun halt).

## 1. Validazione semantica (parser)

### 1.1 Nuovo modulo puro `src/parser/Semantics.{h,cpp}`

- Funzione `Semantics::validate(ParseResult &result)`: secondo pass dopo la costruzione di `dataLines`/`codeLines`, chiamato in fondo a `Parser::parseSource` (così IDE realtime ed ESEGUI ricevono gli errori automaticamente).
- Aggiunto a entrambi i target CMake (`TASM2_IDE` lo prende via glob; `tasm2_tests` esplicitamente).

### 1.2 Numero di riga per le istruzioni

- Aggiungere a `CodeSegment`: `int lineNumber` e `std::string sourceText`.
- Riempiti in `parseCodeLine` (riceve già `lineNumber` e `rawLine`).
- L'esecutore ignora i nuovi campi (nessun impatto funzionale).
- Verificare le costruzioni di `CodeSegment` nei test: usano assegnazione per campo, l'aggiunta è sicura.

### 1.3 Tabelle dei simboli

Costruite scorrendo il `ParseResult`:

- `variables` = insieme dei `name` di `dataLines` (case-insensitive, upper).
- `labels` = insieme dei `labelName` dei `codeLines` con `isLabel == true` (upper).

### 1.4 Regole di validazione operandi

Per ogni `CodeSegment` non-commento, per ciascun operando presente (`operand1`, `operand2`):

- `OPERAND_REGISTER` → valido.
- `OPERAND_IMMEDIATE` → valido (eventuale controllo overflow, vedi 2.2).
- `OPERAND_INDEXED` (contiene `[`): il simbolo prima della `[` (se presente) deve essere una variabile dichiarata; in caso contrario `ERR_UNDEFINED_SYMBOL`. I registri tra parentesi non sono validati in dettaglio (fuori scope).
- `OPERAND_MEMORY` (testo non riconosciuto):
  - Se l'opcode è un salto/CALL/LOOP (`OP_JMP`, `OP_JE`..`OP_JNS`, `OP_LOOP`, `OP_CALL`): l'operando deve essere un'**etichetta** dichiarata, altrimenti `ERR_UNDEFINED_LABEL`.
  - Altrimenti: rimuovere l'eventuale parte aritmetica (`VAR+n` / `VAR-n`) per ottenere la base; la base deve essere una variabile dichiarata **oppure** `@data`/`@code`/`@stack`, altrimenti `ERR_UNDEFINED_SYMBOL`.
- `OP_INT`: l'operando è immediate (numero di interrupt), nessun controllo simbolo.

Messaggi (italiano):
- `ERR_UNDEFINED_SYMBOL` → "Variabile o simbolo non dichiarato: NOME".
- `ERR_UNDEFINED_LABEL` → "Etichetta non definita: NOME".

### 1.5 Nuovi tipi di errore

Aggiungere a `ParseErrorType`: `ERR_UNDEFINED_SYMBOL`, `ERR_UNDEFINED_LABEL`, `ERR_OVERFLOW`.

## 2. Controllo overflow

### 2.1 Parse numerico a 64 bit con segno

- Helper in `Semantics` (o piccolo modulo numerico riusabile): parse di dec / hex (suffisso `H`) / bin (suffisso `B`) / carattere (`'A'`), gestione del segno iniziale `-`, ritorno `value` (64 bit con segno) + `ok`.
- Range per tipo:
  - DB: `-128 .. 255`.
  - DW: `-32768 .. 65535`.
  - DD: `-2147483648 .. 4294967295`.
- Un valore numerico fuori range per il tipo dichiarato → `ERR_OVERFLOW` con messaggio "Valore fuori range per TIPO: VALORE".

### 2.2 Overflow in `.data`

- In `parseDataLine` (riga già nota): controllare ogni valore numerico (`initValue` singolo, ogni elemento di `elements`, `dupValue`) rispetto a `DataType`. Le stringhe (`VALUE_STRING`) e `?` sono escluse.

### 2.3 Overflow in `.code` (assegnazione immediata)

- Nel pass `Semantics`: per istruzioni con operando2 immediate (es. `MOV`, `ADD`, `SUB`, `CMP`, `AND`, `OR`, `XOR`, `TEST`, `ADC`, `SBB`), determinare la dimensione del bersaglio (operando1):
  - registro a 8 bit (AL/AH/BL/...) → limite DB; registro a 16 bit (AX/BX/...) → limite DW.
  - variabile → limite del suo `DataType`.
- Valore immediato fuori dal limite del bersaglio → `ERR_OVERFLOW`.

### 2.4 Overflow runtime → console

- Negli handler aritmetici dell'esecutore (ADD/ADC/SUB/SBB/MUL/IMUL/INC/DEC/NEG): quando CF/OF indicano overflow del risultato, aggiungere una nota in `outputBuffer` (es. "Overflow: ..."). Nessun halt; i flag restano calcolati come oggi.

## 3. UI — pulsante ESEGUI

- In `IdeScreen.cpp`: il bottone "ESEGUI" deve occupare praticamente tutta la larghezza della sidebar. Impostare `buttonSize.x = sidebarAvailWidth` (larghezza disponibile della sidebar) e rimuovere l'offset `SetCursorPosX` che lo allineava a destra. Altezza invariata.

## 4. Documentazione interna (`HelpScreen.cpp`)

- Migliorare la formattazione visiva (intestazioni, spaziatura, leggibilità).
- Nuova sezione **Macro**: spiegazione di `NOME MACRO p1,p2 … ENDM`, parametri posizionali, sostituzione testuale, annidamento.
- Nuova sezione **Tipi di dato**: DB (8 bit), DW (16 bit), DD (32 bit), Array (elementi separati da virgola), DUP (`count DUP(valore)`), con esempi.
- Verifica visiva a carico dell'utente.

## 5. Build / OS

### 5.1 Console nascosta

- `set_target_properties(TASM2_IDE PROPERTIES WIN32_EXECUTABLE TRUE)`. Su MinGW corrisponde a `-mwindows` e nasconde la console; `main()` resta valido (la CRT MinGW fornisce l'entry GUI). Applicato solo su Windows; innocuo altrove.

### 5.2 Icona applicazione

- Nuovo file `resources/app.rc` con una direttiva icona che punta a `LogoRIDOTTO-2.ico` (path risolvibile da windres).
- `enable_language(RC)` e aggiunta del `.rc` ai sorgenti dell'eseguibile, il tutto dentro `if(WIN32)`.
- Mantiene il progetto compilabile su piattaforme non-Windows (blocco saltato).

## Strategia di test (TDD)

Logica pura testabile in `tests/test_logic.cpp`:

- Parse numerico con segno: dec/hex/bin/char, valori limite e fuori range.
- `Semantics::validate`:
  - Variabile non dichiarata in operando dati → `ERR_UNDEFINED_SYMBOL`.
  - Etichetta non definita in salto → `ERR_UNDEFINED_LABEL`.
  - Variabile/etichetta dichiarate → nessun errore.
  - `@data`/`@code`/`@stack` → validi.
  - Overflow DB/DW/DD in `.data` (valore valido e valore fuori range).
  - Overflow `MOV AL, 300` (immediate vs registro 8 bit); `MOV AX, 70000` (16 bit).
  - Forme indicizzate con base variabile valida/non valida.

GUI e build (bottone ESEGUI, documentazione, console nascosta, icona) = verifica manuale dell'utente (non headless).

## Confini fuori scope

- Indirizzamento segment:offset reale (segmenti restano inerti).
- Valutazione di `EQU`/costanti.
- Validazione dettagliata delle combinazioni di registri indice.
- Memoria flat 64KB e viewer byte-per-byte.

## Piano di commit

Un commit unico per il Task 9, messaggio in italiano stile `feat:`, dopo build pulita + test verdi.
