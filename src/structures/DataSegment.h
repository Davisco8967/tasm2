#ifndef DATA_SEGMENT_H
#define DATA_SEGMENT_H

#include <string>
#include <vector>

enum DataType
{
    TYPE_DB,
    TYPE_DW,
    TYPE_DD
};

enum ValueKind
{
    VALUE_STRING,
    VALUE_NUMBER
};

struct DataSegment
{
    std::string name;
    DataType type;
    std::string initValue;
    ValueKind kind;
    bool isArray;
    std::vector<std::string> elements;
    bool isDup;
    int dupCount;
    std::string dupValue;
    int lineNumber = 0;
};

#endif
