#include "parser/Parser.h"
#include "parser/Tokens.h"
#include "parser/Macros.h"
#include "parser/Semantics.h"

enum ParseSection
{
    SECTION_NONE,
    SECTION_STACK,
    SECTION_DATA,
    SECTION_CODE,
    SECTION_SEGMENT,        // NAME SEGMENT ... NAME ENDS: data and code together
    SECTION_STACK_SEGMENT   // PILA SEGMENT STACK: only the space reserved for the stack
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
        if (value > 0xFFFFFFFFL)
        {
            return 0;
        }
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

static bool expandDataValues(const std::string &text, std::vector<std::string> &out, int depth);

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
        const std::string &element = elements[index];
        if ((element[0] == '\'' || element[0] == '"') && (element.size() < 2 || element[element.size() - 1] != element[0]))
        {
            addError(result, lineNumber, rawLine, std::string("Stringa non chiusa: manca l'apice finale ") + element[0], ERR_BAD_ARRAY);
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
    long singleCount = 0;
    std::string singleValue;
    if (hasDup && elements.size() == 1)
    {
        parseDup(elements[0], singleCount, singleValue);
    }
    if (hasDup && elements.size() == 1 && (singleCount < 0 || singleCount > 65536))
    {
        addError(result, lineNumber, rawLine, "Variabile troppo grande: un segmento dati contiene al massimo 64 KB", ERR_BAD_ARRAY);
        return;
    }
    if (hasDup && elements.size() == 1 && Tokens::toUpper(singleValue).find("DUP") == std::string::npos)
    {
        long count = singleCount;
        std::string dupValue = singleValue;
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
    if (elements.size() > 1 || hasDup)
    {
        // Lists and nested DUP ("3 DUP(1, 2 DUP(0))") are expanded value by value.
        std::vector<std::string> expanded;
        if (expandDataValues(rest, expanded, 0) == false || expanded.empty())
        {
            addError(result, lineNumber, rawLine, "Sintassi DUP non valida o variabile troppo grande (al massimo 65536 elementi)", ERR_BAD_ARRAY);
            return;
        }
        segment.isArray = true;
        segment.elements = expanded;
        segment.kind = Tokens::classifyValue(expanded[0]);
        std::vector<std::string> checked;
        for (size_t elementIndex = 0; elementIndex < expanded.size(); elementIndex = elementIndex + 1)
        {
            bool seen = false;
            for (size_t previous = 0; previous < checked.size() && seen == false; previous = previous + 1)
            {
                seen = (checked[previous] == expanded[elementIndex]);
            }
            if (seen == false)
            {
                checked.push_back(expanded[elementIndex]);
                checkDataValueOverflow(result, expanded[elementIndex], dataType, lineNumber, rawLine);
            }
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

// ---------------------------------------------------------------------------
// Constant expressions
//
// TASM computes expressions such as N*2, LUNG-1, 'a'+1 or (QUANTI+1)*2 while
// assembling. They are folded here into plain numbers before a line is parsed,
// so the rest of the engine only ever sees literals.

enum ExprTokenKind
{
    EXPR_NUMBER,
    EXPR_OPERATOR,
    EXPR_OPEN,
    EXPR_CLOSE,
    EXPR_WORD,
    EXPR_OTHER
};

struct ExprToken
{
    ExprTokenKind kind;
    size_t start;
    size_t end;
    long value;
    char op;
    std::string text;
};

static size_t codeLength(const std::string &line)
{
    char quote = 0;
    for (size_t index = 0; index < line.size(); index = index + 1)
    {
        char current = line[index];
        if (quote != 0)
        {
            if (current == quote)
            {
                quote = 0;
            }
        }
        else if (current == '\'' || current == '"')
        {
            quote = current;
        }
        else if (current == ';')
        {
            return index;
        }
    }
    return line.size();
}

static std::vector<ExprToken> tokenizeExpressions(const std::string &line, size_t limit)
{
    std::vector<ExprToken> tokens;
    size_t index = 0;
    while (index < limit)
    {
        char current = line[index];
        if (current == ' ' || current == '\t')
        {
            index = index + 1;
            continue;
        }
        ExprToken token;
        token.kind = EXPR_OTHER;
        token.start = index;
        token.end = index + 1;
        token.value = 0;
        token.op = 0;
        if (current == '\'' || current == '"')
        {
            size_t close = line.find(current, index + 1);
            if (close == std::string::npos || close >= limit)
            {
                close = limit - 1;
            }
            token.end = close + 1;
            if (close == index + 2)
            {
                token.kind = EXPR_NUMBER;
                token.value = (unsigned char)line[index + 1];
            }
            else if (close == index + 3)
            {
                // 'AB' is the word 4142h.
                token.kind = EXPR_NUMBER;
                token.value = ((unsigned char)line[index + 1] << 8) | (unsigned char)line[index + 2];
            }
        }
        else if (current >= '0' && current <= '9')
        {
            size_t end = index;
            while (end < limit && isIdentifierChar(line[end]))
            {
                end = end + 1;
            }
            token.end = end;
            long long value = 0;
            if (Semantics::parseSignedNumber(line.substr(index, end - index), value))
            {
                token.kind = EXPR_NUMBER;
                token.value = (long)value;
            }
        }
        else if (isIdentifierChar(current))
        {
            size_t end = index;
            while (end < limit && isIdentifierChar(line[end]))
            {
                end = end + 1;
            }
            token.end = end;
            token.kind = EXPR_WORD;
            if (Tokens::toUpper(line.substr(index, end - index)) == "MOD")
            {
                token.kind = EXPR_OPERATOR;
                token.op = '%';
            }
        }
        else if (current == '+' || current == '-' || current == '*' || current == '/')
        {
            token.kind = EXPR_OPERATOR;
            token.op = current;
        }
        else if (current == '(')
        {
            token.kind = EXPR_OPEN;
        }
        else if (current == ')')
        {
            token.kind = EXPR_CLOSE;
        }
        token.text = line.substr(token.start, token.end - token.start);
        tokens.push_back(token);
        index = token.end;
    }
    return tokens;
}

struct ExprEvaluator
{
    const std::vector<ExprToken> &tokens;
    size_t position;
    size_t end;
    bool ok;
    int depth;

    ExprEvaluator(const std::vector<ExprToken> &list, size_t first, size_t last)
        : tokens(list), position(first), end(last), ok(true), depth(0)
    {
    }

    bool atOperator(char op) const
    {
        return position < end && tokens[position].kind == EXPR_OPERATOR && tokens[position].op == op;
    }

    long primary()
    {
        if (position >= end)
        {
            ok = false;
            return 0;
        }
        const ExprToken &token = tokens[position];
        if (token.kind == EXPR_NUMBER)
        {
            position = position + 1;
            return token.value;
        }
        if (token.kind == EXPR_OPEN)
        {
            // Keep the recursion small: the web edition has a small stack.
            depth = depth + 1;
            if (depth > 100)
            {
                ok = false;
                return 0;
            }
            position = position + 1;
            long value = sum();
            depth = depth - 1;
            if (position >= end || tokens[position].kind != EXPR_CLOSE)
            {
                ok = false;
                return 0;
            }
            position = position + 1;
            return value;
        }
        ok = false;
        return 0;
    }

    long unary()
    {
        int sign = 1;
        while (atOperator('-') || atOperator('+'))
        {
            if (tokens[position].op == '-')
            {
                sign = -sign;
            }
            position = position + 1;
        }
        return sign * primary();
    }

    long product()
    {
        long value = unary();
        while (ok && (atOperator('*') || atOperator('/') || atOperator('%')))
        {
            char op = tokens[position].op;
            position = position + 1;
            long right = unary();
            if (op == '*')
            {
                value = value * right;
            }
            else if (right == 0)
            {
                ok = false;
            }
            else if (op == '/')
            {
                value = value / right;
            }
            else
            {
                value = value % right;
            }
            if (value > 0xFFFFFFFL || value < -0xFFFFFFFL)
            {
                ok = false;
            }
        }
        return value;
    }

    long sum()
    {
        long value = product();
        while (ok && (atOperator('+') || atOperator('-')))
        {
            char op = tokens[position].op;
            position = position + 1;
            long right = product();
            value = (op == '+') ? value + right : value - right;
        }
        return value;
    }
};

static bool isExpressionPart(const ExprToken &token)
{
    return token.kind == EXPR_NUMBER || token.kind == EXPR_OPERATOR || token.kind == EXPR_OPEN || token.kind == EXPR_CLOSE;
}

// True when the token is a register, a variable or "]", so that an operator
// right after it is binary ("bx+2", "tab-1", "[bx]+2"); after DB, EQU or a
// mnemonic the operator is a sign instead ("DB -1", "INT -1").
static bool isOperandWord(const ExprToken &token, const std::string &line)
{
    if (token.kind == EXPR_OTHER)
    {
        return token.text == "]" || (token.text.empty() == false && (token.text[0] == '\'' || token.text[0] == '"'));
    }
    if (token.kind != EXPR_WORD)
    {
        return false;
    }
    std::string upper = Tokens::toUpper(line.substr(token.start, token.end - token.start));
    if (upper == "DB" || upper == "DW" || upper == "DD" || upper == "EQU" || upper == "DUP")
    {
        return false;
    }
    OpCode opcode = OP_NONE;
    return Tokens::lookupOpCode(upper, opcode) == false;
}

static bool hasTopLevelSum(const std::vector<ExprToken> &tokens, size_t first, size_t last)
{
    int depth = 0;
    for (size_t index = first; index < last; index = index + 1)
    {
        const ExprToken &token = tokens[index];
        if (token.kind == EXPR_OPEN)
        {
            depth = depth + 1;
        }
        else if (token.kind == EXPR_CLOSE)
        {
            depth = depth - 1;
        }
        else if (depth == 0 && token.kind == EXPR_OPERATOR && (token.op == '+' || token.op == '-') && index > first &&
                 (tokens[index - 1].kind == EXPR_NUMBER || tokens[index - 1].kind == EXPR_CLOSE))
        {
            return true;
        }
    }
    return false;
}

// Replaces every constant sub-expression of the line with its value, leaving
// registers, variables, strings and comments alone: "mov cx, 5*2" becomes
// "mov cx, 10", "tab[5-1]" becomes "tab[4]", "[bx+2*3]" becomes "[bx+6]".
static std::string foldConstantExpressions(const std::string &line)
{
    size_t limit = codeLength(line);
    std::vector<ExprToken> tokens = tokenizeExpressions(line, limit);
    std::vector<std::pair<std::pair<size_t, size_t>, long> > replacements;
    size_t index = 0;
    while (index < tokens.size())
    {
        if (isExpressionPart(tokens[index]) == false)
        {
            index = index + 1;
            continue;
        }
        size_t first = index;
        size_t last = index;
        while (last < tokens.size() && isExpressionPart(tokens[last]))
        {
            last = last + 1;
        }
        index = last;

        // An operator glued to a register or a variable on the left ("bx+2*3")
        // stays outside the folded part; the same on the right ("2*3+bx").
        char before = 0;
        if (first > 0 && tokens[first].kind == EXPR_OPERATOR && isOperandWord(tokens[first - 1], line))
        {
            before = tokens[first].op;
            first = first + 1;
        }
        if (first > 0 && tokens[first - 1].kind == EXPR_WORD && first < last && tokens[first].kind == EXPR_OPEN)
        {
            // "DUP(5*2)": the parenthesis belongs to DUP.
            first = first + 1;
        }
        char after = 0;
        if (last < tokens.size() && last > first && tokens[last - 1].kind == EXPR_OPERATOR &&
            (tokens[last].kind == EXPR_WORD || tokens[last].text == "["))
        {
            after = tokens[last - 1].op;
            last = last - 1;
        }
        // Drop parentheses that are not matched inside the run.
        bool changed = true;
        while (changed && first < last)
        {
            changed = false;
            int depth = 0;
            int lowest = 0;
            for (size_t position = first; position < last; position = position + 1)
            {
                if (tokens[position].kind == EXPR_OPEN)
                {
                    depth = depth + 1;
                }
                else if (tokens[position].kind == EXPR_CLOSE)
                {
                    depth = depth - 1;
                    if (depth < lowest)
                    {
                        lowest = depth;
                    }
                }
            }
            if (lowest < 0 && tokens[last - 1].kind == EXPR_CLOSE)
            {
                last = last - 1;
                changed = true;
            }
            else if (depth > 0 && tokens[first].kind == EXPR_OPEN)
            {
                first = first + 1;
                changed = true;
            }
        }
        if (first >= last)
        {
            continue;
        }
        bool hasOperator = false;
        for (size_t position = first; position < last; position = position + 1)
        {
            if (tokens[position].kind != EXPR_NUMBER)
            {
                hasOperator = true;
            }
        }
        if (hasOperator == false)
        {
            continue;
        }
        if (before == '*' || before == '/' || before == '%' || after == '*' || after == '/' || after == '%')
        {
            continue;
        }
        if (before == '-' && hasTopLevelSum(tokens, first, last))
        {
            continue;
        }
        ExprEvaluator evaluator(tokens, first, last);
        long value = evaluator.sum();
        if (evaluator.ok == false || evaluator.position != last)
        {
            continue;
        }
        replacements.push_back(std::make_pair(std::make_pair(tokens[first].start, tokens[last - 1].end), value));
    }
    std::string output = line;
    for (size_t position = replacements.size(); position > 0; position = position - 1)
    {
        const std::pair<std::pair<size_t, size_t>, long> &replacement = replacements[position - 1];
        output.replace(replacement.first.first, replacement.first.second - replacement.first.first,
                       std::to_string(replacement.second));
    }
    return output;
}

// ---------------------------------------------------------------------------
// Data layout seen by EQU: "lung EQU $ - msg" needs the offset reached in the
// data segment and the offsets of the variables declared so far.

static bool expandDataValues(const std::string &text, std::vector<std::string> &out, int depth)
{
    std::vector<std::string> parts = splitDataElements(text);
    for (size_t index = 0; index < parts.size(); index = index + 1)
    {
        if (parts[index].empty())
        {
            return false;
        }
        long count = 0;
        std::string inner;
        int dupState = parseDup(parts[index], count, inner);
        if (dupState < 0)
        {
            return false;
        }
        if (dupState == 0)
        {
            out.push_back(parts[index]);
            continue;
        }
        std::vector<std::string> innerValues;
        if (depth > 8 || count < 0 || expandDataValues(inner, innerValues, depth + 1) == false)
        {
            return false;
        }
        if ((long)out.size() + count * (long)innerValues.size() > 65536)
        {
            return false;
        }
        for (long repeat = 0; repeat < count; repeat = repeat + 1)
        {
            out.insert(out.end(), innerValues.begin(), innerValues.end());
        }
    }
    return true;
}

static int dataValueSize(const std::string &value, int width)
{
    std::string trimmed = Tokens::trim(value);
    if (trimmed.size() >= 2 && (trimmed[0] == '\'' || trimmed[0] == '"') && trimmed[trimmed.size() - 1] == trimmed[0])
    {
        int characters = (int)trimmed.size() - 2;
        if (width == 1 || characters > width)
        {
            return characters;
        }
    }
    return width;
}

// Size in bytes of a data definition line, or -1 if the line is not one.
static int dataLineSize(const std::string &line, std::string &outName)
{
    std::string working = Tokens::trim(Tokens::stripComment(line));
    std::string upper = Tokens::toUpper(working);
    std::string first = firstToken(upper);
    std::string second = secondToken(upper);
    std::string directive;
    size_t valuesStart = 0;
    outName = "";
    if (first == "DB" || first == "DW" || first == "DD")
    {
        directive = first;
        valuesStart = first.size();
    }
    else if (second == "DB" || second == "DW" || second == "DD")
    {
        directive = second;
        outName = first;
        size_t afterName = working.find_first_of(" \t");
        valuesStart = working.find_first_not_of(" \t", afterName) + second.size();
    }
    else
    {
        return -1;
    }
    int width = directive == "DB" ? 1 : (directive == "DW" ? 2 : 4);
    std::string values = Tokens::trim(working.substr(valuesStart));
    std::vector<std::string> expanded;
    if (values.empty() || expandDataValues(values, expanded, 0) == false)
    {
        return 0;
    }
    int size = 0;
    for (size_t index = 0; index < expanded.size(); index = index + 1)
    {
        size = size + dataValueSize(expanded[index], width);
    }
    return size;
}

// "$ - msg" with $ = 12 and msg at 4 becomes "12 - 4".
static std::string resolveLocationCounter(const std::string &value, long here,
                                          const std::vector<std::string> &variableNames, const std::vector<long> &variableOffsets)
{
    std::string output;
    size_t index = 0;
    char quote = 0;
    while (index < value.size())
    {
        char current = value[index];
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
        if (isIdentifierChar(current) && (current < '0' || current > '9'))
        {
            size_t end = index;
            while (end < value.size() && isIdentifierChar(value[end]))
            {
                end = end + 1;
            }
            std::string word = Tokens::toUpper(value.substr(index, end - index));
            if (word == "$")
            {
                output += std::to_string(here);
            }
            else if (word == "OFFSET")
            {
                // "$ - OFFSET msg" is the same as "$ - msg".
            }
            else
            {
                bool found = false;
                for (size_t name = 0; name < variableNames.size(); name = name + 1)
                {
                    if (variableNames[name] == word)
                    {
                        output += std::to_string(variableOffsets[name]);
                        found = true;
                        break;
                    }
                }
                if (found == false)
                {
                    output += value.substr(index, end - index);
                }
            }
            index = end;
            continue;
        }
        output += current;
        index = index + 1;
    }
    return output;
}

static bool containsLocationCounter(const std::string &value)
{
    char quote = 0;
    for (size_t index = 0; index < value.size(); index = index + 1)
    {
        char current = value[index];
        if (quote != 0)
        {
            if (current == quote)
            {
                quote = 0;
            }
            continue;
        }
        if (current == '\'' || current == '"')
        {
            quote = current;
            continue;
        }
        if (current == '$' && (index == 0 || isIdentifierChar(value[index - 1]) == false) &&
            (index + 1 >= value.size() || isIdentifierChar(value[index + 1]) == false))
        {
            return true;
        }
    }
    return false;
}

// "PILA SEGMENT STACK", "SSEG SEGMENT PARA STACK 'STACK'", "STACK SEGMENT".
static bool isStackSegment(const std::string &upperLine)
{
    std::string name = firstToken(upperLine);
    if (name == "STACK" || name == "PILA" || name == "SSEG" || name == "STACKSEG" || name == "STACK_SEG")
    {
        return true;
    }
    size_t segment = upperLine.find("SEGMENT");
    std::string rest = segment == std::string::npos ? "" : upperLine.substr(segment + 7);
    size_t found = rest.find("STACK");
    while (found != std::string::npos)
    {
        bool startOk = (found == 0 || isIdentifierChar(rest[found - 1]) == false);
        bool endOk = (found + 5 >= rest.size() || isIdentifierChar(rest[found + 5]) == false);
        if (startOk && endOk)
        {
            return true;
        }
        found = rest.find("STACK", found + 1);
    }
    return false;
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
    bool inData = false;
    long dataOffset = 0;
    std::vector<std::string> variableNames;
    std::vector<long> variableOffsets;
    for (size_t index = 0; index < lines.size(); index = index + 1)
    {
        std::string name;
        std::string value;
        if (splitConstantDefinition(lines[index].text, name, value))
        {
            value = replaceConstants(value, names, values);
            if (containsLocationCounter(value))
            {
                value = resolveLocationCounter(value, dataOffset, variableNames, variableOffsets);
            }
            value = foldConstantExpressions(value);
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
        lines[index].text = foldConstantExpressions(replaceConstants(lines[index].text, names, values));

        // Follow the data segment, for the $ of the next EQU.
        std::string upper = Tokens::toUpper(Tokens::trim(Tokens::stripComment(lines[index].text)));
        std::string first = firstToken(upper);
        if (secondToken(upper) == "SEGMENT")
        {
            // MOV AX, DATI loads the data segment, as MOV AX, @data.
            bool stack = isStackSegment(upper);
            if (stack == false)
            {
                names.push_back(first);
                values.push_back("@data");
            }
            inData = (stack == false);
        }
        else if (secondToken(upper) == "ENDS")
        {
            inData = false;
        }
        else if (first == ".DATA" || first == ".DATA?" || first == ".CONST" || first == "DATASEG" || first == "UDATASEG" || first == "CONST")
        {
            inData = true;
        }
        else if (first == ".CODE" || first == "CODESEG" || first == ".STACK" || first == "STACK" || first == "END")
        {
            inData = false;
        }
        else if (inData)
        {
            std::string variable;
            int size = dataLineSize(lines[index].text, variable);
            if (size >= 0)
            {
                if (variable.empty() == false)
                {
                    variableNames.push_back(variable);
                    variableOffsets.push_back(dataOffset);
                }
                dataOffset = dataOffset + size;
            }
        }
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
    // The executor, the trace and the flowchart show the line as it was
    // written (with QUANTI, not with the 5 that replaces it).
    for (size_t index = 0; index < lines.size(); index = index + 1)
    {
        lines[index].display = lines[index].text;
    }
    for (size_t index = 0; index < macroErrors.size(); index = index + 1)
    {
        addError(result, macroErrors[index].lineNumber, "", macroErrors[index].message, ERR_MACRO);
    }
    applyConstants(lines);
    ParseSection currentSection = SECTION_NONE;
    int stackSegmentSize = 0;
    bool segmentHasCode = false;

    for (size_t index = 0; index < lines.size(); index = index + 1)
    {
        int lineNumber = lines[index].originalLineNumber;
        const std::string &parsedLine = lines[index].text;
        const std::string &rawLine = lines[index].display.empty() ? parsedLine : lines[index].display;
        std::string originalTrimmed = Tokens::trim(parsedLine);
        std::string withoutComment = Tokens::trim(Tokens::stripComment(parsedLine));

        if (originalTrimmed.empty())
        {
            continue;
        }

        if (withoutComment.empty())
        {
            if (currentSection == SECTION_CODE || (currentSection == SECTION_SEGMENT && segmentHasCode))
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
        if (secondWord == "SEGMENT")
        {
            currentSection = isStackSegment(upperLine) ? SECTION_STACK_SEGMENT : SECTION_SEGMENT;
            stackSegmentSize = 0;
            segmentHasCode = false;
            continue;
        }
        if (secondWord == "ENDS")
        {
            if (currentSection == SECTION_STACK_SEGMENT)
            {
                StackData stackData;
                stackData.directive = "SEGMENT STACK";
                stackData.hasStart = false;
                stackData.size = stackSegmentSize;
                result.stackLines.push_back(stackData);
            }
            currentSection = SECTION_NONE;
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
            if (currentSection == SECTION_CODE || currentSection == SECTION_SEGMENT)
            {
                result.codeLines.push_back(makeMarkerLine(lineNumber, rawLine, procName, OP_NONE));
                segmentHasCode = true;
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

        std::string dataName;
        bool isDataDefinition = dataLineSize(withoutComment, dataName) >= 0;
        if (currentSection == SECTION_STACK_SEGMENT)
        {
            int size = dataLineSize(withoutComment, dataName);
            if (size < 0)
            {
                addError(result, lineNumber, rawLine, "Nel segmento dello stack si riserva solo spazio (es. DW 128 DUP(?))", ERR_UNKNOWN_SECTION);
            }
            else
            {
                stackSegmentSize = stackSegmentSize + size;
            }
        }
        else if (currentSection == SECTION_DATA || (currentSection == SECTION_SEGMENT && isDataDefinition))
        {
            parseDataLine(result, withoutComment, lineNumber, rawLine);
        }
        else if (currentSection == SECTION_SEGMENT)
        {
            parseCodeLine(result, withoutComment, lineNumber, rawLine);
            segmentHasCode = true;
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

    // The data must fit in one 64 KB segment.
    long dataBytes = 0;
    for (size_t index = 0; index < result.dataLines.size(); index = index + 1)
    {
        const DataSegment &data = result.dataLines[index];
        int width = data.type == TYPE_DB ? 1 : (data.type == TYPE_DW ? 2 : 4);
        if (data.isDup)
        {
            std::vector<std::string> values = Tokens::splitByComma(data.dupValue);
            long one = 0;
            for (size_t value = 0; value < values.size(); value = value + 1)
            {
                one = one + dataValueSize(values[value], width);
            }
            dataBytes = dataBytes + one * data.dupCount;
        }
        else if (data.isArray)
        {
            for (size_t value = 0; value < data.elements.size(); value = value + 1)
            {
                dataBytes = dataBytes + dataValueSize(data.elements[value], width);
            }
        }
        else
        {
            dataBytes = dataBytes + dataValueSize(data.initValue, width);
        }
        if (dataBytes > 65536)
        {
            addError(result, data.lineNumber, "", "I dati superano i 64 KB di un segmento: riduci la dimensione delle variabili", ERR_BAD_ARRAY);
            break;
        }
    }

    Semantics::validate(result);
    return result;
}
