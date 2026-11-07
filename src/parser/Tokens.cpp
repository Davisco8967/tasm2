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

namespace
{
    struct OpcodeEntry
    {
        const char *name;
        OpCode code;
    };

    const OpcodeEntry opcodeTable[] = {
        {"MOV", OP_MOV}, {"XCHG", OP_XCHG}, {"PUSH", OP_PUSH}, {"POP", OP_POP}, {"LEA", OP_LEA},
        {"ADD", OP_ADD}, {"ADC", OP_ADC}, {"SUB", OP_SUB}, {"SBB", OP_SBB}, {"INC", OP_INC}, {"DEC", OP_DEC},
        {"MUL", OP_MUL}, {"IMUL", OP_IMUL}, {"DIV", OP_DIV}, {"IDIV", OP_IDIV}, {"NEG", OP_NEG}, {"CMP", OP_CMP},
        {"AND", OP_AND}, {"OR", OP_OR}, {"XOR", OP_XOR}, {"NOT", OP_NOT}, {"TEST", OP_TEST},
        {"SHL", OP_SHL}, {"SAL", OP_SHL}, {"SHR", OP_SHR}, {"SAR", OP_SAR},
        {"ROL", OP_ROL}, {"ROR", OP_ROR}, {"RCL", OP_RCL}, {"RCR", OP_RCR},
        {"JMP", OP_JMP}, {"JE", OP_JE}, {"JNE", OP_JNE}, {"JZ", OP_JZ}, {"JNZ", OP_JNZ},
        {"JG", OP_JG}, {"JNLE", OP_JG}, {"JGE", OP_JGE}, {"JNL", OP_JGE}, {"JL", OP_JL}, {"JNGE", OP_JL},
        {"JLE", OP_JLE}, {"JNG", OP_JLE}, {"JA", OP_JA}, {"JNBE", OP_JA}, {"JAE", OP_JAE}, {"JNB", OP_JAE},
        {"JB", OP_JB}, {"JNAE", OP_JB}, {"JBE", OP_JBE}, {"JNA", OP_JBE}, {"JC", OP_JC}, {"JNC", OP_JNC},
        {"JO", OP_JO}, {"JNO", OP_JNO}, {"JS", OP_JS}, {"JNS", OP_JNS},
        {"JP", OP_JP}, {"JPE", OP_JP}, {"JNP", OP_JNP}, {"JPO", OP_JNP}, {"JCXZ", OP_JCXZ},
        {"LOOP", OP_LOOP}, {"LOOPE", OP_LOOPE}, {"LOOPZ", OP_LOOPE}, {"LOOPNE", OP_LOOPNE}, {"LOOPNZ", OP_LOOPNE},
        {"CALL", OP_CALL}, {"RET", OP_RET}, {"INT", OP_INT}, {"NOP", OP_NOP}, {"HLT", OP_HLT},
        {"CLC", OP_CLC}, {"STC", OP_STC}, {"CMC", OP_CMC}, {"CLD", OP_CLD}, {"STD", OP_STD}, {"CLI", OP_CLI}, {"STI", OP_STI},
        {"PUSHF", OP_PUSHF}, {"POPF", OP_POPF}, {"LAHF", OP_LAHF}, {"SAHF", OP_SAHF}, {"CBW", OP_CBW}, {"CWD", OP_CWD},
        {"MOVSB", OP_MOVSB}, {"MOVSW", OP_MOVSW}, {"LODSB", OP_LODSB}, {"LODSW", OP_LODSW},
        {"STOSB", OP_STOSB}, {"STOSW", OP_STOSW}, {"CMPSB", OP_CMPSB}, {"CMPSW", OP_CMPSW},
        {"SCASB", OP_SCASB}, {"SCASW", OP_SCASW},
        {"AAA", OP_AAA}, {"AAS", OP_AAS}, {"AAM", OP_AAM}, {"AAD", OP_AAD}, {"DAA", OP_DAA}, {"DAS", OP_DAS},
        {"XLAT", OP_XLAT}, {"XLATB", OP_XLAT}};

    const int opcodeTableSize = (int)(sizeof(opcodeTable) / sizeof(opcodeTable[0]));

    bool isTwoOperandOpcode(OpCode opcode)
    {
        if (opcode == OP_MOV || opcode == OP_XCHG || opcode == OP_ADD || opcode == OP_ADC ||
            opcode == OP_SUB || opcode == OP_SBB || opcode == OP_CMP || opcode == OP_AND ||
            opcode == OP_OR || opcode == OP_XOR || opcode == OP_TEST || opcode == OP_LEA ||
            opcode == OP_SHL || opcode == OP_SHR || opcode == OP_SAR || opcode == OP_ROL ||
            opcode == OP_ROR || opcode == OP_RCL || opcode == OP_RCR)
        {
            return true;
        }
        return false;
    }

    bool isNoOperandOpcode(OpCode opcode)
    {
        if (opcode == OP_NOP || opcode == OP_HLT || opcode == OP_RET || opcode == OP_XLAT)
        {
            return true;
        }
        if (opcode >= OP_CLC && opcode <= OP_CWD)
        {
            return true;
        }
        if (opcode >= OP_MOVSB && opcode <= OP_DAS)
        {
            return true;
        }
        return false;
    }

