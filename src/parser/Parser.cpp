#include "parser/Parser.h"
#include "parser/Tokens.h"
#include "parser/Macros.h"
#include "parser/Semantics.h"

enum ParseSection
{
    SECTION_NONE,
    SECTION_STACK,
    SECTION_DATA,
    SECTION_CODE
};

static std::vector<std::string> splitLines(const std::string &source)
{
    std::vector<std::string> lines;
    std::string current;
    for (size_t index = 0; index < source.size(); index = index + 1)
    {
        char currentChar = source[index];
        if (currentChar == '\n')
        {
            lines.push_back(current);
            current = "";
        }
        else if (currentChar == '\r')
        {
        }
        else
        {
            current += currentChar;
        }
    }
    lines.push_back(current);
    return lines;
}

static bool startsWith(const std::string &text, const std::string &prefix)
{
    if (text.size() < prefix.size())
    {
        return false;
    }
    return text.compare(0, prefix.size(), prefix) == 0;
}

static std::string extractComment(const std::string &rawLine)
{
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < rawLine.size(); index = index + 1)
    {
        char currentChar = rawLine[index];
        if (currentChar == '\'' && insideDouble == false)
        {
            insideSingle = !insideSingle;
        }
        else if (currentChar == '"' && insideSingle == false)
        {
            insideDouble = !insideDouble;
        }
        else if (currentChar == ';' && insideSingle == false && insideDouble == false)
        {
            return Tokens::trim(rawLine.substr(index + 1));
        }
    }
    return "";
}

static long parseInteger(const std::string &token, bool &ok)
{
    std::string trimmed = Tokens::trim(token);
    ok = false;
    if (trimmed.empty())
    {
        return 0;
    }
    std::string upper = Tokens::toUpper(trimmed);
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
        return 0;
    }
    long value = 0;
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
            return 0;
        }
        if (digitValue >= base)
        {
            return 0;
        }
        value = value * base + digitValue;
    }
    ok = true;
    return value;
}

static void addError(ParseResult &result, int lineNumber, const std::string &lineText,
                     const std::string &message, ParseErrorType type)
{
    ParseError error;
    error.lineNumber = lineNumber;
    error.lineText = lineText;
    error.message = message;
    error.type = type;
    result.errors.push_back(error);
}

static std::string firstToken(const std::string &upperLine)
{
    std::string trimmed = Tokens::trim(upperLine);
    size_t space = trimmed.find_first_of(" \t");
    if (space == std::string::npos)
    {
        return trimmed;
    }
    return trimmed.substr(0, space);
}

static std::string secondToken(const std::string &upperLine)
{
    std::string trimmed = Tokens::trim(upperLine);
    size_t space = trimmed.find_first_of(" \t");
    if (space == std::string::npos)
    {
        return "";
    }
    std::string rest = Tokens::trim(trimmed.substr(space));
    size_t space2 = rest.find_first_of(" \t");
    if (space2 == std::string::npos)
    {
        return rest;
    }
    return rest.substr(0, space2);
}

static bool matchesAny(const std::string &token, const char *list[], int count)
{
    for (int index = 0; index < count; index = index + 1)
    {
        if (token == list[index])
        {
            return true;
        }
    }
    return false;
}

static bool isIgnorableDotDirective(const std::string &upperLine)
{
    std::string token = firstToken(upperLine);
    const char *list[] = {
        ".386", ".386P", ".486", ".486P", ".586", ".586P", ".8086", ".186",
        ".286", ".287", ".387", ".STARTUP", ".EXIT", ".CONST", ".DATA?",
        ".FARDATA", ".FARDATA?", ".LIST", ".NOLIST", ".RADIX", ".SEQ", ".ALPHA"};
    int count = (int)(sizeof(list) / sizeof(list[0]));
    return matchesAny(token, list, count);
}

static bool isIgnorableDirective(const std::string &withoutComment)
{
    std::string upper = Tokens::toUpper(withoutComment);
    std::string first = firstToken(upper);
    const char *firstList[] = {
        "END", "ASSUME", "ORG", "PUBLIC", "EXTRN", "EXTERN", "INCLUDE",
        "INCLUDELIB", "TITLE", "SUBTITLE", "NAME", "PAGE", "GROUP", "EVEN",
        "ALIGN", "COMMENT"};
    int firstCount = (int)(sizeof(firstList) / sizeof(firstList[0]));
    if (matchesAny(first, firstList, firstCount))
    {
        return true;
    }
    std::string second = secondToken(upper);
    const char *secondList[] = {
        "PROC", "ENDP", "SEGMENT", "ENDS", "EQU", "=", "LABEL", "STRUC", "RECORD"};
    int secondCount = (int)(sizeof(secondList) / sizeof(secondList[0]));
    return matchesAny(second, secondList, secondCount);
}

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

