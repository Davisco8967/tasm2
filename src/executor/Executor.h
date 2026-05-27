#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <vector>
#include <map>
#include <string>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"
#include "parser/ParseResult.h"

struct ExecutionContext
{
    std::vector<CodeSegment> code;
    std::map<std::string, int> labels;
    std::vector<MachineState> history;
};

namespace Executor
{
    void init(ExecutionContext &ctx, const ParseResult &parseResult);
    bool step(ExecutionContext &ctx);
    bool stepBack(ExecutionContext &ctx);
    void reset(ExecutionContext &ctx);
    const MachineState &current(const ExecutionContext &ctx);
}

#endif
