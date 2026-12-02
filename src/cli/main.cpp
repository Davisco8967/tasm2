#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "parser/Parser.h"
#include "executor/Executor.h"
#include "ui/ValueFormat.h"
#include "docs/Documentation.h"
#include "parser/Tokens.h"
#include "flow/Flowchart.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#define TASM2_ISATTY _isatty
#define TASM2_FILENO _fileno
#else
#include <unistd.h>
#define TASM2_ISATTY isatty
#define TASM2_FILENO fileno
#endif

namespace
{
    const int EXIT_PARSE_ERROR = 1;
    const int EXIT_RUNTIME_ERROR = 2;
    const int EXIT_USAGE = 64;

    struct Options
    {
        std::string command;
        std::string filePath;
        bool json;
        bool assembly;
        std::string theme;
        int maxSteps;
        ValueEncoding encoding;
    };

    void printUsage()
    {
        std::printf(
            "TASM2 %s - simulatore didattico Assembly 8086\n"
            "\n"
            "Uso:\n"
            "  tasm2 run   FILE.asm   esegue il programma (l'input da tastiera arriva da stdin)\n"
            "  tasm2 check FILE.asm   controlla gli errori senza eseguire\n"
            "  tasm2 trace FILE.asm   esegue e mostra registri e flag dopo ogni istruzione\n"
            "  tasm2 doc PAROLA       spiega un'istruzione, un registro o una direttiva\n"
            "  tasm2 flow  FILE.asm   stampa il diagramma di flusso in formato SVG\n"
            "  tasm2 FILE.asm         come 'run'\n"
            "\n"
            "Opzioni:\n"
            "  --json                 (check) errori in formato JSON\n"
            "  --format hex|dec|bin   (trace) formato dei valori, predefinito hex\n"
            "  --max-steps N          numero massimo di istruzioni, predefinito %d\n"
            "  --asm                  (flow) istruzioni Assembly invece dello pseudocodice\n"
            "  --theme light|dark     (flow) colori del diagramma, predefinito light\n"
            "  --help, --version\n"
            "\n"
            "Codici di uscita: 0 ok, 1 errori nel codice, 2 errore durante l'esecuzione.\n",
            TASM2_VERSION, Executor::DEFAULT_MAX_STEPS);
    }

    bool parseArguments(int argc, char **argv, Options &options)
    {
        options.json = false;
        options.assembly = false;
        options.theme = "light";
        options.maxSteps = Executor::DEFAULT_MAX_STEPS;
        options.encoding = ENC_HEX;
        std::vector<std::string> positional;
        for (int index = 1; index < argc; index = index + 1)
        {
            std::string argument = argv[index];
            if (argument == "--json")
            {
                options.json = true;
            }
            else if (argument == "--asm")
            {
                options.assembly = true;
            }
            else if (argument == "--theme" && index + 1 < argc)
            {
                index = index + 1;
                options.theme = argv[index];
            }
            else if (argument == "--max-steps" && index + 1 < argc)
            {
                index = index + 1;
                options.maxSteps = std::atoi(argv[index]);
            }
            else if (argument == "--format" && index + 1 < argc)
            {
                index = index + 1;
                std::string format = argv[index];
                if (format == "dec")
                {
                    options.encoding = ENC_DEC;
                }
                else if (format == "bin")
                {
                    options.encoding = ENC_BIN;
                }
                else
                {
                    options.encoding = ENC_HEX;
                }
            }
            else if (argument == "--help" || argument == "-h")
            {
                options.command = "help";
                return true;
            }
            else if (argument == "--version" || argument == "-v")
            {
                options.command = "version";
                return true;
            }
            else if (argument.size() > 1 && argument[0] == '-')
            {
                std::fprintf(stderr, "Opzione sconosciuta: %s\n", argument.c_str());
                return false;
            }
            else
            {
                positional.push_back(argument);
            }
        }
        if (positional.size() == 1)
        {
            options.command = "run";
            options.filePath = positional[0];
            return true;
        }
        if (positional.size() == 2)
        {
            options.command = positional[0];
            options.filePath = positional[1];
            return options.command == "run" || options.command == "check" || options.command == "trace" || options.command == "doc" ||
                   options.command == "flow";
        }
        return false;
    }

    bool readFile(const std::string &path, std::string &content)
    {
        std::ifstream input(path.c_str(), std::ios::binary);
        if (input.is_open() == false)
        {
            return false;
        }
        std::ostringstream buffer;
        buffer << input.rdbuf();
        content = buffer.str();
        return true;
    }

