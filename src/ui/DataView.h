#ifndef DATA_VIEW_H
#define DATA_VIEW_H

#include <string>
#include <vector>
#include "executor/MachineState.h"
#include "ui/ValueFormat.h"

namespace DataView
{
    std::string dataTypeName(DataType type);
    int typeByteWidth(DataType type);
    std::vector<std::string> formatVariableElements(const Variable &variable, ValueEncoding encoding);
}

#endif
