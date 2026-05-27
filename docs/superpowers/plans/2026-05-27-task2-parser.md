# Task 2 — Parser e Analizzatore Sintattico 8086 — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Implementare un parser testuale puro che legge codice sorgente Assembly 8086 multiriga, isola i segmenti `.stack`/`.data`/`.code` (ignorando `.model`), popola i vector di `StackData`/`DataSegment`/`CodeSegment` e produce una lista di errori di sintassi categorizzati.

**Architettura:** Tre nuovi moduli sotto `src/parser/`: `ParseResult.h` (tipi di output), `Tokens.{h,cpp}` (helper lessicali puri + tabelle opcode/registri), `Parser.{h,cpp}` (orchestrazione `parseSource`). Nessuna dipendenza da ImGui/GLFW/AppState: tutto unit-testabile via il target `tasm2_tests`. Le funzioni helper sono pure e testate una per una (TDD); l'orchestrazione è testata con sorgenti rappresentativi.

**Tech Stack:** C++11, CMake (MinGW), test con asserzioni `<cassert>` nel target `tasm2_tests`.

**Regole di stile tassative (valgono per OGNI blocco di codice, test inclusi):**
- Nessun commento nel codice, per nessun motivo.
- Nessun operatore ternario.
- Condizioni e variabili scritte per esteso e in chiaro.
- Costrutti più semplici possibili, leggibilità prima dell'ottimizzazione.
- Identificatori in inglese, messaggi di errore in italiano.

**Riferimento spec:** `docs/superpowers/specs/2026-05-27-task2-parser-design.md`.

---

## Struttura dei file

```
src/parser/
  ParseResult.h     ParseResult, ParseError, ParseErrorType            (Task 3)
  Tokens.h          dichiarazioni helper                                (Task 1)
  Tokens.cpp        trim/toUpper/stripComment/splitByComma              (Task 1)
                    isRegister/lookupOpCode/expectedOperandCount/
                    classifyValue/classifyOperand                       (Task 2)
  Parser.h          parseSource                                         (Task 3)
  Parser.cpp        orchestrazione + parseDataLine + parseCodeLine      (Task 3/4/5)
tests/
  test_logic.cpp    esteso con i test del parser                        (Task 1-5)
```

Il target app `TASM2_IDE` raccoglie i nuovi `.cpp` automaticamente (`GLOB_RECURSE src/*.cpp`). Il target `tasm2_tests` elenca esplicitamente i sorgenti: in questo Task si aggiungono `src/parser/Tokens.cpp` (Task 1) e `src/parser/Parser.cpp` (Task 3).

---

### Task 1: Tokens — helper di stringa

**Files:**
- Create: `src/parser/Tokens.h`
- Create: `src/parser/Tokens.cpp`
- Modify: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare `src/parser/Tokens.h` (tutte le dichiarazioni del modulo)**

```cpp
#ifndef TOKENS_H
#define TOKENS_H

#include <string>
#include <vector>
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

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

#endif
```

- [ ] **Step 2: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Aggiungere in cima al file (dopo gli include esistenti):
```cpp
#include <vector>
#include "parser/Tokens.h"
```

Aggiungere queste funzioni prima di `int main()`:
```cpp
void test_trim() {
    assert(Tokens::trim("  ciao  ") == "ciao");
    assert(Tokens::trim("\tx\t") == "x");
    assert(Tokens::trim("") == "");
}

void test_toUpper() {
    assert(Tokens::toUpper("MovAx") == "MOVAX");
    assert(Tokens::toUpper("123") == "123");
}

void test_stripComment() {
    assert(Tokens::stripComment("MOV AX, 5 ; commento") == "MOV AX, 5 ");
    assert(Tokens::stripComment("msg DB \"a;b\"") == "msg DB \"a;b\"");
    assert(Tokens::stripComment("; tutto") == "");
    assert(Tokens::stripComment("nessun commento") == "nessun commento");
}

void test_splitByComma() {
    std::vector<std::string> first = Tokens::splitByComma("1, 2, 3");
    assert(first.size() == 3);
    assert(first[0] == "1");
    assert(first[1] == "2");
    assert(first[2] == "3");
    std::vector<std::string> second = Tokens::splitByComma("\"a,b\", c");
    assert(second.size() == 2);
    assert(second[0] == "\"a,b\"");
    assert(second[1] == "c");
}
```

Aggiungere queste chiamate dentro `main()`, prima della riga `printf("All tests passed.\n");`:
```cpp
    test_trim();
    test_toUpper();
    test_stripComment();
    test_splitByComma();
```

- [ ] **Step 3: Aggiornare il target `tasm2_tests` in `CMakeLists.txt`**

