#ifndef SETTINGS_H
#define SETTINGS_H

#include <string>
#include "app/AppState.h"

namespace Settings
{
    std::string serialize(const AppState &state);
    void deserialize(AppState &state, const std::string &text);
    void load(AppState &state);
    void save(const AppState &state);
}

#endif
