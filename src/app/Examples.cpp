#include "app/Examples.h"
#include "ExamplesData.h"

int Examples::count()
{
    return (int)(sizeof(embeddedExamples) / sizeof(embeddedExamples[0]));
}

std::string Examples::source(int index)
{
    if (index < 0 || index >= count())
    {
        return "";
    }
    return embeddedExamples[index].source;
}

std::string Examples::title(int index)
{
    std::string text = source(index);
    size_t end = text.find('\n');
    std::string firstLine = text.substr(0, end);
    size_t start = firstLine.find_first_not_of("; \t");
    if (start == std::string::npos)
    {
        return embeddedExamples[index].fileName;
    }
    firstLine = firstLine.substr(start);
    size_t colon = firstLine.find(':');
    if (colon != std::string::npos)
    {
        firstLine = firstLine.substr(0, colon);
    }
    while (firstLine.empty() == false && (firstLine[firstLine.size() - 1] == '\r' || firstLine[firstLine.size() - 1] == ' '))
    {
        firstLine.erase(firstLine.size() - 1);
    }
    return firstLine;
}

void Examples::open(AppState &state, int index)
{
    if (index < 0 || index >= count())
    {
        return;
    }
    state.filePath = "";
    state.content = source(index);
    state.isModified = false;
    state.currentScreen = SCREEN_IDE;
    state.editorNeedsReload = true;
}