Sostituire il blocco `add_executable(tasm2_tests ...)` con:
```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/app/AppState.cpp
    src/filesystem/FileManager.cpp
    src/app/Actions.cpp
    src/parser/Tokens.cpp
)
target_link_libraries(tasm2_tests comdlg32)
```

- [ ] **Step 4: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
```
Expected: errore (CMake non trova `src/parser/Tokens.cpp`, oppure errore di link `undefined reference to Tokens::trim`). Il file non esiste ancora.

- [ ] **Step 5: Creare `src/parser/Tokens.cpp` (solo gli helper di stringa)**

```cpp
#include "parser/Tokens.h"
#include <cctype>

std::string Tokens::trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && std::isspace((unsigned char)text[start])) {
        start = start + 1;
    }
    size_t end = text.size();
    while (end > start && std::isspace((unsigned char)text[end - 1])) {
        end = end - 1;
    }
    return text.substr(start, end - start);
}

std::string Tokens::toUpper(const std::string& text) {
    std::string result = text;
    for (size_t index = 0; index < result.size(); index = index + 1) {
        result[index] = (char)std::toupper((unsigned char)result[index]);
    }
    return result;
}

std::string Tokens::stripComment(const std::string& line) {
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < line.size(); index = index + 1) {
        char current = line[index];
        if (current == '\'' && insideDouble == false) {
            insideSingle = !insideSingle;
        }
        else if (current == '"' && insideSingle == false) {
            insideDouble = !insideDouble;
        }
        else if (current == ';' && insideSingle == false && insideDouble == false) {
            return line.substr(0, index);
        }
    }
    return line;
}

std::vector<std::string> Tokens::splitByComma(const std::string& text) {
    std::vector<std::string> parts;
    std::string current;
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < text.size(); index = index + 1) {
        char currentChar = text[index];
        if (currentChar == '\'' && insideDouble == false) {
            insideSingle = !insideSingle;
            current += currentChar;
        }
        else if (currentChar == '"' && insideSingle == false) {
            insideDouble = !insideDouble;
            current += currentChar;
        }
        else if (currentChar == ',' && insideSingle == false && insideDouble == false) {
            parts.push_back(trim(current));
            current = "";
        }
        else {
            current += currentChar;
        }
    }
    parts.push_back(trim(current));
    return parts;
}
```

- [ ] **Step 6: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 7: Commit**

```bash
git add src/parser/Tokens.h src/parser/Tokens.cpp tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: Tokens helper di stringa per il parser"
```

---

### Task 2: Tokens — classificazione e tabelle

**Files:**
- Modify: `src/parser/Tokens.cpp`
- Modify: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Aggiungere queste funzioni prima di `int main()`:
```cpp
void test_isRegister() {
    assert(Tokens::isRegister("AX") == true);
    assert(Tokens::isRegister("ax") == true);
    assert(Tokens::isRegister("SI") == true);
    assert(Tokens::isRegister("foo") == false);
}

void test_lookupOpCode() {
    OpCode code = OP_NONE;
    assert(Tokens::lookupOpCode("MOV", code) == true);
    assert(code == OP_MOV);
    assert(Tokens::lookupOpCode("jmp", code) == true);
    assert(code == OP_JMP);
    assert(Tokens::lookupOpCode("xyz", code) == false);
}

void test_expectedOperandCount() {
    assert(Tokens::expectedOperandCount(OP_MOV) == 2);
    assert(Tokens::expectedOperandCount(OP_JMP) == 1);
    assert(Tokens::expectedOperandCount(OP_NOP) == 0);
}

void test_classifyValue() {
    assert(Tokens::classifyValue("\"ciao\"") == VALUE_STRING);
    assert(Tokens::classifyValue("'A'") == VALUE_STRING);
    assert(Tokens::classifyValue("10") == VALUE_NUMBER);
    assert(Tokens::classifyValue("0Ah") == VALUE_NUMBER);
}

void test_classifyOperand() {
    assert(Tokens::classifyOperand("AX") == OPERAND_REGISTER);
    assert(Tokens::classifyOperand("5") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("0Ah") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("'A'") == OPERAND_IMMEDIATE);
    assert(Tokens::classifyOperand("[BX+SI]") == OPERAND_INDEXED);
    assert(Tokens::classifyOperand("var") == OPERAND_MEMORY);
    assert(Tokens::classifyOperand("") == OPERAND_NONE);
}
```

Aggiungere queste chiamate dentro `main()`, prima di `printf("All tests passed.\n");`:
```cpp
    test_isRegister();
    test_lookupOpCode();
    test_expectedOperandCount();
    test_classifyValue();
    test_classifyOperand();
