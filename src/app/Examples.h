#ifndef EXAMPLES_H
#define EXAMPLES_H

#include <string>
#include "app/AppState.h"

namespace Examples
{
    int count();
    std::string title(int index);
    std::string source(int index);
    void open(AppState &state, int index);
}

#endif
