#include <cassert>
#include <cstdio>
#include <string>
#include "app/AppState.h"
#include "filesystem/FileManager.h"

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

int main() {
    test_initAppState_defaults();
    test_writeThenRead_roundTrip();
    test_readMissingFile_returnsFalse();
    printf("All tests passed.\n");
    return 0;
}