```

- [ ] **Step 2: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake --build build --target tasm2_tests
```
Expected: errore di link `undefined reference to Tokens::isRegister` (e simili). Le funzioni non sono ancora definite.

- [ ] **Step 3: Implementare gli helper in `src/parser/Tokens.cpp`**

Aggiungere in fondo a `src/parser/Tokens.cpp`:
```cpp
bool Tokens::isRegister(const std::string& text) {
    std::string upper = toUpper(text);
    const char* registers[] = {
        "AX", "BX", "CX", "DX",
        "AL", "AH", "BL", "BH", "CL", "CH", "DL", "DH",
        "SI", "DI", "BP", "SP",
        "CS", "DS", "ES", "SS",
        "IP"
    };
    int count = (int)(sizeof(registers) / sizeof(registers[0]));
    for (int index = 0; index < count; index = index + 1) {
        if (upper == registers[index]) {
            return true;
        }
    }
    return false;
}

bool Tokens::lookupOpCode(const std::string& mnemonic, OpCode& outOpcode) {
    std::string upper = toUpper(mnemonic);
    struct Entry {
        const char* name;
        OpCode code;
    };
    static const Entry table[] = {
        {"MOV", OP_MOV}, {"XCHG", OP_XCHG}, {"PUSH", OP_PUSH}, {"POP", OP_POP},
        {"LEA", OP_LEA}, {"ADD", OP_ADD}, {"ADC", OP_ADC}, {"SUB", OP_SUB},
        {"SBB", OP_SBB}, {"INC", OP_INC}, {"DEC", OP_DEC}, {"MUL", OP_MUL},
        {"IMUL", OP_IMUL}, {"DIV", OP_DIV}, {"IDIV", OP_IDIV}, {"NEG", OP_NEG},
        {"CMP", OP_CMP}, {"AND", OP_AND}, {"OR", OP_OR}, {"XOR", OP_XOR},
        {"NOT", OP_NOT}, {"TEST", OP_TEST}, {"SHL", OP_SHL}, {"SHR", OP_SHR},
        {"SAR", OP_SAR}, {"ROL", OP_ROL}, {"ROR", OP_ROR}, {"RCL", OP_RCL},
        {"RCR", OP_RCR}, {"JMP", OP_JMP}, {"JE", OP_JE}, {"JNE", OP_JNE},
        {"JZ", OP_JZ}, {"JNZ", OP_JNZ}, {"JG", OP_JG}, {"JGE", OP_JGE},
        {"JL", OP_JL}, {"JLE", OP_JLE}, {"JA", OP_JA}, {"JAE", OP_JAE},
        {"JB", OP_JB}, {"JBE", OP_JBE}, {"JC", OP_JC}, {"JNC", OP_JNC},
        {"JO", OP_JO}, {"JNO", OP_JNO}, {"JS", OP_JS}, {"JNS", OP_JNS},
        {"LOOP", OP_LOOP}, {"CALL", OP_CALL}, {"RET", OP_RET}, {"INT", OP_INT},
        {"NOP", OP_NOP}, {"HLT", OP_HLT}
    };
    int count = (int)(sizeof(table) / sizeof(table[0]));
    for (int index = 0; index < count; index = index + 1) {
        if (upper == table[index].name) {
            outOpcode = table[index].code;
            return true;
        }
    }
    return false;
}

int Tokens::expectedOperandCount(OpCode opcode) {
    if (opcode == OP_MOV || opcode == OP_XCHG || opcode == OP_ADD || opcode == OP_ADC ||
        opcode == OP_SUB || opcode == OP_SBB || opcode == OP_CMP || opcode == OP_AND ||
        opcode == OP_OR || opcode == OP_XOR || opcode == OP_TEST || opcode == OP_LEA ||
        opcode == OP_SHL || opcode == OP_SHR || opcode == OP_SAR || opcode == OP_ROL ||
        opcode == OP_ROR || opcode == OP_RCL || opcode == OP_RCR) {
        return 2;
    }
    if (opcode == OP_RET || opcode == OP_NOP || opcode == OP_HLT) {
        return 0;
    }
    return 1;
}

ValueKind Tokens::classifyValue(const std::string& token) {
    std::string trimmed = trim(token);
    if (trimmed.size() > 0 && (trimmed[0] == '\'' || trimmed[0] == '"')) {
        return VALUE_STRING;
    }
    return VALUE_NUMBER;
}

OperandType Tokens::classifyOperand(const std::string& operand) {
    std::string trimmed = trim(operand);
    if (trimmed.empty()) {
        return OPERAND_NONE;
    }
    if (isRegister(trimmed)) {
        return OPERAND_REGISTER;
    }
    if (trimmed.find('[') != std::string::npos) {
        return OPERAND_INDEXED;
    }
    char first = trimmed[0];
    if (first == '\'') {
        return OPERAND_IMMEDIATE;
    }
    if (first >= '0' && first <= '9') {
        return OPERAND_IMMEDIATE;
    }
    return OPERAND_MEMORY;
}
```

