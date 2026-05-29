#include "ui/ExecutorScreen.h"
#include "ui/ValueFormat.h"
#include "executor/Executor.h"
#include "ui/ExecutorPanels.h"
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
        while (Executor::current(state.execCtx).halted == false &&
               Executor::current(state.execCtx).waitingForInput == false &&
               guard < 100000)
        {
            Executor::step(state.execCtx);
            guard = guard + 1;
        }
        state.isPlaying = false;
    }
    ImGui::EndDisabled();

    std::string backLabel = "Torna all'IDE";
    float backWidth = ImGui::CalcTextSize(backLabel.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f;
    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - backWidth);
    if (ImGui::Button(backLabel.c_str()))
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

    renderControls(state);
    ImGui::Separator();

    const MachineState &machine = Executor::current(state.execCtx);

    ImVec2 totalSize = ImGui::GetContentRegionAvail();
    float consoleHeight = 130.0f;
    float panesHeight = totalSize.y - consoleHeight - 8.0f;
    float leftWidth = totalSize.x * 0.40f;
    float rightWidth = totalSize.x - leftWidth - 8.0f;

    ImGui::BeginChild("RegistersColumn", ImVec2(leftWidth, panesHeight), true);
    ExecutorPanels::renderMainRegisters(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderPointers(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderSegments(state, machine);
    ImGui::Spacing();
    ExecutorPanels::renderFlags(machine);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("RightColumn", ImVec2(rightWidth, panesHeight), false);
    float codeHeight = panesHeight * 0.50f;
    ImGui::BeginChild("CodePane", ImVec2(0.0f, codeHeight), true);
    renderCode(state);
    ImGui::EndChild();

    ImVec2 bottomSize = ImGui::GetContentRegionAvail();
    float stackWidth = bottomSize.x * 0.45f;
    float varsWidth = bottomSize.x - stackWidth - 8.0f;

    ImGui::BeginChild("StackPane", ImVec2(stackWidth, 0.0f), true);
    ExecutorPanels::renderStack(state, machine);
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("VariablesPane", ImVec2(varsWidth, 0.0f), true);
    ExecutorPanels::renderVariables(state, machine);
    ImGui::EndChild();

    ImGui::EndChild();

    ImGui::BeginChild("ConsolePane", ImVec2(0.0f, consoleHeight), true);
    renderConsole(state);
    ImGui::EndChild();

    ImGui::End();
}
