#ifndef REGISTERS_H
#define REGISTERS_H

#include <cstdint>
#include <string>
#include "executor/MachineState.h"

namespace Registers {
    bool is8BitRegister(const std::string& name);
    bool is16BitRegister(const std::string& name);
    uint16_t read16(const MachineState& state, const std::string& name);
    void write16(MachineState& state, const std::string& name, uint16_t value);
    uint8_t read8(const MachineState& state, const std::string& name);
    void write8(MachineState& state, const std::string& name, uint8_t value);
}

#endif
