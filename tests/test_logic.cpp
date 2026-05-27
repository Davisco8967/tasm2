#include <cassert>
#include <cstdio>
#include "app/AppState.h"

void test_initAppState_defaults() {
    AppState state;
    initAppState(state);
    assert(state.currentScreen == SCREEN_WELCOME);
    assert(state.filePath.empty());
    assert(state.content.empty());
    assert(state.isModified == false);
    assert(state.pendingAction == ACTION_NONE);
    assert(state.showSaveDialog == false);
    assert(state.confirmedQuit == false);
    assert(state.stackLines.empty());
    assert(state.dataLines.empty());
    assert(state.codeLines.empty());
}

int main() {
    test_initAppState_defaults();
    printf("All tests passed.\n");
    return 0;
}
