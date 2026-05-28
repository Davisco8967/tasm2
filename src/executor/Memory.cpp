#include "executor/Memory.h"
#include "parser/Tokens.h"

void Memory::pushWord(MachineState &state, uint16_t value)
{
    state.sp = (uint16_t)(state.sp - 2);
    state.stack[state.sp] = (uint8_t)(value & 0x00FF);
    state.stack[state.sp + 1] = (uint8_t)((value >> 8) & 0x00FF);
}

uint16_t Memory::popWord(MachineState &state)
{
    uint8_t low = state.stack[state.sp];
    uint8_t high = state.stack[state.sp + 1];
    state.sp = (uint16_t)(state.sp + 2);
    return (uint16_t)(low | ((uint16_t)high << 8));
}

bool Memory::findVariable(const MachineState &state, const std::string &name, int &outIndex)
{
    std::string upper = Tokens::toUpper(name);
    for (size_t index = 0; index < state.variables.size(); index = index + 1)
    {
        if (Tokens::toUpper(state.variables[index].name) == upper)
        {
            outIndex = (int)index;
            return true;
        }
    }
    return false;
}

bool Memory::findVariableByOffset(const MachineState &state, int offset, int &outIndex)
{
    for (size_t index = 0; index < state.variables.size(); index = index + 1)
    {
        const Variable &var = state.variables[index];
        int start = var.offset;
        int end = var.offset + (int)var.bytes.size();
        if (offset >= start && offset < end)
        {
            outIndex = (int)index;
            return true;
        }
    }
    return false;
}

uint16_t Memory::readVarWord(const MachineState &state, const std::string &name)
{
    int index = 0;
    if (findVariable(state, name, index) == false)
    {
        return 0;
    }
    const Variable &var = state.variables[index];
    uint8_t low = 0;
    uint8_t high = 0;
    if (var.bytes.size() >= 1)
    {
        low = var.bytes[0];
    }
    if (var.bytes.size() >= 2)
    {
        high = var.bytes[1];
    }
    return (uint16_t)(low | ((uint16_t)high << 8));
}

void Memory::writeVarWord(MachineState &state, const std::string &name, uint16_t value)
{
    int index = 0;
    if (findVariable(state, name, index) == false)
    {
        return;
    }
    Variable &var = state.variables[index];
    if (var.bytes.size() < 2)
    {
        var.bytes.assign(2, 0);
    }
    var.bytes[0] = (uint8_t)(value & 0x00FF);
    var.bytes[1] = (uint8_t)((value >> 8) & 0x00FF);
}

uint8_t Memory::readVarByte(const MachineState &state, const std::string &name)
{
    int index = 0;
    if (findVariable(state, name, index) == false)
    {
        return 0;
    }
    const Variable &var = state.variables[index];
    if (var.bytes.empty())
    {
        return 0;
    }
    return var.bytes[0];
}

void Memory::writeVarByte(MachineState &state, const std::string &name, uint8_t value)
{
    int index = 0;
    if (findVariable(state, name, index) == false)
    {
        return;
    }
    Variable &var = state.variables[index];
    if (var.bytes.empty())
    {
        var.bytes.assign(1, 0);
    }
    var.bytes[0] = value;
}

uint16_t Memory::readWordAtOffset(const MachineState &state, int offset)
{
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false)
    {
        return 0;
    }
    const Variable &var = state.variables[index];
    int start = offset - var.offset;
    uint8_t low = 0;
    uint8_t high = 0;
    if (start >= 0 && start < (int)var.bytes.size())
    {
        low = var.bytes[start];
    }
    if (start + 1 >= 0 && start + 1 < (int)var.bytes.size())
    {
        high = var.bytes[start + 1];
    }
    return (uint16_t)(low | ((uint16_t)high << 8));
}

void Memory::writeWordAtOffset(MachineState &state, int offset, uint16_t value)
{
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false)
    {
        return;
    }
    Variable &var = state.variables[index];
    int start = offset - var.offset;
    if (start >= 0 && start < (int)var.bytes.size())
    {
        var.bytes[start] = (uint8_t)(value & 0x00FF);
    }
    if (start + 1 >= 0 && start + 1 < (int)var.bytes.size())
    {
        var.bytes[start + 1] = (uint8_t)((value >> 8) & 0x00FF);
    }
}

uint8_t Memory::readByteAtOffset(const MachineState &state, int offset)
{
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false)
    {
        return 0;
    }
    const Variable &var = state.variables[index];
    int start = offset - var.offset;
    if (start >= 0 && start < (int)var.bytes.size())
    {
        return var.bytes[start];
    }
    return 0;
}

void Memory::writeByteAtOffset(MachineState &state, int offset, uint8_t value)
{
    int index = 0;
    if (findVariableByOffset(state, offset, index) == false)
    {
        return;
    }
    Variable &var = state.variables[index];
    int start = offset - var.offset;
    if (start >= 0 && start < (int)var.bytes.size())
    {
        var.bytes[start] = value;
    }
}
