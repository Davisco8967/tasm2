#ifndef APP_STATE_H
#define APP_STATE_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"
#include "parser/ParseResult.h"
#include "ui/ValueFormat.h"
#include "executor/Executor.h"

enum AppScreen
{
    SCREEN_WELCOME,
    SCREEN_IDE,
    SCREEN_EXECUTOR
};

enum PendingAction
{
    ACTION_NONE,
    ACTION_NEW,
    ACTION_OPEN,
    ACTION_OPEN_EXAMPLE,
    ACTION_QUIT
};

enum ThemeMode
{
    THEME_DARK,
    THEME_LIGHT
};

struct AppState
{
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
    std::vector<ParseError> parseErrors;
    std::string entryLabel;
    bool showHelpWindow;
    bool editorNeedsReload;
    bool editorNeedsParse;
    ExecutionContext execCtx;
    ValueEncoding encoding;
    float autoPlaySpeed;
    bool isPlaying;
    float playAccumulator;
    // "Vai alla Fine" was pressed: after the next input the program keeps running.
    bool runToEnd;
    bool executorNeedsInit;
    bool splitMainRegisters;
    ThemeMode themeMode;
    float accentR;
    float accentG;
    float accentB;
    bool showCreditsWindow;
    std::string errorMessage;
    int pendingExample;
    int pendingEditorLine;
    float fontScale;
    bool showFlowWindow;
    bool flowAssembly;
    float flowZoom;
};

void initAppState(AppState &state);

#endif
