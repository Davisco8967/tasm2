#include "parser/Tokens.h"
#include <cctype>

std::string Tokens::trim(const std::string &text)
{
    size_t start = 0;
    while (start < text.size() && std::isspace((unsigned char)text[start]))
    {
        start = start + 1;
    }
    size_t end = text.size();
    while (end > start && std::isspace((unsigned char)text[end - 1]))
    {
        end = end - 1;
    }
    return text.substr(start, end - start);
}

std::string Tokens::toUpper(const std::string &text)
{
    std::string result = text;
    for (size_t index = 0; index < result.size(); index = index + 1)
    {
        result[index] = (char)std::toupper((unsigned char)result[index]);
    }
    return result;
}

std::string Tokens::stripComment(const std::string &line)
{
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < line.size(); index = index + 1)
    {
        char current = line[index];
        if (current == '\'' && insideDouble == false)
        {
            insideSingle = !insideSingle;
        }
        else if (current == '"' && insideSingle == false)
        {
            insideDouble = !insideDouble;
        }
        else if (current == ';' && insideSingle == false && insideDouble == false)
        {
            return line.substr(0, index);
        }
    }
    return line;
}

std::vector<std::string> Tokens::splitByComma(const std::string &text)
{
    std::vector<std::string> parts;
    std::string current;
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < text.size(); index = index + 1)
    {
        char currentChar = text[index];
        if (currentChar == '\'' && insideDouble == false)
        {
            insideSingle = !insideSingle;
            current += currentChar;
        }
        else if (currentChar == '"' && insideSingle == false)
        {
            insideDouble = !insideDouble;
            current += currentChar;
        }
        else if (currentChar == ',' && insideSingle == false && insideDouble == false)
        {
            parts.push_back(trim(current));
            current = "";
        }
        else
        {
            current += currentChar;
        }
    }
    parts.push_back(trim(current));
    return parts;
}

bool Tokens::isRegister(const std::string &text)
{
    std::string upper = toUpper(text);
    const char *registers[] = {
        "AX", "BX", "CX", "DX",
        "AL", "AH", "BL", "BH", "CL", "CH", "DL", "DH",
        "SI", "DI", "BP", "SP",
        "CS", "DS", "ES", "SS",
        "IP"};
    int count = (int)(sizeof(registers) / sizeof(registers[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (upper == registers[index])
        {
            return true;
        }
    }
    return false;
}

bool Tokens::lookupOpCode(const std::string &mnemonic, OpCode &outOpcode)
{
    std::string upper = toUpper(mnemonic);
    struct Entry
    {
        const char *name;
        OpCode code;
    };
    static const Entry table[] = {
        {"MOV", OP_MOV}, {"XCHG", OP_XCHG}, {"PUSH", OP_PUSH}, {"POP", OP_POP}, {"LEA", OP_LEA}, {"ADD", OP_ADD}, {"ADC", OP_ADC}, {"SUB", OP_SUB}, {"SBB", OP_SBB}, {"INC", OP_INC}, {"DEC", OP_DEC}, {"MUL", OP_MUL}, {"IMUL", OP_IMUL}, {"DIV", OP_DIV}, {"IDIV", OP_IDIV}, {"NEG", OP_NEG}, {"CMP", OP_CMP}, {"AND", OP_AND}, {"OR", OP_OR}, {"XOR", OP_XOR}, {"NOT", OP_NOT}, {"TEST", OP_TEST}, {"SHL", OP_SHL}, {"SHR", OP_SHR}, {"SAR", OP_SAR}, {"ROL", OP_ROL}, {"ROR", OP_ROR}, {"RCL", OP_RCL}, {"RCR", OP_RCR}, {"JMP", OP_JMP}, {"JE", OP_JE}, {"JNE", OP_JNE}, {"JZ", OP_JZ}, {"JNZ", OP_JNZ}, {"JG", OP_JG}, {"JGE", OP_JGE}, {"JL", OP_JL}, {"JLE", OP_JLE}, {"JA", OP_JA}, {"JAE", OP_JAE}, {"JB", OP_JB}, {"JBE", OP_JBE}, {"JC", OP_JC}, {"JNC", OP_JNC}, {"JO", OP_JO}, {"JNO", OP_JNO}, {"JS", OP_JS}, {"JNS", OP_JNS}, {"LOOP", OP_LOOP}, {"CALL", OP_CALL}, {"RET", OP_RET}, {"INT", OP_INT}, {"NOP", OP_NOP}, {"HLT", OP_HLT}};
    int count = (int)(sizeof(table) / sizeof(table[0]));
    for (int index = 0; index < count; index = index + 1)
    {
        if (upper == table[index].name)
        {
            outOpcode = table[index].code;
            return true;
        }
    }
    return false;
}

int Tokens::expectedOperandCount(OpCode opcode)
{
    if (opcode == OP_MOV || opcode == OP_XCHG || opcode == OP_ADD || opcode == OP_ADC ||
        opcode == OP_SUB || opcode == OP_SBB || opcode == OP_CMP || opcode == OP_AND ||
        opcode == OP_OR || opcode == OP_XOR || opcode == OP_TEST || opcode == OP_LEA ||
        opcode == OP_SHL || opcode == OP_SHR || opcode == OP_SAR || opcode == OP_ROL ||
        opcode == OP_ROR || opcode == OP_RCL || opcode == OP_RCR)
    {
        return 2;
    }
    if (opcode == OP_RET || opcode == OP_NOP || opcode == OP_HLT)
    {
        return 0;
    }
    return 1;
}

ValueKind Tokens::classifyValue(const std::string &token)
{
    std::string trimmed = trim(token);
    if (trimmed.size() > 0 && (trimmed[0] == '\'' || trimmed[0] == '"'))
    {
        return VALUE_STRING;
    }
    return VALUE_NUMBER;
}

OperandType Tokens::classifyOperand(const std::string &operand)
{
    std::string trimmed = trim(operand);
    if (trimmed.empty())
    {
        return OPERAND_NONE;
    }
    if (isRegister(trimmed))
    {
        return OPERAND_REGISTER;
    }
    if (trimmed.find('[') != std::string::npos)
    {
        return OPERAND_INDEXED;
    }
    char first = trimmed[0];
    if (first == '\'')
    {
        return OPERAND_IMMEDIATE;
    }
    if (first >= '0' && first <= '9')
    {
        return OPERAND_IMMEDIATE;
    }
    return OPERAND_MEMORY;
}
