#ifndef TOKENS_H
#define TOKENS_H

#include <string>
#include <vector>
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

namespace Tokens {
    std::string trim(const std::string& text);
    std::string toUpper(const std::string& text);
    std::string stripComment(const std::string& line);
    std::vector<std::string> splitByComma(const std::string& text);
    bool isRegister(const std::string& text);
    bool lookupOpCode(const std::string& mnemonic, OpCode& outOpcode);
    int expectedOperandCount(OpCode opcode);
    ValueKind classifyValue(const std::string& token);
    OperandType classifyOperand(const std::string& operand);
}

#endif
