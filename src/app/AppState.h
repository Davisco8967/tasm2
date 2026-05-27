#ifndef APP_STATE_H
#define APP_STATE_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

enum AppScreen {
    SCREEN_WELCOME,
    SCREEN_IDE
};

enum PendingAction {
    ACTION_NONE,
    ACTION_NEW,
    ACTION_OPEN,
    ACTION_QUIT
};

struct AppState {
    AppScreen currentScreen;
    std::string filePath;
    std::string content;
    bool isModified;
    PendingAction pendingAction;
    bool showSaveDialog;
    bool confirmedQuit;
    std::vector<StackData> stackLines;
    std::vector<DataSegment> dataLines;
    std::vector<CodeSegment> codeLines;
};

void initAppState(AppState& state);

#endif
