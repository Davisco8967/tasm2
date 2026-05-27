# Task 7 — Restyling Esecutore: tabelle registri, stack e visualizzatore variabili

Data: 2026-05-28

## Obiettivo

Riorganizzare la UI della schermata Esecutore (creata in Task 5) per renderla
più leggibile e didattica:

1. Registri principali (AX/BX/CX/DX) in una tabella dedicata a 4 righe, con una
   impostazione che permette di visualizzarli interi (16-bit) oppure suddivisi
   nelle parti High e Low (XH/XL).
2. Tabelle separate e ordinate per Puntatori (IP, SP, BP, SI, DI), Segmenti
   (CS, DS, ES, SS) e Flag.
3. Visualizzatore Stack dinamico con scrollbar verticale, diviso in righe che si
   riempiono/svuotano in tempo reale al variare di PUSH/POP.
4. Visualizzatore Variabili `.data`: per ogni variabile nome, tipo e valore
   attuale; gli array mostrano tutti i loro elementi.

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe e messaggi in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

## Punto di partenza

- `ExecutorScreen.cpp` (~600 righe) contiene già: `opcodeMnemonic`,
  `instructionText`, `renderRegisterRow`, `renderState` (registri/stack/flag/
  puntatori/segmenti tutti come testo in un unico pannello sinistro al 60%),
  `renderCode`, `renderControls`, `renderConsole`, `advanceAutoPlay`, `render`.
- Layout attuale: pannello sinistro stato (60%) + pannello destro codice (40%),
  console in basso (130px), barra controlli in fondo.
- `MachineState`: `ax/bx/cx/dx`, `si/di/bp/sp/ip`, `cs/ds/es/ss`, nove flag,
  `std::vector<Variable> variables`, `std::vector<uint8_t> stack`.
- `Variable { std::string name; int offset; DataType type;
  std::vector<uint8_t> bytes; }`.
- `DataType { TYPE_DB, TYPE_DW, TYPE_DD }`.
- `ValueFormat` (modulo puro, no ImGui, già nel target `tasm2_tests`):
  `formatByte`, `formatWord`, `formatRegisterByte`, `formatRegisterWord`,
  `autoPlayStepCount`.
- `MenuBar.cpp` menu "Impostazioni": radio codifica + `InputFloat` velocità.
- `AppState`: contiene `encoding`, `autoPlaySpeed`, `isPlaying`, ecc.

## Scelta architetturale: modulo `ExecutorPanels` + helper puro `DataView`

`ExecutorScreen.cpp` è già grande. Si estrae il rendering dei singoli pannelli
in un nuovo modulo `ui/ExecutorPanels.{h,cpp}` (dipende da ImGui).
`ExecutorScreen.cpp` resta orchestratore: init on-entry, layout, controlli,
console, timing.

La logica pura riutilizzabile e testabile (decomposizione di una `Variable` in
elementi formattati, nome del tipo, larghezza in byte) va in un nuovo modulo
**senza ImGui** `ui/DataView.{h,cpp}`, aggiunto al target `tasm2_tests`. La
formattazione a 32 bit (`formatDword`) si aggiunge a `ValueFormat`.

Alternative scartate: tutto dentro `ExecutorScreen.cpp` (file ancora più
ingestibile); un file per pannello (troppi micro-file per il guadagno).

## 1. Impostazione split registri principali

Nuovo campo in `struct AppState`:
- `bool splitMainRegisters;` — init `false` (visualizzazione 16-bit intera).

`initAppState` lo inizializza a `false`. Nessuna persistenza su disco.

In `MenuBar.cpp`, menu "Impostazioni", nuovo gruppo dopo la codifica:
```
Registri principali
( ) Intero (16-bit)
( ) High e Low (XH/XL)
```
Due `RadioButton` mutuamente esclusivi che scrivono `state.splitMainRegisters`
(`false` per Intero, `true` per High/Low). Effetto immediato.

## 2. Tabella Registri principali (`ExecutorPanels::renderMainRegisters`)

`ImGui::BeginTable` con bordi, 4 righe (AX, BX, CX, DX).

- **Modo intero** (`splitMainRegisters == false`): 2 colonne
  `Registro | Valore`. Valore via `formatRegisterWord(value, encoding)`.
