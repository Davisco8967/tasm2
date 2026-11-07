#ifndef TOKENS_H
#define TOKENS_H

#include <string>
#include <vector>
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

namespace Tokens
{
    std::string trim(const std::string &text);
    std::string toUpper(const std::string &text);
    std::string stripComment(const std::string &line);
    std::vector<std::string> splitByComma(const std::string &text);
    bool isRegister(const std::string &text);
    struct AddressTerm
    {
        std::string text;
        bool negative;
    };

    struct AddressParts
    {
        int explicitSize;
        std::string segmentOverride;
        std::vector<AddressTerm> terms;
    };

    bool lookupOpCode(const std::string &mnemonic, OpCode &outOpcode);
    bool lookupPrefix(const std::string &mnemonic, std::string &outPrefix);
    std::vector<std::string> allMnemonics();
    int expectedOperandCount(OpCode opcode);
    int maxOperandCount(OpCode opcode);
    bool isLabelOpcode(OpCode opcode);
    bool isStringOpcode(OpCode opcode);
    bool isSegmentRegister(const std::string &text);
    int registerWidth(const std::string &text);
    AddressParts splitAddress(const std::string &operand);
    ValueKind classifyValue(const std::string &token);
    OperandType classifyOperand(const std::string &operand);
}

#endif