    std::string jsonEscape(const std::string &text)
    {
        std::string result;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            char character = text[index];
            if (character == '"' || character == '\\')
            {
                result += '\\';
                result += character;
            }
            else if (character == '\n')
            {
                result += "\\n";
            }
            else if ((unsigned char)character < 0x20)
            {
                result += ' ';
            }
            else
            {
                result += character;
            }
        }
        return result;
    }

    void printErrors(const Options &options, const ParseResult &result)
    {
        if (options.json)
        {
            std::printf("[");
            for (size_t index = 0; index < result.errors.size(); index = index + 1)
            {
                if (index > 0)
                {
                    std::printf(",");
                }
                std::printf("{\"line\":%d,\"message\":\"%s\"}", result.errors[index].lineNumber, jsonEscape(result.errors[index].message).c_str());
            }
            std::printf("]\n");
            return;
        }
        for (size_t index = 0; index < result.errors.size(); index = index + 1)
        {
            std::fprintf(stderr, "%s:%d: errore: %s\n", options.filePath.c_str(), result.errors[index].lineNumber, result.errors[index].message.c_str());
        }
        if (result.errors.empty() == false)
        {
            std::fprintf(stderr, "%d errori trovati.\n", (int)result.errors.size());
        }
    }

    bool runtimeFailed(const MachineState &state)
    {
        return state.outputBuffer.find("Errore di esecuzione:") != std::string::npos;
    }

    void flushOutput(const MachineState &state, size_t &printed)
    {
        if (state.outputBuffer.size() > printed)
        {
            std::fwrite(state.outputBuffer.data() + printed, 1, state.outputBuffer.size() - printed, stdout);
            std::fflush(stdout);
            printed = state.outputBuffer.size();
        }
        if (state.outputBuffer.size() < printed)
        {
            printed = state.outputBuffer.size();
        }
    }

    bool feedInput(ExecutionContext &ctx)
    {
        std::string line;
        if (!std::getline(std::cin, line))
        {
            std::fprintf(stderr, "\nErrore: il programma aspetta un input ma stdin è terminato.\n");
            return false;
        }
        if (line.empty() == false && line[line.size() - 1] == '\r')
        {
            line.erase(line.size() - 1);
        }
        Executor::provideInput(ctx, line);
        return true;
    }

    std::string registerLine(const MachineState &state, ValueEncoding encoding)
    {
        std::string text;
        const char *names[] = {"AX", "BX", "CX", "DX", "SI", "DI", "BP", "SP"};
        const uint16_t values[] = {state.ax, state.bx, state.cx, state.dx, state.si, state.di, state.bp, state.sp};
        for (int index = 0; index < 8; index = index + 1)
        {
            text += std::string(names[index]) + "=" + ValueFormat::formatWord(values[index], encoding) + " ";
        }
        const char *flagNames[] = {"CF", "ZF", "SF", "OF", "PF", "AF", "DF"};
        const bool flagValues[] = {state.carryFlag, state.zeroFlag, state.signFlag, state.overflowFlag, state.parityFlag, state.auxiliaryFlag, state.directionFlag};
        for (int index = 0; index < 7; index = index + 1)
        {
            text += std::string(flagNames[index]) + "=";
            if (flagValues[index])
            {
                text += "1 ";
            }
            else
            {
                text += "0 ";
            }
        }
        return text;
    }

    std::string trimmedSource(const CodeSegment &line)
    {
        std::string text = Tokens::stripComment(line.sourceText);
        size_t start = text.find_first_not_of(" \t");
        if (start == std::string::npos)
        {
            return "";
        }
        text = text.substr(start);
        size_t end = text.find_last_not_of(" \t");
        return text.substr(0, end + 1);
    }

    int execute(const Options &options, const ParseResult &result)
    {
        bool tracing = (options.command == "trace");
        ExecutionContext ctx;
        Executor::init(ctx, result);
        bool interactive = TASM2_ISATTY(TASM2_FILENO(stdin)) != 0;
        ctx.history.back().echoInput = (interactive == false);
        ctx.initialState.echoInput = ctx.history.back().echoInput;
        size_t printed = 0;
        int steps = 0;
        std::string traceOutput;
        while (steps < options.maxSteps)
        {
            const MachineState &before = Executor::current(ctx);
            if (before.halted)
            {
                break;
            }
            if (before.waitingForInput)
            {
                if (tracing)
                {
                    std::printf("      (in attesa di input)\n");
                }
                if (feedInput(ctx) == false)
                {
                    return EXIT_RUNTIME_ERROR;
                }
            }
            int lineIndex = Executor::current(ctx).currentInstruction;
            Executor::step(ctx);
            if (Executor::current(ctx).waitingForInput)
            {
                if (tracing == false)
                {
                    flushOutput(Executor::current(ctx), printed);
                }
                continue;
            }
            steps = steps + 1;
            const MachineState &after = Executor::current(ctx);
            if (tracing)
            {
                if (lineIndex < (int)ctx.code.size())
                {
                    const CodeSegment &line = ctx.code[lineIndex];
                    std::printf("#%-5d riga %-4d %-28s %s\n", steps, line.lineNumber, trimmedSource(line).c_str(), registerLine(after, options.encoding).c_str());
                }
                if (after.notice.empty() == false)
                {
                    std::printf("      nota: %s\n", after.notice.c_str());
                }
                if (after.outputBuffer.size() > printed)
                {
                    std::printf("      output: \"%s\"\n", after.outputBuffer.substr(printed).c_str());
                    printed = after.outputBuffer.size();
                }
            }
            else
            {
                flushOutput(after, printed);
            }
        }
        const MachineState &last = Executor::current(ctx);
        if (last.halted == false && steps >= options.maxSteps)
        {
            std::fprintf(stderr, "\nAvviso: esecuzione fermata dopo %d istruzioni. Forse il programma contiene un ciclo infinito.\n", options.maxSteps);
            return EXIT_RUNTIME_ERROR;
        }
        if (tracing)
        {
            std::printf("\n--- Output del programma ---\n%s\n", last.outputBuffer.c_str());
        }
        else if (last.outputBuffer.empty() == false && last.outputBuffer[last.outputBuffer.size() - 1] != '\n')
        {
            std::printf("\n");
        }
        if (runtimeFailed(last))
        {
            return EXIT_RUNTIME_ERROR;
        }
        return 0;
    }
}

