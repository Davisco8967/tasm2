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
