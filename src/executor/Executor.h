#ifndef EXECUTOR_H
#define EXECUTOR_H

#include <deque>
#include <map>
#include <string>
#include <vector>
#include "executor/MachineState.h"
#include "structures/CodeSegment.h"
#include "parser/ParseResult.h"

struct ExecutionContext
{
    std::vector<CodeSegment> code;
    std::map<std::string, int> labels;
    std::deque<MachineState> history;
    MachineState initialState;
};

namespace Executor
{
    // Steps you can go back: at most HISTORY_LIMIT states, using about HISTORY_BYTES.
    const int HISTORY_LIMIT = 20000;
    const int HISTORY_BYTES = 48 * 1024 * 1024;
    const int DEFAULT_MAX_STEPS = 100000;

    void init(ExecutionContext &ctx, const ParseResult &parseResult);
    bool step(ExecutionContext &ctx);
    bool stepBack(ExecutionContext &ctx);
    void reset(ExecutionContext &ctx);
    int run(ExecutionContext &ctx, int maxSteps);
    void provideInput(ExecutionContext &ctx, const std::string &text);
    const MachineState &current(const ExecutionContext &ctx);
}

#endif
