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
        ".286", ".287", ".387", ".STARTUP", ".EXIT", ".LIST", ".NOLIST", ".RADIX", ".SEQ", ".ALPHA"};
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
        "ALIGN", "COMMENT", "MODEL", "IDEAL", "MASM", "P8086", "P186", "P286", "JUMPS", "NOJUMPS",
        "LOCALS", "NOLOCALS", "ENDP"};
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

static std::vector<std::string> splitDataElements(const std::string &text)
{
    std::vector<std::string> parts;
    std::string current;
    char quote = 0;
    int depth = 0;
    for (size_t index = 0; index < text.size(); index = index + 1)
    {
        char currentChar = text[index];
        if (quote != 0)
        {
            if (currentChar == quote)
            {
                quote = 0;
            }
            current += currentChar;
            continue;
        }
        if (currentChar == '\'' || currentChar == '"')
        {
            quote = currentChar;
        }
        else if (currentChar == '(')
        {
            depth = depth + 1;
        }
        else if (currentChar == ')')
        {
            depth = depth - 1;
        }
        else if (currentChar == ',' && depth == 0)
        {
            parts.push_back(Tokens::trim(current));
            current = "";
            continue;
        }
        current += currentChar;
    }
    parts.push_back(Tokens::trim(current));
    return parts;
}

