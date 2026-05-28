#ifndef THEME_H
#define THEME_H

#include <imgui/imgui.h>
#include "app/AppState.h"

namespace Theme
{
    void apply(const AppState &state);
    ImVec4 clearColor(const AppState &state);
}

#endif
