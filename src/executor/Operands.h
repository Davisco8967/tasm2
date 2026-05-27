#ifndef OPERANDS_H
#define OPERANDS_H

#include <string>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"

namespace Operands {
    bool parseNumber(const std::string& token, int& outValue);
    int readOperand(const MachineState& state, const std::string& operand, OperandType type);
    void writeOperand(MachineState& state, const std::string& operand, OperandType type, int value);
}

#endif
