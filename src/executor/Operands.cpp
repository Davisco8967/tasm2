#include "executor/Operands.h"
#include "parser/Tokens.h"

bool Operands::parseNumber(const std::string& token, int& outValue) {
    std::string trimmed = Tokens::trim(token);
    if (trimmed.empty()) {
        return false;
    }
    if (trimmed.size() >= 3 && trimmed[0] == '\'' && trimmed[trimmed.size() - 1] == '\'') {
        outValue = (int)(unsigned char)trimmed[1];
        return true;
    }
    char lastChar = trimmed[trimmed.size() - 1];
    if (lastChar == 'h' || lastChar == 'H') {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty()) {
            return false;
        }
        int value = 0;
        for (size_t index = 0; index < digits.size(); index = index + 1) {
            char current = digits[index];
            int digit = 0;
            if (current >= '0' && current <= '9') {
                digit = current - '0';
            }
            else if (current >= 'a' && current <= 'f') {
                digit = 10 + (current - 'a');
            }
            else if (current >= 'A' && current <= 'F') {
                digit = 10 + (current - 'A');
            }
            else {
                return false;
            }
            value = value * 16 + digit;
        }
        outValue = value;
        return true;
    }
    if (lastChar == 'b' || lastChar == 'B') {
        std::string digits = trimmed.substr(0, trimmed.size() - 1);
        if (digits.empty()) {
            return false;
        }
        bool allBinary = true;
        for (size_t index = 0; index < digits.size(); index = index + 1) {
            if (digits[index] != '0' && digits[index] != '1') {
                allBinary = false;
            }
        }
        if (allBinary) {
            int value = 0;
            for (size_t index = 0; index < digits.size(); index = index + 1) {
                value = value * 2 + (digits[index] - '0');
            }
            outValue = value;
            return true;
        }
        return false;
    }
    size_t start = 0;
    bool negative = false;
    if (trimmed[0] == '-') {
        negative = true;
        start = 1;
    }
    if (start >= trimmed.size()) {
        return false;
    }
    int value = 0;
    for (size_t index = start; index < trimmed.size(); index = index + 1) {
        char current = trimmed[index];
        if (current < '0' || current > '9') {
            return false;
        }
        value = value * 10 + (current - '0');
    }
    if (negative) {
        value = -value;
    }
    outValue = value;
    return true;
}

int Operands::readOperand(const MachineState& state, const std::string& operand, OperandType type) {
    return 0;
}

void Operands::writeOperand(MachineState& state, const std::string& operand, OperandType type, int value) {
}
