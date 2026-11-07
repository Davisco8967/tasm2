#include "platform/Paths.h"
#include <cstdlib>
#include <filesystem>

static std::string environmentValue(const char *name)
{
    const char *value = std::getenv(name);
    if (value == nullptr)
    {
        return "";
    }
    return value;
}

static std::string configDirectory()
{
#if defined(__EMSCRIPTEN__)
    return "";
#elif defined(_WIN32)
    std::string base = environmentValue("APPDATA");
    if (base.empty())
    {
        return "";
    }
    return base + "\\TASM2";
#elif defined(__APPLE__)
    std::string home = environmentValue("HOME");
    if (home.empty())
    {
        return "";
    }
    return home + "/Library/Application Support/TASM2";
#else
    std::string base = environmentValue("XDG_CONFIG_HOME");
    if (base.empty())
    {
        std::string home = environmentValue("HOME");
        if (home.empty())
        {
            return "";
        }
        base = home + "/.config";
    }
    return base + "/tasm2";
#endif
}

std::string Paths::configFile(const std::string &fileName)
{
    std::string directory = configDirectory();
    if (directory.empty())
    {
        return fileName;
    }
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
    {
        return fileName;
    }
    return (std::filesystem::path(directory) / fileName).string();
}
