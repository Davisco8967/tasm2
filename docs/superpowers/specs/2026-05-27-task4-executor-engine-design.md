# Task 4 — Motore Esecutore 8086 e History (Time-Travel)

Data: 2026-05-27

## Obiettivo

Implementare il motore logico che emula l'Assembly 8086: strutture dati dello
stato macchina, esecuzione delle istruzioni a partire dai `CodeSegment` parsati, e
un sistema di history che salva uno snapshot completo dello stato a ogni step per
permettere il ritorno indietro (time-travel).

Solo logica e strutture dati: **nessuna UI**. La schermata esecutore resta il
placeholder di Task 3. Tutto il codice nuovo vive sotto `src/executor/`.

## Vincoli di stile (tassativi)

- Nessun commento nel codice (né `//` né `/* */`), test inclusi.
- Vietato l'operatore ternario: sempre `if`/`else` esteso.
- Identificatori in inglese, stringhe e messaggi eventuali in italiano.
- Nomi estesi e descrittivi, costrutti più semplici possibili.
- Un solo scopo per file, divisione `.h`/`.cpp`.

## Punto di partenza

Il parser (Task 2) produce `ParseResult { stackLines, dataLines, codeLines, errors }`.
Rilevante per l'esecutore:
- `CodeSegment { OpCode opcode; string operand1, operand2; OperandType op1Type, op2Type;
  bool isLabel; string labelName; bool isComment; string commentText; }`. Una riga
  può essere sia label sia istruzione (es. `loop1: ADD AX, 5`).
- `DataSegment { string name; DataType type (TYPE_DB/TYPE_DW/TYPE_DD); string initValue;
  ValueKind kind; bool isArray; vector<string> elements; bool isDup; int dupCount; string dupValue; }`.
- `StackData { string directive; int size; bool hasStart; }`.

## Modello di memoria (scelta: ibrido)

Symbol table per le variabili + stack a byte indicizzato da SP. Niente array
64KB. Ogni variabile `.data` riceve un **offset sintetico sequenziale**, così
`LEA`/`OFFSET` restituiscono un offset e `INT 21h/09h` (stampa stringa il cui
offset è in DX) può ritrovare la variabile dall'offset. L'indirizzamento
indicizzato (`[BX+SI]`, `[SI]`, `[BX+disp]`) è gestito in forma semplificata
tramite gli offset delle variabili.

## 1. MachineState (stato snapshottabile)

Struct semplice, copiata interamente in ogni snapshot della history.

```cpp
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
```

`currentInstruction` è l'indice della prossima riga di `codeLines` da eseguire.
`ip` viene mantenuto allineato a `currentInstruction` (in questo modello l'IP è un
indice di istruzione, non un offset di memoria reale).

I flag tracciati sono nove: sei di stato (CF, ZF, SF, OF, PF, AF) e tre di
controllo (TF, IF, DF). DF, TF e IF sono tracciati come parte dello stato; tra le
54 istruzioni non ci sono operazioni su stringhe, quindi DF non ha effetti
funzionali in questo Task, ma resta nello stato e negli snapshot.

## 2. Registri H/L — modulo `Registers` (puro, testabile)

AX/BX/CX/DX sono `uint16_t`; AH/AL (e BH/BL, CH/CL, DH/DL) sono viste sul byte
alto/basso.

API (namespace `Registers`, operano su `MachineState`):
- `uint16_t read16(const MachineState& state, const std::string& name)`
- `void write16(MachineState& state, const std::string& name, uint16_t value)`
- `uint8_t read8(const MachineState& state, const std::string& name)`
- `void write8(MachineState& state, const std::string& name, uint8_t value)`
- `bool is8BitRegister(const std::string& name)`
- `bool is16BitRegister(const std::string& name)`

Esempio: `write16(state, "AX", 0x1234)` → `read8(state,"AH")==0x12`,
`read8(state,"AL")==0x34`; `write8(state,"AL",0xFF)` → `read16(state,"AX")==0x12FF`.

## 3. Memoria — modulo `Memory` (puro, testabile)

API (namespace `Memory`, operano su `MachineState`):
- `void pushWord(MachineState& state, uint16_t value)`: `sp -= 2`, scrive 2 byte
  (little-endian) nello stack alla nuova posizione di SP.
