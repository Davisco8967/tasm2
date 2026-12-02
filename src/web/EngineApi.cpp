// TASM2 engine for JavaScript.
//
// Compiled with Emscripten into web/engine/tasm2-engine.js, it gives the
// mobile web app (site/app) the very same parser, executor and documentation
// used by the desktop IDE, the CLI and the TUI. Every function returns a JSON
// string; the JavaScript side formats values and draws the interface.

#include <cstdio>
#include <string>
#include <vector>
#include "parser/Parser.h"
#include "parser/Tokens.h"
#include "executor/Executor.h"
#include "docs/Documentation.h"
#include "intellisense/Intellisense.h"
#include "flow/Flowchart.h"
#include "ExamplesData.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define TASM2_EXPORT extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define TASM2_EXPORT extern "C"
#endif

namespace
{
    ExecutionContext context;
    bool loaded = false;
    std::string reply;

    std::string quote(const std::string &text)
    {
        std::string result = "\"";
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            unsigned char character = (unsigned char)text[index];
            if (character == '"' || character == '\\')
            {
                result += '\\';
                result += (char)character;
            }
            else if (character == '\n')
            {
                result += "\\n";
            }
            else if (character == '\r')
            {
                result += "\\r";
            }
            else if (character == '\t')
            {
                result += "\\t";
            }
            else if (character < 0x20)
            {
                char buffer[8];
                std::snprintf(buffer, sizeof(buffer), "\\u%04x", (unsigned int)character);
                result += buffer;
            }
            else
            {
                result += (char)character;
            }
        }
        result += "\"";
        return result;
    }

    std::string boolText(bool value)
    {
        if (value)
        {
            return "true";
        }
        return "false";
    }

    std::string number(int value)
    {
        return std::to_string(value);
    }

    std::string opcodeName(const CodeSegment &segment)
    {
        std::string text = Tokens::trim(Tokens::stripComment(segment.sourceText));
        if (segment.isLabel)
        {
            size_t colon = text.find(':');
            if (colon != std::string::npos)
            {
                text = Tokens::trim(text.substr(colon + 1));
            }
        }
        size_t end = text.find_first_of(" \t");
        std::string word = Tokens::toUpper(text.substr(0, end));
        std::string prefix;
        if (Tokens::lookupPrefix(word, prefix) && end != std::string::npos)
        {
            std::string rest = Tokens::trim(text.substr(end));
            size_t restEnd = rest.find_first_of(" \t");
            word = Tokens::toUpper(rest.substr(0, restEnd));
        }
        return word;
    }

    bool isExecutable(const CodeSegment &segment)
    {
        return segment.isComment == false && segment.opcode != OP_NONE;
    }

    std::string errorsJson(const std::vector<ParseError> &errors)
    {
        std::string json = "[";
        for (size_t index = 0; index < errors.size(); index = index + 1)
        {
            if (index > 0)
            {
                json += ",";
            }
            json += "{\"line\":" + number(errors[index].lineNumber) + ",\"message\":" + quote(errors[index].message) + "}";
        }
        json += "]";
        return json;
    }

    std::string dataTypeName(DataType type)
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

    std::string bytesJson(const std::vector<uint8_t> &bytes, size_t from, size_t to)
    {
        std::string json = "[";
        for (size_t index = from; index < to && index < bytes.size(); index = index + 1)
        {
            if (index > from)
            {
                json += ",";
            }
            json += number(bytes[index]);
        }
        json += "]";
        return json;
    }

    int sourceLine(int instruction)
    {
        if (instruction >= 0 && instruction < (int)context.code.size())
        {
            return context.code[instruction].lineNumber;
        }
        return -1;
    }

    std::string stateJson()
    {
        if (loaded == false)
        {
            return "{\"loaded\":false}";
        }
        const MachineState &state = Executor::current(context);
        int previousInstruction = -1;
        if (context.history.size() > 1)
        {
            previousInstruction = context.history[context.history.size() - 2].currentInstruction;
        }
        std::string json = "{\"loaded\":true";
        json += ",\"regs\":{";
        json += "\"ax\":" + number(state.ax) + ",\"bx\":" + number(state.bx) + ",\"cx\":" + number(state.cx) + ",\"dx\":" + number(state.dx);
        json += ",\"si\":" + number(state.si) + ",\"di\":" + number(state.di) + ",\"bp\":" + number(state.bp) + ",\"sp\":" + number(state.sp);
        json += ",\"ip\":" + number(state.ip) + ",\"cs\":" + number(state.cs) + ",\"ds\":" + number(state.ds) + ",\"es\":" + number(state.es) + ",\"ss\":" + number(state.ss);
        json += "},\"flags\":{";
        json += "\"cf\":" + boolText(state.carryFlag) + ",\"zf\":" + boolText(state.zeroFlag) + ",\"sf\":" + boolText(state.signFlag);
        json += ",\"of\":" + boolText(state.overflowFlag) + ",\"pf\":" + boolText(state.parityFlag) + ",\"af\":" + boolText(state.auxiliaryFlag);
        json += ",\"tf\":" + boolText(state.trapFlag) + ",\"if\":" + boolText(state.interruptFlag) + ",\"df\":" + boolText(state.directionFlag);
        json += "}";
        json += ",\"instruction\":" + number(state.currentInstruction);
        json += ",\"line\":" + number(sourceLine(state.currentInstruction));
        json += ",\"previousLine\":" + number(sourceLine(previousInstruction));
        json += ",\"halted\":" + boolText(state.halted);
        json += ",\"waiting\":" + boolText(state.waitingForInput);
        json += ",\"canBack\":" + boolText(context.history.size() > 1);
        json += ",\"steps\":" + number(state.stepCount);
        json += ",\"output\":" + quote(state.outputBuffer);
        json += ",\"notice\":" + quote(state.notice);
        json += ",\"stackSize\":" + number((int)state.stack.size());
        json += ",\"stack\":" + bytesJson(state.stack, state.sp, state.stack.size());
        json += ",\"vars\":[";
        for (size_t index = 0; index < state.variables.size(); index = index + 1)
        {
            const Variable &variable = state.variables[index];
            if (index > 0)
            {
                json += ",";
            }
            json += "{\"name\":" + quote(variable.name) + ",\"type\":\"" + dataTypeName(variable.type) + "\",\"offset\":" + number(variable.offset);
            json += ",\"bytes\":" + bytesJson(variable.bytes, 0, variable.bytes.size()) + "}";
        }
        json += "]}";
        return json;
    }

    std::string opcodeJson(const Documentation::OpcodeDoc &doc)
    {
        return "{\"mnemonic\":" + quote(doc.mnemonic) + ",\"category\":" + quote(doc.category) + ",\"signature\":" + quote(doc.signature) +
               ",\"description\":" + quote(doc.description) + ",\"result\":" + quote(doc.resultHandling) +
               ",\"flags\":" + quote(doc.flags) + ",\"example\":" + quote(doc.example) + "}";
    }

    const char *finish(const std::string &json)
    {
        reply = json;
        return reply.c_str();
    }
}

