#ifndef FLOW_WINDOW_H
#define FLOW_WINDOW_H

#include "app/AppState.h"

// "Diagramma di flusso" window: the flowchart built by the engine, drawn with
// ImGui, highlighting the instruction being executed. Exports to SVG.
namespace FlowWindow
{
    void render(AppState &state);
}

#endif