static int printDocumentation(const std::string &word)
{
    Documentation::OpcodeDoc doc;
    std::string note;
    if (Documentation::lookupOpcode(word, doc))
    {
        std::printf("%s  (%s)\n\nSintassi:   %s\nCosa fa:    %s\nRisultato:  %s\nFlag:       %s\n\nEsempio:\n%s\n",
                    doc.mnemonic.c_str(), doc.category.c_str(), doc.signature.c_str(), doc.description.c_str(),
                    doc.resultHandling.c_str(), doc.flags.c_str(), doc.example.c_str());
        return 0;
    }
    if (Documentation::lookupRegister(word, note))
    {
        std::printf("Registro %s\n\n%s\n", Tokens::toUpper(word).c_str(), note.c_str());
        return 0;
    }
    if (Documentation::lookupDirective(word, note))
    {
        std::printf("Direttiva %s\n\n%s\n", Tokens::toUpper(word).c_str(), note.c_str());
        return 0;
    }
    std::fprintf(stderr, "Nessuna documentazione per: %s\n", word.c_str());
    return 1;
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    Options options;
    if (parseArguments(argc, argv, options) == false)
    {
        printUsage();
        return EXIT_USAGE;
    }
    if (options.command == "help")
    {
        printUsage();
        return 0;
    }
    if (options.command == "version")
    {
        std::printf("tasm2 %s\n", TASM2_VERSION);
        return 0;
    }
    if (options.command == "doc")
    {
        return printDocumentation(options.filePath);
    }
    std::string source;
    if (readFile(options.filePath, source) == false)
    {
        std::fprintf(stderr, "Impossibile aprire il file: %s\n", options.filePath.c_str());
        return EXIT_USAGE;
    }
    ParseResult result = Parser::parseSource(source);
    if (options.command == "flow")
    {
        if (result.errors.empty() == false)
        {
            printErrors(options, result);
            return EXIT_PARSE_ERROR;
        }
        Flowchart::Options flowOptions;
        flowOptions.pseudocode = (options.assembly == false);
        Flowchart::Diagram diagram = Flowchart::build(result, flowOptions);
        std::printf("%s\n", Flowchart::toSvg(diagram, flowOptions, true, options.theme == "dark" ? "dark" : "light").c_str());
        return 0;
    }
    if (options.command == "check")
    {
        printErrors(options, result);
        if (options.json == false && result.errors.empty())
        {
            std::fprintf(stderr, "Nessun errore.\n");
        }
        if (result.errors.empty())
        {
            return 0;
        }
        return EXIT_PARSE_ERROR;
    }
    if (result.errors.empty() == false)
    {
        printErrors(options, result);
        return EXIT_PARSE_ERROR;
    }
    return execute(options, result);
}
