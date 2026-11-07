#include "filesystem/FileManager.h"
#include <fstream>
#include "platform/FileDialogs.h"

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

static bool reportMissingDialogs(AppState &state)
{
    if (FileDialogs::available())
    {
        return false;
    }
    state.errorMessage = "Nessuna finestra di dialogo per i file disponibile. Su Linux installa zenity o kdialog.";
    return true;
}

static const char *NEW_FILE_TEMPLATE =
    "; Nuovo programma Assembly 8086\n"
    ".MODEL SMALL\n"
    ".STACK 100h\n"
    "\n"
    ".DATA\n"
    "    ; dichiara qui le variabili, ad esempio:\n"
    "    ; messaggio DB 'Ciao!$'\n"
    "\n"
    ".CODE\n"
    "inizio:\n"
    "    mov ax, @data       ; DS deve puntare ai dati\n"
    "    mov ds, ax\n"
    "\n"
    "    ; scrivi qui il tuo programma\n"
    "\n"
    "    mov ah, 4Ch         ; termina il programma\n"
    "    int 21h\n"
    "END inizio\n";

bool FileManager::newFile(AppState &state)
{
    state.filePath = "";
    state.content = NEW_FILE_TEMPLATE;
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
    return true;
}

bool FileManager::loadPath(AppState &state, const std::string &path)
{
    std::string fileContent;
    if (readTextFile(path, fileContent) == false)
    {
        state.errorMessage = "Impossibile aprire il file: " + path;
        return false;
    }
    state.filePath = path;
    state.content = fileContent;
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
    return true;
}

bool FileManager::openFile(AppState &state)
{
    if (reportMissingDialogs(state))
    {
        return false;
    }
    std::string chosenPath;
    if (FileDialogs::chooseOpenPath(chosenPath) == false)
    {
        return false;
    }
    return loadPath(state, chosenPath);
}

#ifdef __EMSCRIPTEN__
static std::string downloadName(const AppState &state)
{
    if (state.filePath.empty())
    {
        return "programma.asm";
    }
    return state.filePath;
}

bool FileManager::saveFileAs(AppState &state)
{
    FileDialogs::downloadFile(downloadName(state), state.content);
    state.isModified = false;
    return true;
}

bool FileManager::saveFile(AppState &state)
{
    return saveFileAs(state);
}
#else
bool FileManager::saveFileAs(AppState &state)
{
    if (reportMissingDialogs(state))
    {
        return false;
    }
    std::string chosenPath;
    if (FileDialogs::chooseSavePath(chosenPath) == false)
    {
        return false;
    }
    if (writeTextFile(chosenPath, state.content) == false)
    {
        state.errorMessage = "Impossibile salvare il file: " + chosenPath;
        return false;
    }
    state.filePath = chosenPath;
    state.isModified = false;
    return true;
}

bool FileManager::saveFile(AppState &state)
{
    if (state.filePath.empty())
    {
        return saveFileAs(state);
    }
    if (writeTextFile(state.filePath, state.content) == false)
    {
        state.errorMessage = "Impossibile salvare il file: " + state.filePath;
        return false;
    }
    state.isModified = false;
    return true;
}
#endif
