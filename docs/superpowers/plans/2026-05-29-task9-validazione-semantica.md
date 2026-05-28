# Task 9 — Validazione semantica + rifiniture UI/build — Piano di implementazione

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Aggiungere validazione semantica (esistenza operandi + overflow per tipo) al parser, rendere prominente il pulsante ESEGUI, ampliare la documentazione interna, nascondere la console e applicare l'icona all'eseguibile.

**Architecture:** Nuovo modulo puro `src/parser/Semantics` con un secondo pass invocato in fondo a `Parser::parseSource`; controllo overflow inline nei dati e nel pass semantico; nota di overflow a runtime negli handler aritmetici dell'esecutore; modifiche mirate a `IdeScreen.cpp`, `HelpScreen.cpp` e `CMakeLists.txt`.

**Tech Stack:** C++11, CMake + MinGW (g++ MSYS2), Dear ImGui, test puri con `<cassert>` nel target `tasm2_tests`.

---

## Note trasversali (leggere prima di iniziare)

- Stile tassativo: nessun commento nel codice, nessun operatore ternario, identificatori in inglese, stringhe utente in italiano, condizioni per esteso.
- Comandi (dalla root del repo `C:/Users/earld/Documents/TASM2_IDE`):
  - Configurare build (una volta): `cmake -S . -B build -G "MinGW Makefiles"`
  - Compilare i test: `cmake --build build --target tasm2_tests`
  - Eseguire i test: `./build/tasm2_tests.exe`
  - Compilare l'app: `cmake --build build --target TASM2_IDE`
- I test stampano nulla se passano; in caso di `assert` fallito il programma termina con codice diverso da zero e segnala riga/condizione.
- Il modulo `src/parser/Semantics.cpp` viene preso automaticamente dal glob `src/*.cpp` per il target `TASM2_IDE`; per `tasm2_tests` va aggiunto esplicitamente (Task 2).
- Le funzioni `Tokens::trim`, `Tokens::toUpper`, `Tokens::isRegister`, `Tokens::classifyOperand` esistono già in `src/parser/Tokens.{h,cpp}`.

---

## Task 1: Numero di riga nelle istruzioni (`CodeSegment`)

