#ifndef FILE_DIALOGS_H
#define FILE_DIALOGS_H

#include <string>

namespace FileDialogs
{
    bool available();
    bool chooseOpenPath(std::string &outPath);
    bool chooseSavePath(std::string &outPath);
#ifdef __EMSCRIPTEN__
    void downloadFile(const std::string &name, const std::string &content);
#endif
}

#endif
