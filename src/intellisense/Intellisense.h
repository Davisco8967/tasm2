#ifndef INTELLISENSE_H
#define INTELLISENSE_H

#include <string>
#include <vector>
#include "docs/Documentation.h"

namespace Intellisense
{
    enum SuggestionKind
    {
        SUGGESTION_NONE,
        SUGGESTION_OPCODE,
        SUGGESTION_OPCODE_LIST,
        SUGGESTION_REGISTER,
        SUGGESTION_DIRECTIVE
    };

    struct Suggestion
    {
        SuggestionKind kind;
        std::string word;
        Documentation::OpcodeDoc opcodeDoc;
        std::vector<std::string> matches;
        std::string note;
    };

    std::string wordAtColumn(const std::string &line, int column);
    Suggestion lookup(const std::string &word);
}

#endif
