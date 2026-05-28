#include "executor/Operands.h"
#include "parser/Tokens.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include <vector>

namespace
{
    int elementWidthForType(DataType type)
    {
        if (type == TYPE_DB)
        {
            return 1;
        }
        if (type == TYPE_DW)
        {
            return 2;
        }
        return 4;
    }

    struct AddressTerm
    {
        std::string text;
        bool negative;
    };

    std::vector<AddressTerm> splitAddressTerms(const std::string &text)
    {
        std::vector<AddressTerm> terms;
        std::string current;
        bool negative = false;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            char symbol = text[index];
            if (symbol == '+' || symbol == '-')
            {
                AddressTerm term;
                term.text = Tokens::trim(current);
                term.negative = negative;
                terms.push_back(term);
                current = "";
                negative = (symbol == '-');
            }
            else
            {
                current += symbol;
            }
        }
        AddressTerm last;
        last.text = Tokens::trim(current);
        last.negative = negative;
        terms.push_back(last);
        return terms;
    }

    bool resolveDataOperand(const MachineState &state, const std::string &operand, int &outOffset, bool &outIsByte)
    {
        std::string inner = Tokens::trim(operand);
        size_t open = inner.find('[');
        size_t close = inner.find(']');
        if (open != std::string::npos && close != std::string::npos && close > open)
        {
            std::string before = Tokens::trim(inner.substr(0, open));
            std::string bracket = inner.substr(open + 1, close - open - 1);
            if (before.empty())
            {
                inner = bracket;
            }
            else
            {
                inner = before + "+" + bracket;
            }
        }
        std::vector<AddressTerm> terms = splitAddressTerms(inner);
        int baseOffset = 0;
        int indexSum = 0;
        int registerSum = 0;
        int elementWidth = 1;
        bool baseFound = false;
        bool baseIsByte = false;
        for (size_t index = 0; index < terms.size(); index = index + 1)
        {
            std::string part = terms[index].text;
            if (part.empty())
            {
                continue;
            }
            int sign = 1;
            if (terms[index].negative)
            {
                sign = -1;
            }
            if (Registers::is16BitRegister(part))
            {
                registerSum = registerSum + sign * (int)Registers::read16(state, part);
                continue;
            }
            if (Registers::is8BitRegister(part))
            {
                registerSum = registerSum + sign * (int)Registers::read8(state, part);
                continue;
            }
            int number = 0;
            if (Operands::parseNumber(part, number))
            {
                indexSum = indexSum + sign * number;
                continue;
            }
            int varIndex = 0;
            if (Memory::findVariable(state, part, varIndex))
            {
                baseOffset = state.variables[varIndex].offset;
                elementWidth = elementWidthForType(state.variables[varIndex].type);
                baseIsByte = (state.variables[varIndex].type == TYPE_DB);
                baseFound = true;
            }
        }
        outOffset = baseOffset + indexSum * elementWidth + registerSum;
        outIsByte = baseIsByte;
        return baseFound;
    }
}

bool Operands::memoryOperandIsByte(const MachineState &state, const std::string &operand)
{
    int offset = 0;
    bool isByte = false;
    resolveDataOperand(state, operand, offset, isByte);
    return isByte;
}

bool Operands::parseNumber(const std::string &token, int &outValue)
{
    std::string trimmed = Tokens::trim(token);
    if (trimmed.empty())
    {
        return false;
    }
    if (trimmed.size() >= 3 && trimmed[0] == '\'' && trimmed[trimmed.size() - 1] == '\'')
    {
        outValue = (int)(unsigned char)trimmed[1];
        return true;
    }
    char lastChar = trimmed[trimmed.size() - 1];
    if (lastChar == 'h' || lastChar == 'H')
    {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty())
        {
            return false;
        }
        int value = 0;
        for (size_t index = 0; index < digits.size(); index = index + 1)
        {
            char current = digits[index];
            int digit = 0;
            if (current >= '0' && current <= '9')
            {
                digit = current - '0';
            }
            else if (current >= 'a' && current <= 'f')
            {
                digit = 10 + (current - 'a');
            }
            else if (current >= 'A' && current <= 'F')
            {
                digit = 10 + (current - 'A');
            }
            else
            {
                return false;
            }
            value = value * 16 + digit;
        }
        outValue = value;
        return true;
    }
    if (lastChar == 'b' || lastChar == 'B')
    {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty())
        {
            return false;
        }
        bool allBinary = true;
        for (size_t index = 0; index < digits.size(); index = index + 1)
        {
            if (digits[index] != '0' && digits[index] != '1')
            {
                allBinary = false;
            }
        }
        if (allBinary)
        {
            int value = 0;
            for (size_t index = 0; index < digits.size(); index = index + 1)
            {
                value = value * 2 + (digits[index] - '0');
            }
            outValue = value;
            return true;
        }
        return false;
    }
    size_t start = 0;
    bool negative = false;
    if (trimmed[0] == '-')
    {
        negative = true;
        start = 1;
    }
    if (start >= trimmed.size())
    {
        return false;
    }
    int value = 0;
    for (size_t index = start; index < trimmed.size(); index = index + 1)
    {
        char current = trimmed[index];
        if (current < '0' || current > '9')
        {
            return false;
        }
        value = value * 10 + (current - '0');
    }
    if (negative)
    {
        value = -value;
    }
    outValue = value;
    return true;
}

int Operands::readOperand(const MachineState &state, const std::string &operand, OperandType type)
{
    std::string trimmedOperand = Tokens::trim(operand);
    if (trimmedOperand.empty() == false && trimmedOperand[0] == '@')
    {
        std::string upperOperand = Tokens::toUpper(trimmedOperand);
        if (upperOperand == "@DATA")
        {
            return (int)state.ds;
        }
        if (upperOperand == "@CODE")
        {
            return (int)state.cs;
        }
        if (upperOperand == "@STACK")
        {
            return (int)state.ss;
        }
        return 0;
    }
    if (type == OPERAND_REGISTER)
    {
        if (Registers::is8BitRegister(operand))
        {
            return (int)Registers::read8(state, operand);
        }
        return (int)Registers::read16(state, operand);
    }
    if (type == OPERAND_IMMEDIATE)
    {
        int value = 0;
        Operands::parseNumber(operand, value);
        return value;
    }
    if (type == OPERAND_MEMORY || type == OPERAND_INDEXED)
    {
        int offset = 0;
        bool isByte = false;
        resolveDataOperand(state, operand, offset, isByte);
        if (isByte)
        {
            return (int)Memory::readByteAtOffset(state, offset);
        }
        return (int)Memory::readWordAtOffset(state, offset);
    }
    return 0;
}

void Operands::writeOperand(MachineState &state, const std::string &operand, OperandType type, int value)
{
    if (type == OPERAND_REGISTER)
    {
        if (Registers::is8BitRegister(operand))
        {
            Registers::write8(state, operand, (uint8_t)(value & 0xFF));
        }
        else
        {
            Registers::write16(state, operand, (uint16_t)(value & 0xFFFF));
        }
        return;
    }
    if (type == OPERAND_MEMORY || type == OPERAND_INDEXED)
    {
        int offset = 0;
        bool isByte = false;
        resolveDataOperand(state, operand, offset, isByte);
        if (isByte)
        {
            Memory::writeByteAtOffset(state, offset, (uint8_t)(value & 0xFF));
        }
        else
        {
            Memory::writeWordAtOffset(state, offset, (uint16_t)(value & 0xFFFF));
        }
        return;
    }
}