- [ ] **Step 4: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```bash
git add src/parser/Tokens.cpp tests/test_logic.cpp
git commit -m "feat: Tokens classificazione operandi/valori e tabelle opcode"
```

---

### Task 3: Parser — ParseResult, routing sezioni, stack, commenti

**Files:**
- Create: `src/parser/ParseResult.h`
- Create: `src/parser/Parser.h`
- Create: `src/parser/Parser.cpp`
- Modify: `tests/test_logic.cpp`
- Modify: `CMakeLists.txt`

- [ ] **Step 1: Creare `src/parser/ParseResult.h`**

```cpp
#ifndef PARSE_RESULT_H
#define PARSE_RESULT_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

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

#endif
```

- [ ] **Step 2: Creare `src/parser/Parser.h`**

```cpp
#ifndef PARSER_H
#define PARSER_H

#include <string>
#include "parser/ParseResult.h"

namespace Parser {
    ParseResult parseSource(const std::string& source);
}

#endif
```

- [ ] **Step 3: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Aggiungere in cima al file (dopo gli include esistenti):
```cpp
#include "parser/Parser.h"
```

Aggiungere queste funzioni prima di `int main()`:
```cpp
void test_parse_sections_and_stack() {
    std::string source =
        ".model small\n"
        ".stack 100h\n"
        ".code\n"
        "; solo commento\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.stackLines.size() == 1);
    assert(result.stackLines[0].size == 256);
    assert(result.codeLines.size() == 1);
    assert(result.codeLines[0].isComment == true);
    assert(result.codeLines[0].commentText == "solo commento");
}

void test_parse_unknownSection() {
    std::string source = ".foo\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_SECTION);
    assert(result.errors[0].lineNumber == 1);
}

void test_parse_codeOutsideSection() {
    std::string source = "MOV AX, BX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_SECTION);
}
```

Aggiungere queste chiamate dentro `main()`, prima di `printf("All tests passed.\n");`:
```cpp
    test_parse_sections_and_stack();
    test_parse_unknownSection();
    test_parse_codeOutsideSection();
```

- [ ] **Step 4: Aggiornare il target `tasm2_tests` in `CMakeLists.txt`**

Sostituire il blocco `add_executable(tasm2_tests ...)` con:
```cmake
add_executable(tasm2_tests
    tests/test_logic.cpp
    src/app/AppState.cpp
    src/filesystem/FileManager.cpp
    src/app/Actions.cpp
    src/parser/Tokens.cpp
    src/parser/Parser.cpp
)
target_link_libraries(tasm2_tests comdlg32)
```

- [ ] **Step 5: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
```
Expected: errore (CMake non trova `src/parser/Parser.cpp` o link `undefined reference to Parser::parseSource`).

- [ ] **Step 6: Creare `src/parser/Parser.cpp` (orchestrazione + stub di parseDataLine/parseCodeLine)**

```cpp
#include "parser/Parser.h"
#include "parser/Tokens.h"

enum ParseSection {
    SECTION_NONE,
    SECTION_STACK,
    SECTION_DATA,
    SECTION_CODE
};

static std::vector<std::string> splitLines(const std::string& source) {
    std::vector<std::string> lines;
    std::string current;
    for (size_t index = 0; index < source.size(); index = index + 1) {
        char currentChar = source[index];
        if (currentChar == '\n') {
            lines.push_back(current);
            current = "";
        }
        else if (currentChar == '\r') {
        }
        else {
            current += currentChar;
        }
    }
    lines.push_back(current);
    return lines;
}

static bool startsWith(const std::string& text, const std::string& prefix) {
    if (text.size() < prefix.size()) {
        return false;
    }
    return text.compare(0, prefix.size(), prefix) == 0;
}

static std::string extractComment(const std::string& rawLine) {
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < rawLine.size(); index = index + 1) {
        char currentChar = rawLine[index];
        if (currentChar == '\'' && insideDouble == false) {
            insideSingle = !insideSingle;
        }
        else if (currentChar == '"' && insideSingle == false) {
            insideDouble = !insideDouble;
        }
        else if (currentChar == ';' && insideSingle == false && insideDouble == false) {
            return Tokens::trim(rawLine.substr(index + 1));
        }
    }
    return "";
}

