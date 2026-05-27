#include "intellisense/Intellisense.h"
#include "parser/Tokens.h"

namespace
{
    bool isTokenChar(char value)
    {
        if (value >= 'a' && value <= 'z')
        {
            return true;
        }
        if (value >= 'A' && value <= 'Z')
        {
            return true;
        }
        if (value >= '0' && value <= '9')
        {
            return true;
        }
        if (value == '.')
        {
            return true;
        }
        if (value == '_')
        {
            return true;
        }
        return false;
    }
}

std::string Intellisense::wordAtColumn(const std::string &line, int column)
{
    if (line.empty())
    {
        return "";
    }
    int size = (int)line.size();
    int clamped = column;
    if (clamped < 0)
    {
        clamped = 0;
    }
    if (clamped > size)
    {
        clamped = size;
    }
    int start = clamped;
    while (start > 0 && isTokenChar(line[start - 1]))
    {
        start = start - 1;
    }
    int end = clamped;
    while (end < size && isTokenChar(line[end]))
    {
        end = end + 1;
    }
    return line.substr(start, end - start);
}

Intellisense::Suggestion Intellisense::lookup(const std::string &word)
{
    Suggestion suggestion;
    suggestion.kind = SUGGESTION_NONE;
    suggestion.word = word;
    if (word.empty())
    {
        return suggestion;
    }

    std::string upper = Tokens::toUpper(word);

    Documentation::OpcodeDoc doc;
    if (Documentation::lookupOpcode(upper, doc))
    {
        suggestion.kind = SUGGESTION_OPCODE;
        suggestion.opcodeDoc = doc;
        return suggestion;
    }

    std::string registerNote;
    if (Documentation::lookupRegister(upper, registerNote))
    {
        suggestion.kind = SUGGESTION_REGISTER;
        suggestion.note = registerNote;
        return suggestion;
    }

    std::string directiveNote;
    if (Documentation::lookupDirective(upper, directiveNote))
    {
        suggestion.kind = SUGGESTION_DIRECTIVE;
        suggestion.note = directiveNote;
        return suggestion;
    }

    std::vector<std::string> all = Documentation::allOpcodeMnemonics();
    std::vector<std::string> matches;
    for (size_t index = 0; index < all.size(); index = index + 1)
    {
        const std::string &candidate = all[index];
        if (candidate.size() >= upper.size() && candidate.compare(0, upper.size(), upper) == 0)
        {
            matches.push_back(candidate);
        }
    }
    if (matches.empty() == false)
    {
        suggestion.kind = SUGGESTION_OPCODE_LIST;
        suggestion.matches = matches;
        return suggestion;
    }

    return suggestion;
}
