#include "ui/ExecutorPanels.h"
#include "ui/ValueFormat.h"
#include "ui/DataView.h"
#include <imgui/imgui.h>
#include <string>
#include <vector>

void ExecutorPanels::renderMainRegisters(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Registri principali");
    const char *names[4] = {"AX", "BX", "CX", "DX"};
    uint16_t values[4] = {machine.ax, machine.bx, machine.cx, machine.dx};
    if (state.splitMainRegisters == false)
    {
        if (ImGui::BeginTable("MainRegistersFull", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Registro");
            ImGui::TableSetupColumn("Valore");
            ImGui::TableHeadersRow();
            for (int index = 0; index < 4; index = index + 1)
            {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(names[index]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
            }
            ImGui::EndTable();
        }
    }
    else
    {
        const char *highNames[4] = {"AH", "BH", "CH", "DH"};
        const char *lowNames[4] = {"AL", "BL", "CL", "DL"};
        if (ImGui::BeginTable("MainRegistersSplit", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
        {
            ImGui::TableSetupColumn("Registro");
            ImGui::TableSetupColumn("High");
            ImGui::TableSetupColumn("Low");
            ImGui::TableHeadersRow();
            for (int index = 0; index < 4; index = index + 1)
            {
                uint8_t high = (uint8_t)((values[index] >> 8) & 0xFF);
                uint8_t low = (uint8_t)(values[index] & 0xFF);
                std::string highText = std::string(highNames[index]) + "=" + ValueFormat::formatRegisterByte(high, state.encoding);
                std::string lowText = std::string(lowNames[index]) + "=" + ValueFormat::formatRegisterByte(low, state.encoding);
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(names[index]);
                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(highText.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(lowText.c_str());
            }
            ImGui::EndTable();
        }
    }
}

void ExecutorPanels::renderPointers(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Puntatori");
    if (ImGui::BeginTable("Pointers", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Registro");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[5] = {"IP", "SP", "BP", "SI", "DI"};
        uint16_t values[5] = {machine.ip, machine.sp, machine.bp, machine.si, machine.di};
        for (int index = 0; index < 5; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
        }
        ImGui::EndTable();
    }
}

void ExecutorPanels::renderSegments(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Segmenti");
    if (ImGui::BeginTable("Segments", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Registro");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[4] = {"CS", "DS", "ES", "SS"};
        uint16_t values[4] = {machine.cs, machine.ds, machine.es, machine.ss};
        for (int index = 0; index < 4; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(ValueFormat::formatRegisterWord(values[index], state.encoding).c_str());
        }
        ImGui::EndTable();
    }
}

void ExecutorPanels::renderFlags(const MachineState &machine)
{
    ImGui::TextUnformatted("Flag");
    if (ImGui::BeginTable("Flags", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
    {
        ImGui::TableSetupColumn("Flag");
        ImGui::TableSetupColumn("Valore");
        ImGui::TableHeadersRow();
        const char *names[9] = {"C (Carry)", "Z (Zero)", "S (Sign)", "O (Overflow)", "P (Parity)", "A (Auxiliary)", "T (Trap)", "I (Interrupt)", "D (Direction)"};
        bool values[9] = {machine.carryFlag, machine.zeroFlag, machine.signFlag, machine.overflowFlag, machine.parityFlag, machine.auxiliaryFlag, machine.trapFlag, machine.interruptFlag, machine.directionFlag};
        for (int index = 0; index < 9; index = index + 1)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(names[index]);
            ImGui::TableSetColumnIndex(1);
            if (values[index])
            {
                ImGui::TextUnformatted("1");
            }
            else
            {
                ImGui::TextUnformatted("0");
            }
        }
        ImGui::EndTable();
    }
}

void ExecutorPanels::renderStack(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Stack");
    ImGui::Separator();
    int stackTop = (int)machine.stack.size();
    int stackPointer = (int)machine.sp;
    if (stackPointer >= stackTop)
    {
        ImGui::TextUnformatted("(stack vuoto)");
        return;
    }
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
            ImGui::Text("       [%04X] %s", offset, value.c_str());
        }
        offset = offset + 2;
    }
}

void ExecutorPanels::renderVariables(AppState &state, const MachineState &machine)
{
    ImGui::TextUnformatted("Variabili (.data)");
    ImGui::Separator();
    if (machine.variables.empty())
    {
        ImGui::TextUnformatted("(nessuna variabile)");
        return;
    }
    std::vector<std::vector<std::string>> allElements;
    size_t maxElements = 1;
    for (size_t index = 0; index < machine.variables.size(); index = index + 1)
    {
        std::vector<std::string> elements = DataView::formatVariableElements(machine.variables[index], state.encoding);
        if (elements.size() > maxElements)
        {
            maxElements = elements.size();
        }
        allElements.push_back(elements);
    }

    const size_t maxColumns = 256;
    if (maxElements > maxColumns)
    {
        maxElements = maxColumns;
    }

    int columnCount = 2 + (int)maxElements;
    ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollX | ImGuiTableFlags_SizingFixedFit;
    if (ImGui::BeginTable("Variables", columnCount, tableFlags))
    {
        ImGui::TableSetupColumn("Nome");
        ImGui::TableSetupColumn("Tipo");
        for (size_t elementIndex = 0; elementIndex < maxElements; elementIndex = elementIndex + 1)
        {
            std::string header = "[" + std::to_string(elementIndex) + "]";
            ImGui::TableSetupColumn(header.c_str());
        }
        ImGui::TableHeadersRow();
        for (size_t index = 0; index < machine.variables.size(); index = index + 1)
        {
            const Variable &variable = machine.variables[index];
            const std::vector<std::string> &elements = allElements[index];
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(variable.name.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(DataView::dataTypeName(variable.type).c_str());
            for (size_t elementIndex = 0; elementIndex < elements.size() && elementIndex < maxElements; elementIndex = elementIndex + 1)
            {
                ImGui::TableSetColumnIndex(2 + (int)elementIndex);
                ImGui::TextUnformatted(elements[elementIndex].c_str());
            }
        }
        ImGui::EndTable();
    }
}