- `uint16_t popWord(MachineState& state)`: legge 2 byte alla posizione di SP,
  `sp += 2`.
- `bool findVariable(const MachineState& state, const std::string& name, int& outIndex)`
- `uint16_t readVarWord(const MachineState& state, const std::string& name)`
- `void writeVarWord(MachineState& state, const std::string& name, uint16_t value)`
- `uint8_t readVarByte(const MachineState& state, const std::string& name)`
- `void writeVarByte(MachineState& state, const std::string& name, uint8_t value)`
- accesso per offset usato da `INT 21h/09h`: `bool findVariableByOffset(state, offset, outIndex)`.

Lo `stack` è dimensionato in base a `StackData.size` (default 256 se assente). SP
parte dalla cima (es. `sp = stack.size()`).

## 4. Operandi — modulo `Operands`

- `bool parseNumber(const std::string& token, int& outValue)` **puro, testabile**:
  decimale (`42`), esadecimale (`0Ah`, `100h`), binario (`1010b`), carattere
  (`'A'`). Ritorna `false` se non riconosciuto.
- `int readOperand(const MachineState& state, const std::string& operand, OperandType type)`
- `void writeOperand(MachineState& state, const std::string& operand, OperandType type, int value)`

Risolvono register / immediate / memory (variabile per nome) / indexed
(`[registro]`, `[reg+reg]`, `[reg+disp]` in forma semplificata sugli offset). La
dimensione (8/16 bit) è dedotta dal registro coinvolto o dal tipo della variabile.

## 5. Flag — modulo `Flags` (puro, testabile)

Helper che aggiornano i flag secondo le regole 8086:
- `void updateZeroSignParity(MachineState& state, int result, bool isByte)`
- `void updateAddFlags(MachineState& state, int a, int b, int result, bool isByte)`
  (CF, OF, AF per la somma)
- `void updateSubFlags(MachineState& state, int a, int b, int result, bool isByte)`
  (CF, OF, AF per la sottrazione/confronto)
- `void clearCarryOverflow(MachineState& state)` (per le operazioni logiche)

## 6. Esecuzione — modulo `Executor`

```cpp
struct ExecutionContext {
    std::vector<CodeSegment> code;
    std::map<std::string, int> labels;
    std::vector<MachineState> history;
};
```

API (namespace `Executor`):
- `void init(ExecutionContext& ctx, const ParseResult& parseResult)`: costruisce
  la mappa label→indice, carica le variabili `.data` (con offset e byte iniziali),
  dimensiona e posiziona lo stack/SP, imposta `currentInstruction` alla prima riga
  eseguibile, azzera buffer e flag, e salva lo **snapshot iniziale** in
  `history` (diventa `history[0]`).
- `bool step(ExecutionContext& ctx)`: esegue l'istruzione corrente (switch su
  `OpCode`). Salta le righe commento e le righe solo-label (`opcode == OP_NONE`),
  aggiorna registri/flag/memoria, avanza `currentInstruction`/`ip`, poi **accoda
  un nuovo `MachineState`** alla history. Ritorna `false` quando non c'è altro da
  eseguire (stato `halted`). Termina su `HLT`, `INT 21h` con `AH=4Ch`, `INT 20h`,
  o superamento della fine del codice.
- `bool stepBack(ExecutionContext& ctx)`: rimuove l'ultimo snapshot e ripristina
  il precedente; non scende sotto `history[0]`. Ritorna `false` se già all'inizio.
- `const MachineState& current(const ExecutionContext& ctx)`: ritorna
  `history.back()`.
- `void reset(ExecutionContext& ctx)`: riporta la history al solo `history[0]`.

Se `step` incontra `waitingForInput` (input esaurito su una lettura INT), non
avanza `currentInstruction` né accoda un nuovo stato definitivo: lo step è
sospeso e riprendibile quando `inputBuffer` viene riempito.

## 7. Salti, CALL/RET, LOOP

- Jump incondizionato `JMP label` → `currentInstruction = labels[label]`.
- Jump condizionali (JE/JNE/JZ/JNZ/JG/JGE/JL/JLE/JA/JAE/JB/JBE/JC/JNC/JO/JNO/JS/JNS):
  leggono i flag e saltano o proseguono.
