#ifndef EXECUTOR_PANELS_H
#define EXECUTOR_PANELS_H

#include "app/AppState.h"
#include "executor/MachineState.h"

namespace ExecutorPanels
{
    void renderMainRegisters(AppState &state, const MachineState &machine);
    void renderPointers(AppState &state, const MachineState &machine);
    void renderSegments(AppState &state, const MachineState &machine);
    void renderFlags(const MachineState &machine);
    void renderStack(AppState &state, const MachineState &machine);
    void renderVariables(AppState &state, const MachineState &machine);
}

#endif