static int parseDup(const std::string &element, long &outCount, std::string &outValue)
{
    if (element.empty() || element[0] == '\'' || element[0] == '"')
    {
        return 0;
    }
    std::string upper = Tokens::toUpper(element);
    size_t dupPos = upper.find("DUP");
    if (dupPos == std::string::npos)
    {
        return 0;
    }
    std::string countPart = Tokens::trim(element.substr(0, dupPos));
    std::string afterDup = Tokens::trim(element.substr(dupPos + 3));
    size_t openParen = afterDup.find('(');
    size_t closeParen = afterDup.rfind(')');
    bool ok = false;
    outCount = parseInteger(countPart, ok);
    if (ok == false || openParen != 0 || closeParen == std::string::npos || closeParen < openParen)
    {
        return -1;
    }
    outValue = Tokens::trim(afterDup.substr(openParen + 1, closeParen - openParen - 1));
    if (outValue.empty())
    {
        return -1;
    }
    return 1;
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
    std::string upperName = Tokens::toUpper(name);
    if (upperName == "DB" || upperName == "DW" || upperName == "DD")
    {
        afterName = working;
        name = "";
    }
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
    segment.lineNumber = lineNumber;

    if (rest == "?")
    {
        segment.initValue = "?";
        result.dataLines.push_back(segment);
        return;
    }

    std::vector<std::string> elements = splitDataElements(rest);
    for (size_t index = 0; index < elements.size(); index = index + 1)
    {
        if (elements[index].empty())
        {
            addError(result, lineNumber, rawLine, "Sintassi array non valida: c'è una virgola di troppo", ERR_BAD_ARRAY);
            return;
        }
    }
    bool hasDup = false;
    for (size_t index = 0; index < elements.size(); index = index + 1)
    {
        long count = 0;
        std::string value;
        int dupState = parseDup(elements[index], count, value);
        if (dupState < 0)
        {
            addError(result, lineNumber, rawLine, "Sintassi DUP non valida: usa ad esempio 10 DUP(0)", ERR_BAD_ARRAY);
            return;
        }
        if (dupState > 0)
        {
            hasDup = true;
        }
    }
    if (hasDup && elements.size() == 1)
    {
        long count = 0;
        std::string dupValue;
        parseDup(elements[0], count, dupValue);
        segment.isDup = true;
        segment.dupCount = (int)count;
        segment.dupValue = dupValue;
        segment.kind = Tokens::classifyValue(dupValue);
        std::vector<std::string> dupElements = splitDataElements(dupValue);
        for (size_t index = 0; index < dupElements.size(); index = index + 1)
        {
            checkDataValueOverflow(result, dupElements[index], dataType, lineNumber, rawLine);
        }
        result.dataLines.push_back(segment);
        return;
    }
    if (elements.size() > 1)
    {
        std::vector<std::string> expanded;
        for (size_t index = 0; index < elements.size(); index = index + 1)
        {
            long count = 0;
            std::string value;
            if (parseDup(elements[index], count, value) > 0)
            {
                std::vector<std::string> inner = splitDataElements(value);
                for (long repeat = 0; repeat < count; repeat = repeat + 1)
                {
                    expanded.insert(expanded.end(), inner.begin(), inner.end());
                }
            }
            else
            {
                expanded.push_back(elements[index]);
            }
        }
        segment.isArray = true;
        segment.elements = expanded;
        segment.kind = Tokens::classifyValue(expanded[0]);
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

    std::string prefix;
    if (Tokens::lookupPrefix(mnemonic, prefix))
    {
        if (rest.empty())
        {
            addError(result, lineNumber, rawLine, prefix + " deve essere seguito da un'istruzione su stringhe (es. REP MOVSB)", ERR_MISSING_OPERAND);
            return;
        }
        size_t prefixedSpace = rest.find_first_of(" \t");
        if (prefixedSpace == std::string::npos)
        {
            mnemonic = rest;
            rest = "";
        }
        else
        {
            mnemonic = rest.substr(0, prefixedSpace);
            rest = Tokens::trim(rest.substr(prefixedSpace));
        }
    }

    OpCode opcode = OP_NONE;
    bool found = Tokens::lookupOpCode(mnemonic, opcode);
    if (found == false)
    {
        std::string upperMnemonic = Tokens::toUpper(mnemonic);
        if (upperMnemonic == "DB" || upperMnemonic == "DW" || upperMnemonic == "DD" || Tokens::toUpper(rest.substr(0, 2)) == "DB" || Tokens::toUpper(rest.substr(0, 2)) == "DW")
        {
            addError(result, lineNumber, rawLine, "Le variabili vanno dichiarate nella sezione .data, non in .code", ERR_UNKNOWN_OPCODE);
            return;
        }
        addError(result, lineNumber, rawLine, "Istruzione sconosciuta: " + mnemonic, ERR_UNKNOWN_OPCODE);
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
        if (required == 2)
        {
            addError(result, lineNumber, rawLine, "Operandi mancanti: " + Tokens::toUpper(mnemonic) + " vuole due operandi (destinazione, sorgente)", ERR_MISSING_OPERAND);
        }
        else
        {
            addError(result, lineNumber, rawLine, "Operando mancante per " + Tokens::toUpper(mnemonic), ERR_MISSING_OPERAND);
        }
        return;
    }
    if (operandCount > Tokens::maxOperandCount(opcode))
    {
        addError(result, lineNumber, rawLine, "Troppi operandi per " + Tokens::toUpper(mnemonic), ERR_MISSING_OPERAND);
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
    segment.prefix = prefix;
    result.codeLines.push_back(segment);
}

static CodeSegment makeMarkerLine(int lineNumber, const std::string &rawLine, const std::string &labelName, OpCode opcode)
{
    CodeSegment segment;
    segment.opcode = opcode;
    segment.operand1 = "";
    segment.operand2 = "";
    segment.op1Type = OPERAND_NONE;
    segment.op2Type = OPERAND_NONE;
    segment.isLabel = (labelName.empty() == false);
    segment.labelName = labelName;
    segment.isComment = false;
    segment.commentText = "";
    segment.lineNumber = lineNumber;
    segment.sourceText = rawLine;
    return segment;
}

static bool isIdentifierChar(char value)
{
    return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
           value == '_' || value == '@' || value == '?' || value == '$';
}

static std::string replaceConstants(const std::string &line, const std::vector<std::string> &names, const std::vector<std::string> &values)
{
    std::string output;
    char quote = 0;
    size_t index = 0;
    while (index < line.size())
    {
        char current = line[index];
        if (quote != 0)
        {
            output += current;
            if (current == quote)
            {
                quote = 0;
            }
            index = index + 1;
            continue;
        }
        if (current == '\'' || current == '"')
        {
            quote = current;
            output += current;
            index = index + 1;
            continue;
        }
        if (current == ';')
        {
            output += line.substr(index);
            break;
        }
        if (isIdentifierChar(current))
        {
            size_t end = index;
            while (end < line.size() && isIdentifierChar(line[end]))
            {
                end = end + 1;
            }
            std::string word = line.substr(index, end - index);
            std::string upperWord = Tokens::toUpper(word);
            bool replaced = false;
            for (size_t name = 0; name < names.size(); name = name + 1)
            {
                if (names[name] == upperWord)
                {
                    output += values[name];
                    replaced = true;
                    break;
                }
            }
            if (replaced == false)
            {
                output += word;
            }
            index = end;
            continue;
        }
        output += current;
        index = index + 1;
    }
    return output;
}

static bool splitConstantDefinition(const std::string &line, std::string &outName, std::string &outValue)
{
    std::string working = Tokens::trim(Tokens::stripComment(line));
    size_t end = 0;
    while (end < working.size() && isIdentifierChar(working[end]))
    {
        end = end + 1;
    }
    if (end == 0)
    {
        return false;
    }
    std::string rest = Tokens::trim(working.substr(end));
    std::string upperRest = Tokens::toUpper(rest);
    if (rest.size() >= 1 && rest[0] == '=')
    {
        outValue = Tokens::trim(rest.substr(1));
    }
    else if (upperRest.size() > 3 && upperRest.compare(0, 3, "EQU") == 0 && (upperRest[3] == ' ' || upperRest[3] == '\t'))
    {
        outValue = Tokens::trim(rest.substr(3));
    }
    else
    {
        return false;
    }
    if (outValue.size() >= 2 && outValue[0] == '<' && outValue[outValue.size() - 1] == '>')
    {
        outValue = Tokens::trim(outValue.substr(1, outValue.size() - 2));
    }
    outName = Tokens::toUpper(working.substr(0, end));
    return outValue.empty() == false;
}

static void applyConstants(std::vector<SourceLine> &lines)
{
    std::vector<std::string> names;
    std::vector<std::string> values;
    for (size_t index = 0; index < lines.size(); index = index + 1)
    {
        std::string name;
        std::string value;
        if (splitConstantDefinition(lines[index].text, name, value))
        {
            value = replaceConstants(value, names, values);
            bool updated = false;
            for (size_t existing = 0; existing < names.size(); existing = existing + 1)
            {
                if (names[existing] == name)
                {
                    values[existing] = value;
                    updated = true;
                }
            }
            if (updated == false)
            {
                names.push_back(name);
                values.push_back(value);
            }
            lines[index].text = "";
            continue;
        }
        lines[index].text = replaceConstants(lines[index].text, names, values);
    }
}

ParseResult Parser::parseSource(const std::string &source)
{
    ParseResult result;
    // Notepad and other Windows editors may start UTF-8 files with a byte
    // order mark: without this, line 1 would be reported as invalid.
    std::string text = source;
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF)
    {
        text.erase(0, 3);
    }
    std::vector<std::string> rawLines = splitLines(text);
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
    applyConstants(lines);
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
            else if (upperLine == ".DATA" || upperLine == ".DATA?" || upperLine == ".CONST" || upperLine == ".FARDATA" || upperLine == ".FARDATA?")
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

        std::string firstWord = firstToken(upperLine);
        std::string secondWord = secondToken(upperLine);
        if (firstWord == "END")
        {
            std::string entry = Tokens::trim(withoutComment.substr(3));
            if (entry.empty() == false)
            {
                result.entryLabel = entry;
                result.entryLine = lineNumber;
            }
            break;
        }
        if (firstWord == "DATASEG" || firstWord == "UDATASEG" || firstWord == "CONST")
        {
            currentSection = SECTION_DATA;
            continue;
        }
        if (firstWord == "CODESEG")
        {
            currentSection = SECTION_CODE;
            continue;
        }
        if (firstWord == "STACK" && secondWord != "DB" && secondWord != "DW")
        {
            StackData stackData;
            stackData.directive = "STACK";
            stackData.hasStart = false;
            bool ok = false;
            long value = parseInteger(secondWord, ok);
            stackData.size = 0;
            if (ok)
            {
                stackData.size = (int)value;
            }
            result.stackLines.push_back(stackData);
            currentSection = SECTION_NONE;
            continue;
        }
        if (secondWord == "PROC" || firstWord == "PROC")
        {
            std::string procName = firstToken(withoutComment);
            if (firstWord == "PROC")
            {
                procName = secondToken(withoutComment);
            }
            if (currentSection == SECTION_CODE)
            {
                result.codeLines.push_back(makeMarkerLine(lineNumber, rawLine, procName, OP_NONE));
            }
            else
            {
                addError(result, lineNumber, rawLine, "Le procedure vanno scritte nella sezione .code", ERR_UNKNOWN_SECTION);
            }
            continue;
        }
        if (firstWord == "STARTUPCODE" && currentSection == SECTION_CODE)
        {
            result.codeLines.push_back(makeMarkerLine(lineNumber, rawLine, "@Startup", OP_NONE));
            if (result.entryLabel.empty())
            {
                result.entryLabel = "@Startup";
                result.entryLine = lineNumber;
            }
            continue;
        }
        if (firstWord == "EXITCODE" && currentSection == SECTION_CODE)
        {
            result.codeLines.push_back(makeMarkerLine(lineNumber, rawLine, "", OP_HLT));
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
