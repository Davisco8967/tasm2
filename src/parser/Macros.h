#ifndef MACROS_H
#define MACROS_H

#include <string>
#include <vector>

struct SourceLine {
    std::string text;
    int originalLineNumber;
    std::string display;   // text before constants are replaced, for display
};

struct MacroError {
    int lineNumber;
    std::string message;
};

namespace Macros {
    std::vector<SourceLine> expand(const std::vector<SourceLine>& input,
                                   std::vector<MacroError>& errors);
}

#endif
