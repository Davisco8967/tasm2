# Task 6 — Direttive, Macro, Registri di Segmento e Input da Tastiera

Data: 2026-05-27

## Obiettivo

Espandere parser ed emulatore per avvicinarsi all'Assembly 8086 reale su quattro
fronti indipendenti ma correlati:

1. **Direttive**: caricare un file `.asm` standard senza falsi errori di sintassi,
   ignorando/gestendo le direttive standard (quelle che iniziano con `.`,
   `END`, `ASSUME`, `PROC`/`ENDP`, `@data`, ecc.).
2. **Macro**: riconoscere `NOME MACRO ... ENDM` con parametri posizionali ed
   espandere (srotolare) le chiamate nel codice.
3. **Registri di segmento**: aggiungere CS/DS/ES/SS allo stato macchina.
4. **Input da tastiera**: completare l'I/O interattivo (servizi DOS di lettura
   carattere) con blocco dell'esecuzione automatica finché l'utente non fornisce
   l'input.

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe e messaggi in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

## Punto di partenza

- `Parser::parseSource(source)` divide in righe, riconosce le sezioni `.stack`/
  `.data`/`.code` (e `.model` → nessuna sezione), parsa dati e codice, e produce
  `ParseResult { stackLines, dataLines, codeLines, errors }`. Oggi: ogni
  dot-directive non nota → `ERR_UNKNOWN_SECTION`; ogni mnemonico non noto →
  `ERR_UNKNOWN_OPCODE`; riga fuori sezione → errore.
- `Tokens::isRegister` **include già** CS/DS/ES/SS, quindi `mov ds, ax` è già
  classificato register↔register. Ma `Registers::read16`/`write16` **non** li
  gestiscono e `MachineState` **non** ha i campi → `write16("DS")` è un no-op.
- `Tokens::classifyOperand("@data")` → `OPERAND_MEMORY` (non registro, niente
  `[`, non inizia con apice o cifra). Oggi `readOperand` su `@data` cerca una
  variabile, fallisce e ritorna 0.
- Motore `executeInterrupt` (INT 21h) già implementa: `4Ch`/`INT 20h` (termina),
  `02h` (stampa char), `09h` (stampa stringa `$`), `01h` (legge char con echo),
  `0Ah` (input riga bufferizzato). Quando il buffer input è esaurito imposta
  `state.waitingForInput = true`. `Executor::step` con `waitingForInput`
  **non avanza** `currentInstruction` né accoda un nuovo stato: marca
  `history.back().waitingForInput = true` e ritorna `false`; alla `step`
  successiva, se `inputBuffer` è stato riempito, l'istruzione viene riprovata.
- Schermata esecutore (Task 5): pannello sinistro (registri/stack/flag/puntatori),
  destro (lista istruzioni), barra controlli, auto-play. **Non mostra
  `outputBuffer`** e non ha casella di input.

## Decisioni di scope

- **Macro**: parametri posizionali, sostituzione **testuale** whole-word
  case-insensitive. Espansione in un **pre-pass del parser** (executor e UI
  invariati). Espansione iterativa con limite di profondità per macro che
  chiamano macro.