TASM2_EXPORT const char *tasm2_version()
{
    return TASM2_VERSION;
}

// Errors only, for the live check while typing.
TASM2_EXPORT const char *tasm2_check(const char *source)
{
    ParseResult result = Parser::parseSource(source);
    return finish("{\"errors\":" + errorsJson(result.errors) + "}");
}

// Parses the program and, if it has no errors, prepares it for execution.
TASM2_EXPORT const char *tasm2_load(const char *source)
{
    ParseResult result = Parser::parseSource(source);
    std::string json = "{\"errors\":" + errorsJson(result.errors);
    if (result.errors.empty() == false)
    {
        loaded = false;
        return finish(json + ",\"ok\":false}");
    }
    Executor::init(context, result);
    loaded = true;
    json += ",\"ok\":true,\"code\":[";
    bool first = true;
    for (size_t index = 0; index < context.code.size(); index = index + 1)
    {
        const CodeSegment &segment = context.code[index];
        if (isExecutable(segment) == false)
        {
            continue;
        }
        if (first == false)
        {
            json += ",";
        }
        first = false;
        json += "{\"index\":" + number((int)index) + ",\"line\":" + number(segment.lineNumber) + ",\"op\":" + quote(opcodeName(segment)) + "}";
    }
    json += "],\"state\":" + stateJson() + "}";
    return finish(json);
}

TASM2_EXPORT const char *tasm2_state()
{
    return finish(stateJson());
}

TASM2_EXPORT const char *tasm2_step()
{
    if (loaded && Executor::current(context).waitingForInput == false)
    {
        Executor::step(context);
    }
    return finish(stateJson());
}

TASM2_EXPORT const char *tasm2_back()
{
    if (loaded)
    {
        Executor::stepBack(context);
    }
    return finish(stateJson());
}

TASM2_EXPORT const char *tasm2_reset()
{
    if (loaded)
    {
        Executor::reset(context);
    }
    return finish(stateJson());
}

// Runs until the program ends, asks for input or reaches maxSteps.
TASM2_EXPORT const char *tasm2_run(int maxSteps)
{
    if (loaded)
    {
        if (maxSteps <= 0)
        {
            maxSteps = Executor::DEFAULT_MAX_STEPS;
        }
        Executor::run(context, maxSteps);
    }
    return finish(stateJson());
}