    bool startsWithWord(const std::string &upper, const std::string &word)
    {
        if (upper.size() <= word.size())
        {
            return false;
        }
        if (upper.compare(0, word.size(), word) != 0)
        {
            return false;
        }
        char next = upper[word.size()];
        return next == ' ' || next == '\t' || next == '[';
    }
}

bool Tokens::lookupOpCode(const std::string &mnemonic, OpCode &outOpcode)
{
    std::string upper = toUpper(mnemonic);
    for (int index = 0; index < opcodeTableSize; index = index + 1)
    {
        if (upper == opcodeTable[index].name)
        {
            outOpcode = opcodeTable[index].code;
            return true;
        }
    }
    return false;
}

std::vector<std::string> Tokens::allMnemonics()
{
    std::vector<std::string> names;
    for (int index = 0; index < opcodeTableSize; index = index + 1)
    {
        names.push_back(opcodeTable[index].name);
    }
    return names;
}

bool Tokens::lookupPrefix(const std::string &mnemonic, std::string &outPrefix)
{
    std::string upper = toUpper(mnemonic);
    if (upper == "REP")
    {
        outPrefix = "REP";
        return true;
    }
    if (upper == "REPE" || upper == "REPZ")
    {
        outPrefix = "REPE";
        return true;
    }
    if (upper == "REPNE" || upper == "REPNZ")
    {
        outPrefix = "REPNE";
        return true;
    }
    return false;
}

int Tokens::expectedOperandCount(OpCode opcode)
{
    if (isTwoOperandOpcode(opcode))
    {
        return 2;
    }
    if (isNoOperandOpcode(opcode))
    {
        return 0;
    }
    return 1;
}

int Tokens::maxOperandCount(OpCode opcode)
{
    if (opcode == OP_RET || opcode == OP_XLAT)
    {
        return 1;
    }
    return expectedOperandCount(opcode);
}

bool Tokens::isLabelOpcode(OpCode opcode)
{
    if (opcode == OP_JMP || opcode == OP_CALL || opcode == OP_LOOP || opcode == OP_LOOPE ||
        opcode == OP_LOOPNE || opcode == OP_JCXZ || opcode == OP_JP || opcode == OP_JNP)
    {
        return true;
    }
    if (opcode >= OP_JE && opcode <= OP_JNS)
    {
        return true;
    }
    return false;
}

bool Tokens::isStringOpcode(OpCode opcode)
{
    return opcode >= OP_MOVSB && opcode <= OP_SCASW;
}

bool Tokens::isSegmentRegister(const std::string &text)
{
    std::string upper = toUpper(trim(text));
    return upper == "CS" || upper == "DS" || upper == "ES" || upper == "SS";
}

int Tokens::registerWidth(const std::string &text)
{
    std::string upper = toUpper(trim(text));
    if (isRegister(upper) == false)
    {
        return 0;
    }
    if (upper[1] == 'L' || upper[1] == 'H')
    {
        return 1;
    }
    return 2;
}

Tokens::AddressParts Tokens::splitAddress(const std::string &operand)
{
    AddressParts parts;
    parts.explicitSize = 0;
    std::string text = trim(operand);
    std::string upper = toUpper(text);
    const char *sizeWords[] = {"BYTE", "WORD", "DWORD"};
    const int sizeValues[] = {1, 2, 4};
    for (int index = 0; index < 3; index = index + 1)
    {
        if (startsWithWord(upper, sizeWords[index]))
        {
            std::string rest = trim(text.substr(std::string(sizeWords[index]).size()));
            if (startsWithWord(toUpper(rest), "PTR"))
            {
                rest = trim(rest.substr(3));
            }
            parts.explicitSize = sizeValues[index];
            text = rest;
            break;
        }
    }
    std::string flat;
    for (size_t index = 0; index < text.size(); index = index + 1)
    {
        if (text[index] == '[')
        {
            flat += '+';
        }
        else if (text[index] != ']')
        {
            flat += text[index];
        }
    }
    std::string current;
    bool negative = false;
    for (size_t index = 0; index <= flat.size(); index = index + 1)
    {
        bool atEnd = (index == flat.size());
        if (atEnd || flat[index] == '+' || flat[index] == '-')
        {
            std::string termText = trim(current);
            size_t colon = termText.find(':');
            if (colon != std::string::npos)
            {
                parts.segmentOverride = toUpper(trim(termText.substr(0, colon)));
                termText = trim(termText.substr(colon + 1));
            }
            if (termText.empty() == false)
            {
                AddressTerm term;
                term.text = termText;
                term.negative = negative;
                parts.terms.push_back(term);
            }
            current = "";
            if (atEnd == false)
            {
                negative = (flat[index] == '-');
            }
        }
        else
        {
            current += flat[index];
        }
    }
    return parts;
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
    std::string upper = toUpper(trimmed);
    if (startsWithWord(upper, "OFFSET") || startsWithWord(upper, "SEG"))
    {
        return OPERAND_IMMEDIATE;
    }
    if (trimmed.find('[') != std::string::npos)
    {
        return OPERAND_INDEXED;
    }
    char first = trimmed[0];
    if (first == '\'' || first == '"')
    {
        return OPERAND_IMMEDIATE;
    }
    if (first >= '0' && first <= '9')
    {
        return OPERAND_IMMEDIATE;
    }
    if ((first == '-' || first == '+') && trimmed.size() > 1 && trimmed[1] >= '0' && trimmed[1] <= '9')
    {
        return OPERAND_IMMEDIATE;
    }
    return OPERAND_MEMORY;
}