**Files:**
- Modify: `src/structures/CodeSegment.h`
- Modify: `src/parser/Parser.cpp` (parseCodeLine e costruzioni di `CodeSegment`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere il test fallente**

In `tests/test_logic.cpp`, dopo `test_parse_macro_expanded_in_code()` (intorno alla riga 168), aggiungere:

```cpp
void test_codeline_has_line_number() {
    ParseResult result = Parser::parseSource(".code\nnop\nhlt\n");
    bool foundHlt = false;
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1) {
        if (result.codeLines[index].opcode == OP_HLT) {
            foundHlt = true;
            assert(result.codeLines[index].lineNumber == 3);
        }
    }
    assert(foundHlt);
}
```

In `int main()` (intorno alla riga 1688), dopo `test_parse_macro_expanded_in_code();` aggiungere:

```cpp
    test_codeline_has_line_number();
```

- [ ] **Step 2: Compilare e verificare il fallimento**

Run: `cmake --build build --target tasm2_tests`
Expected: errore di compilazione `'struct CodeSegment' has no member named 'lineNumber'`.

- [ ] **Step 3: Aggiungere i campi a `CodeSegment`**

In `src/structures/CodeSegment.h`, dentro `struct CodeSegment`, dopo `std::string commentText;`:

```cpp
struct CodeSegment
{
    OpCode opcode;
    std::string operand1;
    std::string operand2;
    OperandType op1Type;
    OperandType op2Type;
    bool isLabel;
    std::string labelName;
    bool isComment;
    std::string commentText;
    int lineNumber;
    std::string sourceText;
};
```

- [ ] **Step 4: Popolare i nuovi campi in `Parser.cpp`**

In `src/parser/Parser.cpp`, funzione `parseCodeLine`, nel ramo `if (working.empty())` (segmento etichetta-sola, intorno alla riga 343) aggiungere prima del `result.codeLines.push_back(segment);`:

```cpp
        segment.isComment = false;
        segment.commentText = "";
        segment.lineNumber = lineNumber;
        segment.sourceText = rawLine;
        result.codeLines.push_back(segment);
        return;
```

Sempre in `parseCodeLine`, nel segmento finale (istruzione normale, intorno alla riga 404) aggiungere prima del `result.codeLines.push_back(segment);`:

```cpp
    segment.isComment = false;
    segment.commentText = "";
    segment.lineNumber = lineNumber;
    segment.sourceText = rawLine;
    result.codeLines.push_back(segment);
```

In `Parser::parseSource`, nel ramo del commento (intorno alla riga 453, `segment.isComment = true;`) aggiungere prima del `result.codeLines.push_back(segment);`:

```cpp
                segment.isComment = true;
                segment.commentText = extractComment(rawLine);
                segment.lineNumber = lineNumber;
                segment.sourceText = rawLine;
                result.codeLines.push_back(segment);
```

- [ ] **Step 5: Compilare ed eseguire i test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: compila, tutti i test passano (nessun output, exit code 0).

- [ ] **Step 6: Commit**

```bash
git add src/structures/CodeSegment.h src/parser/Parser.cpp tests/test_logic.cpp
git commit -m "feat: numero di riga e testo sorgente in CodeSegment"
```

---

## Task 2: Modulo `Semantics` — parse numerico e helper di range

**Files:**
- Create: `src/parser/Semantics.h`
- Create: `src/parser/Semantics.cpp`
- Modify: `src/parser/ParseResult.h` (nuovi tipi di errore)
- Modify: `CMakeLists.txt` (aggiunta a `tasm2_tests`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test fallenti**

In `tests/test_logic.cpp`, aggiungere l'include in cima (dopo `#include "parser/Macros.h"`):

```cpp
#include "parser/Semantics.h"
```

Dopo `test_codeline_has_line_number()` aggiungere:

```cpp
void test_semantics_parse_decimal_and_sign() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("255", value) == true);
    assert(value == 255);
    assert(Semantics::parseSignedNumber("-128", value) == true);
    assert(value == -128);
}

void test_semantics_parse_hex_bin_char() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("0FFh", value) == true);
    assert(value == 255);
    assert(Semantics::parseSignedNumber("1010b", value) == true);
    assert(value == 10);
    assert(Semantics::parseSignedNumber("'A'", value) == true);
    assert(value == 65);
}

void test_semantics_parse_rejects_symbol() {
    long long value = 0;
    assert(Semantics::parseSignedNumber("foo", value) == false);
}

void test_semantics_fits_in_type() {
    assert(Semantics::fitsInType(255, TYPE_DB) == true);
    assert(Semantics::fitsInType(256, TYPE_DB) == false);
    assert(Semantics::fitsInType(-128, TYPE_DB) == true);
    assert(Semantics::fitsInType(-129, TYPE_DB) == false);
    assert(Semantics::fitsInType(65535, TYPE_DW) == true);
    assert(Semantics::fitsInType(65536, TYPE_DW) == false);
    assert(Semantics::fitsInType(4294967295LL, TYPE_DD) == true);
    assert(Semantics::fitsInType(4294967296LL, TYPE_DD) == false);
}

void test_semantics_register_width() {
    assert(Semantics::registerByteWidth("AL") == 1);
    assert(Semantics::registerByteWidth("ax") == 2);
    assert(Semantics::registerByteWidth("foo") == 0);
}
```

In `int main()`, dopo `test_codeline_has_line_number();`:

```cpp
    test_semantics_parse_decimal_and_sign();
    test_semantics_parse_hex_bin_char();
    test_semantics_parse_rejects_symbol();
    test_semantics_fits_in_type();
    test_semantics_register_width();
```

- [ ] **Step 2: Compilare e verificare il fallimento**

Run: `cmake --build build --target tasm2_tests`
Expected: errore `parser/Semantics.h: No such file or directory`.

- [ ] **Step 3: Creare `src/parser/ParseResult.h` con i nuovi tipi di errore**

In `src/parser/ParseResult.h`, estendere l'enum `ParseErrorType`:

```cpp
enum ParseErrorType
{
    ERR_UNKNOWN_SECTION,
    ERR_BAD_DATA_DIRECTIVE,
    ERR_BAD_ARRAY,
    ERR_UNKNOWN_OPCODE,
    ERR_MISSING_OPERAND,
    ERR_MACRO,
    ERR_UNDEFINED_SYMBOL,
    ERR_UNDEFINED_LABEL,
    ERR_OVERFLOW
};
```

- [ ] **Step 4: Creare `src/parser/Semantics.h`**

```cpp
#ifndef SEMANTICS_H
#define SEMANTICS_H

#include <string>
#include "parser/ParseResult.h"
#include "structures/DataSegment.h"

namespace Semantics
{
    bool parseSignedNumber(const std::string &token, long long &value);
    bool fitsInType(long long value, DataType type);
    int registerByteWidth(const std::string &registerName);
    void validate(ParseResult &result);
}

#endif
```

- [ ] **Step 5: Creare `src/parser/Semantics.cpp` (solo helper numerici per ora)**

```cpp
#include "parser/Semantics.h"
#include "parser/Tokens.h"

bool Semantics::parseSignedNumber(const std::string &token, long long &value)
{
    std::string trimmed = Tokens::trim(token);
    value = 0;
    if (trimmed.empty())
    {
        return false;
    }
    bool negative = false;
    size_t start = 0;
    if (trimmed[0] == '+' || trimmed[0] == '-')
    {
        if (trimmed[0] == '-')
        {
            negative = true;
        }
        start = 1;
    }
    std::string body = trimmed.substr(start);
    if (body.empty())
    {
        return false;
    }
    if (body[0] == '\'')
    {
        if (body.size() == 3 && body[2] == '\'')
        {
            long long charValue = (long long)(unsigned char)body[1];
            if (negative)
            {
                charValue = -charValue;
            }
            value = charValue;
            return true;
        }
        return false;
    }
    std::string upper = Tokens::toUpper(body);
    int base = 10;
    std::string digits = upper;
    char last = upper[upper.size() - 1];
    if (last == 'H')
    {
        base = 16;
        digits = upper.substr(0, upper.size() - 1);
    }
    else if (last == 'B')
    {
        base = 2;
        digits = upper.substr(0, upper.size() - 1);
    }
    if (digits.empty())
    {
        return false;
    }
    long long result = 0;
    for (size_t index = 0; index < digits.size(); index = index + 1)
    {
        char currentChar = digits[index];
        int digitValue = 0;
        if (currentChar >= '0' && currentChar <= '9')
        {
            digitValue = currentChar - '0';
        }
        else if (currentChar >= 'A' && currentChar <= 'F')
        {
            digitValue = 10 + (currentChar - 'A');
        }
        else
        {
            return false;
        }
        if (digitValue >= base)
        {
            return false;
        }
        result = result * base + digitValue;
    }
    if (negative)
    {
        result = -result;
    }
    value = result;
    return true;
}

bool Semantics::fitsInType(long long value, DataType type)
{
    if (type == TYPE_DB)
    {
        return value >= -128 && value <= 255;
    }
    if (type == TYPE_DW)
    {
        return value >= -32768 && value <= 65535;
    }
    return value >= -2147483648LL && value <= 4294967295LL;
}

int Semantics::registerByteWidth(const std::string &registerName)
{
    std::string upper = Tokens::toUpper(Tokens::trim(registerName));
    const char *byteRegisters[] = {"AL", "AH", "BL", "BH", "CL", "CH", "DL", "DH"};
    int byteCount = (int)(sizeof(byteRegisters) / sizeof(byteRegisters[0]));
    for (int index = 0; index < byteCount; index = index + 1)
    {
        if (upper == byteRegisters[index])
        {
            return 1;
        }
    }
    if (Tokens::isRegister(upper))
    {
        return 2;
    }
    return 0;
}

void Semantics::validate(ParseResult &result)
{
}
```

- [ ] **Step 6: Aggiungere `Semantics.cpp` al target di test in `CMakeLists.txt`**

In `CMakeLists.txt`, nel blocco `add_executable(tasm2_tests ...)`, dopo `src/parser/Macros.cpp`:

```cmake
    src/parser/Macros.cpp
    src/parser/Semantics.cpp
    src/docs/Documentation.cpp
```

- [ ] **Step 7: Riconfigurare, compilare ed eseguire i test**

Run: `cmake -S . -B build -G "MinGW Makefiles" && cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: compila, tutti i test passano.

- [ ] **Step 8: Commit**

```bash
git add src/parser/Semantics.h src/parser/Semantics.cpp src/parser/ParseResult.h CMakeLists.txt tests/test_logic.cpp
git commit -m "feat: modulo Semantics con parse numerico con segno e helper di range"
```

---

## Task 3: Controllo overflow nei dati (`.data`)

**Files:**
- Modify: `src/parser/Parser.cpp` (parseDataLine, include)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test fallenti**

In `tests/test_logic.cpp`, dopo `test_semantics_register_width()`:

```cpp
static bool hasErrorType(const ParseResult &result, ParseErrorType type) {
    for (size_t index = 0; index < result.errors.size(); index = index + 1) {
        if (result.errors[index].type == type) {
            return true;
        }
    }
    return false;
}

void test_overflow_data_db_too_big() {
    ParseResult result = Parser::parseSource(".data\nb db 300\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_data_db_ok() {
    ParseResult result = Parser::parseSource(".data\nb db 255\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_data_dw_too_big() {
    ParseResult result = Parser::parseSource(".data\nw dw 70000\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_data_negative_ok() {
    ParseResult result = Parser::parseSource(".data\nb db -128\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_data_array_element() {
    ParseResult result = Parser::parseSource(".data\nv db 1, 2, 300\n.code\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}
```

In `int main()`, dopo `test_semantics_register_width();`:

```cpp
    test_overflow_data_db_too_big();
    test_overflow_data_db_ok();
    test_overflow_data_dw_too_big();
    test_overflow_data_negative_ok();
    test_overflow_data_array_element();
```

- [ ] **Step 2: Compilare ed eseguire i test (verifica fallimento)**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `assert` fallito in `test_overflow_data_db_too_big` (l'overflow non è ancora rilevato).

- [ ] **Step 3: Includere `Semantics.h` in `Parser.cpp`**

In cima a `src/parser/Parser.cpp`, dopo `#include "parser/Macros.h"`:

```cpp
#include "parser/Semantics.h"
```

- [ ] **Step 4: Aggiungere il controllo in `parseDataLine`**

In `src/parser/Parser.cpp`, aggiungere questa funzione statica subito prima di `parseDataLine`:

```cpp
static void checkDataValueOverflow(ParseResult &result, const std::string &valueToken,
                                   DataType dataType, int lineNumber, const std::string &rawLine)
{
    std::string trimmed = Tokens::trim(valueToken);
    if (trimmed.empty())
    {
        return;
    }
    if (trimmed == "?")
    {
        return;
    }
    if (Tokens::classifyValue(trimmed) == VALUE_STRING)
    {
        return;
    }
    long long value = 0;
    bool ok = Semantics::parseSignedNumber(trimmed, value);
    if (ok == false)
    {
        return;
    }
    if (Semantics::fitsInType(value, dataType) == false)
    {
        addError(result, lineNumber, rawLine, "Valore fuori range per il tipo: " + trimmed, ERR_OVERFLOW);
    }
}
```

In `parseDataLine`, nel ramo DUP (prima di `result.dataLines.push_back(segment);` intorno alla riga 293):

```cpp
        segment.kind = Tokens::classifyValue(dupValue);
        checkDataValueOverflow(result, dupValue, dataType, lineNumber, rawLine);
        result.dataLines.push_back(segment);
        return;
```

Nel ramo array (dopo `segment.kind = Tokens::classifyValue(elements[0]);`, intorno alla riga 316):

```cpp
        segment.isArray = true;
        segment.elements = elements;
        segment.kind = Tokens::classifyValue(elements[0]);
        for (size_t elementIndex = 0; elementIndex < elements.size(); elementIndex = elementIndex + 1)
        {
            checkDataValueOverflow(result, elements[elementIndex], dataType, lineNumber, rawLine);
        }
        result.dataLines.push_back(segment);
        return;
```

Nel ramo valore singolo finale (intorno alla riga 321):

```cpp
    segment.initValue = rest;
    segment.kind = Tokens::classifyValue(rest);
    checkDataValueOverflow(result, rest, dataType, lineNumber, rawLine);
    result.dataLines.push_back(segment);
```

- [ ] **Step 5: Compilare ed eseguire i test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: tutti i test passano.

- [ ] **Step 6: Commit**

```bash
git add src/parser/Parser.cpp tests/test_logic.cpp
git commit -m "feat: controllo overflow dei valori in .data per tipo"
```

---

## Task 4: Validazione esistenza operandi (`Semantics::validate`)

**Files:**
- Modify: `src/parser/Semantics.cpp` (implementare `validate` + helper)
- Modify: `src/parser/Parser.cpp` (chiamare `Semantics::validate` in fondo a `parseSource`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test fallenti**

In `tests/test_logic.cpp`, dopo `test_overflow_data_array_element()`:

```cpp
void test_validate_undefined_variable() {
    ParseResult result = Parser::parseSource(".code\nmov ax, foo\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL));
}

void test_validate_declared_variable_ok() {
    ParseResult result = Parser::parseSource(".data\nfoo dw 1\n.code\nmov ax, foo\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_undefined_label() {
    ParseResult result = Parser::parseSource(".code\njmp nowhere\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_LABEL));
}

void test_validate_declared_label_ok() {
    ParseResult result = Parser::parseSource(".code\nloop1:\njmp loop1\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_LABEL) == false);
}

void test_validate_segment_symbol_ok() {
    ParseResult result = Parser::parseSource(".code\nmov ax, @data\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_offset_variable_ok() {
    ParseResult result = Parser::parseSource(".data\nmsg db \"x$\"\n.code\nmov dx, offset msg\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_indexed_base_variable() {
    ParseResult result = Parser::parseSource(".data\nv dw 1, 2\n.code\nmov ax, v[bx]\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}

void test_validate_array_arithmetic_ok() {
    ParseResult result = Parser::parseSource(".data\nv dw 1, 2\n.code\nmov ax, v+1\nhlt\n");
    assert(hasErrorType(result, ERR_UNDEFINED_SYMBOL) == false);
}
```

In `int main()`, dopo `test_overflow_data_array_element();`:

```cpp
    test_validate_undefined_variable();
    test_validate_declared_variable_ok();
    test_validate_undefined_label();
    test_validate_declared_label_ok();
    test_validate_segment_symbol_ok();
    test_validate_offset_variable_ok();
    test_validate_indexed_base_variable();
    test_validate_array_arithmetic_ok();
```

- [ ] **Step 2: Compilare ed eseguire i test (verifica fallimento)**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `assert` fallito in `test_validate_undefined_variable` (validate è ancora vuota).

- [ ] **Step 3: Implementare `Semantics::validate` e gli helper**

In `src/parser/Semantics.cpp`, aggiungere gli include in cima (dopo `#include "parser/Tokens.h"`):

```cpp
#include "structures/CodeSegment.h"
#include <vector>
```

Sostituire la `Semantics::validate` vuota con la seguente implementazione e gli helper statici che la precedono:

```cpp
static bool startsWithText(const std::string &text, const std::string &prefix)
{
    if (text.size() < prefix.size())
    {
        return false;
    }
    return text.compare(0, prefix.size(), prefix) == 0;
}

static bool containsName(const std::vector<std::string> &names, const std::string &target)
{
    for (size_t index = 0; index < names.size(); index = index + 1)
    {
        if (names[index] == target)
        {
            return true;
        }
    }
    return false;
}

static std::string baseSymbol(const std::string &operand)
{
    std::string work = Tokens::trim(operand);
    std::string upperWork = Tokens::toUpper(work);
    if (startsWithText(upperWork, "OFFSET "))
    {
        work = Tokens::trim(work.substr(7));
    }
    size_t bracket = work.find('[');
    if (bracket != std::string::npos)
    {
        work = Tokens::trim(work.substr(0, bracket));
    }
    for (size_t index = 1; index < work.size(); index = index + 1)
    {
        if (work[index] == '+' || work[index] == '-')
        {
            work = work.substr(0, index);
            break;
        }
    }
    return Tokens::trim(work);
}

static bool isJumpOpcode(OpCode opcode)
{
    if (opcode == OP_JMP || opcode == OP_LOOP || opcode == OP_CALL)
    {
        return true;
    }
    if (opcode >= OP_JE && opcode <= OP_JNS)
    {
        return true;
    }
    return false;
}

static void addSemanticError(ParseResult &result, const CodeSegment &line,
                             const std::string &message, ParseErrorType type)
{
    ParseError error;
    error.lineNumber = line.lineNumber;
    error.lineText = line.sourceText;
    error.message = message;
    error.type = type;
    result.errors.push_back(error);
}

static void validateOperand(ParseResult &result, const CodeSegment &line,
                            const std::string &operand, OperandType type,
                            const std::vector<std::string> &variables,
                            const std::vector<std::string> &labels)
{
    if (type == OPERAND_NONE)
    {
        return;
    }
    if (type == OPERAND_REGISTER)
    {
        return;
    }
    if (type == OPERAND_IMMEDIATE)
    {
        return;
    }
    std::string symbol = baseSymbol(operand);
    if (symbol.empty())
    {
        return;
    }
    std::string upper = Tokens::toUpper(symbol);
    if (upper == "@DATA" || upper == "@CODE" || upper == "@STACK")
    {
        return;
    }
    if (Tokens::isRegister(upper))
    {
        return;
    }
    long long numeric = 0;
    if (Semantics::parseSignedNumber(symbol, numeric))
    {
        return;
    }
    if (isJumpOpcode(line.opcode))
    {
        if (containsName(labels, upper) == false)
        {
            addSemanticError(result, line, "Etichetta non definita: " + symbol, ERR_UNDEFINED_LABEL);
        }
        return;
    }
    if (containsName(variables, upper) == false)
    {
        addSemanticError(result, line, "Variabile o simbolo non dichiarato: " + symbol, ERR_UNDEFINED_SYMBOL);
    }
}

void Semantics::validate(ParseResult &result)
{
    std::vector<std::string> variables;
    for (size_t index = 0; index < result.dataLines.size(); index = index + 1)
    {
        variables.push_back(Tokens::toUpper(result.dataLines[index].name));
    }
    std::vector<std::string> labels;
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1)
    {
        if (result.codeLines[index].isLabel)
        {
            labels.push_back(Tokens::toUpper(result.codeLines[index].labelName));
        }
    }
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1)
    {
        const CodeSegment &line = result.codeLines[index];
        if (line.isComment)
        {
            continue;
        }
        validateOperand(result, line, line.operand1, line.op1Type, variables, labels);
        validateOperand(result, line, line.operand2, line.op2Type, variables, labels);
    }
}
```

- [ ] **Step 4: Chiamare `Semantics::validate` in fondo a `parseSource`**

In `src/parser/Parser.cpp`, in `Parser::parseSource`, subito prima di `return result;` (riga finale):

```cpp
    Semantics::validate(result);
    return result;
}
```

- [ ] **Step 5: Compilare ed eseguire l'INTERA suite di test**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: tutti i test passano, **inclusi** `test_parse_standard_directives_no_errors` e `test_parse_macro_expanded_in_code` (verificano che `@data`, `OFFSET msg` ed etichette dichiarate non generino errori). Se uno di questi fallisce, rivedere la gestione di `OFFSET`/`@data` in `baseSymbol`/`validateOperand`.

- [ ] **Step 6: Commit**

```bash
git add src/parser/Semantics.cpp src/parser/Parser.cpp tests/test_logic.cpp
git commit -m "feat: validazione esistenza di variabili ed etichette negli operandi"
```

---

## Task 5: Overflow su assegnazione immediata in `.code`

**Files:**
- Modify: `src/parser/Semantics.cpp` (estendere `validate`)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test fallenti**

In `tests/test_logic.cpp`, dopo `test_validate_array_arithmetic_ok()`:

```cpp
void test_overflow_code_mov_al_too_big() {
    ParseResult result = Parser::parseSource(".code\nmov al, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_code_mov_ax_too_big() {
    ParseResult result = Parser::parseSource(".code\nmov ax, 70000\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}

void test_overflow_code_mov_al_ok() {
    ParseResult result = Parser::parseSource(".code\nmov al, 200\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_code_mov_ax_ok() {
    ParseResult result = Parser::parseSource(".code\nmov ax, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW) == false);
}

void test_overflow_code_mov_var_byte() {
    ParseResult result = Parser::parseSource(".data\nb db 0\n.code\nmov b, 300\nhlt\n");
    assert(hasErrorType(result, ERR_OVERFLOW));
}
```

In `int main()`, dopo `test_validate_array_arithmetic_ok();`:

```cpp
    test_overflow_code_mov_al_too_big();
    test_overflow_code_mov_ax_too_big();
    test_overflow_code_mov_al_ok();
    test_overflow_code_mov_ax_ok();
    test_overflow_code_mov_var_byte();
```

- [ ] **Step 2: Compilare ed eseguire i test (verifica fallimento)**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `assert` fallito in `test_overflow_code_mov_al_too_big`.

- [ ] **Step 3: Aggiungere il controllo immediato in `Semantics.cpp`**

In `src/parser/Semantics.cpp`, aggiungere questi helper statici prima di `void Semantics::validate`:

```cpp
static bool isImmediateTargetOpcode(OpCode opcode)
{
    if (opcode == OP_MOV || opcode == OP_ADD || opcode == OP_ADC)
    {
        return true;
    }
    if (opcode == OP_SUB || opcode == OP_SBB || opcode == OP_CMP)
    {
        return true;
    }
    if (opcode == OP_AND || opcode == OP_OR || opcode == OP_XOR || opcode == OP_TEST)
    {
        return true;
    }
    return false;
}

static int targetByteWidth(const ParseResult &result, const std::string &operand, OperandType type)
{
    if (type == OPERAND_REGISTER)
    {
        return Semantics::registerByteWidth(operand);
    }
    if (type == OPERAND_MEMORY)
    {
        std::string upper = Tokens::toUpper(Tokens::trim(operand));
        for (size_t index = 0; index < result.dataLines.size(); index = index + 1)
        {
            if (Tokens::toUpper(result.dataLines[index].name) == upper)
            {
                if (result.dataLines[index].type == TYPE_DB)
                {
                    return 1;
                }
                if (result.dataLines[index].type == TYPE_DW)
                {
                    return 2;
                }
                return 4;
            }
        }
    }
    return 0;
}

static void checkImmediateOverflow(ParseResult &result, const CodeSegment &line)
{
    if (isImmediateTargetOpcode(line.opcode) == false)
    {
        return;
    }
    long long value = 0;
    if (Semantics::parseSignedNumber(line.operand2, value) == false)
    {
        return;
    }
    int width = targetByteWidth(result, line.operand1, line.op1Type);
    if (width == 0)
    {
        return;
    }
    DataType type = TYPE_DD;
    if (width == 1)
    {
        type = TYPE_DB;
    }
    else if (width == 2)
    {
        type = TYPE_DW;
    }
    if (Semantics::fitsInType(value, type) == false)
    {
        addSemanticError(result, line, "Valore immediato fuori range per l'operando: " + line.operand2, ERR_OVERFLOW);
    }
}
```

In `Semantics::validate`, dentro il ciclo finale sulle `codeLines`, dopo la seconda chiamata a `validateOperand`:

```cpp
        validateOperand(result, line, line.operand1, line.op1Type, variables, labels);
        validateOperand(result, line, line.operand2, line.op2Type, variables, labels);
        checkImmediateOverflow(result, line);
```

- [ ] **Step 4: Compilare ed eseguire l'intera suite**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: tutti i test passano (controllare che i test esistenti con immediati piccoli come `mov ah, 4Ch` non vengano segnalati).

- [ ] **Step 5: Commit**

```bash
git add src/parser/Semantics.cpp tests/test_logic.cpp
git commit -m "feat: controllo overflow su assegnazione immediata a registri e variabili"
```

---

## Task 6: Nota di overflow a runtime nell'esecutore

**Files:**
- Modify: `src/executor/Executor.cpp` (helper + chiamate negli handler aritmetici)
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test fallenti**

In `tests/test_logic.cpp`, dopo `test_overflow_code_mov_var_byte()`:

```cpp
void test_runtime_overflow_add_note() {
    ParseResult parseResult = Parser::parseSource(".code\nmov al, 100\nadd al, 50\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &machine = Executor::current(ctx);
    assert(machine.outputBuffer.find("overflow") != std::string::npos);
}

void test_runtime_overflow_absent_when_no_overflow() {
    ParseResult parseResult = Parser::parseSource(".code\nmov al, 10\nadd al, 5\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState &machine = Executor::current(ctx);
    assert(machine.outputBuffer.find("overflow") == std::string::npos);
}
```

In `int main()`, dopo `test_overflow_code_mov_var_byte();`:

```cpp
    test_runtime_overflow_add_note();
    test_runtime_overflow_absent_when_no_overflow();
```

- [ ] **Step 2: Compilare ed eseguire i test (verifica fallimento)**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: `assert` fallito in `test_runtime_overflow_add_note`.

- [ ] **Step 3: Aggiungere l'helper `reportOverflow` in `Executor.cpp`**

In `src/executor/Executor.cpp`, subito dopo la funzione `raiseRuntimeError` (intorno alla riga 18):

```cpp
    void reportOverflow(MachineState &state)
    {
        if (state.overflowFlag == false)
        {
            return;
        }
        if (state.outputBuffer.empty() == false)
        {
            state.outputBuffer += "\n";
        }
        state.outputBuffer += "Avviso: overflow aritmetico";
    }
```

(Se `raiseRuntimeError` è dentro un namespace anonimo o `namespace Executor`, inserire `reportOverflow` nello stesso scope, con la stessa indentazione.)

- [ ] **Step 4: Chiamare `reportOverflow` negli handler aritmetici**

In `executeArithmetic`, aggiungere `reportOverflow(state);` prima del `return true;` nei seguenti handler:

- `OP_ADD`/`OP_ADC` (dopo `Operands::writeOperand(...)`, riga ~243).
- `OP_SUB`/`OP_SBB` (dopo `Operands::writeOperand(...)`, riga ~258).
- `OP_INC` (dopo `Operands::writeOperand(...)`, riga ~278).
- `OP_DEC` (dopo `Operands::writeOperand(...)`, riga ~289).
- `OP_NEG` (dopo `Operands::writeOperand(...)`, riga ~298).

Esempio per `OP_ADD`/`OP_ADC`:

```cpp
            int result = a + b + carryIn;
            Flags::updateAddFlags(state, a, b + carryIn, result, isByte);
            Operands::writeOperand(state, line.operand1, line.op1Type, result);
            reportOverflow(state);
            return true;
```

Per `OP_MUL`, dove vengono impostati `carryFlag`/`overflowFlag` (riga ~336), aggiungere prima del `return true;`:

```cpp
            reportOverflow(state);
            return true;
```

- [ ] **Step 5: Compilare ed eseguire l'intera suite**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: tutti i test passano. Verificare che i test esecutore esistenti che controllano `outputBuffer.empty()` (es. `test_executor_int08_reads_char_no_echo`) restino verdi, perché non eseguono operazioni in overflow.

- [ ] **Step 6: Commit**

```bash
git add src/executor/Executor.cpp tests/test_logic.cpp
git commit -m "feat: nota di overflow in console nelle operazioni aritmetiche a runtime"
```

---

## Task 7: Pulsante ESEGUI a tutta larghezza (verifica manuale)

**Files:**
- Modify: `src/ui/IdeScreen.cpp:124-126`

- [ ] **Step 1: Modificare il layout del pulsante**

In `src/ui/IdeScreen.cpp`, sostituire le righe 124-126:

```cpp
    ImVec2 buttonSize = ImVec2(160.0f, buttonHeight);
    float sidebarAvailWidth = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + sidebarAvailWidth - buttonSize.x);
    if (ImGui::Button("ESEGUI", buttonSize))
```

con:

```cpp
    float sidebarAvailWidth = ImGui::GetContentRegionAvail().x;
    ImVec2 buttonSize = ImVec2(sidebarAvailWidth, buttonHeight);
    if (ImGui::Button("ESEGUI", buttonSize))
```

- [ ] **Step 2: Compilare l'app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori.

- [ ] **Step 3: Verifica manuale (utente)**

Avviare `./build/TASM2_IDE.exe`, andare alla schermata IDE, confermare che il pulsante ESEGUI occupa tutta la larghezza della sidebar destra.

- [ ] **Step 4: Commit**

```bash
git add src/ui/IdeScreen.cpp
git commit -m "feat: pulsante ESEGUI a tutta larghezza nella sidebar IDE"
```

---

## Task 8: Documentazione interna ampliata (verifica manuale)

**Files:**
- Modify: `src/ui/HelpScreen.cpp`

- [ ] **Step 1: Ristrutturare `HelpScreen::render`**

In `src/ui/HelpScreen.cpp`, sostituire il corpo di `HelpScreen::render` dalla riga `ImGui::TextWrapped("TASM2 IDE - Guida all'uso");` fino a `ImGui::Separator();` (riga 27 inclusa) e l'intero blocco `CollapsingHeader("Riferimento istruzioni")`, con:

```cpp
    ImGui::TextUnformatted("TASM2 IDE - Guida all'uso");
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::CollapsingHeader("Per iniziare", ImGuiTreeNodeFlags_DefaultOpen))
    {
        ImGui::BulletText("Editor: scrivi il codice Assembly 8086 nel pannello a sinistra.");
        ImGui::Indent();
        ImGui::TextWrapped("Il numero di una riga diventa rosso quando quella riga contiene un errore.");
        ImGui::Unindent();
        ImGui::BulletText("Sidebar: mentre digiti compaiono i suggerimenti su istruzioni, registri e direttive.");
        ImGui::BulletText("Esegui: il pulsante ESEGUI apre la schermata dell'esecutore.");
        ImGui::BulletText("File: Ctrl+N nuovo, Ctrl+O apri, Ctrl+S salva (attivi in ogni schermata).");
        ImGui::BulletText("Tema: dal menu Impostazioni scegli chiaro/scuro e il colore di accento.");
        ImGui::BulletText("Esecutore: freccia destra avanza, freccia sinistra torna indietro, barra spaziatrice avvia/pausa.");
    }

    if (ImGui::CollapsingHeader("Tipi di dato"))
    {
        ImGui::TextWrapped("Le variabili si dichiarano nel segmento .data con una direttiva di tipo.");
        ImGui::Spacing();
        ImGui::BulletText("DB - Define Byte: dato a 8 bit (intervallo -128..255).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  eta db 25");
        ImGui::Unindent();
        ImGui::BulletText("DW - Define Word: dato a 16 bit (intervallo -32768..65535).");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  totale dw 1000");
        ImGui::Unindent();
        ImGui::BulletText("DD - Define Doubleword: dato a 32 bit.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  grande dd 100000");
        ImGui::Unindent();
        ImGui::BulletText("Array: piu' valori separati da virgola.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  vett db 10, 20, 30");
        ImGui::Unindent();
        ImGui::BulletText("DUP: ripete un valore iniziale piu' volte.");
        ImGui::Indent();
        ImGui::TextUnformatted("Esempio:  buffer db 5 DUP(0)   ; cinque byte a zero");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextWrapped("Un valore che supera l'intervallo del tipo viene segnalato come errore di overflow.");
    }

    if (ImGui::CollapsingHeader("Macro"))
    {
        ImGui::TextWrapped("Una macro e' un blocco di codice riusabile, espanso testualmente a ogni chiamata.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Definizione:");
        ImGui::Indent();
        ImGui::TextUnformatted("NOME MACRO parametro1, parametro2");
        ImGui::TextUnformatted("    ... istruzioni ...");
        ImGui::TextUnformatted("ENDM");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::TextUnformatted("Esempio:");
        ImGui::Indent();
        ImGui::TextUnformatted("stampa MACRO testo");
        ImGui::TextUnformatted("    mov dx, offset testo");
        ImGui::TextUnformatted("    mov ah, 09h");
        ImGui::TextUnformatted("    int 21h");
        ImGui::TextUnformatted("ENDM");
        ImGui::TextUnformatted("stampa messaggio   ; chiamata: testo viene sostituito con messaggio");
        ImGui::Unindent();
        ImGui::Spacing();
        ImGui::BulletText("I parametri sono posizionali e sostituiti come parole intere.");
        ImGui::BulletText("Le macro possono essere annidate (fino a 50 livelli di profondita').");
    }

    if (ImGui::CollapsingHeader("Riferimento istruzioni"))
    {
        std::vector<std::string> mnemonics = Documentation::allOpcodeMnemonics();
        for (size_t index = 0; index < mnemonics.size(); index = index + 1)
        {
            Documentation::OpcodeDoc doc;
            bool found = Documentation::lookupOpcode(mnemonics[index], doc);
            if (found)
            {
                ImGui::TextWrapped("%s  -  %s", doc.signature.c_str(), doc.description.c_str());
            }
        }
    }
```

- [ ] **Step 2: Compilare l'app**

Run: `cmake --build build --target TASM2_IDE`
Expected: compila senza errori.

- [ ] **Step 3: Verifica manuale (utente)**

Avviare l'app, aprire il menu Aiuto, confermare le sezioni a tendina "Per iniziare", "Tipi di dato", "Macro", "Riferimento istruzioni" e la leggibilità migliorata.

- [ ] **Step 4: Commit**

```bash
git add src/ui/HelpScreen.cpp
git commit -m "docs: documentazione interna con sezioni Tipi di dato e Macro"
```

---

## Task 9: Console nascosta + icona dell'eseguibile (verifica manuale)

**Files:**
- Create: `resources/app.rc`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare il file di risorse `resources/app.rc`**

```rc
1 ICON "LogoRIDOTTO-2.ico"
```

(Il file `LogoRIDOTTO-2.ico` è nella root del repo, che è già tra le `include_directories`; windres lo risolve via `-I`.)

- [ ] **Step 2: Modificare `CMakeLists.txt`**

In `CMakeLists.txt`, subito dopo il blocco `file(GLOB_RECURSE APP_SOURCES ...)` (riga ~23), aggiungere:

```cmake
set(APP_RESOURCES "")
if(WIN32)
    enable_language(RC)
    set(APP_RESOURCES ${CMAKE_CURRENT_SOURCE_DIR}/resources/app.rc)
endif()
```

Modificare la riga `add_executable(TASM2_IDE ...)` per includere le risorse:

```cmake
add_executable(TASM2_IDE ${APP_SOURCES} ${IMGUI_SOURCES} external/ImGuiColorTextEdit/TextEditor.cpp ${APP_RESOURCES})
```

Dopo il blocco `target_link_libraries(TASM2_IDE ...)` (riga ~33), aggiungere:

```cmake
if(WIN32)
    set_target_properties(TASM2_IDE PROPERTIES WIN32_EXECUTABLE TRUE)
endif()
```

- [ ] **Step 3: Riconfigurare e compilare l'app**

Run: `cmake -S . -B build -G "MinGW Makefiles" && cmake --build build --target TASM2_IDE`
Expected: compila; windres elabora `app.rc` senza errori.

- [ ] **Step 4: Compilare anche i test (verifica nessuna regressione build)**

Run: `cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe`
Expected: compila, tutti i test passano (il target test non è influenzato dalle risorse).

- [ ] **Step 5: Verifica manuale (utente)**

Avviare `./build/TASM2_IDE.exe` con doppio click: confermare che NON appare la finestra nera della console e che l'icona dell'eseguibile/della finestra è il logo `LogoRIDOTTO-2.ico`.

- [ ] **Step 6: Commit**

```bash
git add resources/app.rc CMakeLists.txt LogoRIDOTTO-2.ico
git commit -m "build: console nascosta su Windows e icona dell'eseguibile"
```

---

## Verifica finale

- [ ] Tutti i target compilano: `cmake --build build`
- [ ] Tutti i test passano: `./build/tasm2_tests.exe`
- [ ] Verifiche manuali UI/build effettuate dall'utente (Task 7, 8, 9).
- [ ] Aggiornare la memoria `project_roadmap.md` con il completamento del Task 9.
