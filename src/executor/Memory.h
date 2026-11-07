#ifndef MEMORY_H
#define MEMORY_H

#include <cstdint>
#include <string>
#include "executor/MachineState.h"

namespace Memory
{
    void pushWord(MachineState &state, uint16_t value);
    uint16_t popWord(MachineState &state);
    bool findVariable(const MachineState &state, const std::string &name, int &outIndex);
    bool findVariableByOffset(const MachineState &state, int offset, int &outIndex);
    uint16_t readVarWord(const MachineState &state, const std::string &name);
    void writeVarWord(MachineState &state, const std::string &name, uint16_t value);
    uint8_t readVarByte(const MachineState &state, const std::string &name);
    void writeVarByte(MachineState &state, const std::string &name, uint8_t value);
    uint16_t readWordAtOffset(const MachineState &state, int offset);
    void writeWordAtOffset(MachineState &state, int offset, uint16_t value);
    uint8_t readByteAtOffset(const MachineState &state, int offset);
    void writeByteAtOffset(MachineState &state, int offset, uint8_t value);
    bool isValidDataOffset(const MachineState &state, int offset);
    uint8_t readStackByte(const MachineState &state, int offset);
    void writeStackByte(MachineState &state, int offset, uint8_t value);
}

#endif
