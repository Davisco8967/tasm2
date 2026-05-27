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
