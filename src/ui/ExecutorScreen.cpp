#include "ui/ExecutorScreen.h"
#include "ui/ValueFormat.h"
#include "executor/Executor.h"
#include "parser/ParseResult.h"
#include <imgui/imgui.h>
#include <string>

static int lastHighlighted = -1;
static bool errorMode = false;
static char inputFieldBuffer[256] = "";
static bool wasWaitingForInput = false;

static std::string opcodeMnemonic(OpCode opcode)
{
    if (opcode == OP_MOV)
    {
        return "MOV";
    }
    if (opcode == OP_XCHG)
    {
        return "XCHG";
    }
    if (opcode == OP_PUSH)
    {
        return "PUSH";
    }
    if (opcode == OP_POP)
    {
        return "POP";
    }
    if (opcode == OP_LEA)
    {
        return "LEA";
    }
    if (opcode == OP_ADD)
    {
        return "ADD";
    }
    if (opcode == OP_ADC)
    {
        return "ADC";
    }
    if (opcode == OP_SUB)
    {
        return "SUB";
    }
    if (opcode == OP_SBB)
    {
        return "SBB";
    }
    if (opcode == OP_INC)
    {
        return "INC";
    }
    if (opcode == OP_DEC)
    {
        return "DEC";
    }
    if (opcode == OP_MUL)
    {
        return "MUL";
    }
    if (opcode == OP_IMUL)
    {
        return "IMUL";
    }
    if (opcode == OP_DIV)
    {
        return "DIV";
    }
    if (opcode == OP_IDIV)
    {
        return "IDIV";
    }
    if (opcode == OP_NEG)
    {
        return "NEG";
    }
    if (opcode == OP_CMP)
    {
        return "CMP";
    }
    if (opcode == OP_AND)
    {
        return "AND";
    }
    if (opcode == OP_OR)
    {
        return "OR";
    }
    if (opcode == OP_XOR)
    {
        return "XOR";
    }
    if (opcode == OP_NOT)
    {
        return "NOT";
    }
    if (opcode == OP_TEST)
    {
        return "TEST";
    }
    if (opcode == OP_SHL)
    {
        return "SHL";
    }
    if (opcode == OP_SHR)
    {
        return "SHR";
    }
    if (opcode == OP_SAR)
    {
        return "SAR";
    }
    if (opcode == OP_ROL)
    {
        return "ROL";
    }
    if (opcode == OP_ROR)
    {
        return "ROR";
    }
    if (opcode == OP_RCL)
    {
        return "RCL";
    }
    if (opcode == OP_RCR)
    {
        return "RCR";
    }
    if (opcode == OP_JMP)
    {
        return "JMP";
    }
    if (opcode == OP_JE)
    {
        return "JE";
    }
    if (opcode == OP_JNE)
    {
        return "JNE";
    }
    if (opcode == OP_JZ)
    {
        return "JZ";
    }
    if (opcode == OP_JNZ)
    {
        return "JNZ";
    }
    if (opcode == OP_JG)
    {
        return "JG";
    }
    if (opcode == OP_JGE)
    {
        return "JGE";
    }
    if (opcode == OP_JL)
    {
        return "JL";
    }
    if (opcode == OP_JLE)
    {
        return "JLE";
    }
    if (opcode == OP_JA)
    {
        return "JA";
    }
    if (opcode == OP_JAE)
    {
        return "JAE";
    }
    if (opcode == OP_JB)
    {
        return "JB";
    }
    if (opcode == OP_JBE)
    {
        return "JBE";
    }
    if (opcode == OP_JC)
    {
        return "JC";
    }
    if (opcode == OP_JNC)
    {
        return "JNC";
    }
    if (opcode == OP_JO)
    {
        return "JO";
    }
    if (opcode == OP_JNO)
    {
        return "JNO";
    }
    if (opcode == OP_JS)
    {
        return "JS";
    }
    if (opcode == OP_JNS)
    {
        return "JNS";
    }
    if (opcode == OP_LOOP)
    {
        return "LOOP";
    }
    if (opcode == OP_CALL)
    {
        return "CALL";
    }
    if (opcode == OP_RET)
    {
        return "RET";
    }
    if (opcode == OP_INT)
    {
        return "INT";
    }
    if (opcode == OP_NOP)
    {
        return "NOP";
    }
    if (opcode == OP_HLT)
    {
        return "HLT";
    }
    return "";
}

