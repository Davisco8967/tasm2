#include "ui/FlowWindow.h"
#include "flow/Flowchart.h"
#include "parser/Parser.h"
#include "filesystem/FileManager.h"
#include "platform/FileDialogs.h"
#include <imgui/imgui.h>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <string>

namespace
{
    Flowchart::Diagram diagram;
    std::string builtSource;
    bool builtAssembly = false;
    float builtCharWidth = 0.0f;
    bool builtOnce = false;

    struct Palette
    {
        ImU32 fill[5];
        ImU32 stroke[5];
        ImU32 text;
        ImU32 edge;
        ImU32 activeFill;
        ImU32 activeStroke;
        ImU32 background;
    };

    Palette palette(bool light)
    {
        Palette colors;
        if (light)
        {
            // terminal, process, decision, io, call (same order as Flowchart::Shape)
            ImU32 fill[5] = {IM_COL32(234, 242, 251, 255), IM_COL32(255, 255, 255, 255), IM_COL32(255, 244, 234, 255),
                             IM_COL32(236, 253, 243, 255), IM_COL32(244, 243, 255, 255)};
            ImU32 stroke[5] = {IM_COL32(33, 95, 154, 255), IM_COL32(52, 64, 84, 255), IM_COL32(181, 71, 8, 255),
                               IM_COL32(6, 118, 71, 255), IM_COL32(89, 37, 220, 255)};
            for (int index = 0; index < 5; index = index + 1)
            {
                colors.fill[index] = fill[index];
                colors.stroke[index] = stroke[index];
            }
            colors.text = IM_COL32(16, 24, 40, 255);
            colors.edge = IM_COL32(71, 84, 103, 255);
            colors.background = IM_COL32(248, 250, 252, 255);
        }
        else
        {
            ImU32 fill[5] = {IM_COL32(22, 50, 82, 255), IM_COL32(22, 32, 46, 255), IM_COL32(58, 36, 18, 255),
                             IM_COL32(16, 50, 31, 255), IM_COL32(37, 30, 69, 255)};
            ImU32 stroke[5] = {IM_COL32(116, 170, 226, 255), IM_COL32(141, 155, 176, 255), IM_COL32(240, 160, 102, 255),
                               IM_COL32(95, 209, 154, 255), IM_COL32(169, 155, 245, 255)};
            for (int index = 0; index < 5; index = index + 1)
            {
                colors.fill[index] = fill[index];
                colors.stroke[index] = stroke[index];
            }
            colors.text = IM_COL32(228, 235, 243, 255);
            colors.edge = IM_COL32(141, 155, 176, 255);
            colors.background = IM_COL32(15, 21, 32, 255);
        }
        colors.activeFill = light ? IM_COL32(255, 231, 214, 255) : IM_COL32(90, 48, 20, 255);
        colors.activeStroke = IM_COL32(228, 111, 43, 255);
        return colors;
    }

    void rebuild(const AppState &state)
    {
        float charWidth = ImGui::CalcTextSize("M").x;
        if (builtOnce && builtSource == state.content && builtAssembly == state.flowAssembly && builtCharWidth == charWidth)
        {
            return;
        }
        Flowchart::Options options;
        options.pseudocode = (state.flowAssembly == false);
        options.ascii = true;     // the IDE font has no arrows or math symbols
        options.charWidth = charWidth;
        options.lineHeight = ImGui::GetTextLineHeight() + 5.0f;
        diagram = Flowchart::build(Parser::parseSource(state.content), options);
        builtSource = state.content;
        builtAssembly = state.flowAssembly;
        builtCharWidth = charWidth;
        builtOnce = true;
    }

    bool containsInstruction(const Flowchart::Node &node, int instruction)
    {
        for (size_t index = 0; index < node.instructions.size(); index = index + 1)
        {
            if (node.instructions[index] == instruction)
            {
                return true;
            }
        }
        return false;
    }

    void exportSvg(const AppState &state)
    {
        Flowchart::Options options;
        options.pseudocode = (state.flowAssembly == false);
        Flowchart::Diagram full = Flowchart::build(Parser::parseSource(state.content), options);
        if (full.charts.empty())
        {
            return;
        }
        std::string svg = Flowchart::toSvg(full, options, true, "light");
        std::string name = "programma-diagramma.svg";
        if (state.filePath.empty() == false)
        {
            name = std::filesystem::path(state.filePath).stem().string() + "-diagramma.svg";
        }
#ifdef __EMSCRIPTEN__
        FileDialogs::downloadFile(name, svg);
#else
        std::string path;
        if (FileDialogs::chooseSaveSvgPath(path, name))
        {
            if (path.size() < 4 || path.compare(path.size() - 4, 4, ".svg") != 0)
            {
                path += ".svg";
            }
            FileManager::writeTextFile(path, svg);
        }
#endif
    }
}