- **Direttive**: **whitelist** di direttive standard ignorate; righe davvero
  ignote restano errori (l'IDE resta utile). `EQU`/`=` ignorate ma **non
  valutate** (limite documentato).
- **Segmenti**: livello **funzionale-pragmatico**. CS/DS/ES/SS sono registri veri
  (mov/push/pop), `@data`/`@code`/`@stack` risolti a valori sintetici, mostrati in
  UI. **Nessuna memoria flat 64KB**: l'indirizzamento resta basato sugli offset
  sintetici, i segmenti non alterano la risoluzione di variabili/stack (limite
  documentato).
- **Input**: aggiungo i servizi DOS `08h` e `07h` (lettura char **senza echo**)
  accanto a 01h/0Ah; UI con pannello console (output) e casella input; auto-play
  bloccato su `waitingForInput`.

---

## 1. Macro — `src/parser/Macros.{h,cpp}` (puro, testabile)

### Strutture e API

```cpp
struct SourceLine {
    std::string text;
    int originalLineNumber;
};

struct MacroError {
    int lineNumber;
    std::string message;
};

namespace Macros {
    std::vector<SourceLine> expand(const std::vector<SourceLine>& input,
                                   std::vector<MacroError>& errors);
}
```

### Algoritmo

1. **Raccolta definizioni.** Scansione delle righe (testo già senza commenti e
   trimmato per il riconoscimento). Una riga la cui **seconda** parola (toUpper) è
   `MACRO` apre una definizione: prima parola = nome (toUpper come chiave), resto
   dopo `MACRO` = lista parametri separati da virgola (trimmati). Le righe
   successive fino a `ENDM` (toUpper) formano il corpo (testo originale). Le righe
   di definizione (header, corpo, `ENDM`) **non** finiscono nell'output.
   - `ENDM` senza una `MACRO` aperta → `MacroError` "ENDM senza MACRO".
   - Fine input con una `MACRO` ancora aperta → `MacroError` "MACRO non chiusa".
2. **Espansione chiamate.** Per ogni riga non-definizione, si guarda la prima
   parola (toUpper). Se è il nome di una macro nota → è una chiamata:
   - argomenti = `splitByComma` del resto della riga (trimmati).
   - per ogni riga del corpo, sostituzione **token-aware**: la riga viene
     scomposta in token identificatore (sequenze di lettere/cifre/`_`/`@`) e
     separatori; ogni token che, in `toUpper`, eguaglia un nome di parametro viene
     rimpiazzato dall'argomento corrispondente per **posizione**. Parametri senza
     argomento corrispondente → sostituiti con stringa vuota.
   - le righe espanse ereditano `originalLineNumber` **della chiamata**.
   - se la chiamata ha una label davanti (`etichetta: NOME ...`), la label viene
     mantenuta sulla prima riga espansa.
3. **Macro che chiamano macro.** L'espansione viene ripetuta sulle righe prodotte
   finché non restano chiamate, con un limite di profondità (`MAX_EXPANSION = 50`).
   Superato il limite → `MacroError` "Espansione macro troppo profonda
   (ricorsione?)" e si interrompe l'espansione di quel ramo.

### Integrazione nel parser

`Parser::parseSource`:
- costruisce `std::vector<SourceLine>` dalle righe (numero = indice+1);
- chiama `Macros::expand`; ogni `MacroError` diventa un `ParseError` con
  `type = ERR_MACRO`;
- prosegue il parsing normale sulle righe espanse, usando `originalLineNumber`
  per il numero di riga degli errori (così i marker nell'editor restano su righe
  reali).

La lista istruzioni dell'esecutore mostrerà il corpo **srotolato** (i
`CodeSegment` derivano dalle righe espanse): comportamento voluto.

### Nuovo tipo di errore

In `ParseResult.h`, `enum ParseErrorType` aggiunge `ERR_MACRO`.

### Esempio

```asm
print MACRO testo
    mov dx, offset testo
    mov ah, 09h
    int 21h
ENDM
.data
    msg db "Ciao$"
.code
    print msg
    mov ah, 4Ch
    int 21h
```

`print msg` espande a tre righe con `testo`→`msg`.

---

## 2. Direttive — modifica `Parser.cpp`

### Whitelist (case-insensitive)

- **Dot-directive** ignorate: `.MODEL` (già: sezione nessuna), `.386`, `.386P`,
  `.486`, `.486P`, `.586`, `.586P`, `.8086`, `.186`, `.286`, `.287`, `.387`,
  `.STARTUP`, `.EXIT`, `.CONST`, `.DATA?`, `.FARDATA`, `.FARDATA?`, `.LIST`,
  `.NOLIST`, `.RADIX`, `.SEQ`, `.ALPHA`.
- **Primo token** ignorato: `END`, `ASSUME`, `ORG`, `PUBLIC`, `EXTRN`, `EXTERN`,
  `INCLUDE`, `INCLUDELIB`, `TITLE`, `SUBTITLE`, `NAME`, `PAGE`, `GROUP`, `EVEN`,
  `ALIGN`, `COMMENT`.
- **Secondo token** ignorato (forma `simbolo DIRETTIVA ...`): `PROC`, `ENDP`,
  `SEGMENT`, `ENDS`, `EQU`, `=`, `LABEL`, `STRUC`, `RECORD`.

### Comportamento

