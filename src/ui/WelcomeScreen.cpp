#include "ui/WelcomeScreen.h"
#include "ui/Texture.h"
#include "app/Actions.h"
#include <imgui/imgui.h>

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
    backgroundLoaded = Texture::loadFromFile("Logo_esteso.png", backgroundTextureId, backgroundWidth, backgroundHeight);
}

void WelcomeScreen::render(AppState &state)
{
    ensureBackground();

    ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::Begin("Benvenuto", NULL, flags);

    ImVec2 windowPos = ImGui::GetWindowPos();
    ImVec2 windowSize = ImGui::GetWindowSize();

    if (backgroundLoaded)
    {
        float imageAspect = (float)backgroundWidth / (float)backgroundHeight;
        float drawWidth = windowSize.x * 0.6f;
        float drawHeight = drawWidth / imageAspect;
        float drawX = windowPos.x + (windowSize.x - drawWidth) / 2.0f;
        float drawY = windowPos.y + (windowSize.y - drawHeight) / 2.0f;
        ImVec2 topLeft = ImVec2(drawX, drawY);
        ImVec2 bottomRight = ImVec2(drawX + drawWidth, drawY + drawHeight);
        ImU32 tint = IM_COL32(255, 255, 255, 38);
        ImGui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)backgroundTextureId, topLeft, bottomRight, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), tint);
    }

    ImVec2 buttonSize = ImVec2(340.0f, 90.0f);
    float buttonX = (windowSize.x - buttonSize.x) / 2.0f;

    ImVec4 accent = ImVec4(state.accentR, state.accentG, state.accentB, 1.0f);
    ImVec4 accentHovered = ImVec4(state.accentR * 1.2f, state.accentG * 1.2f, state.accentB * 1.2f, 1.0f);

    ImGui::Dummy(ImVec2(0.0f, 100.0f));

    float titleWidth = ImGui::CalcTextSize("TASM2 IDE").x;
    ImGui::SetCursorPosX((windowSize.x - titleWidth) / 2.0f);
    ImGui::TextUnformatted("TASM2 IDE");

    float subtitleWidth = ImGui::CalcTextSize("Ambiente di sviluppo Assembly 8086").x;
    ImGui::SetCursorPosX((windowSize.x - subtitleWidth) / 2.0f);
    ImGui::TextUnformatted("Ambiente di sviluppo Assembly 8086");

    ImGui::Dummy(ImVec2(0.0f, 60.0f));

    ImGui::PushStyleColor(ImGuiCol_Button, accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, accentHovered);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.0f);

    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Crea nuovo file", buttonSize))
    {
        Actions::requestNew(state);
    }

    ImGui::Dummy(ImVec2(0.0f, 30.0f));
    ImGui::SetCursorPosX(buttonX);
    if (ImGui::Button("Apri file", buttonSize))
    {
        Actions::requestOpen(state);
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);

    ImGui::End();
}
