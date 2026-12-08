#include "app/AppState.h"

void initAppState(AppState &state)
{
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
    state.execCtx.code.clear();
    state.execCtx.labels.clear();
    state.execCtx.history.clear();
    state.encoding = ENC_HEX;
    state.autoPlaySpeed = 2.0f;
    state.isPlaying = false;
    state.playAccumulator = 0.0f;
    state.runToEnd = false;
    state.executorNeedsInit = false;
    state.splitMainRegisters = false;
    state.themeMode = THEME_DARK;
    state.accentR = 0.26f;
    state.accentG = 0.59f;
    state.accentB = 0.98f;
    state.showCreditsWindow = false;
    state.errorMessage = "";
    state.pendingExample = -1;
    state.pendingEditorLine = -1;
    state.fontScale = 1.0f;
    state.showFlowWindow = false;
    state.flowAssembly = false;
    state.flowZoom = 1.0f;
}
