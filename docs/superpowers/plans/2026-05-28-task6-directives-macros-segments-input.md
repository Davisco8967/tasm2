# Task 6 — Direttive, Macro, Registri di Segmento e Input — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Espandere parser ed emulatore 8086 con: gestione delle direttive standard (no falsi errori), macro con parametri posizionali, registri di segmento CS/DS/ES/SS, e input da tastiera interattivo con blocco dell'auto-play.

**Architecture:** Le macro sono espanse da un nuovo modulo puro `src/parser/Macros` in un pre-pass che `Parser::parseSource` invoca prima del parsing normale (executor e UI invariati a valle). Le direttive standard sono ignorate via whitelist nel parser. CS/DS/ES/SS diventano registri reali in `MachineState`/`Registers` (inerti sull'indirizzamento). L'input riusa il meccanismo `waitingForInput` esistente del motore, aggiungendo i servizi DOS 08h/07h e la UI (console + casella input).

**Tech Stack:** C++11, ImGui+GLFW+OpenGL3, CMake (MinGW Makefiles, g++ MSYS2). Test puri nel target `tasm2_tests` (`<cassert>`).

**Vincoli di stile (tassativi):** nessun commento nel codice (test inclusi); vietato l'operatore ternario; identificatori in inglese, stringhe in italiano; nomi estesi; un solo scopo per file. (Un linter riformatta le graffe in stile Allman: non è un problema, scrivi normalmente.)

**Comandi (dalla root `C:/Users/earld/Documents/TASM2_IDE`):**
- Riconfigura (dopo nuovi file o modifiche a `CMakeLists.txt`): `cmake -S . -B build -G "MinGW Makefiles"`
- Build test: `cmake --build build --target tasm2_tests`
- Esegui test: `./build/tasm2_tests.exe`
- Build app: `cmake --build build --target TASM2_IDE`
- Esegui app: `./build/TASM2_IDE.exe`
- Identità git (override per-comando, niente modifiche alla config): `git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" ...`

---

## File Structure

- `src/parser/Macros.{h,cpp}` (NUOVO) — `SourceLine`, `MacroError`, `Macros::expand`. Puro, no ImGui.
- `src/parser/ParseResult.h` (MODIFICA) — `ERR_MACRO`.
- `src/parser/Parser.cpp` (MODIFICA) — pre-pass macro + whitelist direttive + numerazione errori su riga originale.
- `src/executor/MachineState.h` (MODIFICA) — campi `cs/ds/es/ss`.
- `src/executor/Registers.cpp` (MODIFICA) — CS/DS/ES/SS in `is16BitRegister`/`read16`/`write16`.
- `src/executor/Operands.cpp` (MODIFICA) — `@data`/`@code`/`@stack` in `readOperand`.
- `src/executor/Executor.cpp` (MODIFICA) — init segmenti, servizi INT 08h/07h.
- `src/ui/ExecutorScreen.cpp` (MODIFICA) — blocco Segmenti, pannello console + casella input, guardie `waitingForInput`.
- `src/ui/Shortcuts.cpp` (MODIFICA) — guardia `waitingForInput` su freccia destra/spazio.
- `CMakeLists.txt` (MODIFICA) — `src/parser/Macros.cpp` nel target `tasm2_tests`.
- `tests/test_logic.cpp` (MODIFICA) — test.

---

## Task 1: Modulo Macros (espansione, TDD)

**Files:**
- Create: `src/parser/Macros.h`, `src/parser/Macros.cpp`
- Modify: `src/parser/ParseResult.h`, `CMakeLists.txt`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Aggiungere `ERR_MACRO` in `src/parser/ParseResult.h`**

Nell'enum `ParseErrorType`, aggiungere `ERR_MACRO` come ultimo valore:

```cpp
enum ParseErrorType {
    ERR_UNKNOWN_SECTION,
    ERR_BAD_DATA_DIRECTIVE,
    ERR_BAD_ARRAY,
    ERR_UNKNOWN_OPCODE,
    ERR_MISSING_OPERAND,
    ERR_MACRO
};
```

- [ ] **Step 2: Creare `src/parser/Macros.h`**

```cpp
#ifndef MACROS_H
#define MACROS_H

#include <string>
#include <vector>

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

#endif
```

- [ ] **Step 3: Aggiungere `src/parser/Macros.cpp` al target test in `CMakeLists.txt`**

Nella lista di `add_executable(tasm2_tests ...)`, aggiungere `src/parser/Macros.cpp` subito dopo `src/parser/Parser.cpp`:

```cmake
    src/parser/Tokens.cpp
    src/parser/Parser.cpp
    src/parser/Macros.cpp
    src/docs/Documentation.cpp
```

- [ ] **Step 4: Scrivere i test in `tests/test_logic.cpp`**

Aggiungere `#include "parser/Macros.h"` nel blocco include (dopo `#include "ui/ValueFormat.h"`), poi aggiungere prima di `int main()`:

```cpp
void test_macro_no_params() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"clear MACRO", 1});
    input.push_back(SourceLine{"xor ax, ax", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"clear", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "xor ax, ax");
    assert(out[0].originalLineNumber == 4);
}

void test_macro_with_params() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"saluta MACRO destinatario", 1});
    input.push_back(SourceLine{"mov dx, offset destinatario", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"saluta msg", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "mov dx, offset msg");
}

void test_macro_whole_word_substitution() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"m MACRO a", 1});
    input.push_back(SourceLine{"mov ax, a", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"m 5", 4});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(out.size() == 1);
    assert(out[0].text == "mov ax, 5");
}

void test_macro_multiple_calls() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"inc2 MACRO r", 1});
    input.push_back(SourceLine{"inc r", 2});
    input.push_back(SourceLine{"inc r", 3});
    input.push_back(SourceLine{"ENDM", 4});
    input.push_back(SourceLine{"inc2 ax", 5});
    input.push_back(SourceLine{"inc2 bx", 6});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(out.size() == 4);
    assert(out[0].text == "inc ax");
    assert(out[1].text == "inc ax");
    assert(out[2].text == "inc bx");
    assert(out[3].text == "inc bx");
}

void test_macro_nested() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"inner MACRO", 1});
    input.push_back(SourceLine{"inc ax", 2});
    input.push_back(SourceLine{"ENDM", 3});
    input.push_back(SourceLine{"outer MACRO", 4});
    input.push_back(SourceLine{"inner", 5});
    input.push_back(SourceLine{"ENDM", 6});
    input.push_back(SourceLine{"outer", 7});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.empty());
    assert(out.size() == 1);
    assert(out[0].text == "inc ax");
    assert(out[0].originalLineNumber == 7);
}

void test_macro_endm_without_macro() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"ENDM", 1});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.size() == 1);
    assert(errors[0].lineNumber == 1);
}

void test_macro_unterminated() {
    std::vector<SourceLine> input;
    input.push_back(SourceLine{"m MACRO", 1});
    input.push_back(SourceLine{"inc ax", 2});
    std::vector<MacroError> errors;
    std::vector<SourceLine> out = Macros::expand(input, errors);
    assert(errors.size() == 1);
}
```

Registrare in `main()` (dopo l'ultima `test_autoplay_*` o in fondo prima di `printf`):

```cpp
    test_macro_no_params();
    test_macro_with_params();
    test_macro_whole_word_substitution();
    test_macro_multiple_calls();
    test_macro_nested();
    test_macro_endm_without_macro();
    test_macro_unterminated();
```

- [ ] **Step 5: Riconfigurare e verificare il fallimento**

Run: `cmake -S . -B build -G "MinGW Makefiles" >/dev/null; cmake --build build --target tasm2_tests 2>&1 | tail -8`
Expected: errore (CMake non trova `src/parser/Macros.cpp` oppure simboli `Macros::expand` non definiti).

- [ ] **Step 6: Implementare `src/parser/Macros.cpp`**

```cpp
#include "parser/Macros.h"
#include "parser/Tokens.h"

namespace {
    const int MAX_EXPANSION = 50;

    struct MacroDef {
        std::string name;
        std::vector<std::string> params;
        std::vector<std::string> body;
    };

    std::string firstWord(const std::string& line) {
        std::string trimmed = Tokens::trim(line);
        size_t space = trimmed.find_first_of(" \t");
        if (space == std::string::npos) {
            return trimmed;
        }
        return trimmed.substr(0, space);
    }

    std::string secondWord(const std::string& line) {
        std::string trimmed = Tokens::trim(line);
        size_t space = trimmed.find_first_of(" \t");
        if (space == std::string::npos) {
            return "";
        }
        std::string rest = Tokens::trim(trimmed.substr(space));
        size_t space2 = rest.find_first_of(" \t");
        if (space2 == std::string::npos) {
            return rest;
        }
        return rest.substr(0, space2);
    }

    void splitLabel(const std::string& line, std::string& label, std::string& rest) {
        std::string trimmed = Tokens::trim(line);
        size_t firstWhitespace = trimmed.find_first_of(" \t");
        size_t colon = trimmed.find(':');
        if (colon != std::string::npos && (firstWhitespace == std::string::npos || colon < firstWhitespace)) {
            label = trimmed.substr(0, colon + 1);
            rest = Tokens::trim(trimmed.substr(colon + 1));
        }
        else {
            label = "";
            rest = trimmed;
        }
    }

    bool isIdentifierChar(char value) {
        if (value >= 'a' && value <= 'z') {
            return true;
        }
        if (value >= 'A' && value <= 'Z') {
            return true;
        }
        if (value >= '0' && value <= '9') {
            return true;
        }
        if (value == '_') {
            return true;
        }
        if (value == '@') {
            return true;
        }
        return false;
    }

    std::string substituteParams(const std::string& line,
                                 const std::vector<std::string>& params,
                                 const std::vector<std::string>& args) {
        std::string result;
        size_t index = 0;
        while (index < line.size()) {
            char current = line[index];
            if (isIdentifierChar(current)) {
                size_t start = index;
                while (index < line.size() && isIdentifierChar(line[index])) {
                    index = index + 1;
                }
                std::string token = line.substr(start, index - start);
                std::string upperToken = Tokens::toUpper(token);
                bool replaced = false;
                for (size_t paramIndex = 0; paramIndex < params.size(); paramIndex = paramIndex + 1) {
                    if (Tokens::toUpper(params[paramIndex]) == upperToken) {
                        if (paramIndex < args.size()) {
                            result += args[paramIndex];
                        }
                        replaced = true;
                        break;
                    }
                }
                if (replaced == false) {
                    result += token;
                }
            }
            else {
                result += current;
                index = index + 1;
            }
        }
        return result;
    }

    int findMacro(const std::vector<MacroDef>& macros, const std::string& upperName) {
        for (size_t index = 0; index < macros.size(); index = index + 1) {
            if (macros[index].name == upperName) {
                return (int)index;
            }
        }
        return -1;
    }

    std::vector<std::string> splitArguments(const std::string& text) {
        std::vector<std::string> result;
        std::string trimmed = Tokens::trim(text);
        if (trimmed.empty()) {
            return result;
        }
        std::vector<std::string> raw = Tokens::splitByComma(trimmed);
        for (size_t index = 0; index < raw.size(); index = index + 1) {
            result.push_back(Tokens::trim(raw[index]));
        }
        return result;
    }
}

std::vector<SourceLine> Macros::expand(const std::vector<SourceLine>& input,
                                       std::vector<MacroError>& errors) {
    std::vector<MacroDef> macros;
    std::vector<SourceLine> stripped;

    bool insideMacro = false;
    MacroDef current;
    int macroStartLine = 0;

    for (size_t index = 0; index < input.size(); index = index + 1) {
        const SourceLine& sourceLine = input[index];
        std::string noComment = Tokens::trim(Tokens::stripComment(sourceLine.text));
        std::string upperFirst = Tokens::toUpper(firstWord(noComment));
        std::string upperSecond = Tokens::toUpper(secondWord(noComment));

        if (insideMacro) {
            if (upperFirst == "ENDM") {
                macros.push_back(current);
                insideMacro = false;
                current = MacroDef();
            }
            else {
                current.body.push_back(sourceLine.text);
            }
            continue;
        }

        if (upperSecond == "MACRO") {
            insideMacro = true;
            macroStartLine = sourceLine.originalLineNumber;
            current = MacroDef();
            std::string name = firstWord(noComment);
            std::string afterName = Tokens::trim(noComment.substr(name.size()));
            std::string paramsPart = Tokens::trim(afterName.substr(firstWord(afterName).size()));
            current.name = Tokens::toUpper(name);
            current.params = splitArguments(paramsPart);
            continue;
        }

        if (upperFirst == "ENDM") {
            MacroError error;
            error.lineNumber = sourceLine.originalLineNumber;
            error.message = "ENDM senza una MACRO aperta";
            errors.push_back(error);
            continue;
        }

        stripped.push_back(sourceLine);
    }

    if (insideMacro) {
        MacroError error;
        error.lineNumber = macroStartLine;
        error.message = "MACRO non chiusa (manca ENDM)";
        errors.push_back(error);
    }

    std::vector<SourceLine> currentLines = stripped;
    int depth = 0;
    bool expandedSomething = true;
    while (expandedSomething && depth < MAX_EXPANSION) {
        expandedSomething = false;
        std::vector<SourceLine> nextLines;
        for (size_t index = 0; index < currentLines.size(); index = index + 1) {
            const SourceLine& sourceLine = currentLines[index];
            std::string noComment = Tokens::trim(Tokens::stripComment(sourceLine.text));
            std::string label;
            std::string rest;
            splitLabel(noComment, label, rest);
            std::string callName = Tokens::toUpper(firstWord(rest));
            int macroIndex = findMacro(macros, callName);
            if (macroIndex >= 0) {
                expandedSomething = true;
                const MacroDef& definition = macros[macroIndex];
                std::string argsPart = Tokens::trim(rest.substr(firstWord(rest).size()));
                std::vector<std::string> args = splitArguments(argsPart);
                for (size_t bodyIndex = 0; bodyIndex < definition.body.size(); bodyIndex = bodyIndex + 1) {
                    std::string expandedText = substituteParams(definition.body[bodyIndex], definition.params, args);
                    if (bodyIndex == 0 && label.empty() == false) {
                        expandedText = label + " " + expandedText;
                    }
                    SourceLine out;
                    out.text = expandedText;
                    out.originalLineNumber = sourceLine.originalLineNumber;
                    nextLines.push_back(out);
                }
            }
            else {
                nextLines.push_back(sourceLine);
            }
        }
        currentLines = nextLines;
        depth = depth + 1;
    }

    if (expandedSomething && depth >= MAX_EXPANSION) {
        MacroError error;
        error.lineNumber = 0;
        error.message = "Espansione macro troppo profonda (ricorsione?)";
        errors.push_back(error);
    }

    return currentLines;
}
```

- [ ] **Step 7: Build ed esecuzione test**

Run: `cmake -S . -B build -G "MinGW Makefiles" >/dev/null; cmake --build build --target tasm2_tests 2>&1 | tail -4 && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 8: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/parser/Macros.h src/parser/Macros.cpp src/parser/ParseResult.h CMakeLists.txt tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: modulo Macros (espansione con parametri posizionali)"
```

---

## Task 2: Integrazione parser — macro + whitelist direttive

**Files:**
- Modify: `src/parser/Parser.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test in `tests/test_logic.cpp`**

Aggiungere prima di `int main()`:

```cpp
void test_parse_standard_directives_no_errors() {
    std::string source =
        ".model small\n"
        ".386\n"
        ".stack 100h\n"
        ".data\n"
        "msg db \"Hi$\"\n"
        ".code\n"
        "start:\n"
        "mov ax, @data\n"
        "mov ds, ax\n"
        "main proc\n"
        "mov ah, 4Ch\n"
        "int 21h\n"
        "main endp\n"
        "end start\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
}

void test_parse_unknown_directive_still_errors() {
    ParseResult result = Parser::parseSource(".code\n.pippo\n");
    assert(result.errors.empty() == false);
}

void test_parse_macro_expanded_in_code() {
    std::string source =
        ".data\n"
        "msg db \"Hi$\"\n"
        ".code\n"
        "stampa MACRO testo\n"
        "mov dx, offset testo\n"
        "mov ah, 09h\n"
        "int 21h\n"
        "ENDM\n"
        "stampa msg\n"
        "mov ah, 4Ch\n"
        "int 21h\n";
    ParseResult result = Parser::parseSource(source);
    assert(result.errors.empty());
    int movCount = 0;
    int intCount = 0;
    for (size_t index = 0; index < result.codeLines.size(); index = index + 1) {
        if (result.codeLines[index].opcode == OP_MOV) {
            movCount = movCount + 1;
        }
        if (result.codeLines[index].opcode == OP_INT) {
            intCount = intCount + 1;
        }
    }
    assert(movCount == 2);
    assert(intCount == 2);
}
```

Registrare in `main()`:

```cpp
    test_parse_standard_directives_no_errors();
    test_parse_unknown_directive_still_errors();
    test_parse_macro_expanded_in_code();
```

- [ ] **Step 2: Build e verifica fallimento**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -6 && ./build/tasm2_tests.exe`
Expected: una o più assert falliscono (es. `main proc`/`end start`/`.386` generano errori, oppure la macro non è espansa).

- [ ] **Step 3: Aggiungere include e helper whitelist in `src/parser/Parser.cpp`**

In cima, dopo `#include "parser/Tokens.h"`, aggiungere:

```cpp
#include "parser/Macros.h"
```

Aggiungere questi helper statici prima di `ParseResult Parser::parseSource(...)` (dopo `addError`):

```cpp
static std::string firstToken(const std::string& upperLine) {
    std::string trimmed = Tokens::trim(upperLine);
    size_t space = trimmed.find_first_of(" \t");
    if (space == std::string::npos) {
        return trimmed;
    }
    return trimmed.substr(0, space);
}

static std::string secondToken(const std::string& upperLine) {
    std::string trimmed = Tokens::trim(upperLine);
    size_t space = trimmed.find_first_of(" \t");
    if (space == std::string::npos) {
        return "";
    }
    std::string rest = Tokens::trim(trimmed.substr(space));
    size_t space2 = rest.find_first_of(" \t");
    if (space2 == std::string::npos) {
        return rest;
    }
    return rest.substr(0, space2);
}

static bool matchesAny(const std::string& token, const char* list[], int count) {
    for (int index = 0; index < count; index = index + 1) {
        if (token == list[index]) {
            return true;
        }
    }
    return false;
}

static bool isIgnorableDotDirective(const std::string& upperLine) {
    std::string token = firstToken(upperLine);
    const char* list[] = {
        ".386", ".386P", ".486", ".486P", ".586", ".586P", ".8086", ".186",
        ".286", ".287", ".387", ".STARTUP", ".EXIT", ".CONST", ".DATA?",
        ".FARDATA", ".FARDATA?", ".LIST", ".NOLIST", ".RADIX", ".SEQ", ".ALPHA"
    };
    int count = (int)(sizeof(list) / sizeof(list[0]));
    return matchesAny(token, list, count);
}

static bool isIgnorableDirective(const std::string& withoutComment) {
    std::string upper = Tokens::toUpper(withoutComment);
    std::string first = firstToken(upper);
    const char* firstList[] = {
        "END", "ASSUME", "ORG", "PUBLIC", "EXTRN", "EXTERN", "INCLUDE",
        "INCLUDELIB", "TITLE", "SUBTITLE", "NAME", "PAGE", "GROUP", "EVEN",
        "ALIGN", "COMMENT"
    };
    int firstCount = (int)(sizeof(firstList) / sizeof(firstList[0]));
    if (matchesAny(first, firstList, firstCount)) {
        return true;
    }
    std::string second = secondToken(upper);
    const char* secondList[] = {
        "PROC", "ENDP", "SEGMENT", "ENDS", "EQU", "=", "LABEL", "STRUC", "RECORD"
    };
    int secondCount = (int)(sizeof(secondList) / sizeof(secondList[0]));
    return matchesAny(second, secondList, secondCount);
}
```

- [ ] **Step 4: Modificare `Parser::parseSource` — pre-pass macro e iterazione sulle righe espanse**

Sostituire l'inizio della funzione:

```cpp
ParseResult Parser::parseSource(const std::string& source) {
    ParseResult result;
    std::vector<std::string> lines = splitLines(source);
    ParseSection currentSection = SECTION_NONE;

    for (size_t index = 0; index < lines.size(); index = index + 1) {
        int lineNumber = (int)(index + 1);
        const std::string& rawLine = lines[index];
```

con:

```cpp
ParseResult Parser::parseSource(const std::string& source) {
    ParseResult result;
    std::vector<std::string> rawLines = splitLines(source);
    std::vector<SourceLine> sourceLines;
    for (size_t index = 0; index < rawLines.size(); index = index + 1) {
        SourceLine entry;
        entry.text = rawLines[index];
        entry.originalLineNumber = (int)(index + 1);
        sourceLines.push_back(entry);
    }
    std::vector<MacroError> macroErrors;
    std::vector<SourceLine> lines = Macros::expand(sourceLines, macroErrors);
    for (size_t index = 0; index < macroErrors.size(); index = index + 1) {
        addError(result, macroErrors[index].lineNumber, "", macroErrors[index].message, ERR_MACRO);
    }
    ParseSection currentSection = SECTION_NONE;

    for (size_t index = 0; index < lines.size(); index = index + 1) {
        int lineNumber = lines[index].originalLineNumber;
        const std::string& rawLine = lines[index].text;
```

(Il resto del corpo del ciclo resta invariato perché usa `rawLine` e `lineNumber`.)

- [ ] **Step 5: Modificare il ramo dot-directive e aggiungere la guardia direttive ignorabili**

Nel ramo `if (withoutComment[0] == '.') { ... }`, sostituire il blocco `else` finale:

```cpp
            else {
                addError(result, lineNumber, rawLine, "Direttiva di sezione sconosciuta", ERR_UNKNOWN_SECTION);
            }
            continue;
```

con:

```cpp
            else if (isIgnorableDotDirective(upperLine)) {
            }
            else {
                addError(result, lineNumber, rawLine, "Direttiva di sezione sconosciuta", ERR_UNKNOWN_SECTION);
            }
            continue;
```

Subito dopo la chiusura del ramo dot-directive (prima di `if (currentSection == SECTION_DATA)`), aggiungere:

```cpp
        if (isIgnorableDirective(withoutComment)) {
            continue;
        }

```

- [ ] **Step 6: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -4 && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 7: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/parser/Parser.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: parser espande macro e ignora direttive standard"
```

---

## Task 3: Registri di segmento CS/DS/ES/SS + `@data`

**Files:**
- Modify: `src/executor/MachineState.h`, `src/executor/Registers.cpp`, `src/executor/Operands.cpp`, `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test in `tests/test_logic.cpp`**

Aggiungere prima di `int main()`:

```cpp
void test_registers_segment_roundtrip() {
    MachineState state;
    Registers::write16(state, "DS", 0x2000);
    Registers::write16(state, "ES", 0x1234);
    Registers::write16(state, "CS", 0x1000);
    Registers::write16(state, "SS", 0x3000);
    assert(Registers::read16(state, "DS") == 0x2000);
    assert(Registers::read16(state, "ES") == 0x1234);
    assert(Registers::read16(state, "CS") == 0x1000);
    assert(Registers::read16(state, "SS") == 0x3000);
    assert(Registers::is16BitRegister("DS"));
    assert(Registers::is16BitRegister("SS"));
}

void test_executor_atdata_into_ds() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ax, @data\nmov ds, ax\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.ax == 0x2000);
    assert(machine.ds == 0x2000);
}

void test_executor_push_pop_segment() {
    ParseResult parseResult = Parser::parseSource(".code\npush ds\npop bx\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.bx == 0x2000);
}
```

Registrare in `main()`:

```cpp
    test_registers_segment_roundtrip();
    test_executor_atdata_into_ds();
    test_executor_push_pop_segment();
```

- [ ] **Step 2: Build e verifica fallimento**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -6`
Expected: errore di compilazione (`MachineState` senza membro `ds`/`cs`/`es`/`ss`) o assert fallite.

- [ ] **Step 3: Aggiungere i campi in `src/executor/MachineState.h`**

In `struct MachineState`, dopo `uint16_t ip;`, aggiungere:

```cpp
    uint16_t cs;
    uint16_t ds;
    uint16_t es;
    uint16_t ss;
```

- [ ] **Step 4: Gestire i segmenti in `src/executor/Registers.cpp`**

In `is16BitRegister`, estendere la condizione per includere i segmenti:

```cpp
bool Registers::is16BitRegister(const std::string& name) {
    std::string upper = Tokens::toUpper(name);
    if (upper == "AX" || upper == "BX" || upper == "CX" || upper == "DX" ||
        upper == "SI" || upper == "DI" || upper == "BP" || upper == "SP" ||
        upper == "IP" || upper == "CS" || upper == "DS" || upper == "ES" ||
        upper == "SS") {
        return true;
    }
    return false;
}
```

In `read16`, prima di `return 0;`, aggiungere:

```cpp
    if (upper == "CS") { return state.cs; }
    if (upper == "DS") { return state.ds; }
    if (upper == "ES") { return state.es; }
    if (upper == "SS") { return state.ss; }
```

In `write16`, prima della chiusura della funzione, aggiungere:

```cpp
    if (upper == "CS") { state.cs = value; return; }
    if (upper == "DS") { state.ds = value; return; }
    if (upper == "ES") { state.es = value; return; }
    if (upper == "SS") { state.ss = value; return; }
```

- [ ] **Step 5: Inizializzare i segmenti in `src/executor/Executor.cpp`**

In `initMachineState`, dopo `state.ip = 0;`, aggiungere:

```cpp
        state.cs = 0x1000;
        state.ds = 0x2000;
        state.es = 0x2000;
        state.ss = 0x3000;
```

- [ ] **Step 6: Risolvere `@data`/`@code`/`@stack` in `src/executor/Operands.cpp`**

All'inizio di `Operands::readOperand` (prima di `if (type == OPERAND_REGISTER)`), aggiungere:

```cpp
    std::string trimmedOperand = Tokens::trim(operand);
    if (trimmedOperand.empty() == false && trimmedOperand[0] == '@') {
        std::string upperOperand = Tokens::toUpper(trimmedOperand);
        if (upperOperand == "@DATA") {
            return (int)state.ds;
        }
        if (upperOperand == "@CODE") {
            return (int)state.cs;
        }
        if (upperOperand == "@STACK") {
            return (int)state.ss;
        }
        return 0;
    }
```

- [ ] **Step 7: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -4 && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 8: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/executor/MachineState.h src/executor/Registers.cpp src/executor/Operands.cpp src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: registri di segmento CS/DS/ES/SS e risoluzione @data"
```

---

## Task 4: Servizi INT 08h/07h (lettura char senza echo, TDD)

**Files:**
- Modify: `src/executor/Executor.cpp`
- Test: `tests/test_logic.cpp`

- [ ] **Step 1: Scrivere i test in `tests/test_logic.cpp`**

Aggiungere prima di `int main()`:

```cpp
void test_executor_int08_reads_char_no_echo() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ah, 08h\nint 21h\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    ctx.history.back().inputBuffer = "Z";
    Executor::step(ctx);
    Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert((machine.ax & 0x00FF) == (uint16_t)'Z');
    assert(machine.outputBuffer.empty());
}

void test_executor_int08_waits_when_empty() {
    ParseResult parseResult = Parser::parseSource(".code\nmov ah, 08h\nint 21h\nhlt\n");
    ExecutionContext ctx;
    Executor::init(ctx, parseResult);
    Executor::step(ctx);
    int before = Executor::current(ctx).currentInstruction;
    bool advanced = Executor::step(ctx);
    const MachineState& machine = Executor::current(ctx);
    assert(machine.waitingForInput == true);
    assert(machine.currentInstruction == before);
    assert(advanced == false);
}
```

Registrare in `main()`:

```cpp
    test_executor_int08_reads_char_no_echo();
    test_executor_int08_waits_when_empty();
```

- [ ] **Step 2: Build e verifica fallimento**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -4 && ./build/tasm2_tests.exe`
Expected: assert fallita (con buffer "Z", `AH=08h`/`int 21h` non legge ancora il carattere).

- [ ] **Step 3: Aggiungere i servizi 08h/07h in `src/executor/Executor.cpp`**

In `executeInterrupt`, dopo il blocco `if (service == 0x01) { ... }`, aggiungere:

```cpp
        if (service == 0x08 || service == 0x07) {
            if (state.inputPosition < (int)state.inputBuffer.size()) {
                char character = state.inputBuffer[state.inputPosition];
                state.inputPosition = state.inputPosition + 1;
                Registers::write8(state, "AL", (uint8_t)character);
            }
            else {
                state.waitingForInput = true;
            }
            return true;
        }
```

- [ ] **Step 4: Build ed esecuzione test**

Run: `cmake --build build --target tasm2_tests 2>&1 | tail -4 && ./build/tasm2_tests.exe`
Expected: `All tests passed.`

- [ ] **Step 5: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/executor/Executor.cpp tests/test_logic.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: servizi INT 21h 08h/07h (lettura char senza echo)"
```

---

## Task 5: UI esecutore — segmenti, console, input, guardie

**Files:**
- Modify: `src/ui/ExecutorScreen.cpp`, `src/ui/Shortcuts.cpp`

- [ ] **Step 1: Blocco "Segmenti" in `renderState` (`src/ui/ExecutorScreen.cpp`)**

In `renderState`, dopo la riga `ImGui::Text("BP = %s", ...)` (fine del blocco Puntatori), aggiungere:

```cpp
    ImGui::Spacing();
    ImGui::TextUnformatted("Segmenti");
    ImGui::Separator();
    ImGui::Text("CS = %s", ValueFormat::formatRegisterWord(machine.cs, state.encoding).c_str());
    ImGui::Text("DS = %s", ValueFormat::formatRegisterWord(machine.ds, state.encoding).c_str());
    ImGui::Text("ES = %s", ValueFormat::formatRegisterWord(machine.es, state.encoding).c_str());
    ImGui::Text("SS = %s", ValueFormat::formatRegisterWord(machine.ss, state.encoding).c_str());
```

- [ ] **Step 2: Stato statico e funzione `renderConsole`**

Dopo le righe `static int lastHighlighted = -1;` e `static bool errorMode = false;` (in cima al file), aggiungere:

```cpp
static char inputFieldBuffer[256] = "";
static bool wasWaitingForInput = false;
```

Aggiungere la funzione `renderConsole` prima di `advanceAutoPlay`:

```cpp
static void renderConsole(AppState &state)
{
    bool waiting = Executor::current(state.execCtx).waitingForInput;
    ImGui::TextUnformatted("Console");
    ImGui::Separator();
    ImGui::TextWrapped("%s", Executor::current(state.execCtx).outputBuffer.c_str());
    if (waiting)
    {
        ImGui::Spacing();
        ImGui::TextUnformatted("In attesa di input:");
        ImGui::SameLine();
        if (wasWaitingForInput == false)
        {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(300.0f);
        bool submitted = ImGui::InputText("##inputField", inputFieldBuffer, sizeof(inputFieldBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        bool clicked = ImGui::Button("Invia");
        if (submitted || clicked)
        {
            MachineState &top = state.execCtx.history.back();
            top.inputBuffer += std::string(inputFieldBuffer);
            top.inputBuffer += "\n";
            top.waitingForInput = false;
            inputFieldBuffer[0] = '\0';
            Executor::step(state.execCtx);
        }
    }
    wasWaitingForInput = waiting;
}
```

- [ ] **Step 3: Guardia `waitingForInput` in `advanceAutoPlay`**

In `advanceAutoPlay`, dopo il blocco `if (Executor::current(state.execCtx).halted) { ... }` (e prima del calcolo di `deltaTime`), aggiungere:

```cpp
    if (Executor::current(state.execCtx).waitingForInput)
    {
        state.isPlaying = false;
        return;
    }
```

- [ ] **Step 4: Disabilitare Play/Step/Fine quando in attesa di input — `renderControls`**

In `renderControls`, dopo `bool atStart = (state.execCtx.history.size() <= 1);`, aggiungere:

```cpp
    bool waiting = machine.waitingForInput;
    bool blockForward = halted || waiting;
```

Sostituire le tre `ImGui::BeginDisabled(halted);` che precedono i pulsanti **Riproduci**, **Step Avanti** e **Vai alla Fine** con `ImGui::BeginDisabled(blockForward);`. Lasciare invariate le `ImGui::BeginDisabled(atStart);` di **Step Indietro** e **Vai all'Inizio**.

- [ ] **Step 5: Aggiungere la regione console nel layout di `render`**

In `ExecutorScreen::render`, sostituire il blocco del layout:

```cpp
    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float controlsHeight = 48.0f;
    float panesHeight = totalSize.y - controlsHeight - 8.0f;
    float leftWidth = totalSize.x * 0.60f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("StatePane", ImVec2(leftWidth, panesHeight), true);
    renderState(state);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("CodePane", ImVec2(rightWidth, panesHeight), true);
    renderCode(state);
    ImGui::EndChild();

    renderControls(state);
```

con:

```cpp
    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float controlsHeight = 48.0f;
    float consoleHeight = 130.0f;
    float panesHeight = totalSize.y - controlsHeight - consoleHeight - 16.0f;
    float leftWidth = totalSize.x * 0.60f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("StatePane", ImVec2(leftWidth, panesHeight), true);
    renderState(state);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("CodePane", ImVec2(rightWidth, panesHeight), true);
    renderCode(state);
    ImGui::EndChild();

    ImGui::BeginChild("ConsolePane", ImVec2(0.0f, consoleHeight), true);
    renderConsole(state);
    ImGui::EndChild();

    renderControls(state);
```

- [ ] **Step 6: Guardia `waitingForInput` nelle scorciatoie — `src/ui/Shortcuts.cpp`**

Nel blocco `if (state.currentScreen == SCREEN_EXECUTOR && state.execCtx.history.empty() == false)`, modificare la condizione della freccia destra e della barra spaziatrice per non agire durante l'attesa input. Sostituire:

```cpp
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        {
            if (Executor::current(state.execCtx).halted == false)
            {
```

con:

```cpp
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
```

e sostituire:

```cpp
        if (ImGui::IsKeyPressed(ImGuiKey_Space))
        {
            if (Executor::current(state.execCtx).halted == false)
            {
```

con:

```cpp
        if (ImGui::IsKeyPressed(ImGuiKey_Space))
        {
            if (Executor::current(state.execCtx).halted == false && Executor::current(state.execCtx).waitingForInput == false)
            {
```

- [ ] **Step 7: Build app**

Run: `cmake --build build --target TASM2_IDE 2>&1 | tail -4`
Expected: compilazione senza errori.

- [ ] **Step 8: Verifica manuale**

Run: `./build/TASM2_IDE.exe`
Programma di prova (input carattere):

```asm
.model small
.stack 100h
.data
    prompt db "Premi un tasto: $"
.code
start:
    mov ax, @data
    mov ds, ax
    mov dx, offset prompt
    mov ah, 09h
    int 21h
    mov ah, 01h
    int 21h
    mov ah, 4Ch
    int 21h
```

Verificare: blocco "Segmenti" mostra CS/DS/ES/SS (DS=2000h, dopo `mov ds,ax` resta 2000h); il pannello Console mostra il prompt; arrivati a `int 21h` (AH=01h) compare la casella input, l'auto-play si ferma e Play/Step sono disabilitati; digitando un carattere e premendo Invio l'esecuzione prosegue e il carattere appare in console (echo del servizio 01h).

- [ ] **Step 9: Commit**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" add src/ui/ExecutorScreen.cpp src/ui/Shortcuts.cpp
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" commit -m "feat: UI esecutore con segmenti, console e input da tastiera"
```

---

## Task 6: Verifica finale end-to-end

**Files:** nessuna modifica (solo verifica).

- [ ] **Step 1: Build completa e test**

Run: `cmake --build build && ./build/tasm2_tests.exe`
Expected: tutti i target compilano; `All tests passed.`

- [ ] **Step 2: Verifica manuale completa**

Run: `./build/TASM2_IDE.exe`
Programma che esercita macro + direttive + segmenti + input:

```asm
.model small
.stack 100h
.data
    domanda db "Carattere? $"
.code

stampa MACRO testo
    mov dx, offset testo
    mov ah, 09h
    int 21h
ENDM

start:
    mov ax, @data
    mov ds, ax
    stampa domanda
    mov ah, 08h
    int 21h
    mov ah, 4Ch
    int 21h
end start
```

Verificare:
1. ESEGUI: nessun errore di parsing (`.model`, `end start` ignorati); la lista istruzioni mostra la macro `stampa` **srotolata** (mov dx / mov ah / int 21h).
2. Step fino a `mov ds, ax`: blocco Segmenti mostra DS=2000h.
3. La console mostra "Carattere? ".
4. Su `int 21h` con AH=08h compare la casella input; l'auto-play è bloccato; digitando un carattere senza che appaia (servizio 08h senza echo) e premendo Invio l'esecuzione prosegue fino a halt.
5. Step Indietro / Vai all'Inizio funzionano; frecce e spazio non agiscono durante l'attesa input.

- [ ] **Step 3: Stato finale**

```bash
git -c user.name="TASM2 Dev" -c user.email="dev@tasm2.local" status
```

Se restano modifiche, committarle con messaggio appropriato; altrimenti il Task 6 è completo.

---

## Note di esecuzione

- `CMakeLists.txt` usa `GLOB_RECURSE` per l'app: dopo aver creato `src/parser/Macros.cpp` serve un `cmake -S . -B build` (Task 1 Step 5) perché entri nell'eseguibile dell'app; il target `tasm2_tests` lo riceve esplicitamente.
- Un linter riformatta le graffe in stile Allman su salvataggio: ininfluente, il contenuto resta identico.
- `Macros::expand` riceve righe con `originalLineNumber`; gli errori di parsing nelle righe espanse puntano alla riga della chiamata (marker editor su righe reali).
- Limiti documentati nello spec (non regressioni): segmenti inerti sull'indirizzamento, `EQU`/`=` non valutati, `SEGMENT`/`ENDS` ignorati non interpretati, macro solo posizionali.
