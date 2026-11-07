#ifndef FLAGS_H
#define FLAGS_H

#include "executor/MachineState.h"

namespace Flags
{
    void updateZeroSignParity(MachineState &state, int result, bool isByte);
    int add(MachineState &state, int a, int b, int carryIn, bool isByte);
    int subtract(MachineState &state, int a, int b, int borrowIn, bool isByte);
    int packFlags(const MachineState &state);
    void unpackFlags(MachineState &state, int value);
    void clearCarryOverflow(MachineState &state);
}

#endif
