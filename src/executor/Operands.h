#ifndef OPERANDS_H
#define OPERANDS_H

#include <string>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"

namespace Operands
{
    struct MemoryReference
    {
        int offset;
        int size;
        bool inStack;
        bool hasVariable;
    };

    bool parseNumber(const std::string &token, int &outValue);
    MemoryReference resolveMemory(const MachineState &state, const std::string &operand);
    bool isAccessValid(const MachineState &state, const MemoryReference &reference, int size);
    int operandSize(const MachineState &state, const std::string &operand, OperandType type);
    bool memoryOperandIsByte(const MachineState &state, const std::string &operand);
    int readSized(const MachineState &state, const std::string &operand, OperandType type, int size);
    void writeSized(MachineState &state, const std::string &operand, OperandType type, int value, int size);
    int readOperand(const MachineState &state, const std::string &operand, OperandType type);
    void writeOperand(MachineState &state, const std::string &operand, OperandType type, int value);
}

#endif
