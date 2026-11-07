#ifndef FILE_DIALOGS_H
#define FILE_DIALOGS_H

#include <string>

namespace FileDialogs
{
    bool available();
    bool chooseOpenPath(std::string &outPath);
    bool chooseSavePath(std::string &outPath);
}

#endif