- `CALL label`: `pushWord(indice della riga successiva)` poi salta a `labels[label]`.
- `RET`: `popWord` e salta a quell'indice.
- `LOOP label`: `cx -= 1`; se `cx != 0` salta, altrimenti prosegue.

## 8. INT 21h (servizi base, I/O via buffer)

- `AH=4Ch` (e `INT 20h`): termina il programma (`halted = true`).
- `AH=02h`: stampa il carattere in DL → append a `outputBuffer`.
- `AH=09h`: stampa la stringa `$`-terminata il cui offset è in DX → trova la
  variabile per offset e accoda i byte fino a `$` a `outputBuffer`.
- `AH=01h`: legge un carattere in AL consumando da `inputBuffer[inputPosition]` e
  avanzando `inputPosition` (con echo: append a `outputBuffer`).
- `AH=0Ah`: input bufferizzato (legge una riga da `inputBuffer`).
- Se l'input è esaurito su una lettura: `waitingForInput = true` e lo step si
  ferma senza avanzare, riprendibile quando la UI riempie `inputBuffer`.

## 9. History / Time-Travel

`history` è `std::vector<MachineState>`. `history[0]` è lo stato iniziale dopo
`init`. Ogni `step` accoda lo stato risultante; `stepBack` torna indietro di uno
snapshot; `reset` ritorna a `history[0]`. Questo soddisfa il requisito: ogni
avanzamento salva l'intero stato (registri, flag, stack, variabili, buffer,
istruzione corrente) per poter ripristinare i dati precedenti.

## 10. Strategia di test (TDD)

Tutto nel target `tasm2_tests` (asserzioni `<cassert>`, niente GUI):
- `Registers`: viste H/L, round-trip 8/16 bit, riconoscimento nomi.
- `Memory`: `pushWord`/`popWord` (SP e byte little-endian), read/write variabili
  byte/word, ricerca per nome e per offset.
- `Operands::parseNumber`: decimale, esadecimale, binario, carattere, input non
  valido.
- `Flags`: zero/sign/parity, carry/overflow per add e sub, clear per logica.
- `Executor` end-to-end con micro-programmi:
  - `MOV AX,5` + `ADD AX,3` → AX=8, ZF=0;
  - sottrazione che azzera → ZF=1; sottrazione che va sotto zero → SF/CF;
  - `PUSH`/`POP` round-trip;
  - `CMP` + `JE`/`JNE` (salto preso e non preso);
  - `LOOP` con CX che itera il numero giusto di volte;
  - `CALL`/`RET`;
  - `INT 21h` `AH=09h` → `outputBuffer` corretto;
  - `INT 21h` `AH=4Ch` → `halted == true`;
  - history: dopo N step `history.size() == N+1`; `stepBack` ripristina lo stato
    precedente; `reset` torna a `history[0]`.

## Componenti / file

- `src/executor/MachineState.h` — struct `MachineState` e `Variable` (NUOVO).
- `src/executor/Registers.{h,cpp}` — accesso registri 8/16 bit (NUOVO).
- `src/executor/Memory.{h,cpp}` — stack push/pop, accesso variabili (NUOVO).
- `src/executor/Operands.{h,cpp}` — parseNumber, read/write operandi (NUOVO).
- `src/executor/Flags.{h,cpp}` — calcolo flag (NUOVO).
- `src/executor/Executor.{h,cpp}` — `ExecutionContext`, init/step/stepBack/reset/current (NUOVO).
- `CMakeLists.txt` — i nuovi `.cpp` entrano nell'app via `GLOB_RECURSE`; vanno
  aggiunti esplicitamente al target `tasm2_tests`.
- `tests/test_logic.cpp` — unit test dei moduli + programmi end-to-end.

## Fuori scope

- Collegamento alla UI / schermata esecutore (resta placeholder).
- Memoria flat 64KB completa e segmentazione reale.
- Servizi INT diversi da quelli elencati; istruzioni su stringhe (non presenti tra
  le 54).
- Esecuzione automatica "run all" con timing reale: questo Task fornisce
  `step`/`stepBack`; un eventuale `runToEnd` di convenienza può essere aggiunto, ma
  l'orchestrazione di riproduzione è demandata alla UI futura.
