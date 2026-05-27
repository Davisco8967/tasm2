#include "executor/Operands.h"
#include "parser/Tokens.h"
#include "executor/Registers.h"
#include "executor/Memory.h"
#include <vector>

namespace
{
    std::vector<std::string> splitByPlus(const std::string &text)
    {
        std::vector<std::string> parts;
        std::string current;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            if (text[index] == '+')
            {
                parts.push_back(Tokens::trim(current));
                current = "";
            }
            else
            {
                current += text[index];
            }
        }
        parts.push_back(Tokens::trim(current));
        return parts;
    }

    int effectiveOffset(const MachineState &state, const std::string &operand)
    {
        std::string inner = operand;
        size_t open = inner.find('[');
        size_t close = inner.find(']');
        if (open != std::string::npos && close != std::string::npos && close > open)
        {
            inner = inner.substr(open + 1, close - open - 1);
        }
        std::vector<std::string> parts = splitByPlus(inner);
        int total = 0;
        for (size_t index = 0; index < parts.size(); index = index + 1)
        {
            std::string part = parts[index];
            if (part.empty())
            {
                continue;
            }
            if (Registers::is16BitRegister(part))
            {
                total = total + (int)Registers::read16(state, part);
            }
            else if (Registers::is8BitRegister(part))
            {
                total = total + (int)Registers::read8(state, part);
            }
            else
            {
                int number = 0;
                if (Operands::parseNumber(part, number))
                {
                    total = total + number;
                }
                else
                {
                    int varIndex = 0;
                    if (Memory::findVariable(state, part, varIndex))
                    {
                        total = total + state.variables[varIndex].offset;
                    }
                }
            }
        }
        return total;
    }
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
    if (type == OPERAND_MEMORY)
    {
        int index = 0;
        if (Memory::findVariable(state, operand, index))
        {
            if (state.variables[index].type == TYPE_DB)
            {
                return (int)Memory::readVarByte(state, operand);
            }
            return (int)Memory::readVarWord(state, operand);
        }
        return 0;
    }
    if (type == OPERAND_INDEXED)
    {
        int offset = effectiveOffset(state, operand);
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
    if (type == OPERAND_MEMORY)
    {
        int index = 0;
        if (Memory::findVariable(state, operand, index))
        {
            if (state.variables[index].type == TYPE_DB)
            {
                Memory::writeVarByte(state, operand, (uint8_t)(value & 0xFF));
            }
            else
            {
                Memory::writeVarWord(state, operand, (uint16_t)(value & 0xFFFF));
            }
        }
        return;
    }
    if (type == OPERAND_INDEXED)
    {
        int offset = effectiveOffset(state, operand);
        Memory::writeWordAtOffset(state, offset, (uint16_t)(value & 0xFFFF));
        return;
    }
}