- **Modo split** (`splitMainRegisters == true`): 3 colonne
  `Registro | High (XH) | Low (XL)`. Per AX: riga `AX | AH=.. | AL=..` dove
  `high = (value >> 8) & 0xFF`, `low = value & 0xFF`, formattati con
  `formatRegisterByte(high/low, encoding)`. Le etichette mostrano il nome del
  sotto-registro (AH/AL, BH/BL, CH/CL, DH/DL).

Le due varianti usano intestazioni di colonna diverse, quindi si ricostruisce la
tabella in base al flag.

## 3. Tabelle Puntatori, Segmenti, Flag

Tre `BeginTable` separate, ciascuna con titolo (`TextUnformatted` + `Separator`
o header di tabella), sotto i registri principali.

- **Puntatori** (`renderPointers`): righe IP, SP, BP, SI, DI. Colonne
  `Registro | Valore`, valore via `formatRegisterWord`.
- **Segmenti** (`renderSegments`): righe CS, DS, ES, SS. Stesse colonne.
- **Flag** (`renderFlags`): tabella nome→valore `0/1` per C, Z, S, O, P, A, T,
  I, D (Carry, Zero, Sign, Overflow, Parity, Auxiliary, Trap, Interrupt,
  Direction). I flag sono sempre `0/1`, indipendenti dalla codifica. Disposizione
  compatta (es. tabella a più colonne nome/valore affiancate, oppure due colonne
  Flag | Valore con 9 righe — scelta resa in implementazione per compattezza).

## 4. Visualizzatore Stack dinamico (`renderStack`)

`stack` è `vector<uint8_t>`; `sp` parte da `stack.size()` (vuoto) e le PUSH sono
word (SP decrementa di 2). La porzione occupata è `[sp, stack.size())`.