// "Run to here": executes at least one instruction, then stops on the first
// instruction of the given source line, at the end, on input or after maxSteps.
TASM2_EXPORT const char *tasm2_run_to_line(int line, int maxSteps)
{
    if (loaded)
    {
        if (maxSteps <= 0)
        {
            maxSteps = Executor::DEFAULT_MAX_STEPS;
        }
        int executed = 0;
        while (executed < maxSteps)
        {
            const MachineState &top = Executor::current(context);
            if (top.halted || top.waitingForInput)
            {
                break;
            }
            Executor::step(context);
            executed = executed + 1;
            if (sourceLine(Executor::current(context).currentInstruction) == line)
            {
                break;
            }
        }
    }
    return finish(stateJson());
}

// Gives the waiting program a line of keyboard input (empty = Enter) and
// executes the instruction that asked for it, like the desktop IDE does.
TASM2_EXPORT const char *tasm2_input(const char *text)
{
    if (loaded && Executor::current(context).waitingForInput)
    {
        Executor::provideInput(context, text);
        Executor::step(context);
    }
    return finish(stateJson());
}

// Flowchart of the program as SVG. flags: 1 = assembly instead of pseudocode,
// 2 = standalone file with its own colors, 4 = dark colors (with 2).
TASM2_EXPORT const char *tasm2_flow(const char *source, int flags)
{
    ParseResult result = Parser::parseSource(source);
    if (result.errors.empty() == false)
    {
        return finish("{\"ok\":false,\"errors\":" + errorsJson(result.errors) + "}");
    }
    Flowchart::Options options;
    options.pseudocode = (flags & 1) == 0;
    Flowchart::Diagram diagram = Flowchart::build(result, options);
    if (diagram.charts.empty())
    {
        return finish("{\"ok\":false,\"errors\":[]}");
    }
    std::string svg = Flowchart::toSvg(diagram, options, (flags & 2) != 0, (flags & 4) != 0 ? "dark" : "light");
    return finish("{\"ok\":true,\"width\":" + number((int)diagram.width) + ",\"height\":" + number((int)diagram.height) +
                  ",\"svg\":" + quote(svg) + "}");
}

// Explanation of a word: instruction, register, directive or a list of
// instructions that start with it.
TASM2_EXPORT const char *tasm2_doc(const char *word)
{
    Intellisense::Suggestion suggestion = Intellisense::lookup(word);
    std::string json = "{\"word\":" + quote(suggestion.word) + ",\"kind\":";
    if (suggestion.kind == Intellisense::SUGGESTION_OPCODE)
    {
        json += "\"opcode\",\"doc\":" + opcodeJson(suggestion.opcodeDoc);
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_REGISTER)
    {
        json += "\"register\",\"note\":" + quote(suggestion.note);
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_DIRECTIVE)
    {
        json += "\"directive\",\"note\":" + quote(suggestion.note);
    }
    else if (suggestion.kind == Intellisense::SUGGESTION_OPCODE_LIST)
    {
        json += "\"list\",\"matches\":[";
        for (size_t index = 0; index < suggestion.matches.size(); index = index + 1)
        {
            if (index > 0)
            {
                json += ",";
            }
            json += quote(suggestion.matches[index]);
        }
        json += "]";
    }
    else
    {
        json += "\"none\"";
    }
    return finish(json + "}");
}

// Whole instruction reference, grouped by category in the guide.
TASM2_EXPORT const char *tasm2_opcodes()
{
    std::vector<std::string> mnemonics = Documentation::allOpcodeMnemonics();
    std::string json = "[";
    for (size_t index = 0; index < mnemonics.size(); index = index + 1)
    {
        Documentation::OpcodeDoc doc;
        if (Documentation::lookupOpcode(mnemonics[index], doc) == false)
        {
            continue;
        }
        if (index > 0)
        {
            json += ",";
        }
        json += opcodeJson(doc);
    }
    return finish(json + "]");
}

// Every mnemonic the parser accepts (aliases included), for highlighting
// and autocompletion.
TASM2_EXPORT const char *tasm2_mnemonics()
{
    std::vector<std::string> names = Tokens::allMnemonics();
    std::string json = "[";
    for (size_t index = 0; index < names.size(); index = index + 1)
    {
        if (index > 0)
        {
            json += ",";
        }
        json += quote(names[index]);
    }
    return finish(json + "]");
}

// The commented example programs, embedded at build time from examples/.
TASM2_EXPORT const char *tasm2_examples()
{
    int count = (int)(sizeof(embeddedExamples) / sizeof(embeddedExamples[0]));
    std::string json = "[";
    for (int index = 0; index < count; index = index + 1)
    {
        if (index > 0)
        {
            json += ",";
        }
        json += "{\"file\":" + quote(embeddedExamples[index].fileName) + ",\"source\":" + quote(embeddedExamples[index].source) + "}";
    }
    return finish(json + "]");
}
