#ifndef SEMANTICS_H
#define SEMANTICS_H

#include <string>
#include "parser/ParseResult.h"
#include "structures/DataSegment.h"

namespace Semantics
{
    bool parseSignedNumber(const std::string &token, long long &value);
    bool fitsInType(long long value, DataType type);
    int registerByteWidth(const std::string &registerName);
    void validate(ParseResult &result);
}

#endif