void FlowWindow::render(AppState &state)
{
    if (state.showFlowWindow == false)
    {
        return;
    }
    float fontSize = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontSize * 46.0f, fontSize * 40.0f), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("Diagramma di flusso", &open) == false)
    {
        ImGui::End();
        if (open == false)
        {
            state.showFlowWindow = false;
        }
        return;
    }

    int mode = state.flowAssembly ? 1 : 0;
    ImGui::RadioButton("Pseudocodice", &mode, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Assembly", &mode, 1);
    state.flowAssembly = (mode == 1);
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (ImGui::Button(" - "))
    {
        state.flowZoom = state.flowZoom / 1.2f;
    }
    ImGui::SameLine();
    if (ImGui::Button("100%"))
    {
        state.flowZoom = 1.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button(" + "))
    {
        state.flowZoom = state.flowZoom * 1.2f;
    }
    if (state.flowZoom < 0.3f)
    {
        state.flowZoom = 0.3f;
    }
    if (state.flowZoom > 3.0f)
    {
        state.flowZoom = 3.0f;
    }
    ImGui::SameLine();
    if (ImGui::Button("Esporta SVG..."))
    {
        exportSvg(state);
    }

    rebuild(state);
    if (diagram.charts.empty())
    {
        ImGui::Spacing();
        ImGui::TextWrapped("Il diagramma compare quando il programma non contiene errori. Correggi gli errori indicati nell'IDE.");
        ImGui::End();
        if (open == false)
        {
            state.showFlowWindow = false;
        }
        return;
    }

    int current = -1;
    if (state.currentScreen == SCREEN_EXECUTOR && state.execCtx.history.empty() == false)
    {
        const MachineState &machine = Executor::current(state.execCtx);
        if (machine.halted == false)
        {
            current = machine.currentInstruction;
        }
    }
    if (state.currentScreen == SCREEN_EXECUTOR)
    {
        ImGui::TextDisabled("Il blocco in arancione contiene la prossima istruzione.");
    }
    else
    {
        ImGui::TextDisabled("Fai clic su un blocco per andare alla riga nel codice.");
    }

    Palette colors = palette(state.themeMode == THEME_LIGHT);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(colors.background));
    ImGui::BeginChild("FlowCanvas", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    float zoom = state.flowZoom;
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2((float)diagram.width * zoom, (float)diagram.height * zoom));
    bool clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
    ImVec2 mouse = ImGui::GetIO().MousePos;
    ImDrawList *draw = ImGui::GetWindowDrawList();
    ImFont *font = ImGui::GetFont();
    float textSize = fontSize * zoom;
    float thickness = 1.5f * zoom;

    for (size_t chartIndex = 0; chartIndex < diagram.charts.size(); chartIndex = chartIndex + 1)
    {
        const Flowchart::Chart &chart = diagram.charts[chartIndex];
        float baseX = origin.x + (float)chart.x * zoom;
        float baseY = origin.y + (float)chart.y * zoom;
        if (diagram.charts.size() > 1)
        {
            ImVec2 size = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, chart.title.c_str());
            draw->AddText(font, textSize, ImVec2(baseX + (float)chart.width * zoom / 2.0f - size.x / 2.0f, baseY + 4.0f * zoom), colors.text, chart.title.c_str());
        }
        for (size_t index = 0; index < chart.edges.size(); index = index + 1)
        {
            const Flowchart::Edge &edge = chart.edges[index];
            if (edge.points.size() < 2)
            {
                continue;
            }
            ImVec2 points[8];
            int count = 0;
            for (size_t point = 0; point < edge.points.size() && count < 8; point = point + 1)
            {
                points[count] = ImVec2(baseX + (float)edge.points[point].x * zoom, baseY + (float)edge.points[point].y * zoom);
                count = count + 1;
            }
            draw->AddPolyline(points, count, colors.edge, ImDrawFlags_None, thickness);
            ImVec2 tip = points[count - 1];
            ImVec2 from = points[count - 2];
            float dx = tip.x - from.x;
            float dy = tip.y - from.y;
            float length = dx * dx + dy * dy > 0.0f ? sqrtf(dx * dx + dy * dy) : 1.0f;
            dx = dx / length;
            dy = dy / length;
            float head = 7.0f * zoom;
            draw->AddTriangleFilled(tip, ImVec2(tip.x - dx * head - dy * head * 0.55f, tip.y - dy * head + dx * head * 0.55f),
                                    ImVec2(tip.x - dx * head + dy * head * 0.55f, tip.y - dy * head - dx * head * 0.55f), colors.edge);
            if (edge.hasJunction)
            {
                draw->AddCircleFilled(ImVec2(baseX + (float)edge.junction.x * zoom, baseY + (float)edge.junction.y * zoom), 3.0f * zoom, colors.edge);
            }
            if (edge.label.empty() == false)
            {
                float labelSize = textSize * 0.85f;
                ImVec2 size = font->CalcTextSizeA(labelSize, FLT_MAX, 0.0f, edge.label.c_str());
                bool leftSide = edge.points.size() > 2 && edge.points[1].x < edge.points[0].x;
                float x = baseX + (float)edge.labelPosition.x * zoom - (leftSide ? size.x : 0.0f);
                float y = baseY + (float)edge.labelPosition.y * zoom - size.y * 0.8f;
                draw->AddText(font, labelSize, ImVec2(x, y), colors.edge, edge.label.c_str());
            }
        }
        for (size_t index = 0; index < chart.nodes.size(); index = index + 1)
        {
            const Flowchart::Node &node = chart.nodes[index];
            ImVec2 min(baseX + (float)node.x * zoom, baseY + (float)node.y * zoom);
            ImVec2 max(min.x + (float)node.width * zoom, min.y + (float)node.height * zoom);
            bool active = current >= 0 && containsInstruction(node, current);
            ImU32 fill = active ? colors.activeFill : colors.fill[node.shape];
            ImU32 stroke = active ? colors.activeStroke : colors.stroke[node.shape];
            float width = active ? thickness * 2.0f : thickness;
            float midX = (min.x + max.x) / 2.0f;
            float midY = (min.y + max.y) / 2.0f;
            if (node.shape == Flowchart::SHAPE_DECISION)
            {
                ImVec2 a(midX, min.y), b(max.x, midY), c(midX, max.y), d(min.x, midY);
                draw->AddQuadFilled(a, b, c, d, fill);
                draw->AddQuad(a, b, c, d, stroke, width);
            }
            else if (node.shape == Flowchart::SHAPE_IO)
            {
                float slant = 12.0f * zoom;
                ImVec2 a(min.x + slant, min.y), b(max.x, min.y), c(max.x - slant, max.y), d(min.x, max.y);
                draw->AddQuadFilled(a, b, c, d, fill);
                draw->AddQuad(a, b, c, d, stroke, width);
            }
            else
            {
                float rounding = node.shape == Flowchart::SHAPE_TERMINAL ? (max.y - min.y) / 2.0f : 3.0f * zoom;
                draw->AddRectFilled(min, max, fill, rounding);
                draw->AddRect(min, max, stroke, rounding, ImDrawFlags_None, width);
                if (node.shape == Flowchart::SHAPE_CALL)
                {
                    draw->AddLine(ImVec2(min.x + 8.0f * zoom, min.y), ImVec2(min.x + 8.0f * zoom, max.y), stroke, width);
                    draw->AddLine(ImVec2(max.x - 8.0f * zoom, min.y), ImVec2(max.x - 8.0f * zoom, max.y), stroke, width);
                }
            }
            const std::vector<std::string> &lines = (state.flowAssembly && node.code.empty() == false) ? node.code : node.pseudo;
            float lineHeight = (ImGui::GetTextLineHeight() + 5.0f) * zoom;
            float top = midY - lines.size() * lineHeight / 2.0f + (lineHeight - textSize) / 2.0f;
            for (size_t line = 0; line < lines.size(); line = line + 1)
            {
                ImVec2 size = font->CalcTextSizeA(textSize, FLT_MAX, 0.0f, lines[line].c_str());
                draw->AddText(font, textSize, ImVec2(midX - size.x / 2.0f, top + line * lineHeight), colors.text, lines[line].c_str());
            }
            if (clicked && mouse.x >= min.x && mouse.x <= max.x && mouse.y >= min.y && mouse.y <= max.y &&
                state.currentScreen == SCREEN_IDE && node.firstLine > 0)
            {
                state.pendingEditorLine = node.firstLine;
            }
            if (ImGui::IsWindowHovered() && mouse.x >= min.x && mouse.x <= max.x && mouse.y >= min.y && mouse.y <= max.y && node.firstLine > 0)
            {
                ImGui::SetTooltip(node.firstLine == node.lastLine ? "Riga %d" : "Righe %d-%d", node.firstLine, node.lastLine);
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::End();
    if (open == false)
    {
        state.showFlowWindow = false;
    }
}
