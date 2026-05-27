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

void Flags::updateAddFlags(MachineState &state, int a, int b, int result, bool isByte)
{
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte)
    {
        mask = 0xFF;
        signBit = 0x80;
    }
    if ((result & ~mask) != 0)
    {
        state.carryFlag = true;
    }
    else
    {
        state.carryFlag = false;
    }
    int signA = a & signBit;
    int signB = b & signBit;
    int signR = result & signBit;
    if (signA == signB && signR != signA)
    {
        state.overflowFlag = true;
    }
    else
    {
        state.overflowFlag = false;
    }
    if (((a & 0xF) + (b & 0xF)) > 0xF)
    {
        state.auxiliaryFlag = true;
    }
    else
    {
        state.auxiliaryFlag = false;
    }
    updateZeroSignParity(state, result, isByte);
}

void Flags::updateSubFlags(MachineState &state, int a, int b, int result, bool isByte)
{
    int mask = 0xFFFF;
    int signBit = 0x8000;
    if (isByte)
    {
        mask = 0xFF;
        signBit = 0x80;
    }
    int unsignedA = a & mask;
    int unsignedB = b & mask;
    if (unsignedA < unsignedB)
    {
        state.carryFlag = true;
    }
    else
    {
        state.carryFlag = false;
    }
    int signA = a & signBit;
    int signB = b & signBit;
    int signR = result & signBit;
    if (signA != signB && signR != signA)
    {
        state.overflowFlag = true;
    }
    else
    {
        state.overflowFlag = false;
    }
    if ((a & 0xF) < (b & 0xF))
    {
        state.auxiliaryFlag = true;
    }
    else
    {
        state.auxiliaryFlag = false;
    }
    updateZeroSignParity(state, result, isByte);
}

void Flags::clearCarryOverflow(MachineState &state)
{
    state.carryFlag = false;
    state.overflowFlag = false;
}