Helper `isIgnorableDirective(const std::string& lineWithoutComment)` che ritorna
`true` se la riga matcha la whitelist (controllando primo e secondo token in
maiuscolo). Modifiche al flusso di `parseSource`:
- Ramo dot-directive: se non è una sezione nota (`.STACK`/`.DATA`/`.CODE`) ma è
  nella whitelist dot → ignora (nessun errore). Se non è né sezione né whitelist
  → resta `ERR_UNKNOWN_SECTION`.
- Prima di `parseCodeLine`/del ramo "fuori sezione": se la riga è
  `isIgnorableDirective` → ignora (nessun `CodeSegment`, nessun errore). Questo
  vale **anche fuori da una sezione** (es. `nome PROC` prima di `.code`).

### Limiti documentati

`EQU`/`=` vengono ignorate ma non valutate: codice che usa una costante definita
con `EQU` produrrà comunque "Istruzione sconosciuta"/operando non risolto. La
definizione completa di segmenti con `SEGMENT`/`ENDS` (stile classico) è ignorata,
non interpretata come sezione: i programmi devono usare le direttive semplificate
`.data`/`.code`/`.stack`.

---

## 3. Registri di segmento CS/DS/ES/SS

- `MachineState` (in `MachineState.h`): aggiungere `uint16_t cs; uint16_t ds;
  uint16_t es; uint16_t ss;`.
- `Registers`:
  - `is16BitRegister`: aggiungere CS/DS/ES/SS.
  - `read16`/`write16`: aggiungere i quattro casi.
- `Executor::initMachineState`: valori sintetici distinti —
  `cs = 0x1000`, `ds = 0x2000`, `es = 0x2000`, `ss = 0x3000`.
- `Operands::readOperand`: prima della logica esistente, se l'operando (trim,
  toUpper) inizia con `@`: `@DATA` → `state.ds`; `@CODE` → `state.cs`; `@STACK` →
  `state.ss`; altri `@...` → 0. Così `mov ax, @data` carica il valore di DS e il
  successivo `mov ds, ax` lo copia (no-op semantico ma corretto come registri).
- `push ds` / `pop ds` funzionano già tramite il percorso registro di
  `PUSH`/`POP` una volta che `Registers` conosce i segmenti.
- UI esecutore (`ExecutorScreen`): nuovo blocco "Segmenti" (CS, DS, ES, SS) nel
  pannello sinistro, formattati con `ValueFormat::formatRegisterWord`.

### Limite documentato

I segmenti **non** partecipano al calcolo degli indirizzi: il modello di memoria
resta a offset sintetici (Task 4). DS/ES non cambiano come si risolvono le
variabili; SS:SP resta lo stack a byte esistente. I segmenti sono registri reali
(leggibili/scrivibili/visualizzati) ma inerti sull'indirizzamento.

---

## 4. Input da tastiera

### Motore — `executeInterrupt` (INT 21h)

Aggiungere due servizi accanto a quelli esistenti, modellati su `01h` ma **senza
echo** (nessun `outputBuffer.push_back`):
- `AH = 08h`: lettura carattere senza echo. Se `inputPosition < inputBuffer.size()`
  → `AL = inputBuffer[inputPosition]`, avanza `inputPosition`. Altrimenti
  `waitingForInput = true`.
- `AH = 07h`: identico a `08h` (senza echo, senza controllo break).

`01h` e `0Ah` restano invariati. Il meccanismo `waitingForInput` di `step` è già
quello giusto e non va modificato.

### UI esecutore — `ExecutorScreen`

- **Pannello console**: mostrare `current().outputBuffer` (testo dell'output del
  programma), in fondo al pannello sinistro o in una regione dedicata. Necessario
  per vedere i prompt prima dell'input.
- **Casella input**: quando `current().waitingForInput == true`, mostrare un campo
  `ImGui::InputText` con focus e un pulsante "Invia" (e invio da tastiera). Alla
  conferma:
  - appendere il testo digitato a `state.execCtx.history.back().inputBuffer`;
  - per l'input riga (`0Ah`) aggiungere `\n` in coda;
  - impostare `state.execCtx.history.back().waitingForInput = false`;
  - chiamare `Executor::step(state.execCtx)` per consumare subito l'input;
  - svuotare il buffer del campo di testo.
  Per i servizi a singolo carattere, viene consumato un carattere per step; gli
  altri restano nel buffer (type-ahead), comportamento realistico.