static void parseDataLine(ParseResult &result, const std::string &line, int lineNumber,
                          const std::string &rawLine)
{
    std::string working = Tokens::trim(line);
    size_t firstSpace = working.find_first_of(" \t");
    if (firstSpace == std::string::npos)
    {
        addError(result, lineNumber, rawLine, "Direttiva dati non valida (atteso DB, DW o DD)", ERR_BAD_DATA_DIRECTIVE);
        return;
    }
    std::string name = working.substr(0, firstSpace);
    std::string afterName = Tokens::trim(working.substr(firstSpace));
    size_t secondSpace = afterName.find_first_of(" \t");
    std::string directiveToken;
    std::string rest;
    if (secondSpace == std::string::npos)
    {
        directiveToken = afterName;
        rest = "";
    }
    else
    {
        directiveToken = afterName.substr(0, secondSpace);
        rest = Tokens::trim(afterName.substr(secondSpace));
    }

    std::string upperDirective = Tokens::toUpper(directiveToken);
    DataType dataType = TYPE_DB;
    if (upperDirective == "DB")
    {
        dataType = TYPE_DB;
    }
    else if (upperDirective == "DW")
    {
        dataType = TYPE_DW;
    }
    else if (upperDirective == "DD")
    {
        dataType = TYPE_DD;
    }
    else
    {
        addError(result, lineNumber, rawLine, "Direttiva dati non valida (atteso DB, DW o DD)", ERR_BAD_DATA_DIRECTIVE);
        return;
    }

    if (rest.empty())
    {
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

    if (rest == "?")
    {
        segment.initValue = "?";
        result.dataLines.push_back(segment);
        return;
    }

    bool startsWithQuote = (rest[0] == '\'' || rest[0] == '"');
    std::string upperRest = Tokens::toUpper(rest);
    size_t dupPos = upperRest.find("DUP");
    if (startsWithQuote == false && dupPos != std::string::npos)
    {
        std::string countPart = Tokens::trim(rest.substr(0, dupPos));
        std::string afterDup = Tokens::trim(rest.substr(dupPos + 3));
        size_t openParen = afterDup.find('(');
        size_t closeParen = afterDup.rfind(')');
        bool ok = false;
        long countValue = parseInteger(countPart, ok);
        if (ok == false || openParen == std::string::npos || closeParen == std::string::npos || closeParen < openParen)
        {
            addError(result, lineNumber, rawLine, "Sintassi array non valida", ERR_BAD_ARRAY);
            return;
        }
        std::string dupValue = Tokens::trim(afterDup.substr(openParen + 1, closeParen - openParen - 1));
        segment.isDup = true;
        segment.dupCount = (int)countValue;
        segment.dupValue = dupValue;
        segment.kind = Tokens::classifyValue(dupValue);
        checkDataValueOverflow(result, dupValue, dataType, lineNumber, rawLine);
        result.dataLines.push_back(segment);
        return;
    }

    std::vector<std::string> elements = Tokens::splitByComma(rest);
    if (elements.size() > 1)
    {
        bool hasEmpty = false;
        for (size_t index = 0; index < elements.size(); index = index + 1)
        {
            if (elements[index].empty())
            {
                hasEmpty = true;
            }
        }
        if (hasEmpty)
        {
            addError(result, lineNumber, rawLine, "Sintassi array non valida", ERR_BAD_ARRAY);
            return;
        }
        segment.isArray = true;
        segment.elements = elements;
        segment.kind = Tokens::classifyValue(elements[0]);
        for (size_t elementIndex = 0; elementIndex < elements.size(); elementIndex = elementIndex + 1)
        {
            checkDataValueOverflow(result, elements[elementIndex], dataType, lineNumber, rawLine);
        }
        result.dataLines.push_back(segment);
        return;
    }

    segment.initValue = rest;
    segment.kind = Tokens::classifyValue(rest);
    checkDataValueOverflow(result, rest, dataType, lineNumber, rawLine);
    result.dataLines.push_back(segment);
}

static void parseCodeLine(ParseResult &result, const std::string &line, int lineNumber,
                          const std::string &rawLine)
{
    std::string working = Tokens::trim(line);

    bool isLabel = false;
    std::string labelName;
    size_t firstWhitespace = working.find_first_of(" \t");
    size_t colonPos = working.find(':');
    if (colonPos != std::string::npos && (firstWhitespace == std::string::npos || colonPos < firstWhitespace))
    {
        labelName = Tokens::trim(working.substr(0, colonPos));
        isLabel = true;
        working = Tokens::trim(working.substr(colonPos + 1));
    }

    if (working.empty())
    {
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
        segment.lineNumber = lineNumber;
        segment.sourceText = rawLine;
        result.codeLines.push_back(segment);
        return;
    }

    size_t mnemonicSpace = working.find_first_of(" \t");
    std::string mnemonic;
    std::string rest;
    if (mnemonicSpace == std::string::npos)
    {
        mnemonic = working;
        rest = "";
    }
    else
    {
        mnemonic = working.substr(0, mnemonicSpace);
        rest = Tokens::trim(working.substr(mnemonicSpace));
    }

    OpCode opcode = OP_NONE;
    bool found = Tokens::lookupOpCode(mnemonic, opcode);
    if (found == false)
    {
        addError(result, lineNumber, rawLine, "Istruzione sconosciuta", ERR_UNKNOWN_OPCODE);
        return;
    }

    std::string operand1 = "";
    std::string operand2 = "";
    int operandCount = 0;
    if (rest.empty() == false)
    {
        std::vector<std::string> operands = Tokens::splitByComma(rest);
        operandCount = (int)operands.size();
        if (operands.size() >= 1)
        {
            operand1 = operands[0];
        }
        if (operands.size() >= 2)
        {
            operand2 = operands[1];
        }
    }

    int required = Tokens::expectedOperandCount(opcode);
    if (operandCount < required)
    {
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
    segment.lineNumber = lineNumber;
    segment.sourceText = rawLine;
    result.codeLines.push_back(segment);
}

ParseResult Parser::parseSource(const std::string &source)
{
    ParseResult result;
    std::vector<std::string> rawLines = splitLines(source);
    std::vector<SourceLine> sourceLines;
    for (size_t index = 0; index < rawLines.size(); index = index + 1)
    {
        SourceLine entry;
        entry.text = rawLines[index];
        entry.originalLineNumber = (int)(index + 1);
        sourceLines.push_back(entry);
    }
    std::vector<MacroError> macroErrors;
    std::vector<SourceLine> lines = Macros::expand(sourceLines, macroErrors);
    for (size_t index = 0; index < macroErrors.size(); index = index + 1)
    {
        addError(result, macroErrors[index].lineNumber, "", macroErrors[index].message, ERR_MACRO);
    }
    ParseSection currentSection = SECTION_NONE;

    for (size_t index = 0; index < lines.size(); index = index + 1)
    {
        int lineNumber = lines[index].originalLineNumber;
        const std::string &rawLine = lines[index].text;
        std::string originalTrimmed = Tokens::trim(rawLine);
        std::string withoutComment = Tokens::trim(Tokens::stripComment(rawLine));

        if (originalTrimmed.empty())
        {
            continue;
        }

        if (withoutComment.empty())
        {
            if (currentSection == SECTION_CODE)
            {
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
                segment.lineNumber = lineNumber;
                segment.sourceText = rawLine;
                result.codeLines.push_back(segment);
            }
            continue;
        }

        std::string upperLine = Tokens::toUpper(withoutComment);
        if (withoutComment[0] == '.')
        {
            if (upperLine == ".MODEL" || startsWith(upperLine, ".MODEL "))
            {
                currentSection = SECTION_NONE;
            }
            else if (upperLine == ".STACK" || startsWith(upperLine, ".STACK "))
            {
                currentSection = SECTION_STACK;
                StackData stackData;
                stackData.directive = ".stack";
                stackData.hasStart = false;
                std::string rest = Tokens::trim(withoutComment.substr(6));
                if (rest.empty())
                {
                    stackData.size = 0;
                }
                else
                {
                    bool ok = false;
                    long value = parseInteger(rest, ok);
                    if (ok)
                    {
                        stackData.size = (int)value;
                    }
                    else
                    {
                        stackData.size = 0;
                    }
                }
                result.stackLines.push_back(stackData);
            }
            else if (upperLine == ".DATA")
            {
                currentSection = SECTION_DATA;
            }
            else if (upperLine == ".CODE")
            {
                currentSection = SECTION_CODE;
            }
            else if (isIgnorableDotDirective(upperLine))
            {
            }
            else
            {
                addError(result, lineNumber, rawLine, "Direttiva di sezione sconosciuta", ERR_UNKNOWN_SECTION);
            }
            continue;
        }

        if (isIgnorableDirective(withoutComment))
        {
            continue;
        }

        if (currentSection == SECTION_DATA)
        {
            parseDataLine(result, withoutComment, lineNumber, rawLine);
        }
        else if (currentSection == SECTION_CODE)
        {
            parseCodeLine(result, withoutComment, lineNumber, rawLine);
        }
        else
        {
            addError(result, lineNumber, rawLine, "Istruzione fuori da una sezione valida", ERR_UNKNOWN_SECTION);
        }
    }

    Semantics::validate(result);
    return result;
}
