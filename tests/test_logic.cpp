#include <cassert>
#include <cstdio>
#include <string>
#include "app/AppState.h"
#include "filesystem/FileManager.h"
#include "app/Actions.h"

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

void test_writeThenRead_roundTrip() {
    std::string path = "test_roundtrip.asm";
    std::string original = "MOV AX, 5\nADD AX, 3\n";
    bool wrote = FileManager::writeTextFile(path, original);
    assert(wrote == true);
    std::string readBack;
    bool read = FileManager::readTextFile(path, readBack);
    assert(read == true);
    assert(readBack == original);
    std::remove(path.c_str());
}

void test_readMissingFile_returnsFalse() {
    std::string readBack;
    bool read = FileManager::readTextFile("definitely_missing_file_12345.asm", readBack);
    assert(read == false);
}

void test_requestNew_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == true);
}

void test_requestNew_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestNew(state);
    assert(state.pendingAction == ACTION_NEW);
    assert(state.showSaveDialog == false);
}

void test_requestOpen_whenModified_opensDialog() {
    AppState state;
    initAppState(state);
    state.isModified = true;
    Actions::requestOpen(state);
    assert(state.pendingAction == ACTION_OPEN);
    assert(state.showSaveDialog == true);
}

void test_requestQuit_whenClean_noDialog() {
    AppState state;
    initAppState(state);
    state.isModified = false;
    Actions::requestQuit(state);
    assert(state.pendingAction == ACTION_QUIT);
    assert(state.showSaveDialog == false);
}

void test_executePending_quit_setsConfirmedQuit() {
    AppState state;
    initAppState(state);
    state.pendingAction = ACTION_QUIT;
    Actions::executePending(state);
    assert(state.confirmedQuit == true);
    assert(state.pendingAction == ACTION_NONE);
}

int main() {
    test_initAppState_defaults();
    test_writeThenRead_roundTrip();
    test_readMissingFile_returnsFalse();
    test_requestNew_whenModified_opensDialog();
    test_requestNew_whenClean_noDialog();
    test_requestOpen_whenModified_opensDialog();
    test_requestQuit_whenClean_noDialog();
    test_executePending_quit_setsConfirmedQuit();
    printf("All tests passed.\n");
    return 0;
}
