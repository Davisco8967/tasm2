#ifndef MACHINE_STATE_H
#define MACHINE_STATE_H

#include <cstdint>
#include <string>
#include <vector>
#include "structures/DataSegment.h"

struct Variable
{
    std::string name;
    int offset;
    DataType type;
    std::vector<uint8_t> bytes;
};

struct MachineState
{
    uint16_t ax;
    uint16_t bx;
    uint16_t cx;
    uint16_t dx;
    uint16_t si;
    uint16_t di;
    uint16_t bp;
    uint16_t sp;
    uint16_t ip;
    uint16_t cs;
    uint16_t ds;
    uint16_t es;
    uint16_t ss;

    bool carryFlag;
    bool zeroFlag;
    bool signFlag;
    bool overflowFlag;
    bool parityFlag;
    bool auxiliaryFlag;
    bool trapFlag;
    bool interruptFlag;
    bool directionFlag;

    std::vector<Variable> variables;
    std::vector<uint8_t> stack;

    std::string outputBuffer;
    std::string inputBuffer;
    int inputPosition;
    bool waitingForInput;
    bool echoInput;

    bool halted;
    int currentInstruction;
    // Instructions executed since the start. Unlike the history size it
    // stays right after the oldest states are dropped (HISTORY_LIMIT).
    int stepCount;
    // Teaching note about the last instruction (e.g. a signed overflow).
    // Shown next to the flags, never mixed with the program output.
    std::string notice;
};

#endif
