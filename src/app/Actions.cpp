#include "app/Actions.h"
#include "filesystem/FileManager.h"

void Actions::requestNew(AppState &state)
{
    state.pendingAction = ACTION_NEW;
    if (state.isModified)
    {
        state.showSaveDialog = true;
    }
    else
    {
        state.showSaveDialog = false;
    }
}

void Actions::requestOpen(AppState &state)
{
    state.pendingAction = ACTION_OPEN;
    if (state.isModified)
    {
        state.showSaveDialog = true;
    }
    else
    {
        state.showSaveDialog = false;
    }
}

void Actions::requestQuit(AppState &state)
{
    state.pendingAction = ACTION_QUIT;
    if (state.isModified)
    {
        state.showSaveDialog = true;
    }
    else
    {
        state.showSaveDialog = false;
    }
}

void Actions::executePending(AppState &state)
{
    if (state.pendingAction == ACTION_NEW)
    {
        FileManager::newFile(state);
    }
    else if (state.pendingAction == ACTION_OPEN)
    {
        FileManager::openFile(state);
    }
    else if (state.pendingAction == ACTION_QUIT)
    {
        state.confirmedQuit = true;
    }
    state.pendingAction = ACTION_NONE;
}
