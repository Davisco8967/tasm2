#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include <string>
#include "app/AppState.h"

namespace FileManager
{
    bool readTextFile(const std::string &path, std::string &outContent);
    bool writeTextFile(const std::string &path, const std::string &content);
    bool openOpenDialog(std::string &outPath);
    bool openSaveDialog(std::string &outPath);
    bool newFile(AppState &state);
    bool openFile(AppState &state);
    bool saveFile(AppState &state);
}

#endif