static std::string instructionText(const CodeSegment &segment)
{
    std::string text;
    if (segment.isLabel && segment.labelName.empty() == false)
    {
        text = segment.labelName + ":";
    }
    if (segment.opcode != OP_NONE)
    {
        if (text.empty() == false)
        {
            text = text + " ";
        }
        text = text + opcodeMnemonic(segment.opcode);
        if (segment.operand1.empty() == false)
        {
            text = text + " " + segment.operand1;
        }
        if (segment.operand2.empty() == false)
        {
            text = text + ", " + segment.operand2;
        }
    }
    if (segment.isComment && segment.commentText.empty() == false)
    {
        if (text.empty() == false)
        {
            text = text + "  ";
        }
        text = text + segment.commentText;
    }
    if (text.empty())
    {
        text = " ";
    }
    return text;
}

static void renderRegisterRow(AppState &state, const char *name, uint16_t value)
{
    uint8_t high = (uint8_t)((value >> 8) & 0xFF);
    uint8_t low = (uint8_t)(value & 0xFF);
    std::string full = ValueFormat::formatRegisterWord(value, state.encoding);
    std::string highText = ValueFormat::formatRegisterByte(high, state.encoding);
    std::string lowText = ValueFormat::formatRegisterByte(low, state.encoding);
    ImGui::Text("%s = %s    H=%s  L=%s", name, full.c_str(), highText.c_str(), lowText.c_str());
}

static void renderState(AppState &state)
{
    const MachineState &machine = Executor::current(state.execCtx);

    ImGui::TextUnformatted("Registri");
    ImGui::Separator();
    renderRegisterRow(state, "AX", machine.ax);
    renderRegisterRow(state, "BX", machine.bx);
    renderRegisterRow(state, "CX", machine.cx);
    renderRegisterRow(state, "DX", machine.dx);

    ImGui::Spacing();
    ImGui::TextUnformatted("Stack");
    ImGui::Separator();
    int stackTop = (int)machine.stack.size();
    int stackPointer = (int)machine.sp;
    if (stackPointer >= stackTop)
    {
        ImGui::TextUnformatted("(stack vuoto)");
    }
    else
    {
        int offset = stackPointer;
        while (offset + 1 < stackTop)
        {
            uint16_t word = (uint16_t)((unsigned int)machine.stack[offset] | ((unsigned int)machine.stack[offset + 1] << 8));
            std::string value = ValueFormat::formatWord(word, state.encoding);
            if (offset == stackPointer)
            {
                ImGui::Text("SP -> [%04X] %s", offset, value.c_str());
            }
            else
            {
                ImGui::Text("      [%04X] %s", offset, value.c_str());
            }
            offset = offset + 2;
        }
    }

    ImGui::Spacing();
    ImGui::TextUnformatted("Flag");
    ImGui::Separator();
    ImGui::Text("C=%d  Z=%d  S=%d  O=%d  P=%d  A=%d  T=%d  I=%d  D=%d",
                (int)machine.carryFlag, (int)machine.zeroFlag, (int)machine.signFlag,
                (int)machine.overflowFlag, (int)machine.parityFlag, (int)machine.auxiliaryFlag,
                (int)machine.trapFlag, (int)machine.interruptFlag, (int)machine.directionFlag);

    ImGui::Spacing();
    ImGui::TextUnformatted("Puntatori");
    ImGui::Separator();
    ImGui::Text("IP = %s", ValueFormat::formatRegisterWord(machine.ip, state.encoding).c_str());
    ImGui::Text("SP = %s", ValueFormat::formatRegisterWord(machine.sp, state.encoding).c_str());
    ImGui::Text("SI = %s", ValueFormat::formatRegisterWord(machine.si, state.encoding).c_str());
    ImGui::Text("DI = %s", ValueFormat::formatRegisterWord(machine.di, state.encoding).c_str());
    ImGui::Text("BP = %s", ValueFormat::formatRegisterWord(machine.bp, state.encoding).c_str());

    ImGui::Spacing();
    ImGui::TextUnformatted("Segmenti");
    ImGui::Separator();
    ImGui::Text("CS = %s", ValueFormat::formatRegisterWord(machine.cs, state.encoding).c_str());
    ImGui::Text("DS = %s", ValueFormat::formatRegisterWord(machine.ds, state.encoding).c_str());
    ImGui::Text("ES = %s", ValueFormat::formatRegisterWord(machine.es, state.encoding).c_str());
    ImGui::Text("SS = %s", ValueFormat::formatRegisterWord(machine.ss, state.encoding).c_str());
}