static long parseInteger(const std::string& token, bool& ok) {
    std::string trimmed = Tokens::trim(token);
    ok = false;
    if (trimmed.empty()) {
        return 0;
    }
    std::string upper = Tokens::toUpper(trimmed);
    int base = 10;
    std::string digits = upper;
    char last = upper[upper.size() - 1];
    if (last == 'H') {
        base = 16;
        digits = upper.substr(0, upper.size() - 1);
    }
    else if (last == 'B') {
        base = 2;
        digits = upper.substr(0, upper.size() - 1);
    }
    if (digits.empty()) {
        return 0;
    }
    long value = 0;
    for (size_t index = 0; index < digits.size(); index = index + 1) {
        char currentChar = digits[index];
        int digitValue = 0;
        if (currentChar >= '0' && currentChar <= '9') {
            digitValue = currentChar - '0';
        }
        else if (currentChar >= 'A' && currentChar <= 'F') {
            digitValue = 10 + (currentChar - 'A');
        }
        else {
            return 0;
        }
        if (digitValue >= base) {
            return 0;
        }
        value = value * base + digitValue;
    }
    ok = true;
    return value;
}

static void addError(ParseResult& result, int lineNumber, const std::string& lineText,
                     const std::string& message, ParseErrorType type) {
    ParseError error;
    error.lineNumber = lineNumber;
    error.lineText = lineText;
    error.message = message;
    error.type = type;
    result.errors.push_back(error);
}

static void parseDataLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
}

static void parseCodeLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
}

ParseResult Parser::parseSource(const std::string& source) {
    ParseResult result;
    std::vector<std::string> lines = splitLines(source);
    ParseSection currentSection = SECTION_NONE;

    for (size_t index = 0; index < lines.size(); index = index + 1) {
        int lineNumber = (int)(index + 1);
        const std::string& rawLine = lines[index];
        std::string originalTrimmed = Tokens::trim(rawLine);
        std::string withoutComment = Tokens::trim(Tokens::stripComment(rawLine));

        if (originalTrimmed.empty()) {
            continue;
        }

        if (withoutComment.empty()) {
            if (currentSection == SECTION_CODE) {
                CodeSegment segment;
                segment.opcode = OP_NONE;
                segment.operand1 = "";
                segment.operand2 = "";
                segment.op1Type = OPERAND_NONE;
                segment.op2Type = OPERAND_NONE;
                segment.isLabel = false;
                segment.labelName = "";
                segment.isComment = true;
                segment.commentText = extractComment(rawLine);
                result.codeLines.push_back(segment);
            }
            continue;
        }

        std::string upperLine = Tokens::toUpper(withoutComment);
        if (withoutComment[0] == '.') {
            if (upperLine == ".MODEL" || startsWith(upperLine, ".MODEL ")) {
                currentSection = SECTION_NONE;
            }
            else if (upperLine == ".STACK" || startsWith(upperLine, ".STACK ")) {
                currentSection = SECTION_STACK;
                StackData stackData;
                stackData.directive = ".stack";
                stackData.hasStart = false;
                std::string rest = Tokens::trim(withoutComment.substr(6));
                if (rest.empty()) {
                    stackData.size = 0;
                }
                else {
                    bool ok = false;
                    long value = parseInteger(rest, ok);
                    if (ok) {
                        stackData.size = (int)value;
                    }
                    else {
                        stackData.size = 0;
                    }
                }
                result.stackLines.push_back(stackData);
            }
            else if (upperLine == ".DATA") {
                currentSection = SECTION_DATA;
            }
            else if (upperLine == ".CODE") {
                currentSection = SECTION_CODE;
            }
            else {
                addError(result, lineNumber, rawLine, "Direttiva di sezione sconosciuta", ERR_UNKNOWN_SECTION);
            }
            continue;
        }

        if (currentSection == SECTION_DATA) {
            parseDataLine(result, withoutComment, lineNumber, rawLine);
        }
        else if (currentSection == SECTION_CODE) {
            parseCodeLine(result, withoutComment, lineNumber, rawLine);
        }
        else {
            addError(result, lineNumber, rawLine, "Istruzione fuori da una sezione valida", ERR_UNKNOWN_SECTION);
        }
    }

    return result;
}
```

- [ ] **Step 7: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake -S . -B build
cmake --build build --target tasm2_tests
./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 8: Commit**

```bash
git add src/parser/ParseResult.h src/parser/Parser.h src/parser/Parser.cpp tests/test_logic.cpp CMakeLists.txt
git commit -m "feat: Parser orchestrazione sezioni, stack e righe di commento"
```

---

### Task 4: Parser — parsing del segmento .data

**Files:**
- Modify: `src/parser/Parser.cpp`
- Modify: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Aggiungere queste funzioni prima di `int main()`:
```cpp
void test_parse_data_variants() {
    std::string source =
        ".data\n"
        "num DB 5\n"
        "uninit DW ?\n"
        "arr DB 1, 2, 3\n"
        "buf DB 10 DUP(0)\n"
        "msg DB \"ciao\", 0\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.dataLines.size() == 5);

    assert(result.dataLines[0].name == "num");
    assert(result.dataLines[0].type == TYPE_DB);
    assert(result.dataLines[0].initValue == "5");
    assert(result.dataLines[0].isArray == false);
    assert(result.dataLines[0].isDup == false);

    assert(result.dataLines[1].name == "uninit");
    assert(result.dataLines[1].type == TYPE_DW);
    assert(result.dataLines[1].initValue == "?");

    assert(result.dataLines[2].name == "arr");
    assert(result.dataLines[2].isArray == true);
    assert(result.dataLines[2].elements.size() == 3);
    assert(result.dataLines[2].elements[1] == "2");

    assert(result.dataLines[3].name == "buf");
    assert(result.dataLines[3].isDup == true);
    assert(result.dataLines[3].dupCount == 10);
    assert(result.dataLines[3].dupValue == "0");

    assert(result.dataLines[4].name == "msg");
    assert(result.dataLines[4].isArray == true);
    assert(result.dataLines[4].elements.size() == 2);
    assert(result.dataLines[4].elements[0] == "\"ciao\"");
    assert(result.dataLines[4].kind == VALUE_STRING);
}

