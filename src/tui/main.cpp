#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include "parser/Parser.h"
#include "executor/Executor.h"
#include "ui/ValueFormat.h"
#include "ui/DataView.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
    struct DebuggerState
    {
        ExecutionContext ctx;
        ValueEncoding encoding;
        bool playing;
        // 'e' was pressed: after the next input the program keeps running.
        bool runToEnd;
        std::string inputText;
        std::string fileName;
    };

    std::string instructionText(const CodeSegment &segment)
    {
        std::string text;
        for (size_t index = 0; index < segment.sourceText.size(); index = index + 1)
        {
            char character = segment.sourceText[index];
            if (character == '\t')
            {
                text += "    ";
            }
            else if (character != '\r')
            {
                text += character;
            }
        }
        size_t start = text.find_first_not_of(' ');
        if (start == std::string::npos)
        {
            return "";
        }
        return text.substr(start);
    }

    std::string padLeft(const std::string &text, size_t width)
    {
        if (text.size() >= width)
        {
            return text;
        }
        return std::string(width - text.size(), ' ') + text;
    }

    int rightWidth(const DebuggerState &debugger);

    // Cuts a UTF-8 line to at most maxGlyphs characters, so a long comment never
    // makes the code panel wider than the space it has.
    std::string clipText(const std::string &text, int maxGlyphs)
    {
        int glyphs = 0;
        for (size_t index = 0; index < text.size(); index = index + 1)
        {
            if (((unsigned char)text[index] & 0xC0) != 0x80)
            {
                if (glyphs == maxGlyphs)
                {
                    return text.substr(0, index);
                }
                glyphs = glyphs + 1;
            }
        }
        return text;
    }

    ftxui::Element codePanel(const DebuggerState &debugger)
    {
        int room = ftxui::Terminal::Size().dimx - rightWidth(debugger) - 3;
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Elements lines;
        for (size_t index = 0; index < debugger.ctx.code.size(); index = index + 1)
        {
            const CodeSegment &segment = debugger.ctx.code[index];
            std::string marker = "  ";
            bool isCurrent = ((int)index == machine.currentInstruction);
            if (isCurrent)
            {
                marker = "> ";
            }
            std::string text = marker + padLeft(std::to_string(segment.lineNumber), 4) + "  " + instructionText(segment);
            ftxui::Element line = ftxui::text(clipText(text, room));
            if (isCurrent)
            {
                line = line | ftxui::inverted | ftxui::focus;
            }
            else if (segment.isComment || segment.opcode == OP_NONE)
            {
                line = line | ftxui::dim;
            }
            lines.push_back(line);
        }
        if (lines.empty())
        {
            lines.push_back(ftxui::text("(nessuna istruzione)") | ftxui::dim);
        }
        return ftxui::window(ftxui::text(" Codice: " + debugger.fileName + " "),
                             ftxui::vbox(lines) | ftxui::vscroll_indicator | ftxui::yframe) |
               ftxui::flex;
    }

    ftxui::Element registerRow(const std::string &name, uint16_t value, ValueEncoding encoding)
    {
        return ftxui::hbox({ftxui::text(name) | ftxui::bold, ftxui::text("  " + ValueFormat::formatRegisterWord(value, encoding))});
    }

    ftxui::Element registersPanel(const DebuggerState &debugger)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Element general = ftxui::vbox({
            registerRow("AX", machine.ax, debugger.encoding),
            registerRow("BX", machine.bx, debugger.encoding),
            registerRow("CX", machine.cx, debugger.encoding),
            registerRow("DX", machine.dx, debugger.encoding),
        });
        ftxui::Element pointers = ftxui::vbox({
            registerRow("SI", machine.si, debugger.encoding),
            registerRow("DI", machine.di, debugger.encoding),
            registerRow("BP", machine.bp, debugger.encoding),
            registerRow("SP", machine.sp, debugger.encoding),
        });
        ftxui::Element segments = ftxui::vbox({
            registerRow("CS", machine.cs, debugger.encoding),
            registerRow("DS", machine.ds, debugger.encoding),
            registerRow("ES", machine.es, debugger.encoding),
            registerRow("SS", machine.ss, debugger.encoding),
        });
        return ftxui::window(ftxui::text(" Registri "),
                             ftxui::hbox({general, ftxui::text("   "), pointers, ftxui::text("   "), segments}));
    }

    ftxui::Element flagCell(const std::string &name, bool value)
    {
        ftxui::Element cell = ftxui::text(" " + name + "=" + std::string(1, (char)('0' + (int)value)) + " ");
        if (value)
        {
            return cell | ftxui::color(ftxui::Color::Green) | ftxui::bold;
        }
        return cell | ftxui::dim;
    }

    ftxui::Element flagsPanel(const DebuggerState &debugger)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Elements rows = {
            ftxui::hbox({
                flagCell("CF", machine.carryFlag),
                flagCell("ZF", machine.zeroFlag),
                flagCell("SF", machine.signFlag),
                flagCell("OF", machine.overflowFlag),
            }),
            ftxui::hbox({
                flagCell("PF", machine.parityFlag),
                flagCell("AF", machine.auxiliaryFlag),
                flagCell("DF", machine.directionFlag),
                flagCell("IF", machine.interruptFlag),
            }),
        };
        if (machine.notice.empty() == false)
        {
            rows.push_back(ftxui::paragraph(machine.notice) | ftxui::color(ftxui::Color::Yellow));
        }
        return ftxui::window(ftxui::text(" Flag "), ftxui::vbox(rows));
    }

    ftxui::Element stackPanel(const DebuggerState &debugger)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Elements rows;
        int top = (int)machine.stack.size();
        for (int offset = (int)machine.sp; offset + 1 < top; offset = offset + 2)
        {
            uint16_t word = (uint16_t)(machine.stack[offset] | (machine.stack[offset + 1] << 8));
            std::string prefix = "      ";
            if (offset == (int)machine.sp)
            {
                prefix = "SP -> ";
            }
            char address[16];
            std::snprintf(address, sizeof(address), "%04X", offset & 0xFFFF);
            rows.push_back(ftxui::text(prefix + "[" + address + "] " + ValueFormat::formatWord(word, debugger.encoding)));
        }
        if (rows.empty())
        {
            rows.push_back(ftxui::text("(stack vuoto)") | ftxui::dim);
        }
        return ftxui::window(ftxui::text(" Stack "), ftxui::vbox(rows) | ftxui::yframe) | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, 26);
    }

    ftxui::Element variablesPanel(const DebuggerState &debugger)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Elements rows;
        for (size_t index = 0; index < machine.variables.size(); index = index + 1)
        {
            const Variable &variable = machine.variables[index];
            std::vector<std::string> elements = DataView::formatVariableElements(variable, debugger.encoding);
            std::string values;
            for (size_t element = 0; element < elements.size() && element < 16; element = element + 1)
            {
                if (element > 0)
                {
                    values += " ";
                }
                values += elements[element];
            }
            if (elements.size() > 16)
            {
                values += " ...";
            }
            std::string name = variable.name;
            if (name.empty())
            {
                name = "(senza nome)";
            }
            rows.push_back(ftxui::hbox({ftxui::text(name) | ftxui::bold, ftxui::text(" " + DataView::dataTypeName(variable.type) + " ") | ftxui::dim, ftxui::text(values) | ftxui::flex_shrink}));
        }
        if (rows.empty())
        {
            rows.push_back(ftxui::text("(nessuna variabile)") | ftxui::dim);
        }
        return ftxui::window(ftxui::text(" Variabili (.data) "), ftxui::vbox(rows) | ftxui::yframe) | ftxui::flex;
    }

    ftxui::Element consolePanel(const DebuggerState &debugger, ftxui::Component inputBox)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        ftxui::Elements lines;
        std::string current;
        for (size_t index = 0; index < machine.outputBuffer.size(); index = index + 1)
        {
            char character = machine.outputBuffer[index];
            if (character == '\n')
            {
                lines.push_back(ftxui::text(current));
                current = "";
            }
            else if (character != '\r')
            {
                current += character;
            }
        }
        ftxui::Element lastLine = ftxui::text(current);
        if (machine.waitingForInput)
        {
            lastLine = ftxui::hbox({ftxui::text(current), inputBox->Render() | ftxui::color(ftxui::Color::Yellow) | ftxui::flex});
        }
        lines.push_back(lastLine | ftxui::focus);
        return ftxui::window(ftxui::text(" Console "), ftxui::vbox(lines) | ftxui::yframe | ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 6));
    }

    // The machine column gets the width its values need; the code panel takes
    // the rest and clips long comments instead of squeezing the registers.
    int rightWidth(const DebuggerState &debugger)
    {
        int width = 42;
        if (debugger.encoding == ENC_BIN)
        {
            width = 72;
        }
        int available = ftxui::Terminal::Size().dimx - 32;
        if (width > available)
        {
            width = available;
        }
        if (width < 20)
        {
            width = 20;
        }
        return width;
    }

    ftxui::Element statusBar(const DebuggerState &debugger)
    {
        const MachineState &machine = Executor::current(debugger.ctx);
        std::string status = "pronto";
        if (machine.halted)
        {
            status = "programma terminato";
        }
        else if (machine.waitingForInput && debugger.runToEnd)
        {
            status = "in attesa di input: dopo l'Invio va avanti fino alla fine";
        }
        else if (machine.waitingForInput)
        {
            status = "in attesa di input: scrivi e premi Invio ([Fine] poi va avanti fino alla fine)";
        }
        else if (debugger.playing)
        {
            status = "esecuzione automatica";
        }
        std::string keys = " [->] avanti  [<-] indietro  [spazio] play/pausa  [e/Fine] fino alla fine  [r] ricomincia  [f] formato  [q] esci ";
        return ftxui::hbox({ftxui::text(keys) | ftxui::dim | ftxui::flex_shrink, ftxui::filler(),
                            ftxui::text(" passo " + std::to_string(machine.stepCount) + " | " + status + " ") | ftxui::inverted});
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

    void nextEncoding(DebuggerState &debugger)
    {
        if (debugger.encoding == ENC_HEX)
        {
            debugger.encoding = ENC_DEC;
        }
        else if (debugger.encoding == ENC_DEC)
        {
            debugger.encoding = ENC_BIN;
        }
        else
        {
            debugger.encoding = ENC_HEX;
        }
    }
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    if (argc < 2 || std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")
    {
        std::printf("TASM2 %s - debugger Assembly 8086 da terminale\n\nUso: tasm2-tui FILE.asm\n", TASM2_VERSION);
        return argc < 2;
    }
    std::string source;
    std::string path = argv[1];
    if (readFile(path, source) == false)
    {
        std::fprintf(stderr, "Impossibile aprire il file: %s\n", path.c_str());
        return 64;
    }
    ParseResult result = Parser::parseSource(source);
    if (result.errors.empty() == false)
    {
        for (size_t index = 0; index < result.errors.size(); index = index + 1)
        {
            std::fprintf(stderr, "%s:%d: errore: %s\n", path.c_str(), result.errors[index].lineNumber, result.errors[index].message.c_str());
        }
        std::fprintf(stderr, "Correggi gli errori prima di avviare il debugger.\n");
        return 1;
    }

    DebuggerState debugger;
    Executor::init(debugger.ctx, result);
    debugger.encoding = ENC_HEX;
    debugger.playing = false;
    debugger.runToEnd = false;
    size_t slash = path.find_last_of("/\\");
    debugger.fileName = path;
    if (slash != std::string::npos)
    {
        debugger.fileName = path.substr(slash + 1);
    }

    ftxui::ScreenInteractive screen = ftxui::ScreenInteractive::Fullscreen();

    ftxui::InputOption inputOption;
    inputOption.multiline = false;
    inputOption.on_enter = [&debugger]
    {
        Executor::provideInput(debugger.ctx, debugger.inputText);
        debugger.inputText.clear();
        Executor::step(debugger.ctx);
        if (debugger.runToEnd)
        {
            Executor::run(debugger.ctx, Executor::DEFAULT_MAX_STEPS);
        }
    };
    ftxui::Component inputBox = ftxui::Input(&debugger.inputText, "scrivi qui", inputOption);

    ftxui::Component layout = ftxui::Renderer(inputBox, [&debugger, inputBox]
                                              {
        ftxui::Element right = ftxui::vbox({registersPanel(debugger), flagsPanel(debugger),
                                            ftxui::hbox({stackPanel(debugger), variablesPanel(debugger)}) | ftxui::flex});
        return ftxui::vbox({
            ftxui::hbox({codePanel(debugger) | ftxui::size(ftxui::WIDTH, ftxui::GREATER_THAN, 30),
                         right | ftxui::size(ftxui::WIDTH, ftxui::EQUAL, rightWidth(debugger))}) | ftxui::flex,
            consolePanel(debugger, inputBox),
            statusBar(debugger),
        }); });

    ftxui::Component application = ftxui::CatchEvent(layout, [&debugger, &screen](ftxui::Event event)
                                                     {
        const MachineState &machine = Executor::current(debugger.ctx);
        if (event == ftxui::Event::Custom)
        {
            if (debugger.playing && machine.halted == false && machine.waitingForInput == false)
            {
                Executor::step(debugger.ctx);
            }
            else
            {
                debugger.playing = false;
            }
            return true;
        }
        if (machine.waitingForInput && event == ftxui::Event::End)
        {
            // Like 'e', which here would be typed into the input: after the
            // answer the program goes on by itself until the end.
            debugger.playing = false;
            debugger.runToEnd = true;
            return true;
        }
        if (machine.waitingForInput && event != ftxui::Event::Escape)
        {
            return false;
        }
        if (event == ftxui::Event::Character('q') || event == ftxui::Event::Escape)
        {
            screen.ExitLoopClosure()();
            return true;
        }
        if (event == ftxui::Event::ArrowRight || event == ftxui::Event::Character('n'))
        {
            Executor::step(debugger.ctx);
            debugger.runToEnd = false;
            return true;
        }
        if (event == ftxui::Event::ArrowLeft || event == ftxui::Event::Character('b'))
        {
            Executor::stepBack(debugger.ctx);
            debugger.playing = false;
            debugger.runToEnd = false;
            return true;
        }
        if (event == ftxui::Event::Character(' '))
        {
            debugger.playing = (debugger.playing == false);
            debugger.runToEnd = false;
            return true;
        }
        if (event == ftxui::Event::Character('e') || event == ftxui::Event::End)
        {
            Executor::run(debugger.ctx, Executor::DEFAULT_MAX_STEPS);
            debugger.playing = false;
            debugger.runToEnd = true;
            return true;
        }
        if (event == ftxui::Event::Character('r'))
        {
            Executor::reset(debugger.ctx);
            debugger.playing = false;
            debugger.runToEnd = false;
            return true;
        }
        if (event == ftxui::Event::Character('f'))
        {
            nextEncoding(debugger);
            return true;
        }
        return false; });

    std::atomic<bool> running(true);
    std::thread ticker([&screen, &running]
                       {
        while (running)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            screen.PostEvent(ftxui::Event::Custom);
        } });
    screen.Loop(application);
    running = false;
    ticker.join();
    return 0;
}
