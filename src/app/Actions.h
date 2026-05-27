#ifndef ACTIONS_H
#define ACTIONS_H

#include "app/AppState.h"

namespace Actions
{
    void requestNew(AppState &state);
    void requestOpen(AppState &state);
    void requestQuit(AppState &state);
    void executePending(AppState &state);
}

#endif