void test_parse_data_badDirective() {
    std::string source =
        ".data\n"
        "x DQ 1\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_BAD_DATA_DIRECTIVE);
    assert(result.dataLines.empty());
}

void test_parse_data_badArray() {
    std::string source =
        ".data\n"
        "arr DB 1,,2\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_BAD_ARRAY);
    assert(result.dataLines.empty());
}
```

Aggiungere queste chiamate dentro `main()`, prima di `printf("All tests passed.\n");`:
```cpp
    test_parse_data_variants();
    test_parse_data_badDirective();
    test_parse_data_badArray();
```

- [ ] **Step 2: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe
```
Expected: fallimento di un'asserzione in `test_parse_data_variants` (lo stub di `parseDataLine` non popola nulla → `dataLines.size()` è 0, non 5). Il programma termina con errore di assert.

- [ ] **Step 3: Implementare `parseDataLine` in `src/parser/Parser.cpp`**

Sostituire l'intera funzione stub:
```cpp
static void parseDataLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
}
```
con:
```cpp
static void parseDataLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
    std::string working = Tokens::trim(line);
    size_t firstSpace = working.find_first_of(" \t");
    if (firstSpace == std::string::npos) {
        addError(result, lineNumber, rawLine, "Direttiva dati non valida (atteso DB, DW o DD)", ERR_BAD_DATA_DIRECTIVE);
        return;
    }
    std::string name = working.substr(0, firstSpace);
    std::string afterName = Tokens::trim(working.substr(firstSpace));
    size_t secondSpace = afterName.find_first_of(" \t");
    std::string directiveToken;
    std::string rest;
    if (secondSpace == std::string::npos) {
        directiveToken = afterName;
        rest = "";
    }
    else {
        directiveToken = afterName.substr(0, secondSpace);
        rest = Tokens::trim(afterName.substr(secondSpace));
    }

    std::string upperDirective = Tokens::toUpper(directiveToken);
    DataType dataType = TYPE_DB;
    if (upperDirective == "DB") {
        dataType = TYPE_DB;
    }
    else if (upperDirective == "DW") {
        dataType = TYPE_DW;
    }
    else if (upperDirective == "DD") {
        dataType = TYPE_DD;
    }
    else {
        addError(result, lineNumber, rawLine, "Direttiva dati non valida (atteso DB, DW o DD)", ERR_BAD_DATA_DIRECTIVE);
        return;
    }

    if (rest.empty()) {
        addError(result, lineNumber, rawLine, "Direttiva dati non valida (atteso DB, DW o DD)", ERR_BAD_DATA_DIRECTIVE);
        return;
    }

    DataSegment segment;
    segment.name = name;
    segment.type = dataType;
    segment.initValue = "";
    segment.kind = VALUE_NUMBER;
    segment.isArray = false;
    segment.isDup = false;
    segment.dupCount = 0;
    segment.dupValue = "";

    if (rest == "?") {
        segment.initValue = "?";
        result.dataLines.push_back(segment);
        return;
    }

    bool startsWithQuote = (rest[0] == '\'' || rest[0] == '"');
    std::string upperRest = Tokens::toUpper(rest);
    size_t dupPos = upperRest.find("DUP");
    if (startsWithQuote == false && dupPos != std::string::npos) {
        std::string countPart = Tokens::trim(rest.substr(0, dupPos));
        std::string afterDup = Tokens::trim(rest.substr(dupPos + 3));
        size_t openParen = afterDup.find('(');
        size_t closeParen = afterDup.rfind(')');
        bool ok = false;
        long countValue = parseInteger(countPart, ok);
        if (ok == false || openParen == std::string::npos || closeParen == std::string::npos || closeParen < openParen) {
            addError(result, lineNumber, rawLine, "Sintassi array non valida", ERR_BAD_ARRAY);
            return;
        }
        std::string dupValue = Tokens::trim(afterDup.substr(openParen + 1, closeParen - openParen - 1));
        segment.isDup = true;
        segment.dupCount = (int)countValue;
        segment.dupValue = dupValue;
        segment.kind = Tokens::classifyValue(dupValue);
        result.dataLines.push_back(segment);
        return;
    }

    std::vector<std::string> elements = Tokens::splitByComma(rest);
    if (elements.size() > 1) {
        bool hasEmpty = false;
        for (size_t index = 0; index < elements.size(); index = index + 1) {
            if (elements[index].empty()) {
                hasEmpty = true;
            }
        }
        if (hasEmpty) {
            addError(result, lineNumber, rawLine, "Sintassi array non valida", ERR_BAD_ARRAY);
            return;
        }
        segment.isArray = true;
        segment.elements = elements;
        segment.kind = Tokens::classifyValue(elements[0]);
        result.dataLines.push_back(segment);
        return;
    }

    segment.initValue = rest;
    segment.kind = Tokens::classifyValue(rest);
    result.dataLines.push_back(segment);
}
```