- Child ImGui dedicato con scrollbar verticale
  (`ImGui::BeginChild(..., ImGuiWindowFlags_None)` con altezza fissa che forza lo
  scroll quando le righe superano l'area).
- **Lista dinamica che cresce**: si mostrano solo le word occupate, una riga per
  word, dalla cima (offset `sp`, in alto) verso il fondo (`stack.size()`).
- Ogni riga: marcatore SP sulla cima (`SP →`), offset `[%04X]`, valore word via
  `formatWord(word, encoding)` (`word = stack[off] | (stack[off+1] << 8)`).
- Stack vuoto (`sp >= stack.size()`): messaggio "(stack vuoto)".
- Il riempimento/svuotamento in tempo reale deriva automaticamente da `sp`: a
  ogni step la lista riflette lo stato corrente, quindi PUSH aggiunge una riga in
  cima e POP la rimuove.

## 5. Visualizzatore Variabili `.data` (`renderVariables` + `DataView`)

Child ImGui dedicato con scrollbar verticale. Tabella a 3 colonne
`Nome | Tipo | Valore`. Una riga per `Variable` in `machine.variables`.

- **Tipo**: stringa grezza `DB`/`DW`/`DD` da `DataView::dataTypeName(type)`.
- **Valore**: elementi formattati da
  `DataView::formatVariableElements(variable, encoding)`:
  - larghezza elemento dal tipo: DB=1, DW=2, DD=4 byte
    (`DataView::typeByteWidth`).
  - numero elementi = `bytes.size() / width`.
  - ogni elemento formattato: DB via `formatByte`, DW via `formatWord`, DD via
    `ValueFormat::formatDword` (little-endian: byte 0 meno significativo).
  - più elementi (array) → uniti in un'unica stringa separati da spazio, mostrati
    sulla stessa riga. Variabile singola → un solo elemento.
- Se `bytes` è vuoto o non multiplo della larghezza, mostrare gli elementi
  ricavabili e ignorare i byte residui (nessun crash).
- Nessuna variabile: messaggio "(nessuna variabile)".

Le costanti `EQU` non sono `Variable` con byte (non occupano memoria dati); se in
`machine.variables` non compaiono, restano fuori scope di questo viewer
(coerente con il modello attuale).

## 6. `ValueFormat::formatDword`

```cpp
std::string formatDword(uint32_t value, ValueEncoding encoding);
```
- `ENC_HEX`: `"%08Xh"`.
- `ENC_DEC`: decimale senza segno.
- `ENC_BIN`: 32 bit + suffisso `b`.
- `ENC_TEXT`: quattro caratteri ASCII in ordine di memoria (byte 0..3), ognuno
  via la stessa regola di `asciiChar` (stampabile o `.`).

## 7. Modulo puro `ui/DataView`

```cpp
std::string dataTypeName(DataType type);
int typeByteWidth(DataType type);
std::vector<std::string> formatVariableElements(const Variable &variable,
                                                ValueEncoding encoding);
```
Nessuna dipendenza da ImGui. Include `MachineState.h` (per `Variable`) e
`ValueFormat.h`. Aggiunto al target `tasm2_tests`.

## 8. Layout schermata (`ExecutorScreen::render`)

Finestra unica a tutto viewport (come ora). Dall'alto verso il basso:

- **Barra controlli** in alto (Riproduci/Pausa, Step Avanti/Indietro, Vai
  all'Inizio, Vai alla Fine, Torna all'IDE) — spostata in alto.
- **Area centrale** divisa in due colonne:
  - **Colonna sinistra** (~40%): child unico con, in sequenza verticale, le
    tabelle Registri principali → Puntatori → Segmenti → Flag.
  - **Colonna destra** (~60%): suddivisa verticalmente:
    - in alto: listato Codice (child scrollabile, `renderCode` invariato).
    - in basso: due child affiancati, **Stack** (sinistra) e **Variabili**
      (destra), ciascuno con la propria scrollbar.
- **Console** a tutta larghezza in fondo (`renderConsole` invariato, con input
  runtime).

Le proporzioni esatte (altezze/larghezze dei child) sono dettagli di
implementazione; mantenere la console e i controlli sempre visibili.

In modalità errori di parsing, la schermata resta com'è (lista errori + "Torna
all'IDE").

## 9. Strategia di test (TDD)

Unit test puri nel target `tasm2_tests` (asserzioni `<cassert>`, niente GUI):

- `ValueFormat::formatDword`:
  - HEX: `0x1234ABCD → "1234ABCDh"`, padding a 8 cifre (`0x0000000A →
    "0000000Ah"`).
  - DEC: `0x0000000A → "10"`.
  - BIN: larghezza 32 + suffisso `b`.
  - TEXT: quattro caratteri in ordine di memoria, non stampabile → `.`.
- `DataView::dataTypeName`: `TYPE_DB → "DB"`, `TYPE_DW → "DW"`, `TYPE_DD → "DD"`.
- `DataView::typeByteWidth`: 1 / 2 / 4.
- `DataView::formatVariableElements`:
  - variabile DB singola → un elemento.
  - array DW con 3 word → tre stringhe nell'ordine corretto, little-endian.
  - array DD → elementi a 32 bit.
  - byte residui non multipli della larghezza ignorati senza crash.

La UI ImGui (tabelle, layout, scrollbar, stack visivo) **non** è unit-testata:
verifica manuale eseguendo l'app.

## Componenti / file

- `src/app/AppState.h` / `.cpp` — nuovo campo `splitMainRegisters` + init
  (MODIFICA).
- `src/ui/MenuBar.cpp` — gruppo "Registri principali" con due radio (MODIFICA).
- `src/ui/ValueFormat.h` / `.cpp` — `formatDword` (MODIFICA).
- `src/ui/DataView.h` / `.cpp` — helper puri `dataTypeName`, `typeByteWidth`,
  `formatVariableElements` (NUOVO, no ImGui).
- `src/ui/ExecutorPanels.h` / `.cpp` — render pannelli: `renderMainRegisters`,
  `renderPointers`, `renderSegments`, `renderFlags`, `renderStack`,
  `renderVariables` (NUOVO, ImGui).
- `src/ui/ExecutorScreen.cpp` — nuovo layout, controlli in alto, colonne, chiama
  i pannelli; rimuove `renderState`/`renderRegisterRow` (MODIFICA).
- `CMakeLists.txt` — aggiungere `src/ui/DataView.cpp` al target `tasm2_tests`.
  L'app usa `GLOB_RECURSE`, i nuovi file entrano automaticamente (MODIFICA).
- `tests/test_logic.cpp` — test di `formatDword` e `DataView` (MODIFICA).

## Fuori scope

- Persistenza delle impostazioni tra sessioni.
- Costanti `EQU` nel visualizzatore variabili (non presenti come `Variable` con
  byte nel modello attuale).
- Viewer di memoria flat byte-per-byte completo.
- Slot di stack a numero fisso preallocati (scelta: lista dinamica che cresce).
- Modifica interattiva dei valori di registri/memoria dall'interfaccia.
