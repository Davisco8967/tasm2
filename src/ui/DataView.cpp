#include "ui/DataView.h"

std::string DataView::dataTypeName(DataType type)
{
    if (type == TYPE_DB)
    {
        return "DB";
    }
    if (type == TYPE_DW)
    {
        return "DW";
    }
    return "DD";
}

int DataView::typeByteWidth(DataType type)
{
    if (type == TYPE_DB)
    {
        return 1;
    }
    if (type == TYPE_DW)
    {
        return 2;
    }
    return 4;
}

std::vector<std::string> DataView::formatVariableElements(const Variable &variable, ValueEncoding encoding)
{
    std::vector<std::string> result;
    int width = typeByteWidth(variable.type);
    size_t index = 0;
    while (index + (size_t)width <= variable.bytes.size())
    {
        if (width == 1)
        {
            uint8_t value = variable.bytes[index];
            result.push_back(ValueFormat::formatByte(value, encoding));
        }
        else if (width == 2)
        {
            uint16_t value = (uint16_t)((unsigned int)variable.bytes[index] | ((unsigned int)variable.bytes[index + 1] << 8));
            result.push_back(ValueFormat::formatWord(value, encoding));
        }
        else
        {
            uint32_t value = (uint32_t)variable.bytes[index]
                | ((uint32_t)variable.bytes[index + 1] << 8)
                | ((uint32_t)variable.bytes[index + 2] << 16)
                | ((uint32_t)variable.bytes[index + 3] << 24);
            result.push_back(ValueFormat::formatDword(value, encoding));
        }
        index = index + (size_t)width;
    }
    return result;
}