static void renderCode(AppState &state)
{
    const MachineState &machine = Executor::current(state.execCtx);
    int currentIndex = machine.currentInstruction;
    for (size_t index = 0; index < state.execCtx.code.size(); index = index + 1)
    {
        const CodeSegment &segment = state.execCtx.code[index];
        std::string line = instructionText(segment);
        bool isCurrent = ((int)index == currentIndex);
        bool dimmed = (segment.isComment || segment.opcode == OP_NONE);
        ImGui::PushID((int)index);
        if (dimmed && isCurrent == false)
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.5f, 0.5f, 0.5f, 1.0f));
            ImGui::TextUnformatted(line.c_str());
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::Selectable(line.c_str(), isCurrent);
        }
        if (isCurrent && lastHighlighted != currentIndex)
        {
            ImGui::SetScrollHereY(0.5f);
        }
        ImGui::PopID();
    }
    lastHighlighted = currentIndex;
}

static void renderControls(AppState &state)
{
    const MachineState &machine = Executor::current(state.execCtx);
    bool halted = machine.halted;
    bool atStart = (state.execCtx.history.size() <= 1);
    bool waiting = machine.waitingForInput;
    bool blockForward = halted || waiting;

    std::string playLabel = "Riproduci";
    if (state.isPlaying)
    {
        playLabel = "Pausa";
    }

    ImGui::BeginDisabled(blockForward);
    if (ImGui::Button(playLabel.c_str(), ImVec2(110.0f, 0.0f)))
    {
        if (state.isPlaying)
        {
            state.isPlaying = false;
        }
        else
        {
            state.isPlaying = true;
            state.playAccumulator = 0.0f;
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(blockForward);
    if (ImGui::Button("Step Avanti"))
    {
        Executor::step(state.execCtx);
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(atStart);
    if (ImGui::Button("Step Indietro"))
    {
        Executor::stepBack(state.execCtx);
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(atStart);
    if (ImGui::Button("Vai all'Inizio"))
    {
        Executor::reset(state.execCtx);
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    ImGui::BeginDisabled(blockForward);
    if (ImGui::Button("Vai alla Fine"))
    {
        int guard = 0;
        while (Executor::current(state.execCtx).halted == false && guard < 100000)
        {
            Executor::step(state.execCtx);
            guard = guard + 1;
        }
        state.isPlaying = false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();

    if (ImGui::Button("Torna all'IDE"))
    {
        state.isPlaying = false;
        state.currentScreen = SCREEN_IDE;
    }
}

static void renderErrors(AppState &state)
{
    ImGui::TextUnformatted("Errori di parsing - correggi nell'IDE prima di eseguire:");
    ImGui::Separator();
    for (size_t index = 0; index < state.parseErrors.size(); index = index + 1)
    {
        ImGui::Text("Riga %d: %s", state.parseErrors[index].lineNumber, state.parseErrors[index].message.c_str());
    }
    ImGui::Spacing();
    if (ImGui::Button("Torna all'IDE", ImVec2(200.0f, 40.0f)))
    {
        state.currentScreen = SCREEN_IDE;
    }
}

static void renderConsole(AppState &state)
{
    bool waiting = Executor::current(state.execCtx).waitingForInput;
    ImGui::TextUnformatted("Console");
    ImGui::Separator();
    ImGui::TextWrapped("%s", Executor::current(state.execCtx).outputBuffer.c_str());
    if (waiting)
    {
        ImGui::Spacing();
        ImGui::TextUnformatted("In attesa di input:");
        ImGui::SameLine();
        if (wasWaitingForInput == false)
        {
            ImGui::SetKeyboardFocusHere();
        }
        ImGui::SetNextItemWidth(300.0f);
        bool submitted = ImGui::InputText("##inputField", inputFieldBuffer, sizeof(inputFieldBuffer), ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        bool clicked = ImGui::Button("Invia");
        if (submitted || clicked)
        {
            MachineState &top = state.execCtx.history.back();
            top.inputBuffer += std::string(inputFieldBuffer);
            top.inputBuffer += "\n";
            top.waitingForInput = false;
            inputFieldBuffer[0] = '\0';
            Executor::step(state.execCtx);
        }
    }
    wasWaitingForInput = waiting;
}

static void advanceAutoPlay(AppState &state)
{
    if (state.isPlaying == false)
    {
        return;
    }
    if (Executor::current(state.execCtx).halted)
    {
        state.isPlaying = false;
        return;
    }
    if (Executor::current(state.execCtx).waitingForInput)
    {
        state.isPlaying = false;
        return;
    }
    float deltaTime = ImGui::GetIO().DeltaTime;
    if (deltaTime > 0.25f)
    {
        deltaTime = 0.25f;
    }
    int steps = ValueFormat::autoPlayStepCount(state.playAccumulator, deltaTime, state.autoPlaySpeed);
    int index = 0;
    while (index < steps)
    {
        if (Executor::current(state.execCtx).halted)
        {
            break;
        }
        Executor::step(state.execCtx);
        index = index + 1;
    }
    if (Executor::current(state.execCtx).halted)
    {
        state.isPlaying = false;
    }
}

void ExecutorScreen::render(AppState &state)
{
    if (state.executorNeedsInit)
    {
        state.executorNeedsInit = false;
        state.isPlaying = false;
        state.playAccumulator = 0.0f;
        lastHighlighted = -1;
        if (state.parseErrors.empty() == false)
        {
            errorMode = true;
        }
        else
        {
            errorMode = false;
            ParseResult parseResult;
            parseResult.stackLines = state.stackLines;
            parseResult.dataLines = state.dataLines;
            parseResult.codeLines = state.codeLines;
            parseResult.errors = state.parseErrors;
            Executor::init(state.execCtx, parseResult);
        }
    }

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Esecutore", NULL, flags);

    if (errorMode)
    {
        renderErrors(state);
        ImGui::End();
        return;
    }

    advanceAutoPlay(state);

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float controlsHeight = 48.0f;
    float consoleHeight = 130.0f;
    float panesHeight = totalSize.y - controlsHeight - consoleHeight - 16.0f;
    float leftWidth = totalSize.x * 0.60f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("StatePane", ImVec2(leftWidth, panesHeight), true);
    renderState(state);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("CodePane", ImVec2(rightWidth, panesHeight), true);
    renderCode(state);
    ImGui::EndChild();

    ImGui::BeginChild("ConsolePane", ImVec2(0.0f, consoleHeight), true);
    renderConsole(state);
    ImGui::EndChild();

    renderControls(state);

    ImGui::End();
}
