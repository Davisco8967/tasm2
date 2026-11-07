#include "executor/Operands.h"
#include "parser/Tokens.h"
#include "parser/Semantics.h"
#include "executor/Registers.h"
#include "executor/Memory.h"

namespace
{
    int variableSize(DataType type)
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

    bool startsWithKeyword(const std::string &upper, const std::string &keyword)
    {
        if (upper.size() <= keyword.size())
        {
            return false;
        }
        return upper.compare(0, keyword.size(), keyword) == 0 && (upper[keyword.size()] == ' ' || upper[keyword.size()] == '\t');
    }

    int immediateValue(const MachineState &state, const std::string &operand)
    {
        std::string trimmed = Tokens::trim(operand);
        std::string upper = Tokens::toUpper(trimmed);
        if (startsWithKeyword(upper, "OFFSET"))
        {
            Operands::MemoryReference reference = Operands::resolveMemory(state, trimmed.substr(6));
            return reference.offset;
        }
        if (startsWithKeyword(upper, "SEG"))
        {
            return (int)state.ds;
        }
        int value = 0;
        Operands::parseNumber(trimmed, value);
        return value;
    }

    int readMemory(const MachineState &state, const Operands::MemoryReference &reference, int size)
    {
        int low = 0;
        int high = 0;
        if (reference.inStack)
        {
            low = Memory::readStackByte(state, reference.offset);
            if (size == 2)
            {
                high = Memory::readStackByte(state, reference.offset + 1);
            }
        }
        else
        {
            low = Memory::readByteAtOffset(state, reference.offset);
            if (size == 2)
            {
                high = Memory::readByteAtOffset(state, reference.offset + 1);
            }
        }
        return low | (high << 8);
    }

    void writeMemory(MachineState &state, const Operands::MemoryReference &reference, int value, int size)
    {
        if (reference.inStack)
        {
            Memory::writeStackByte(state, reference.offset, (uint8_t)(value & 0xFF));
            if (size == 2)
            {
                Memory::writeStackByte(state, reference.offset + 1, (uint8_t)((value >> 8) & 0xFF));
            }
            return;
        }
        Memory::writeByteAtOffset(state, reference.offset, (uint8_t)(value & 0xFF));
        if (size == 2)
        {
            Memory::writeByteAtOffset(state, reference.offset + 1, (uint8_t)((value >> 8) & 0xFF));
        }
    }

    int clampSize(int size)
    {
        if (size == 1)
        {
            return 1;
        }
        return 2;
    }
}

bool Operands::parseNumber(const std::string &token, int &outValue)
{
    long long value = 0;
    if (Semantics::parseSignedNumber(token, value) == false)
    {
        return false;
    }
    outValue = (int)value;
    return true;
}

Operands::MemoryReference Operands::resolveMemory(const MachineState &state, const std::string &operand)
{
    Tokens::AddressParts parts = Tokens::splitAddress(operand);
    MemoryReference reference;
    reference.offset = 0;
    reference.size = parts.explicitSize;
    reference.inStack = false;
    reference.hasVariable = false;
    bool usesBasePointer = false;
    for (size_t index = 0; index < parts.terms.size(); index = index + 1)
    {
        const std::string &part = parts.terms[index].text;
        int sign = 1;
        if (parts.terms[index].negative)
        {
            sign = -1;
        }
        if (Registers::is16BitRegister(part))
        {
            if (Tokens::toUpper(part) == "BP")
            {
                usesBasePointer = true;
            }
            reference.offset = reference.offset + sign * (int)Registers::read16(state, part);
            continue;
        }
        if (Registers::is8BitRegister(part))
        {
            reference.offset = reference.offset + sign * (int)Registers::read8(state, part);
            continue;
        }
        int number = 0;
        if (parseNumber(part, number))
        {
            reference.offset = reference.offset + sign * number;
            continue;
        }
        int varIndex = 0;
        if (Memory::findVariable(state, part, varIndex))
        {
            reference.offset = reference.offset + sign * state.variables[varIndex].offset;
            reference.hasVariable = true;
            if (reference.size == 0)
            {
                reference.size = variableSize(state.variables[varIndex].type);
            }
        }
    }
    reference.offset = reference.offset & 0xFFFF;
    if (parts.segmentOverride == "SS")
    {
        reference.inStack = true;
    }
    else if (parts.segmentOverride.empty() && usesBasePointer)
    {
        reference.inStack = true;
    }
    return reference;
}

bool Operands::isAccessValid(const MachineState &state, const MemoryReference &reference, int size)
{
    int count = clampSize(size);
    for (int index = 0; index < count; index = index + 1)
    {
        int position = reference.offset + index;
        if (reference.inStack)
        {
            if (position < 0 || position >= (int)state.stack.size())
            {
                return false;
            }
        }
        else if (Memory::isValidDataOffset(state, position) == false)
        {
            return false;
        }
    }
    return true;
}

int Operands::operandSize(const MachineState &state, const std::string &operand, OperandType type)
{
    if (type == OPERAND_REGISTER)
    {
        return Tokens::registerWidth(operand);
    }
    if (type == OPERAND_MEMORY || type == OPERAND_INDEXED)
    {
        std::string trimmed = Tokens::trim(operand);
        if (trimmed.empty() == false && trimmed[0] == '@')
        {
            return 2;
        }
        return resolveMemory(state, operand).size;
    }
    return 0;
}

bool Operands::memoryOperandIsByte(const MachineState &state, const std::string &operand)
{
    return resolveMemory(state, operand).size == 1;
}

int Operands::readSized(const MachineState &state, const std::string &operand, OperandType type, int size)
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
        return immediateValue(state, operand);
    }
    if (type == OPERAND_MEMORY || type == OPERAND_INDEXED)
    {
        return readMemory(state, resolveMemory(state, operand), clampSize(size));
    }
    return 0;
}

void Operands::writeSized(MachineState &state, const std::string &operand, OperandType type, int value, int size)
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
        writeMemory(state, resolveMemory(state, operand), value, clampSize(size));
    }
}

int Operands::readOperand(const MachineState &state, const std::string &operand, OperandType type)
{
    return readSized(state, operand, type, operandSize(state, operand, type));
}

void Operands::writeOperand(MachineState &state, const std::string &operand, OperandType type, int value)
{
    writeSized(state, operand, type, value, operandSize(state, operand, type));
}
