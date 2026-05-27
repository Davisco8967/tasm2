# Task 2 — Sviluppo del Parser e Analizzatore Sintattico

**Data:** 2026-05-27
**Progetto:** TASM2_IDE — simulatore/esecutore Assembly 8086 con IDE integrato (livello didattico)
**Stack:** C++11, CMake (MinGW). Il parser è codice puro: nessuna dipendenza da ImGui, GLFW o AppState.

## Decisioni concordate

- **Output:** il parser restituisce una struct `ParseResult` (non muta AppState). Puro e unit-testabile.
- **Modello errore:** ogni `ParseError` ha `lineNumber` (1-based), `lineText`, `message` (italiano), `type` (enum `ParseErrorType`).
- **Formati valore:** completo TASM — decimale (`10`), esadecimale (`0Ah`), binario (`1010b`), carattere (`'A'`), stringa (`"ciao"`).
- **Classificazione operandi:** sintattica, una passata, nessuna tabella simboli.
- **Fuori scope:** nessun cablaggio in AppState/IDE (popolamento dei vector di stato, evidenziazione errori nell'editor). Task 2 = parser + test.

## Regole di stile (tassative)

- Nessun commento nel codice, per nessun motivo.
- Nessun operatore ternario.
- Condizioni e variabili scritte per esteso e in chiaro.
- Costrutti più semplici possibili, leggibilità prima dell'ottimizzazione.
- Identificatori in inglese, messaggi di errore in italiano.
- Un solo scopo per file (.h/.cpp).

## Struttura dei file

```
src/parser/
  ParseResult.h        ParseResult, ParseError, ParseErrorType
  Tokens.h / .cpp      helper lessicali e di classificazione (puri) + tabelle
  Parser.h / .cpp      parseSource(const std::string&) -> ParseResult
tests/
  test_logic.cpp       esteso con i test del parser
```

I nuovi `.cpp` (`Tokens.cpp`, `Parser.cpp`) vengono aggiunti sia al target app `TASM2_IDE` (via `GLOB_RECURSE src/*.cpp`, automatico) sia esplicitamente al target `tasm2_tests`.

## Tipi (ParseResult.h)

```cpp
enum ParseErrorType {
    ERR_UNKNOWN_SECTION,
    ERR_BAD_DATA_DIRECTIVE,
    ERR_BAD_ARRAY,
    ERR_UNKNOWN_OPCODE,
    ERR_MISSING_OPERAND
};

struct ParseError {
    int lineNumber;
    std::string lineText;
    std::string message;
    ParseErrorType type;
};

struct ParseResult {
    std::vector<StackData> stackLines;
    std::vector<DataSegment> dataLines;
    std::vector<CodeSegment> codeLines;
    std::vector<ParseError> errors;
};
```

`ParseResult.h` include `structures/StackData.h`, `structures/DataSegment.h`, `structures/CodeSegment.h`.

## Helper puri (Tokens.h)

Tutte funzioni pure, ciascuna testabile in isolamento.

```cpp
namespace Tokens {
    std::string trim(const std::string& text);
    std::string toUpper(const std::string& text);
    std::string stripComment(const std::string& line);
    std::vector<std::string> splitByComma(const std::string& text);

    bool isRegister(const std::string& text);
    bool lookupOpCode(const std::string& mnemonic, OpCode& outOpcode);
    int expectedOperandCount(OpCode opcode);

    ValueKind classifyValue(const std::string& token);
    OperandType classifyOperand(const std::string& operand);
}
```

### Dettaglio helper

- **trim:** rimuove spazi e tab iniziali/finali.
- **toUpper:** copia in maiuscolo (per confronti case-insensitive).
- **stripComment:** ritorna la parte della riga prima di `;`. Un `;` dentro `'...'` o `"..."` non inizia un commento.
- **splitByComma:** divide su `,` rispettando virgolette `'` e `"` (una virgola dentro una stringa non separa). Ogni elemento viene `trim`-mato.
- **isRegister:** vero se il testo (case-insensitive) è in: AX BX CX DX, AL AH BL BH CL CH DL DH, SI DI BP SP, CS DS ES SS, IP.
- **lookupOpCode:** mappa il mnemonico (case-insensitive) sull'enum `OpCode` di `CodeSegment.h`. Ritorna `false` se sconosciuto.
- **expectedOperandCount:** numero minimo di operandi richiesti.
  - 2: MOV, XCHG, ADD, ADC, SUB, SBB, CMP, AND, OR, XOR, TEST, LEA, SHL, SHR, SAR, ROL, ROR, RCL, RCR.
  - 1: PUSH, POP, INC, DEC, MUL, IMUL, DIV, IDIV, NEG, NOT, INT, JMP, JE, JNE, JZ, JNZ, JG, JGE, JL, JLE, JA, JAE, JB, JBE, JC, JNC, JO, JNO, JS, JNS, LOOP, CALL.
  - 0: RET, NOP, HLT.
- **classifyValue:** `VALUE_STRING` se il token inizia con `'` o `"`, altrimenti `VALUE_NUMBER`.
- **classifyOperand:**
  - `OPERAND_REGISTER` se `isRegister`.
  - `OPERAND_IMMEDIATE` se letterale numerico (decimale, suffisso `h`, suffisso `b`) o carattere `'x'`.
  - `OPERAND_INDEXED` se contiene `[`.
  - `OPERAND_MEMORY` altrimenti (identificatore: variabile o etichetta).
  - operando vuoto → `OPERAND_NONE`.

## Orchestrazione (Parser.cpp)

`ParseResult parseSource(const std::string& source)`:

1. Divide `source` in righe su `\n` (gestisce anche `\r\n` rimuovendo `\r`). Numera le righe da 1.
2. Mantiene una variabile `currentSection` con valori `SECTION_NONE`, `SECTION_STACK`, `SECTION_DATA`, `SECTION_CODE`.
3. Per ogni riga:
   - Calcola `withoutComment = trim(stripComment(line))` e `originalTrimmed = trim(line)`.
   - Se `originalTrimmed` è vuota (riga totalmente bianca) → passa oltre.
   - Se `withoutComment` è vuota ma `originalTrimmed` non lo è (riga di **solo commento**):
     - se `currentSection == SECTION_CODE` → crea un `CodeSegment` con `isComment = true`, `commentText` = testo dopo `;`, `opcode = OP_NONE`, e `push_back` in `codeLines`;
     - altrimenti passa oltre (nessun errore).
   - Altrimenti si lavora su `withoutComment`. Se (in maiuscolo) inizia con `.`:
     - `.MODEL ...` → ignorata (nessun cambio sezione? sì cambia: resta fuori dalle tre sezioni, `currentSection = SECTION_NONE`). Riconosciuta, nessun errore, nessun push.
     - `.STACK [size]` → `currentSection = SECTION_STACK`; crea uno `StackData` (vedi sotto).
     - `.DATA` → `currentSection = SECTION_DATA`.
     - `.CODE` → `currentSection = SECTION_CODE`.
     - altrimenti → `ERR_UNKNOWN_SECTION`.
   - Altrimenti, dispatch in base a `currentSection`:
     - `SECTION_STACK`: righe non-direttiva ignorate (lo stack è definito dalla direttiva).
     - `SECTION_DATA` → `parseDataLine`.
     - `SECTION_CODE` → `parseCodeLine`.
     - `SECTION_NONE` → `ERR_UNKNOWN_SECTION` (codice fuori da ogni sezione).

### .stack

Alla direttiva `.STACK [size]` si crea un `StackData`:
- `directive = ".stack"`.
- `size`: se è presente un valore lo si interpreta come numero (decimale/hex/bin); altrimenti `size = 0`.
- `hasStart = false` (il supporto a `end <label>` non rientra in Task 2; il campo resta a `false`).

### parseDataLine

Forma attesa: `nome DIRETTIVA resto`.
1. Estrae il primo token (`name`), il secondo token (direttiva).
2. Direttiva (maiuscolo) deve essere `DB`/`DW`/`DD` → altrimenti `ERR_BAD_DATA_DIRECTIVE`. Mappa su `TYPE_DB`/`TYPE_DW`/`TYPE_DD`.
3. Il `resto` (tutto dopo la direttiva, trim-mato):
   - vuoto → `ERR_BAD_DATA_DIRECTIVE` (manca il valore).
   - `?` → `initValue = "?"`, `isArray = false`, `isDup = false`, `kind = VALUE_NUMBER`.
   - forma `N DUP(valore)` (riconosciuta cercando `DUP` seguito da `(` e `)`):
     - `isDup = true`, `dupCount = N` (numero prima di DUP), `dupValue` = contenuto tra parentesi (trim).
     - parentesi mancanti o `N` non numerico → `ERR_BAD_ARRAY`.
   - contiene `,` → `isArray = true`, `elements = splitByComma(resto)`. Un elemento vuoto (virgola pendente, es. `1,,2` o `1,`) → `ERR_BAD_ARRAY`. `kind` impostato dal primo elemento via `classifyValue`.
   - valore singolo → `initValue = resto`, `kind = classifyValue(resto)`, `isArray = false`.
4. In assenza di errori, `push_back` del `DataSegment` in `dataLines`.

### parseCodeLine

1. Se il primo token termina con `:` → etichetta:
   - `isLabel = true`, `labelName` = token senza `:`.
   - Se dopo l'etichetta resta dell'istruzione, la si elabora come istruzione (stessi passi sotto) sulla **stessa** struct (oppure su una seconda struct): per semplicità si crea un solo `CodeSegment`; se c'è anche un'istruzione, opcode/operandi vengono riempiti, altrimenti `opcode = OP_NONE`.
2. (Le righe di solo commento sono già gestite dall'orchestrazione, non arrivano qui.)
3. Istruzione:
   - mnemonico = primo token; `lookupOpCode` → se `false`, `ERR_UNKNOWN_OPCODE`.
   - resto = dopo il mnemonico; `splitByComma` → al più 2 operandi. `operand1`/`operand2` (vuoto = stringa vuota), `op1Type`/`op2Type` via `classifyOperand`.
   - se numero operandi presenti < `expectedOperandCount(opcode)` → `ERR_MISSING_OPERAND`.
4. In assenza di errori, `push_back` del `CodeSegment` in `codeLines`.

## Gestione errori

- Ogni riga malformata produce un `ParseError` (lineNumber, lineText originale, message in italiano, type) e **non** viene aggiunta ai vector dati/code.
- Il parsing prosegue su tutte le righe: si raccolgono tutti gli errori in `result.errors`.
- Messaggi di esempio:
  - `ERR_UNKNOWN_SECTION`: "Direttiva di sezione sconosciuta" / "Istruzione fuori da una sezione valida".
  - `ERR_BAD_DATA_DIRECTIVE`: "Direttiva dati non valida (atteso DB, DW o DD)".
  - `ERR_BAD_ARRAY`: "Sintassi array non valida".
  - `ERR_UNKNOWN_OPCODE`: "Istruzione sconosciuta".
  - `ERR_MISSING_OPERAND`: "Operandi mancanti".

## Testing (TDD)

I test estendono `tests/test_logic.cpp` e girano nel target `tasm2_tests` (nessuna GUI).

**Helper di Tokens (uno o più assert per funzione):**
- `trim`, `toUpper`, `stripComment` (incluso `;` dentro stringa), `splitByComma` (incluso virgola dentro stringa).
- `isRegister` (AX vero, ax vero, foo falso).
- `lookupOpCode` (MOV→OP_MOV, mov→OP_MOV, xyz→false).
- `expectedOperandCount` (MOV=2, JMP=1, NOP=0).
- `classifyValue` ("ciao"→VALUE_STRING, 10→VALUE_NUMBER).
- `classifyOperand` (AX→REGISTER, 5→IMMEDIATE, 0Ah→IMMEDIATE, [BX]→INDEXED, var→MEMORY, ""→NONE).

**parseSource:**
- Sorgente valido completo (.model ignorato, .stack, .data con singolo valore / `?` / lista virgole / DUP / stringa, .code con etichetta, istruzione 2 operandi, istruzione 1 operando, riga commento) → vector popolati correttamente, `errors` vuoto.
- Un caso per ciascun `ParseErrorType`:
  - `.foo` → ERR_UNKNOWN_SECTION.
  - `.data` con `x DQ 1` → ERR_BAD_DATA_DIRECTIVE.
  - `arr DB 1,,2` → ERR_BAD_ARRAY.
  - `.code` con `FOO AX, BX` → ERR_UNKNOWN_OPCODE.
  - `.code` con `MOV AX` → ERR_MISSING_OPERAND.

## Fuori scope (Task 2)

- Popolamento dei vector di `AppState` e visualizzazione degli errori nell'editor/IDE.
- Risoluzione semantica (tabella simboli, validazione che i target di salto siano etichette definite).
- Supporto a `end <label>` / `hasStart` dello stack.
- Esecuzione/simulazione delle istruzioni.