- [ ] **Step 4: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```bash
git add src/parser/Parser.cpp tests/test_logic.cpp
git commit -m "feat: parsing del segmento .data (valori, array, DUP, errori)"
```

---

### Task 5: Parser — parsing del segmento .code

**Files:**
- Modify: `src/parser/Parser.cpp`
- Modify: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test che falliscono — aggiungere a `tests/test_logic.cpp`**

Aggiungere queste funzioni prima di `int main()`:
```cpp
void test_parse_code_variants() {
    std::string source =
        ".code\n"
        "start:\n"
        "MOV AX, BX\n"
        "INC CX\n"
        "loop1: ADD AX, 5\n"
        "NOP\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    assert(result.codeLines.size() == 5);

    assert(result.codeLines[0].isLabel == true);
    assert(result.codeLines[0].labelName == "start");
    assert(result.codeLines[0].opcode == OP_NONE);

    assert(result.codeLines[1].opcode == OP_MOV);
    assert(result.codeLines[1].operand1 == "AX");
    assert(result.codeLines[1].op1Type == OPERAND_REGISTER);
    assert(result.codeLines[1].operand2 == "BX");
    assert(result.codeLines[1].op2Type == OPERAND_REGISTER);

    assert(result.codeLines[2].opcode == OP_INC);
    assert(result.codeLines[2].operand1 == "CX");

    assert(result.codeLines[3].isLabel == true);
    assert(result.codeLines[3].labelName == "loop1");
    assert(result.codeLines[3].opcode == OP_ADD);
    assert(result.codeLines[3].op2Type == OPERAND_IMMEDIATE);

    assert(result.codeLines[4].opcode == OP_NOP);
}

void test_parse_code_unknownOpcode() {
    std::string source =
        ".code\n"
        "FOO AX, BX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_UNKNOWN_OPCODE);
    assert(result.codeLines.empty());
}

void test_parse_code_missingOperand() {
    std::string source =
        ".code\n"
        "MOV AX\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.size() == 1);
    assert(result.errors[0].type == ERR_MISSING_OPERAND);
    assert(result.codeLines.empty());
}
```

Aggiungere queste chiamate dentro `main()`, prima di `printf("All tests passed.\n");`:
```cpp
    test_parse_code_variants();
    test_parse_code_unknownOpcode();
    test_parse_code_missingOperand();
```

- [ ] **Step 2: Eseguire il test per verificare che FALLISCE**

Run:
```bash
cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe
```
Expected: fallimento di un'asserzione in `test_parse_code_variants` (lo stub di `parseCodeLine` non popola nulla → `codeLines.size()` è 0, non 5).

- [ ] **Step 3: Implementare `parseCodeLine` in `src/parser/Parser.cpp`**

