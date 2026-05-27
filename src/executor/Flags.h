#ifndef FLAGS_H
#define FLAGS_H

#include "executor/MachineState.h"

namespace Flags
{
    void updateZeroSignParity(MachineState &state, int result, bool isByte);
    void updateAddFlags(MachineState &state, int a, int b, int result, bool isByte);
    void updateSubFlags(MachineState &state, int a, int b, int result, bool isByte);
    void clearCarryOverflow(MachineState &state);
}

#endif
