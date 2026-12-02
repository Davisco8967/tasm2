#include "platform/FileDialogs.h"

#if defined(_WIN32)
#include <windows.h>
#include <commdlg.h>

static bool runDialog(std::string &outPath, bool saving, const char *defaultName = "programma.asm",
                      const char *filter = "File Assembly (*.asm)\0*.asm\0Tutti i file\0*.*\0", const char *extension = "asm")
{
    char fileName[MAX_PATH];
    fileName[0] = '\0';
    if (saving)
    {
        lstrcpynA(fileName, defaultName, MAX_PATH);
    }
    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFile = fileName;
    ofn.nMaxFile = sizeof(fileName);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = extension;
    BOOL result = FALSE;
    if (saving)
    {
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
        result = GetSaveFileNameA(&ofn);
    }
    else
    {
        ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        result = GetOpenFileNameA(&ofn);
    }
    if (result == TRUE)
    {
        outPath = fileName;
        return true;
    }
    return false;
}

bool FileDialogs::available()
{
    return true;
}

bool FileDialogs::chooseOpenPath(std::string &outPath)
{
    return runDialog(outPath, false);
}

bool FileDialogs::chooseSavePath(std::string &outPath)
{
    return runDialog(outPath, true);
}

bool FileDialogs::chooseSaveSvgPath(std::string &outPath, const std::string &defaultName)
{
    return runDialog(outPath, true, defaultName.c_str(), "Immagine SVG (*.svg)\0*.svg\0", "svg");
}

#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>

EM_JS_DEPS(tasm2FileDialogs, "$UTF8ToString,$ccall");

EM_JS(void, tasm2OpenFilePicker, (), {
    var input = document.createElement('input');
    input.type = 'file';
    input.accept = '.asm,.ASM,.txt';
    input.onchange = function() {
        var file = input.files[0];
        if (!file) {
            return;
        }
        var reader = new FileReader();
        reader.onload = function() {
            Module.ccall('tasm2WebFileLoaded', null, ['string', 'string'], [file.name, reader.result]);
        };
        reader.readAsText(file);
    };
    input.click();
});

EM_JS(void, tasm2DownloadFile, (const char *name, const char *content), {
    var blob = new Blob([UTF8ToString(content)], {type: 'text/plain'});
    var link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = UTF8ToString(name);
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
    setTimeout(function() { URL.revokeObjectURL(link.href); }, 1000);
});

bool FileDialogs::available()
{
    return true;
}

bool FileDialogs::chooseOpenPath(std::string &outPath)
{
    (void)outPath;
    tasm2OpenFilePicker();
    return false;
}

bool FileDialogs::chooseSavePath(std::string &outPath)
{
    (void)outPath;
    return false;
}

bool FileDialogs::chooseSaveSvgPath(std::string &outPath, const std::string &defaultName)
{
    (void)outPath;
    (void)defaultName;
    return false;
}

void FileDialogs::downloadFile(const std::string &name, const std::string &content)
{
    tasm2DownloadFile(name.c_str(), content.c_str());
}

#else
#include <cstdio>
#include <cstdlib>

static bool hasProgram(const std::string &name)
{
    std::string command = "command -v " + name + " >/dev/null 2>&1";
    return std::system(command.c_str()) == 0;
}

static bool runAndReadPath(const std::string &command, std::string &outPath)
{
    FILE *pipe = popen(command.c_str(), "r");
    if (pipe == nullptr)
    {
        return false;
    }
    std::string text;
    char buffer[4096];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr)
    {
        text += buffer;
    }
    int status = pclose(pipe);
    while (text.empty() == false && (text[text.size() - 1] == '\n' || text[text.size() - 1] == '\r'))
    {
        text.erase(text.size() - 1);
    }
    if (status != 0 || text.empty())
    {
        return false;
    }
    outPath = text;
    return true;
}

bool FileDialogs::available()
{
    return hasProgram("zenity") || hasProgram("kdialog");
}

bool FileDialogs::chooseOpenPath(std::string &outPath)
{
    if (hasProgram("zenity"))
    {
        return runAndReadPath("zenity --file-selection --title='Apri file Assembly' "
                              "--file-filter='File Assembly | *.asm *.ASM' --file-filter='Tutti i file | *' 2>/dev/null",
                              outPath);
    }
    if (hasProgram("kdialog"))
    {
        return runAndReadPath("kdialog --title 'Apri file Assembly' --getopenfilename . '*.asm *.ASM|File Assembly' 2>/dev/null", outPath);
    }
    return false;
}

bool FileDialogs::chooseSavePath(std::string &outPath)
{
    if (hasProgram("zenity"))
    {
        return runAndReadPath("zenity --file-selection --save --confirm-overwrite --title='Salva file Assembly' "
                              "--filename=programma.asm 2>/dev/null",
                              outPath);
    }
    if (hasProgram("kdialog"))
    {
        return runAndReadPath("kdialog --title 'Salva file Assembly' --getsavefilename programma.asm '*.asm *.ASM|File Assembly' 2>/dev/null", outPath);
    }
    return false;
}

static std::string shellQuote(const std::string &text)
{
    std::string quoted = "'";
    for (size_t index = 0; index < text.size(); index = index + 1)
    {
        if (text[index] == '\'')
        {
            quoted += "'\\''";
        }
        else
        {
            quoted += text[index];
        }
    }
    return quoted + "'";
}

bool FileDialogs::chooseSaveSvgPath(std::string &outPath, const std::string &defaultName)
{
    if (hasProgram("zenity"))
    {
        return runAndReadPath("zenity --file-selection --save --confirm-overwrite --title='Esporta il diagramma di flusso' "
                              "--file-filter='Immagine SVG | *.svg' --filename=" + shellQuote(defaultName) + " 2>/dev/null",
                              outPath);
    }
    if (hasProgram("kdialog"))
    {
        return runAndReadPath("kdialog --title 'Esporta il diagramma di flusso' --getsavefilename " + shellQuote(defaultName) +
                                  " '*.svg|Immagine SVG' 2>/dev/null",
                              outPath);
    }
    return false;
}
#endif
