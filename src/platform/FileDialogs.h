#ifndef FILE_DIALOGS_H
#define FILE_DIALOGS_H

#include <string>

namespace FileDialogs
{
    bool available();
    bool chooseOpenPath(std::string &outPath);
    bool chooseSavePath(std::string &outPath);
    // Save dialog for an exported image (flowchart), e.g. "diagramma.svg".
    bool chooseSaveSvgPath(std::string &outPath, const std::string &defaultName);
#ifdef __EMSCRIPTEN__
    void downloadFile(const std::string &name, const std::string &content);
#endif
}

#endif
