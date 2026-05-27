#include "filesystem/FileManager.h"
#include <fstream>
#include <cstdio>
#include <windows.h>
#include <commdlg.h>

bool FileManager::writeTextFile(const std::string &path, const std::string &content)
{
    std::ofstream output(path.c_str(), std::ios::binary);
    if (!output.is_open())
    {
        return false;
    }
    output.write(content.data(), (std::streamsize)content.size());
    output.close();
    return true;
}

bool FileManager::readTextFile(const std::string &path, std::string &outContent)
{
    std::ifstream input(path.c_str(), std::ios::binary);
    if (!input.is_open())
    {
        return false;
    }
    std::string allText;
    char buffer[4096];
    while (true)
    {
        input.read(buffer, sizeof(buffer));
        std::streamsize readCount = input.gcount();
        if (readCount > 0)
        {
            allText.append(buffer, (size_t)readCount);
        }
        if (readCount < (std::streamsize)sizeof(buffer))
        {
            break;
        }
    }
    input.close();
    outContent = allText;
    return true;
}

bool FileManager::openOpenDialog(std::string &outPath)
{
    char fileName[260];
    fileName[0] = '\0';
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    BOOL result = GetOpenFileNameA(&ofn);
    if (result == TRUE)
    {
        outPath = fileName;
        return true;
    }
    return false;
}

bool FileManager::openSaveDialog(std::string &outPath)
{
    char fileName[260];
    fileName[0] = '\0';
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL;
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrFilter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "asm";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    BOOL result = GetSaveFileNameA(&ofn);
    if (result == TRUE)
    {
        outPath = fileName;
        return true;
    }
    return false;
}

bool FileManager::newFile(AppState &state)
{
    std::string chosenPath;
    bool chosen = openSaveDialog(chosenPath);
    if (chosen == false)
    {
        return false;
    }
    bool wrote = writeTextFile(chosenPath, "");
    if (wrote == false)
    {
        return false;
    }
    state.filePath = chosenPath;
    state.content = "";
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
    return true;
}

bool FileManager::openFile(AppState &state)
{
    std::string chosenPath;
    bool chosen = openOpenDialog(chosenPath);
    if (chosen == false)
    {
        return false;
    }
    std::string fileContent;
    bool read = readTextFile(chosenPath, fileContent);
    if (read == false)
    {
        return false;
    }
    state.filePath = chosenPath;
    state.content = fileContent;
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
    return true;
}

bool FileManager::saveFile(AppState &state)
{
    if (state.filePath.empty())
    {
        std::string chosenPath;
        bool chosen = openSaveDialog(chosenPath);
        if (chosen == false)
        {
            return false;
        }
        state.filePath = chosenPath;
    }
    bool wrote = writeTextFile(state.filePath, state.content);
    if (wrote == false)
    {
        return false;
    }
    state.isModified = false;
    return true;
}
