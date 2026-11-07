#include "ui/WelcomeScreen.h"
#include "ui/Texture.h"
#include "app/Actions.h"
#include "app/Examples.h"
#include <imgui/imgui.h>

#include "LogoData.h"

static bool backgroundLoadAttempted = false;
static bool backgroundLoaded = false;
static unsigned int backgroundTextureId = 0;
static int backgroundWidth = 0;
static int backgroundHeight = 0;

static void ensureBackground()
{
    if (backgroundLoadAttempted)
    {
        return;
    }
    backgroundLoadAttempted = true;

    backgroundLoaded = Texture::loadFromMemory(logoPngData, (int)sizeof(logoPngData), backgroundTextureId, backgroundWidth, backgroundHeight);
}

void WelcomeScreen::render(AppState &state)
{
    ensureBackground();

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Benvenuto", NULL, flags);

    ImVec2 windowSize = ImGui::GetWindowSize();

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = ImVec4(state.accentR * 1.2f, state.accentG * 1.2f, state.accentB * 1.2f, 1.0f);

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    if (backgroundLoaded)
    {
        float imageAspect = (float)backgroundWidth / (float)backgroundHeight;
        float logoWidth = windowSize.x * 0.5f;
        if (logoWidth > 520.0f)
        {
            logoWidth = 520.0f;
        }
        float logoHeight = logoWidth / imageAspect;
        ImGui::SetCursorPosX((windowSize.x - logoWidth) / 2.0f);
        ImGui::Image((ImTextureID)(intptr_t)backgroundTextureId, ImVec2(logoWidth, logoHeight));
    }
    else
    {
        float titleWidth = ImGui::CalcTextSize("TASM2 IDE").x;
        ImGui::SetCursorPosX((windowSize.x - titleWidth) / 2.0f);
        ImGui::TextUnformatted("TASM2 IDE");
    }

    float subtitleWidth = ImGui::CalcTextSize("Ambiente di sviluppo Assembly 8086").x;
    ImGui::SetCursorPosX((windowSize.x - subtitleWidth) / 2.0f);
    ImGui::TextUnformatted("Ambiente di sviluppo Assembly 8086");

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    ImVec2 buttonSize = ImVec2(260.0f, 80.0f);
    float buttonSpacing = 40.0f;
    float rowWidth = buttonSize.x * 2.0f + buttonSpacing;
    float rowStartX = (windowSize.x - rowWidth) / 2.0f;

    ImGui::PushStyleColor(ImGuiCol_Button, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHovered);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);

    ImGui::SetCursorPosX(rowStartX);
    if (ImGui::Button("Crea nuovo file", buttonSize))
    {
        Actions::requestNew(state);
    }

    ImGui::SameLine(0.0f, buttonSpacing);
    if (ImGui::Button("Apri file", buttonSize))
    {
        Actions::requestOpen(state);
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    ImGui::Dummy(ImVec2(0.0f, 30.0f));
    float listWidth = rowWidth;
    ImGui::SetCursorPosX(rowStartX);
    ImGui::TextDisabled("Oppure parti da un esempio commentato:");
    ImGui::SetCursorPosX(rowStartX);
    ImGui::BeginChild("ExamplesList", ImVec2(listWidth, 0.0f), ImGuiChildFlags_None);
    float widestTitle = 0.0f;
    for (int index = 0; index < Examples::count(); index = index + 1)
    {
        float titleWidth = ImGui::CalcTextSize(Examples::title(index).c_str()).x;
        if (titleWidth > widestTitle)
        {
            widestTitle = titleWidth;
        }
    }
    int columnCount = 2;
    if (widestTitle > listWidth * 0.5f - ImGui::GetStyle().CellPadding.x * 2.0f)
    {
        columnCount = 1;
    }
    if (ImGui::BeginTable("Examples", columnCount))
    {
        for (int index = 0; index < Examples::count(); index = index + 1)
        {
            ImGui::TableNextColumn();
            ImGui::PushID(index);
            if (ImGui::Selectable(Examples::title(index).c_str()))
            {
                Actions::requestExample(state, index);
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::End();
}
