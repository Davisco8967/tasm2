#include "parser/Semantics.h"
#include "parser/Tokens.h"
#include "structures/CodeSegment.h"
#include <vector>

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
