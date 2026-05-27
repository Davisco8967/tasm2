#include "parser/Tokens.h"
#include <cctype>

std::string Tokens::trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && std::isspace((unsigned char)text[start])) {
        start = start + 1;
    }
    size_t end = text.size();
    while (end > start && std::isspace((unsigned char)text[end - 1])) {
        end = end - 1;
    }
    return text.substr(start, end - start);
}

std::string Tokens::toUpper(const std::string& text) {
    std::string result = text;
    for (size_t index = 0; index < result.size(); index = index + 1) {
        result[index] = (char)std::toupper((unsigned char)result[index]);
    }
    return result;
}

std::string Tokens::stripComment(const std::string& line) {
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < line.size(); index = index + 1) {
        char current = line[index];
        if (current == '\'' && insideDouble == false) {
            insideSingle = !insideSingle;
        }
        else if (current == '"' && insideSingle == false) {
            insideDouble = !insideDouble;
        }
        else if (current == ';' && insideSingle == false && insideDouble == false) {
            return line.substr(0, index);
        }
    }
    return line;
}

std::vector<std::string> Tokens::splitByComma(const std::string& text) {
    std::vector<std::string> parts;
    std::string current;
    bool insideSingle = false;
    bool insideDouble = false;
    for (size_t index = 0; index < text.size(); index = index + 1) {
        char currentChar = text[index];
        if (currentChar == '\'' && insideDouble == false) {
            insideSingle = !insideSingle;
            current += currentChar;
        }
        else if (currentChar == '"' && insideSingle == false) {
            insideDouble = !insideDouble;
            current += currentChar;
        }
        else if (currentChar == ',' && insideSingle == false && insideDouble == false) {
            parts.push_back(trim(current));
            current = "";
        }
        else {
            current += currentChar;
        }
    }
    parts.push_back(trim(current));
    return parts;
}
