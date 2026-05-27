#include "app/AppState.h"

void initAppState(AppState& state) {
    state.currentScreen = SCREEN_WELCOME;
    state.filePath = "";
    state.content = "";
    state.isModified = false;
    state.pendingAction = ACTION_NONE;
    state.showSaveDialog = false;
    state.confirmedQuit = false;
    state.stackLines.clear();
    state.dataLines.clear();
    state.codeLines.clear();
    state.parseErrors.clear();
    state.showHelpWindow = false;
    state.editorNeedsReload = false;
    state.editorNeedsParse = true;
}
