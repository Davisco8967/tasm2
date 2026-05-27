#ifndef PARSER_H
#define PARSER_H

#include <string>
#include "parser/ParseResult.h"

namespace Parser
{
    ParseResult parseSource(const std::string &source);
}

#endif
