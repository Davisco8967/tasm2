#include "executor/Flags.h"

void Flags::updateZeroSignParity(MachineState &state, int result, bool isByte)
{
    int masked = 0;
    if (isByte)
    {
        masked = result & 0xFF;
    }
    else
    {
        masked = result & 0xFFFF;
    }
    if (masked == 0)
    {
        state.zeroFlag = true;
    }
    else
    {
        state.zeroFlag = false;
    }
    int signBit = 0;
    if (isByte)
    {
        signBit = masked & 0x80;
    }
    else
    {
        signBit = masked & 0x8000;
    }
    if (signBit != 0)
    {
        state.signFlag = true;
    }
    else
    {
        state.signFlag = false;
    }
    int lowByte = masked & 0xFF;
    int ones = 0;
    for (int bit = 0; bit < 8; bit = bit + 1)
    {
        if ((lowByte & (1 << bit)) != 0)
        {
            ones = ones + 1;
        }
    }
    if (ones % 2 == 0)
    {
        state.parityFlag = true;
    }
    else
    {
        state.parityFlag = false;
    }
}

int Flags::add(MachineState &state, int a, int b, int carryIn, bool isByte)
{
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte)
    {
        mask = 0xFF;
        signBit = 0x80;
    }
    int first = a & mask;
    int second = b & mask;
    int full = first + second + carryIn;
    int result = full & mask;
    state.carryFlag = (full > mask);
    state.overflowFlag = (((first ^ result) & (second ^ result) & signBit) != 0);
    state.auxiliaryFlag = (((first ^ second ^ result) & 0x10) != 0);
    updateZeroSignParity(state, result, isByte);
    return result;
}

int Flags::subtract(MachineState &state, int a, int b, int borrowIn, bool isByte)
{
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte)
    {
        mask = 0xFF;
        signBit = 0x80;
    }
    int first = a & mask;
    int second = b & mask;
    int full = first - second - borrowIn;
    int result = full & mask;
    state.carryFlag = (full < 0);
    state.overflowFlag = (((first ^ second) & (first ^ result) & signBit) != 0);
    state.auxiliaryFlag = (((first ^ second ^ result) & 0x10) != 0);
    updateZeroSignParity(state, result, isByte);
    return result;
}

int Flags::packFlags(const MachineState &state)
{
    int value = 0xF002;
    if (state.carryFlag)
    {
        value = value | 0x0001;
    }
    if (state.parityFlag)
    {
        value = value | 0x0004;
    }
    if (state.auxiliaryFlag)
    {
        value = value | 0x0010;
    }
    if (state.zeroFlag)
    {
        value = value | 0x0040;
    }
    if (state.signFlag)
    {
        value = value | 0x0080;
    }
    if (state.trapFlag)
    {
        value = value | 0x0100;
    }
    if (state.interruptFlag)
    {
        value = value | 0x0200;
    }
    if (state.directionFlag)
    {
        value = value | 0x0400;
    }
    if (state.overflowFlag)
    {
        value = value | 0x0800;
    }
    return value;
}

void Flags::unpackFlags(MachineState &state, int value)
{
    state.carryFlag = ((value & 0x0001) != 0);
    state.parityFlag = ((value & 0x0004) != 0);
    state.auxiliaryFlag = ((value & 0x0010) != 0);
    state.zeroFlag = ((value & 0x0040) != 0);
    state.signFlag = ((value & 0x0080) != 0);
    state.trapFlag = ((value & 0x0100) != 0);
    state.interruptFlag = ((value & 0x0200) != 0);
    state.directionFlag = ((value & 0x0400) != 0);
    state.overflowFlag = ((value & 0x0800) != 0);
}

void Flags::clearCarryOverflow(MachineState &state)
{
    state.carryFlag = false;
    state.overflowFlag = false;
}
