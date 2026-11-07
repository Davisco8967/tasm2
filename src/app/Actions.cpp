#include "app/Actions.h"
#include "filesystem/FileManager.h"
#include "app/Examples.h"
#include "parser/Parser.h"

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

void Actions::requestExample(AppState &state, int index)
{
    state.pendingExample = index;
    state.pendingAction = ACTION_OPEN_EXAMPLE;
    state.showSaveDialog = state.isModified;
}

void Actions::runProgram(AppState &state)
{
    ParseResult result = Parser::parseSource(state.content);
    state.stackLines = result.stackLines;
    state.dataLines = result.dataLines;
    state.codeLines = result.codeLines;
    state.parseErrors = result.errors;
    state.entryLabel = result.entryLabel;
    state.executorNeedsInit = true;
    state.currentScreen = SCREEN_EXECUTOR;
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
    else if (state.pendingAction == ACTION_OPEN_EXAMPLE)
    {
        Examples::open(state, state.pendingExample);
    }
    else if (state.pendingAction == ACTION_QUIT)
    {
        state.confirmedQuit = true;
    }
    state.pendingAction = ACTION_NONE;
}