Sostituire l'intera funzione stub:
```cpp
static void parseCodeLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
}
```
con:
```cpp
static void parseCodeLine(ParseResult& result, const std::string& line, int lineNumber,
                          const std::string& rawLine) {
    std::string working = Tokens::trim(line);

    bool isLabel = false;
    std::string labelName;
    size_t firstWhitespace = working.find_first_of(" \t");
    size_t colonPos = working.find(':');
    if (colonPos != std::string::npos && (firstWhitespace == std::string::npos || colonPos < firstWhitespace)) {
        labelName = Tokens::trim(working.substr(0, colonPos));
        isLabel = true;
        working = Tokens::trim(working.substr(colonPos + 1));
    }

    if (working.empty()) {
        CodeSegment segment;
        segment.opcode = OP_NONE;
        segment.operand1 = "";
        segment.operand2 = "";
        segment.op1Type = OPERAND_NONE;
        segment.op2Type = OPERAND_NONE;
        segment.isLabel = isLabel;
        segment.labelName = labelName;
        segment.isComment = false;
        segment.commentText = "";
        result.codeLines.push_back(segment);
        return;
    }

    size_t mnemonicSpace = working.find_first_of(" \t");
    std::string mnemonic;
    std::string rest;
    if (mnemonicSpace == std::string::npos) {
        mnemonic = working;
        rest = "";
    }
    else {
        mnemonic = working.substr(0, mnemonicSpace);
        rest = Tokens::trim(working.substr(mnemonicSpace));
    }

    OpCode opcode = OP_NONE;
    bool found = Tokens::lookupOpCode(mnemonic, opcode);
    if (found == false) {
        addError(result, lineNumber, rawLine, "Istruzione sconosciuta", ERR_UNKNOWN_OPCODE);
        return;
    }

    std::string operand1 = "";
    std::string operand2 = "";
    int operandCount = 0;
    if (rest.empty() == false) {
        std::vector<std::string> operands = Tokens::splitByComma(rest);
        operandCount = (int)operands.size();
        if (operands.size() >= 1) {
            operand1 = operands[0];
        }
        if (operands.size() >= 2) {
            operand2 = operands[1];
        }
    }

    int required = Tokens::expectedOperandCount(opcode);
    if (operandCount < required) {
        addError(result, lineNumber, rawLine, "Operandi mancanti", ERR_MISSING_OPERAND);
        return;
    }

    CodeSegment segment;
    segment.opcode = opcode;
    segment.operand1 = operand1;
    segment.operand2 = operand2;
    segment.op1Type = Tokens::classifyOperand(operand1);
    segment.op2Type = Tokens::classifyOperand(operand2);
    segment.isLabel = isLabel;
    segment.labelName = labelName;
    segment.isComment = false;
    segment.commentText = "";
    result.codeLines.push_back(segment);
}
```

- [ ] **Step 4: Eseguire il test per verificare che PASSA**

Run:
```bash
cmake --build build --target tasm2_tests && ./build/tasm2_tests.exe
```
Expected: `All tests passed.`

- [ ] **Step 5: Verificare che l'app compili ancora (i nuovi .cpp entrano nel target via GLOB)**

Run:
```bash
cmake -S . -B build
cmake --build build --target TASM2_IDE
```
Expected: build riuscita. Il parser è compilato nell'eseguibile ma non ancora richiamato (il cablaggio nell'IDE è fuori scope per Task 2).

- [ ] **Step 6: Commit**

```bash
git add src/parser/Parser.cpp tests/test_logic.cpp
git commit -m "feat: parsing del segmento .code (etichette, opcode, operandi, errori)"
```

---

## Copertura rispetto alla spec

- **ParseResult / ParseError / ParseErrorType** → Task 3 (ParseResult.h).
- **Helper puri (trim, toUpper, stripComment, splitByComma)** → Task 1.
- **isRegister, lookupOpCode, expectedOperandCount, classifyValue, classifyOperand** → Task 2.
- **parseSource: divisione righe, sezioni .model/.stack/.data/.code, sezione sconosciuta, righe vuote, righe di solo commento** → Task 3.
- **.stack (StackData, size)** → Task 3.
- **.data (singolo, ?, array virgole, DUP, stringa; errori BAD_DATA_DIRECTIVE e BAD_ARRAY)** → Task 4.
- **.code (etichette, opcode, due operandi + tipo, commenti esclusi; errori UNKNOWN_OPCODE e MISSING_OPERAND)** → Task 3 (commenti/etichette via orchestrazione) + Task 5 (istruzioni).
- **Raccolta di tutti gli errori senza fermarsi al primo** → Task 3 (addError + prosecuzione del ciclo).

## Fuori scope (Task 2)

- Cablaggio in `AppState`/IDE (popolamento vector di stato, evidenziazione errori nell'editor).
- Risoluzione semantica (tabella simboli, validazione target di salto).
- Supporto a `end <label>` / `hasStart`.
- Esecuzione/simulazione.
