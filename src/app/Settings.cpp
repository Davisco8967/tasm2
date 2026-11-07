#include "app/Settings.h"
#include <sstream>
#include <fstream>
#include <cstdlib>
#include "platform/Paths.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

EM_JS_DEPS(tasm2Settings, "$UTF8ToString,$stringToNewUTF8");

EM_JS(char *, tasm2LoadStoredSettings, (), {
    var text = '';
    try {
        text = window.localStorage.getItem('tasm2-settings') || '';
    } catch (error) {
    }
    return stringToNewUTF8(text);
});

EM_JS(void, tasm2StoreSettings, (const char *text), {
    try {
        window.localStorage.setItem('tasm2-settings', UTF8ToString(text));
    } catch (error) {
    }
});
#endif

std::string Settings::serialize(const AppState &state)
{
    std::ostringstream out;
    int themeValue = 0;
    if (state.themeMode == THEME_LIGHT)
    {
        themeValue = 1;
    }
    int splitValue = 0;
    if (state.splitMainRegisters)
    {
        splitValue = 1;
    }
    out << "themeMode=" << themeValue << "\n";
    out << "accentR=" << state.accentR << "\n";
    out << "accentG=" << state.accentG << "\n";
    out << "accentB=" << state.accentB << "\n";
    out << "encoding=" << (int)state.encoding << "\n";
    out << "autoPlaySpeed=" << state.autoPlaySpeed << "\n";
    out << "splitMainRegisters=" << splitValue << "\n";
    out << "fontScale=" << state.fontScale << "\n";
    return out.str();
}

static bool parseLine(const std::string &line, std::string &key, std::string &value)
{
    std::string::size_type separator = line.find('=');
    if (separator == std::string::npos)
    {
        return false;
    }
    if (separator == 0)
    {
        return false;
    }
    key = line.substr(0, separator);
    value = line.substr(separator + 1);
    if (key.empty())
    {
        return false;
    }
    if (value.empty())
    {
        return false;
    }
    return true;
}

void Settings::deserialize(AppState &state, const std::string &text)
{
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line))
    {
        if (line.empty())
        {
            continue;
        }
        if (line[line.size() - 1] == '\r')
        {
            line.erase(line.size() - 1);
        }
        std::string key;
        std::string value;
        bool ok = parseLine(line, key, value);
        if (ok == false)
        {
            continue;
        }
        if (key == "themeMode")
        {
            int themeValue = std::atoi(value.c_str());
            if (themeValue == 1)
            {
                state.themeMode = THEME_LIGHT;
            }
            else
            {
                state.themeMode = THEME_DARK;
            }
        }
        else if (key == "accentR")
        {
            state.accentR = (float)std::atof(value.c_str());
        }
        else if (key == "accentG")
        {
            state.accentG = (float)std::atof(value.c_str());
        }
        else if (key == "accentB")
        {
            state.accentB = (float)std::atof(value.c_str());
        }
        else if (key == "encoding")
        {
            state.encoding = (ValueEncoding)std::atoi(value.c_str());
        }
        else if (key == "autoPlaySpeed")
        {
            state.autoPlaySpeed = (float)std::atof(value.c_str());
        }
        else if (key == "fontScale")
        {
            float scale = (float)std::atof(value.c_str());
            if (scale >= 0.8f && scale <= 2.5f)
            {
                state.fontScale = scale;
            }
        }
        else if (key == "splitMainRegisters")
        {
            int splitValue = std::atoi(value.c_str());
            if (splitValue == 1)
            {
                state.splitMainRegisters = true;
            }
            else
            {
                state.splitMainRegisters = false;
            }
        }
    }
}

void Settings::load(AppState &state)
{
#ifdef __EMSCRIPTEN__
    char *stored = tasm2LoadStoredSettings();
    Settings::deserialize(state, stored);
    std::free(stored);
    return;
#endif
    std::ifstream file(Paths::configFile("settings.ini").c_str());
    if (file.is_open() == false)
    {
        return;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    Settings::deserialize(state, buffer.str());
}

void Settings::save(const AppState &state)
{
#ifdef __EMSCRIPTEN__
    tasm2StoreSettings(Settings::serialize(state).c_str());
    return;
#endif
    std::ofstream file(Paths::configFile("settings.ini").c_str());
    if (file.is_open() == false)
    {
        return;
    }
    file << Settings::serialize(state);
    file.close();
}