- **Auto-play**: in `advanceAutoPlay`, se `current().waitingForInput` →
  `isPlaying = false` e nessuno step (oltre al fatto che `step` ritorna comunque
  `false` senza avanzare). I controlli Step/Play vanno disabilitati quando
  `waitingForInput` (resta abilitato solo l'invio dell'input, Step Indietro e
  Torna all'IDE).

### Nota sulla history

Riempire `history.back().inputBuffer` modifica in place lo snapshot corrente. Un
eventuale `stepBack` successivo all'invio può perdere il testo digitato: limite
accettato per lo scopo didattico.

---

## 5. Strategia di test (TDD)

Unit test puri nel target `tasm2_tests` (`<cassert>`, niente GUI):

- **`Macros::expand`**:
  - macro senza parametri: una chiamata srotola il corpo identico;
  - macro con parametri: sostituzione posizionale corretta, whole-word
    (non sostituisce dentro altri identificatori), case-insensitive;
  - chiamate multiple della stessa macro;
  - macro che chiama un'altra macro (espansione iterativa);
  - `ENDM` senza `MACRO` → errore; `MACRO` non chiusa → errore;
  - le righe espanse riportano `originalLineNumber` della chiamata.
- **Parser (direttive)**: un programma con `.model small`, `.386`, `ASSUME`,
  `nome PROC`/`ENDP`, `END main`, `mov ax,@data` → **zero** `ParseError`; una
  dot-directive inventata (`.pippo`) o un mnemonico ignoto → errore presente.
- **`Registers`**: `write16`/`read16` per CS/DS/ES/SS; `is16BitRegister` li
  riconosce.
- **Executor**:
  - `mov ax, @data` poi `mov ds, ax` → `ds == 0x2000` (valore sintetico iniziale
    di DS) e `ax == 0x2000`;
  - `push ds` poi `pop bx` → `bx == ds`;
  - `INT 21h` `AH=08h` con `inputBuffer` preimpostato → `AL` = carattere, nessun
    echo in `outputBuffer`; con buffer vuoto → `waitingForInput == true` e
    `currentInstruction` invariato.

UI (pannello console, casella input, blocco auto-play, blocco Step su
`waitingForInput`, blocco "Segmenti"): **verifica manuale** lanciando l'app.

## Componenti / file

- `src/parser/Macros.{h,cpp}` — espansione macro (NUOVO, no ImGui).
- `src/parser/ParseResult.h` — `ERR_MACRO` (MODIFICA).
- `src/parser/Parser.cpp` — chiamata a `Macros::expand`, whitelist direttive,
  numerazione errori su `originalLineNumber` (MODIFICA).
- `src/executor/MachineState.h` — campi `cs/ds/es/ss` (MODIFICA).
- `src/executor/Registers.cpp` — CS/DS/ES/SS in `is16BitRegister`/`read16`/
  `write16` (MODIFICA).
- `src/executor/Operands.cpp` — risoluzione `@data`/`@code`/`@stack` in
  `readOperand` (MODIFICA).
- `src/executor/Executor.cpp` — init segmenti, servizi INT `08h`/`07h` (MODIFICA).
- `src/ui/ExecutorScreen.cpp` — blocco "Segmenti", pannello console output,
  casella input, blocco auto-play/Step su `waitingForInput` (MODIFICA).
- `CMakeLists.txt` — aggiungere `src/parser/Macros.cpp` al target `tasm2_tests`
  (l'app lo prende via `GLOB_RECURSE`) (MODIFICA).
- `tests/test_logic.cpp` — test di cui sopra (MODIFICA).

## Fuori scope

- Memoria flat 64KB e indirizzamento segment:offset reale (i segmenti restano
  inerti sull'indirizzamento). Eventuale Task dedicato futuro.
- Valutazione di `EQU`/`=` e costanti simboliche.
- Definizione classica di segmenti con `SEGMENT`/`ENDS` come sezioni reali.
- Macro avanzate: direttive `LOCAL`, `REPT`/`IRP`, operatori `&`/`%`/`<>`,
  etichette locali auto-generate. Solo parametri posizionali con sostituzione
  testuale.
- Servizi INT diversi da quelli elencati.
