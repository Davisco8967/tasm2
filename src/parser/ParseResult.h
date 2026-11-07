#ifndef PARSE_RESULT_H
#define PARSE_RESULT_H

#include <string>
#include <vector>
#include "structures/StackData.h"
#include "structures/DataSegment.h"
#include "structures/CodeSegment.h"

enum ParseErrorType
{
    ERR_UNKNOWN_SECTION,
    ERR_BAD_DATA_DIRECTIVE,
    ERR_BAD_ARRAY,
    ERR_UNKNOWN_OPCODE,
    ERR_MISSING_OPERAND,
    ERR_MACRO,
    ERR_UNDEFINED_SYMBOL,
    ERR_UNDEFINED_LABEL,
    ERR_OVERFLOW,
    ERR_INVALID_OPERANDS
};

struct ParseError
{
    int lineNumber;
    std::string lineText;
    std::string message;
    ParseErrorType type;
};

struct ParseResult
{
    std::vector<StackData> stackLines;
    std::vector<DataSegment> dataLines;
    std::vector<CodeSegment> codeLines;
    std::vector<ParseError> errors;
    std::string entryLabel;
    int entryLine = 0;
};

#endif
